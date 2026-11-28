// implementation-cpp/src/blockchain_test.cpp
//
// Replay a raw block stream (concatenated wire-format blocks) against the
// CHIP-2025-03 reference headers, starting from a pre-upgrade or post-upgrade
// checkpoint.
//
// Uses only the CHIP's headers: block_ticks, asert_ticks (+asert_common),
// abla_ticks, subsidy_ticks, bip34, timelock_ticks, plus sha256.h for hashing.
//
// Checked: framing, prev-hash linkage, header hash, merkle root and duplicate
// txids, PoW, nTime > MTP(prev), tick continuity, activation predicate, ASERT
// nBits, ABLA state (epsilon/beta/blocksize/interval/limit/next-limit) block by
// block, block size vs ABLA limit, subsidy, coinbase shape rule and named-txid
// ban, and (optional) height- and time-mode locktime/sequence and coinbase
// maturity, plus coinbase <= subsidy+fees when the UTXO set covers every input.
//
// Not checked: script/VM execution, sigchecks, parking/finalization policy
// (linear replay has one tip), future-time limit (node-local).

#include "sha256.h"

#include "abla_ticks.h"
#include "asert_common.h"
#include "asert_ticks.h"
#include "bip34.h"
#include "block_ticks.h"
#include "subsidy_ticks.h"
#include "timelock_ticks.h"

#include <CLI/CLI.hpp>

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fstream>
#include <limits>
#include <map>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

using u128 = __uint128_t;

std::string u128Str(u128 v) {
    if (v == 0) return "0";
    std::string s;
    while (v > 0) { s += char('0' + int(v % 10)); v /= 10; }
    std::reverse(s.begin(), s.end());
    return s;
}

std::vector<std::string> splitComma(const std::string &s) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == ',') { out.push_back(cur); cur.clear(); }
        else cur += c;
    }
    out.push_back(cur);
    return out;
}

// ---------------------------------------------------------------- bytes

struct Reader {
    const uint8_t *p;
    size_t n;
    size_t off = 0;

    Reader(const uint8_t *p_, size_t n_) : p(p_), n(n_) {}

    void need(size_t k) const {
        if (off > n || k > n - off) throw std::runtime_error("truncated block stream");
    }
    uint8_t u8() { need(1); return p[off++]; }
    uint32_t u32() {
        need(4);
        const uint32_t v = uint32_t(p[off]) | (uint32_t(p[off + 1]) << 8) |
                           (uint32_t(p[off + 2]) << 16) | (uint32_t(p[off + 3]) << 24);
        off += 4; return v;
    }
    uint64_t u64() {
        need(8);
        uint64_t v = 0;
        for (int i = 0; i < 8; ++i) v |= uint64_t(p[off + i]) << (8 * i);
        off += 8; return v;
    }
    void bytes(uint8_t *out, size_t k) { need(k); std::memcpy(out, p + off, k); off += k; }
    std::vector<uint8_t> vec(size_t k) {
        need(k);
        std::vector<uint8_t> v(p + off, p + off + k);
        off += k; return v;
    }
    uint64_t varint() {
        const uint8_t f = u8();
        if (f < 0xfd) return f;
        if (f == 0xfd) {
            need(2);
            const uint16_t v = uint16_t(p[off]) | (uint16_t(p[off + 1]) << 8);
            off += 2; return v;
        }
        if (f == 0xfe) return u32();
        return u64();
    }
    size_t remaining() const { return n - off; }
};

// ---------------------------------------------------------------- blocks

struct TxIn {
    uint8_t prevHash[32] = {};
    uint32_t prevN = 0;
    uint32_t seq = 0;
};

struct TxOut {
    int64_t value = 0;
};

struct Tx {
    uint32_t version = 0;
    std::vector<TxIn> vin;
    std::vector<TxOut> vout;
    uint32_t locktime = 0;
    uint8_t txid[32] = {};
    size_t rawBegin = 0, rawEnd = 0;

    bool isCoinbase() const {
        if (vin.size() != 1) return false;
        static const uint8_t zero[32] = {};
        return vin[0].prevN == 0xffffffffu &&
               std::memcmp(vin[0].prevHash, zero, 32) == 0;
    }

    u128 valueOut() const {
        u128 sum = 0;
        for (const auto &o : vout) sum += u128(uint64_t(o.value));
        return sum;
    }
};

struct Header {
    uint32_t version = 0;
    uint8_t prev[32] = {};
    uint8_t merkle[32] = {};
    uint32_t time = 0, bits = 0, nonce = 0;
    uint8_t hash[32] = {};
    size_t rawBegin = 0, rawEnd = 0;
};

struct Block {
    Header hdr;
    std::vector<Tx> txs;
    size_t size = 0;
};

Tx parseTx(Reader &r) {
    Tx tx;
    tx.rawBegin = r.off;
    tx.version = r.u32();
    const uint64_t nin = r.varint();
    if (nin > 1'000'000) throw std::runtime_error("absurd vin count");
    tx.vin.reserve(size_t(nin));
    for (uint64_t i = 0; i < nin; ++i) {
        TxIn in;
        r.bytes(in.prevHash, 32);
        in.prevN = r.u32();
        const uint64_t sl = r.varint();
        if (sl > r.remaining()) throw std::runtime_error("bad scriptSig length");
        (void)r.vec(size_t(sl));
        in.seq = r.u32();
        tx.vin.push_back(std::move(in));
    }
    const uint64_t nout = r.varint();
    if (nout > 1'000'000) throw std::runtime_error("absurd vout count");
    tx.vout.reserve(size_t(nout));
    for (uint64_t i = 0; i < nout; ++i) {
        TxOut out;
        out.value = int64_t(r.u64());
        const uint64_t sl = r.varint();
        if (sl > r.remaining()) throw std::runtime_error("bad scriptPubKey length");
        (void)r.vec(size_t(sl));
        tx.vout.push_back(std::move(out));
    }
    tx.locktime = r.u32();
    tx.rawEnd = r.off;
    crypto::dsha256(r.p + tx.rawBegin, tx.rawEnd - tx.rawBegin, tx.txid);
    return tx;
}

Block parseBlock(const uint8_t *p, size_t n, size_t &off) {
    Reader r(p, n);
    r.off = off;
    Block b;
    b.hdr.rawBegin = r.off;
    b.hdr.version = r.u32();
    r.bytes(b.hdr.prev, 32);
    r.bytes(b.hdr.merkle, 32);
    b.hdr.time = r.u32();
    b.hdr.bits = r.u32();
    b.hdr.nonce = r.u32();
    b.hdr.rawEnd = r.off;
    crypto::dsha256(p + b.hdr.rawBegin, 80, b.hdr.hash);

    const uint64_t ntx = r.varint();
    if (ntx == 0 || ntx > 1'000'000) throw std::runtime_error("bad tx count");
    b.txs.reserve(size_t(ntx));
    for (uint64_t i = 0; i < ntx; ++i) b.txs.push_back(parseTx(r));

    b.size = r.off - b.hdr.rawBegin;
    off = r.off;
    return b;
}

// BCH rejects mutated merkle trees, equivalent to rejecting duplicate txids.
// The odd-tail duplication is legitimate, so it must not be flagged.
void merkleRoot(const std::vector<std::array<uint8_t, 32>> &txids,
                uint8_t out[32], bool &mutated) {
    mutated = false;
    std::vector<std::array<uint8_t, 32>> v = txids;
    while (v.size() > 1) {
        for (size_t i = 0; i + 1 < v.size(); i += 2) {
            if (v[i] == v[i + 1]) mutated = true;
        }
        if (v.size() & 1) v.push_back(v.back());
        std::vector<std::array<uint8_t, 32>> next;
        next.reserve(v.size() / 2);
        for (size_t i = 0; i + 1 < v.size(); i += 2) {
            uint8_t buf[64], h[32];
            std::memcpy(buf, v[i].data(), 32);
            std::memcpy(buf + 32, v[i + 1].data(), 32);
            crypto::dsha256(buf, 64, h);
            std::array<uint8_t, 32> a{};
            std::memcpy(a.data(), h, 32);
            next.push_back(a);
        }
        v = std::move(next);
    }
    if (v.size() == 1) std::memcpy(out, v[0].data(), 32);
    else std::memset(out, 0, 32);
}

// ---------------------------------------------------------------- arith

arith_uint256 arithFromHash(const uint8_t h[32]) {
    static const char *d = "0123456789abcdef";
    std::string s; s.reserve(64);
    for (int i = 31; i >= 0; --i) { s += d[h[i] >> 4]; s += d[h[i] & 0xf]; }
    return arith_uint256(s);
}

struct TargetInfo {
    bool ok = false;
    bool negative = false;
    bool overflow = false;
    arith_uint256 target;
};

TargetInfo targetFromBits(uint32_t bits) {
    TargetInfo ti;
    ti.target.SetCompact(bits, &ti.negative, &ti.overflow);
    ti.ok = !ti.negative && !ti.overflow && ti.target != arith_uint256(0);
    return ti;
}

arith_uint256 blockProof(uint32_t bits) {
    const TargetInfo ti = targetFromBits(bits);
    if (!ti.ok) return arith_uint256(0);
    return (~ti.target / (ti.target + arith_uint256(1))) + arith_uint256(1);
}

// ---------------------------------------------------------------- network

struct NetworkParams {
    std::string name;
    std::string powLimitHex;
    bool allowMinDifficulty = false;
    int64_t halfLife = 172800;
    bool hasAnchor = true;
    int anchorHeight = 0;
    uint32_t anchorBits = 0x1d00ffff;
    int64_t anchorPrevTime = 0;
    int64_t anchorTick = -1;      // -1: derive as anchorHeight * 600
    int64_t anchorInterval = 600;
    uint64_t ablaDefaultBlockSize = 32'000'000;
    bool ablaFixedSize = false;
    uint64_t chunksPerEra = 210'000;
    int64_t activationMtp = 1810382400;
};

NetworkParams networkParams(const std::string &net) {
    NetworkParams p;
    p.name = net;
    p.powLimitHex = "00000000ffffffffffffffffffffffffffffffffffffffffffffffffffffffff";

    if (net == "mainnet") {
        p.anchorHeight = 661647;
        p.anchorBits = 0x1804dafe;
        p.anchorPrevTime = 1605447844;
    } else if (net == "regtest") {
        p.allowMinDifficulty = true;
        p.anchorHeight = 661647;
        p.anchorBits = 0x1804dafe;
        p.anchorPrevTime = 1605447844;
        p.chunksPerEra = 150;
    } else if (net == "testnet3") {
        p.allowMinDifficulty = true;
        p.anchorHeight = 1421481;
        p.anchorBits = 0x1d00ffff;
        p.anchorPrevTime = 1605445400;
        p.ablaFixedSize = true;
    } else if (net == "testnet4") {
        p.allowMinDifficulty = true;
        p.anchorHeight = 16844;
        p.anchorBits = 0x1d00ffff;
        p.anchorPrevTime = 1605451779;
        p.ablaDefaultBlockSize = 2'000'000;
        p.ablaFixedSize = true;
    } else if (net == "chipnet") {
        p.allowMinDifficulty = true;
        p.halfLife = 3600;
        p.anchorHeight = 16844;
        p.anchorBits = 0x1d00ffff;
        p.anchorPrevTime = 1605451779;
        p.ablaDefaultBlockSize = 2'000'000;
        p.activationMtp = 1794744000;
    } else if (net == "scalenet") {
        p.allowMinDifficulty = true;
        p.hasAnchor = false;
        p.ablaDefaultBlockSize = 256'000'000;
    } else {
        throw std::runtime_error("unknown --network: " + net);
    }
    return p;
}

// ---------------------------------------------------------------- sidecars

struct Utxo {
    int64_t value = 0;
    int height = 0;
    bool coinbase = false;
    int64_t fundingMTP = 0;
};

using OutPointKey = std::pair<std::array<uint8_t, 32>, uint32_t>;

OutPointKey outpointKey(const uint8_t txid[32], uint32_t n) {
    OutPointKey k{};
    std::memcpy(k.first.data(), txid, 32);
    k.second = n;
    return k;
}

struct AblaRow {
    uint64_t height = 0;
    uint64_t epsilon = 0, beta = 0, blocksize = 0;
    uint64_t blockinterval = 0, blocksizelimit = 0;
    uint64_t nextblockinterval = 0, nextblocksizelimit = 0;
};

struct HdrRow {
    uint64_t height = 0;
    std::array<uint8_t, 32> hash{};
    int64_t time = 0, mtp = 0;
    uint64_t tau = 0, tauNext = 0, ticks = 0, size = 0;
};

bool loadPrevoutsTsv(const std::string &path, std::map<OutPointKey, Utxo> &out,
                     std::string &err, uint64_t &loaded) {
    std::ifstream f(path);
    if (!f) { err = "cannot open " + path; return false; }
    std::string line;
    if (!std::getline(f, line)) { err = "empty file " + path; return false; }
    loaded = 0;
    while (std::getline(f, line)) {
        if (line.empty()) continue;
        std::istringstream ss(line);
        std::string txid;
        uint32_t vout = 0;
        Utxo u;
        int cb = 0;
        if (!(ss >> txid >> vout >> u.value >> u.height >> cb >> u.fundingMTP)) {
            err = "malformed prevout row: " + line;
            return false;
        }
        u.coinbase = (cb != 0);
        uint8_t h[32];
        if (!crypto::parseHash(txid, h)) { err = "bad txid in prevouts: " + txid; return false; }
        out[outpointKey(h, vout)] = u;
        ++loaded;
    }
    return true;
}

bool loadAblaTsv(const std::string &path, std::map<uint64_t, AblaRow> &out,
                 std::string &err) {
    std::ifstream f(path);
    if (!f) { err = "cannot open " + path; return false; }
    std::string line;
    if (!std::getline(f, line)) { err = "empty file " + path; return false; }
    uint64_t n = 0;
    while (std::getline(f, line)) {
        if (line.empty()) continue;
        std::istringstream ss(line);
        AblaRow r;
        if (!(ss >> r.height >> r.epsilon >> r.beta >> r.blocksize
                 >> r.blockinterval >> r.blocksizelimit
                 >> r.nextblockinterval >> r.nextblocksizelimit)) {
            err = "malformed ABLA row: " + line;
            return false;
        }
        out[r.height] = r;
        ++n;
    }
    if (n == 0) { err = "no data rows in " + path; return false; }
    return true;
}

bool loadHdrTsv(const std::string &path, std::map<uint64_t, HdrRow> &out,
                std::string &err) {
    std::ifstream f(path);
    if (!f) { err = "cannot open " + path; return false; }
    std::string line;
    if (!std::getline(f, line)) { err = "empty file " + path; return false; }
    uint64_t n = 0;
    while (std::getline(f, line)) {
        if (line.empty()) continue;
        std::istringstream ss(line);
        HdrRow r;
        std::string hashHex, bitsHex;
        if (!(ss >> r.height >> hashHex >> r.time >> r.mtp
                 >> r.tau >> r.tauNext >> r.ticks >> bitsHex >> r.size)) {
            err = "malformed header row: " + line;
            return false;
        }
        if (!crypto::parseHash(hashHex, r.hash.data())) {
            err = "bad hash in headers row: " + hashHex;
            return false;
        }
        out[r.height] = r;
        ++n;
    }
    if (n == 0) { err = "no data rows in " + path; return false; }
    return true;
}

// ---------------------------------------------------------------- verifier

struct Verifier {
    NetworkParams net;
    arith_uint256 powLimit;
    abla_ticks::Config ablaConfig;
    subsidy_ticks::HalvingSchedule subsidySched{210'000};

    // checkpoint
    int prevHeight = 0;
    uint8_t prevHash[32] = {};
    int64_t prevTime = 0;
    uint64_t prevTick = 0;
    uint64_t prevTau = 600;
    uint64_t prevNextTau = 600;
    int64_t prevMtp = 0;
    std::deque<int64_t> mtpWindow;
    std::optional<abla_ticks::State> ablaState;
    bool ablaDisabled = false;

    // discovered
    std::optional<uint64_t> activationHeight;   // H_a
    std::optional<uint64_t> expectedActivation; // from --activation-height
    std::optional<uint64_t> ablaActivationHeight;
    std::optional<BlockTicks> schedule;

    // sidecars
    std::map<uint64_t, AblaRow> ablaRows;
    std::map<uint64_t, HdrRow> hdrRows;

    // options
    int64_t activationMtp = 0;
    bool checkTimelocks = false;
    bool strictSubsidy = false;
    bool quiet = false;
    uint64_t maxErrors = 20;
    uint64_t reportEvery = 0;
    uint64_t traceMissing = 0;
    uint64_t missingTraced = 0;

    // running
    std::map<OutPointKey, Utxo> utxos;
    arith_uint256 workSinceStart{0};

    struct Stats {
        uint64_t blocks = 0;
        uint64_t txs = 0;
        uint64_t nonCoinbaseTxs = 0;
        uint64_t blocksFeesKnown = 0;
        uint64_t feesUnknownTxs = 0;
        uint64_t timelockChecked = 0;
        uint64_t timelockSkipped = 0;
        uint64_t timelockExempt = 0;
        uint64_t ablaCompared = 0;
        uint64_t hdrCompared = 0;
        u128 subsidySats = 0;
        u128 feesSats = 0;
        uint64_t failures = 0;
        uint64_t warnings = 0;
    } stats;

    void fail(uint64_t height, const std::string &what) {
        ++stats.failures;
        std::fprintf(stderr, "FAIL height=%llu: %s\n",
                     (unsigned long long)height, what.c_str());
        if (stats.failures >= maxErrors) {
            std::fprintf(stderr, "too many failures, stopping\n");
            std::exit(1);
        }
    }
    void warn(uint64_t height, const std::string &what) {
        ++stats.warnings;
        if (!quiet) std::fprintf(stderr, "warn height=%llu: %s\n",
                                 (unsigned long long)height, what.c_str());
    }
    void info(const std::string &s) {
        if (!quiet) std::fprintf(stdout, "%s\n", s.c_str());
    }

    int64_t mtpOfWindow() const {
        if (mtpWindow.empty()) return 0;
        std::vector<int64_t> v(mtpWindow.begin(), mtpWindow.end());
        std::sort(v.begin(), v.end());
        return v[v.size() / 2];
    }

    uint64_t tauAt(uint64_t height) const {
        return schedule ? schedule->GetBlockIntervalTime(height)
                        : legacyTau();
    }
    uint64_t tickAt(uint64_t height) const {
        return schedule ? schedule->HeightToTick(height) : 600ull * height;
    }
    static constexpr uint64_t legacyTau() { return BASE_BLOCK_INTERVAL_TIME; }

    void checkTxTimelocks(uint64_t height, const Tx &tx,
                          const std::vector<std::optional<Utxo>> &funding,
                          int64_t mtpPrev, bool isCoinbase) {
        // The upgrade predicate: true from H_a + 1 onward. Seeded by
        // --activation-height when known; otherwise the explicit schedule's
        // first entry supplies it, since an entry applies to blocks strictly
        // above its own height. Read per block, not hoisted, because the
        // unseeded path discovers H_a mid-replay.
        const std::optional<uint64_t> upgradeAt =
            activationHeight ? activationHeight
            : (schedule && !schedule->GetSchedule().empty()
                   ? std::optional<uint64_t>(
                         schedule->GetSchedule().front().height)
                   : std::nullopt);
        const bool upgradeActive = upgradeAt && height > *upgradeAt;
        if (isCoinbase && upgradeActive) {
            ++stats.timelockExempt;
            return;
        }
        const BlockTicks bt = schedule.value_or(BlockTicks{});
        timelock_ticks::TxSpec spec;
        spec.nVersion = int32_t(tx.version);
        spec.nLockTime = tx.locktime;
        spec.blockTime = 0;
        spec.prevMTP = mtpPrev;

        size_t unresolved = 0;
        for (size_t i = 0; i < tx.vin.size(); ++i) {
            timelock_ticks::InputSpec in;
            in.sequence = tx.vin[i].seq;
            if (const auto &f = funding[i]) {
                in.fundingHeight = uint64_t(f->height);
                in.isCoinbase = f->coinbase;
                in.fundingMTP = f->fundingMTP;
            } else {
                ++unresolved;
            }
            spec.inputs.push_back(in);
        }

        // Absolute locktime. BCH always evaluates it against MTP(prev)
        // (LOCKTIME_MEDIAN_TIME_PAST), so the cutoff is mtpPrev, not the
        // block's own header time.
        if (!timelock_ticks::IsFinalTxTicks(bt, spec, height, mtpPrev)) {
            fail(height, "tx is not final at this block");
        }

        // A coinbase has no funding coin, so BIP 68 sequence locks and coinbase
        // maturity cannot apply to it: SequenceMatureTicks would read a funding
        // height of 0, and CoinbaseMatureTicks a coinbase flag that no input
        // sets. Only the absolute locktime binds, and it reaches the input's
        // nSequence solely through its SEQUENCE_FINAL escape. Return here so
        // neither is evaluated and "skipped (utxo gap)" cannot tick up on the
        // intentional absence of funding data.
        if (isCoinbase) {
            ++stats.timelockChecked;
            return;
        }

        // SequenceMatureTicks branches per input, so one call covers both
        // height- and time-mode inputs.
        if (spec.nVersion >= 2
            && !timelock_ticks::SequenceMatureTicks(bt, spec, height, mtpPrev)) {
            if (unresolved == 0) fail(height, "nSequence not mature");
            else ++stats.timelockSkipped;
        }
        bool anyCoinbase = false;
        for (const auto &in : spec.inputs) anyCoinbase |= in.isCoinbase;
        if (anyCoinbase && !timelock_ticks::CoinbaseMatureTicks(bt, spec, height)) {
            fail(height, "immature coinbase spend");
        }
        ++stats.timelockChecked;
    }

    void run(const std::vector<uint8_t> &raw);
};

void Verifier::run(const std::vector<uint8_t> &raw) {
    size_t off = 0;
    uint64_t height = uint64_t(prevHeight) + 1;
    uint8_t runningPrev[32] = {};
    std::memcpy(runningPrev, prevHash, 32);

    // Mainnet's fixed heights are lower bounds, never applied below H_a:
    // blocks <= H_a keep their pre-upgrade validity. The named-txid table
    // is mainnet-only either way.
    const bool namedTxidApplies = (net.name == "mainnet");

    while (off < raw.size()) {
        Block b;
        try {
            b = parseBlock(raw.data(), raw.size(), off);
        } catch (const std::exception &e) {
            fail(height, std::string("parse: ") + e.what());
            return;
        }
        ++stats.blocks;
        stats.txs += b.txs.size();

        // ---- linkage ----
        if (std::memcmp(b.hdr.prev, runningPrev, 32) != 0) {
            fail(height, "prev hash mismatch (got " + crypto::hashHex(b.hdr.prev) +
                         ", want " + crypto::hashHex(runningPrev) + ")");
        }

        // ---- structure ----
        if (b.txs.empty()) {
            fail(height, "block has no transactions");
        } else {
            if (!b.txs[0].isCoinbase()) fail(height, "first tx is not coinbase");
            for (size_t i = 1; i < b.txs.size(); ++i)
                if (b.txs[i].isCoinbase()) fail(height, "multiple coinbases");
        }

        // ---- merkle ----
        {
            std::vector<std::array<uint8_t, 32>> ids;
            ids.reserve(b.txs.size());
            for (const auto &tx : b.txs) {
                std::array<uint8_t, 32> a{};
                std::memcpy(a.data(), tx.txid, 32);
                ids.push_back(a);
            }
            uint8_t root[32] = {}; bool mutated = false;
            merkleRoot(ids, root, mutated);
            if (std::memcmp(root, b.hdr.merkle, 32) != 0) fail(height, "merkle root mismatch");
            if (mutated) fail(height, "duplicate txids (mutated merkle)");
        }

        // ---- PoW ----
        {
            const TargetInfo ti = targetFromBits(b.hdr.bits);
            if (!ti.ok) {
                fail(height, ti.negative ? "nBits has sign bit set"
                          : ti.overflow ? "nBits overflows"
                                        : "nBits target is zero");
            } else {
                if (ti.target > powLimit) fail(height, "target above powLimit");
                if (arithFromHash(b.hdr.hash) > ti.target)
                    fail(height, "insufficient proof of work");
                workSinceStart += blockProof(b.hdr.bits);
            }
        }

        // ---- ticks ----
        const uint64_t tau  = tauAt(height);
        const uint64_t tick = tickAt(height);

        if (tick != prevTick + tau) {
            fail(height, "tick discontinuity (tick=" + std::to_string(tick) +
                         ", prevTick+tau=" + std::to_string(prevTick + tau) + ")");
        }
        if (tau != prevTau) {
            info("interval change at height " + std::to_string(height) +
                 ": " + std::to_string(prevTau) + " -> " + std::to_string(tau) +
                 " (tick " + std::to_string(tick) + ")");
        }

        // ---- MTP ----
        const int64_t mtpPrev = prevMtp;   // MTP(h-1): used for outputs of h
        mtpWindow.push_back(int64_t(b.hdr.time));
        while (mtpWindow.size() > 11) mtpWindow.pop_front();
        const int64_t mtpThis = mtpOfWindow(); // MTP(h), includes h

        if (int64_t(b.hdr.time) <= mtpPrev) fail(height, "nTime <= MTP(prev)");

        // ---- activation ----
        if (schedule) {
            // Pre-seeded from --activation-height. Assert the CHIP predicate
            // fires here, so the flag is checked rather than trusted.
            if (expectedActivation && height == *expectedActivation) {
                if (!(mtpThis >= activationMtp && tick % 600 == 0)) {
                    fail(height, "H_a does not satisfy the CHIP activation "
                                 "predicate (mtp=" + std::to_string(mtpThis) +
                                 " tick=" + std::to_string(tick) + ")");
                } else {
                    activationHeight = height;
                    info("H_a confirmed at height " + std::to_string(height) +
                         " by the CHIP predicate");
                }
            }
        } else if (mtpThis >= activationMtp && tick % 600 == 0) {
            activationHeight = height;
            try {
                schedule.emplace(std::vector<IntervalChange>{{height, 60}});
            } catch (const std::exception &e) {
                fail(height, std::string("bad activation schedule: ") + e.what());
                return;
            }
            info("activation block at height " + std::to_string(height) +
                 " (" + crypto::hashHex(b.hdr.hash) + ")");
        }

        // ---- ASERT ----
        if (net.hasAnchor) {
            const int64_t anchorTick = net.anchorTick >= 0
                                           ? net.anchorTick
                                           : int64_t(net.anchorHeight) * 600;
            if (int64_t(prevTick) >= anchorTick) {
                asert_ticks::ASERTParams ap;
                ap.powLimit = powLimit;
                ap.fPowAllowMinDifficultyBlocks = net.allowMinDifficulty;
                ap.nASERTHalfLife = net.halfLife;
                ap.asertAnchorParams = asert_ticks::ASERTAnchor{
                    net.anchorHeight, net.anchorBits, net.anchorPrevTime,
                    anchorTick, net.anchorInterval,
                };
                const uint32_t expect = asert_ticks::GetNextASERTWorkRequired(
                    prevTime, int64_t(b.hdr.time), int64_t(prevTick),
                    int64_t(tau), ap);
                if (expect != b.hdr.bits) {
                    char buf[96];
                    std::snprintf(buf, sizeof(buf), "nBits %08x != ASERT %08x",
                                  b.hdr.bits, expect);
                    fail(height, buf);
                }
            } else {
                warn(height, "prev tick before ASERT anchor; skipping DAA");
            }
        }

        // ---- ABLA: compare, then advance ----
        if (!ablaDisabled || !ablaRows.empty()) {
            const auto rowIt = ablaRows.find(height);
            const bool haveRow = (rowIt != ablaRows.end());

            if (haveRow) {
                const AblaRow &row = rowIt->second;

                if (!ablaState) {
                    if (ablaActivationHeight && *ablaActivationHeight != height) {
                        fail(height, "first ablastate at " + std::to_string(height) +
                                     " but --abla-activation-height=" +
                                     std::to_string(*ablaActivationHeight));
                    }
                    ablaActivationHeight = height;

                    // Reset state: floors plus this block's own interval.
                    ablaState.emplace(abla_ticks::State::FromTuple(
                        {b.size, ablaConfig.epsilon0, ablaConfig.beta0,
                         uint64_t(tau)}));

                    if (row.epsilon != ablaConfig.epsilon0 ||
                        row.beta != ablaConfig.beta0) {
                        fail(height, "ABLA activation row is not the reset state "
                                     "(eps=" + std::to_string(row.epsilon) +
                                     " beta=" + std::to_string(row.beta) + ")");
                    }
                    if (row.blocksize != b.size) {
                        fail(height, "ABLA activation blocksize " +
                                     std::to_string(row.blocksize) +
                                     " != serialized size " + std::to_string(b.size));
                    }
                    if (row.blockinterval != tau) {
                        fail(height, "ABLA activation blockinterval " +
                                     std::to_string(row.blockinterval) +
                                     " != tau " + std::to_string(tau));
                    }
                    info("ABLA activated at height " + std::to_string(height) +
                         " (state reset)");
                } else {
                    const uint64_t limit = ablaState->GetNextBlockSizeLimit(
                        ablaConfig, tau, /*disable2GBCap=*/false);
                    if (b.size > limit) {
                        fail(height, "block size " + std::to_string(b.size) +
                                     " exceeds ABLA limit " + std::to_string(limit));
                    }
                    ablaState = ablaState->NextBlockState(ablaConfig, b.size, tau);
                }

                const uint64_t chipLimit = ablaState->GetBlockSizeLimit(ablaConfig, false);
                const uint64_t chipNextLimit = ablaState->GetNextBlockSizeLimit(
                    ablaConfig, row.nextblockinterval, false);

                const bool ok =
                    ablaState->GetControlBlockSize()  == row.epsilon &&
                    ablaState->GetElasticBufferSize() == row.beta &&
                    ablaState->GetBlockSize()         == row.blocksize &&
                    ablaState->GetBlockIntervalTime() == row.blockinterval &&
                    chipLimit                         == row.blocksizelimit &&
                    chipNextLimit                     == row.nextblocksizelimit;

                ++stats.ablaCompared;
                if (!ok) {
                    fail(height,
                         "ABLA state mismatch: eps chip=" +
                         std::to_string(ablaState->GetControlBlockSize()) +
                         " node=" + std::to_string(row.epsilon) +
                         " | beta chip=" +
                         std::to_string(ablaState->GetElasticBufferSize()) +
                         " node=" + std::to_string(row.beta) +
                         " | bs chip=" +
                         std::to_string(ablaState->GetBlockSize()) +
                         " node=" + std::to_string(row.blocksize) +
                         " | interval chip=" +
                         std::to_string(ablaState->GetBlockIntervalTime()) +
                         " node=" + std::to_string(row.blockinterval) +
                         " | limit chip=" + std::to_string(chipLimit) +
                         " node=" + std::to_string(row.blocksizelimit) +
                         " | nextlimit chip=" + std::to_string(chipNextLimit) +
                         " node=" + std::to_string(row.nextblocksizelimit));
                }
            } else if (ablaState) {
                fail(height, "ABLA TSV has no row for height " +
                             std::to_string(height) + " but a state is engaged");
            } else {
                // No row, no state: ABLA still inactive. Nothing to do.
            }
        }

        // ---- hdr.tsv cross-check ----
        if (auto it = hdrRows.find(height); it != hdrRows.end()) {
            const HdrRow &r = it->second;
            ++stats.hdrCompared;
            if (std::memcmp(r.hash.data(), b.hdr.hash, 32) != 0)
                fail(height, "hash: parsed " + crypto::hashHex(b.hdr.hash) +
                             " node " + crypto::hashHex(r.hash.data()));
            if (r.ticks != tick)
                fail(height, "ticks: chip " + std::to_string(tick) +
                             " node " + std::to_string(r.ticks));
            if (r.tau != tau)
                fail(height, "target_time: chip " + std::to_string(tau) +
                             " node " + std::to_string(r.tau));
            if (r.tauNext != tauAt(height + 1))
                fail(height, "next_target_time: chip " +
                             std::to_string(tauAt(height + 1)) +
                             " node " + std::to_string(r.tauNext));
            if (r.mtp != mtpThis)
                fail(height, "mediantime: chip " + std::to_string(mtpThis) +
                             " node " + std::to_string(r.mtp));
            if (r.size != b.size)
                fail(height, "size: parsed " + std::to_string(b.size) +
                             " node " + std::to_string(r.size));
        }

        // ---- subsidy ----
        const uint64_t subsidy =
            subsidy_ticks::GetBlockSubsidyTicks(subsidySched, tick, tau);
        stats.subsidySats += u128(subsidy);

        // ---- coinbase duplicate prevention (BIP-34) ----
        const Tx *cb = b.txs.empty() ? nullptr : &b.txs[0];
        if (cb) {
            // Before H_a is known every replayed height is <= H_a, so the
            // block is exempt either way; value_or(height) encodes that.
            const std::optional<uint64_t> lastExempt =
                net.name == "mainnet"
                    ? std::optional<uint64_t>(std::max(
                          activationHeight.value_or(height),
                          bip34::MAINNET_SHAPE_LAST_EXEMPT))
                    : activationHeight;

            // The shape reads the single input's nSequence; a malformed
            // coinbase has already been reported by the structural checks.
            if (lastExempt && cb->isCoinbase() && cb->vin.size() == 1) {
                const u128 cbOut = cb->valueOut();
                if (cbOut > u128(std::numeric_limits<uint64_t>::max())) {
                    fail(height, "coinbase output sum overflows uint64");
                } else if (bip34::IsCbShapeInvalid(
                               bip34::CbShape{int32_t(cb->version),
                                              cb->locktime,
                                              uint64_t(cbOut),
                                              cb->vin[0].seq},
                               height, *lastExempt)) {
                    fail(height, "coinbase violates the forbidden shape");
                }
            }

            if (namedTxidApplies && activationHeight &&
                height > *activationHeight) {
                bip34::Txid txid{};
                std::memcpy(txid.data(), cb->txid, sizeof(cb->txid));
                if (bip34::IsCbTxidInvalid(txid, height)) {
                    fail(height, "coinbase is the named banned transaction");
                }
            }
        }

        // ---- UTXO bookkeeping ----
        // BCH uses CTOR, so a transaction may spend an output created by another
        // transaction in the same block, and the parent can be ordered after the
        // child. Publish every output of this block first, then resolve inputs.
        for (size_t ti = 0; ti < b.txs.size(); ++ti) {
            const Tx &tx = b.txs[ti];
            const bool isCb = (ti == 0);
            for (uint32_t n = 0; n < tx.vout.size(); ++n) {
                // Outputs of block `height` were funded with MTP(height - 1).
                utxos[outpointKey(tx.txid, n)] =
                    Utxo{tx.vout[n].value, int(height), isCb, mtpPrev};
            }
        }

        // ---- fees, timelocks, spent-output retirement ----
        u128 feeSum = 0;
        bool allFeesKnown = true;

        for (size_t ti = 0; ti < b.txs.size(); ++ti) {
            const Tx &tx = b.txs[ti];
            const bool isCb = (ti == 0);

            std::vector<std::optional<Utxo>> funding(tx.vin.size());
            bool inputsKnown = true;

            if (!isCb) {
                ++stats.nonCoinbaseTxs;
                for (size_t i = 0; i < tx.vin.size(); ++i) {
                    const auto &in = tx.vin[i];
                    const auto it = utxos.find(outpointKey(in.prevHash, in.prevN));
                    if (it == utxos.end()) {
                        if (missingTraced < traceMissing) {
                            std::fprintf(stderr,
                                "missing input: txid=%s vout=%u  (spender %s "
                                "vin %zu, height %llu)\n",
                                crypto::hashHex(in.prevHash).c_str(), in.prevN,
                                crypto::hashHex(tx.txid).c_str(), i,
                                (unsigned long long)height);
                            ++missingTraced;
                        }
                        inputsKnown = false;      // funding[i] stays nullopt
                    } else {
                        funding[i] = it->second;
                    }
                }
            }

            if (!isCb && inputsKnown) {
                u128 inSum = 0;
                for (const auto &f : funding) inSum += u128(uint64_t(f->value));
                const u128 outSum = tx.valueOut();
                if (inSum < outSum) {
                    fail(height, "tx " + crypto::hex(tx.txid, 32) +
                                 " spends more than its inputs");
                }
                feeSum += inSum - outSum;
            } else if (!isCb) {
                allFeesKnown = false;
                ++stats.feesUnknownTxs;
            }

            if (checkTimelocks) {
                if (isCb || inputsKnown) {
                    checkTxTimelocks(height, tx, funding, mtpPrev, isCb);
                } else {
                    ++stats.timelockSkipped;
                }
            }

            // Retire this tx's inputs. Outputs were published in pass 1, so they
            // are NOT re-added here.
            if (!isCb) {
                for (const auto &in : tx.vin)
                    utxos.erase(outpointKey(in.prevHash, in.prevN));
            }
        }

        if (cb) {
            const u128 cbOut = cb->valueOut();
            if (allFeesKnown) {
                ++stats.blocksFeesKnown;
                stats.feesSats += feeSum;
                const u128 allowed = u128(subsidy) + feeSum;
                if (cbOut > allowed) {
                    fail(height, "coinbase pays more than subsidy+fees (" +
                                 u128Str(cbOut) + " > " + u128Str(allowed) + ")");
                } else if (cbOut < u128(subsidy)) {
                    if (strictSubsidy)
                        fail(height, "coinbase pays less than subsidy (" +
                                     u128Str(cbOut) + " < " + u128Str(u128(subsidy)) + ")");
                    else
                        warn(height, "coinbase pays less than subsidy (burn)");
                }
            }
        }

        // ---- advance ----
        std::memcpy(runningPrev, b.hdr.hash, 32);
        prevHeight = int(height);
        std::memcpy(prevHash, b.hdr.hash, 32);
        prevTime = int64_t(b.hdr.time);
        prevTick = tick;
        prevTau = tau;
        prevNextTau = tauAt(height + 1);
        prevMtp = mtpThis;
        ++height;

        if (reportEvery && (stats.blocks % reportEvery) == 0) {
            info("  verified " + std::to_string(stats.blocks) + " blocks, height " +
                 std::to_string(prevHeight) + " (" + crypto::hashHex(prevHash) + ")");
        }
    }

    // ---- summary ----
    std::printf("\n=== blockchain_test ===\n");
    std::printf("network:            %s\n", net.name.c_str());
    std::printf("blocks verified:    %llu\n", (unsigned long long)stats.blocks);
    std::printf("height range:       %d..%d\n",
                prevHeight - int(stats.blocks) + 1, prevHeight);
    std::printf("tip hash:           %s\n", crypto::hashHex(prevHash).c_str());
    std::printf("tip tick:           %llu\n", (unsigned long long)prevTick);
    std::printf("transactions:       %llu (non-coinbase %llu)\n",
                (unsigned long long)stats.txs,
                (unsigned long long)stats.nonCoinbaseTxs);
    std::printf("2027 activation:    %s\n",
                activationHeight ? ("height " + std::to_string(*activationHeight)).c_str()
                                 : "not reached");
    std::printf("abla activation:    %s\n",
                ablaActivationHeight ? ("height " + std::to_string(*ablaActivationHeight)).c_str()
                                     : (ablaState ? "checkpoint" : "not reached"));
    std::printf("abla rows compared: %llu\n", (unsigned long long)stats.ablaCompared);
    std::printf("header rows checked:%llu\n", (unsigned long long)stats.hdrCompared);
    std::printf("subsidy total:      %s sats\n", u128Str(stats.subsidySats).c_str());
    std::printf("fees (known):       %s sats over %llu blocks (%llu txs with "
                "unknown inputs)\n",
                u128Str(stats.feesSats).c_str(),
                (unsigned long long)stats.blocksFeesKnown,
                (unsigned long long)stats.feesUnknownTxs);
    std::printf("work since start:   %s\n", workSinceStart.GetHex().c_str());
    if (checkTimelocks) {
        std::printf("timelock checks:    %llu ok, %llu skipped (utxo gap), "
                    "%llu coinbase-exempt\n",
                    (unsigned long long)stats.timelockChecked,
                    (unsigned long long)stats.timelockSkipped,
                    (unsigned long long)stats.timelockExempt);
    }
    std::printf("warnings:           %llu\n", (unsigned long long)stats.warnings);
    std::printf("failures:           %llu\n", (unsigned long long)stats.failures);
    std::printf("%s\n", stats.failures == 0 ? "PASS" : "FAIL");
}

} // namespace

int main(int argc, char **argv) {
    CLI::App app{"Replay a raw block stream against the CHIP-2025-03 reference"};

    std::string network = "chipnet";
    std::string chainPath, prevHashHex, mtpWindowStr;
    std::string prevoutsPath, ablaStatePath, headersPath, scheduleStr;
    int prevHeight = 0;
    int64_t prevTime = 0, prevMtpExplicit = 0;
    std::optional<uint64_t> prevTickOpt;
    uint64_t prevTau = 600;
    int64_t prevNextTau = -1;
    std::optional<uint64_t> prevIntervalArg;

    std::optional<uint64_t> ablaEpsilon, ablaBeta, ablaPrevBlocksize;
    bool ablaInactive = false;
    std::optional<uint64_t> ablaDefaultBlocksize;
    std::optional<bool> ablaFixed;
    std::optional<int> ablaActivationHeightArg;

    std::optional<int64_t> activationMtp;
    std::optional<int> activationHeightArg;
    std::optional<int> anchorHeight;
    std::optional<std::string> anchorBitsStr;
    std::optional<int64_t> anchorPrevTime, anchorTick, anchorInterval;
    std::optional<uint64_t> chunksPerEra;

    bool checkTimelocks = false;
    bool strictSubsidy = false;
    bool quiet = false;
    uint64_t maxErrors = 20;
    uint64_t reportEvery = 0;
    uint64_t traceMissing = 0;

    app.add_option("--network", network, "mainnet|testnet3|testnet4|chipnet|scalenet|regtest");
    app.add_option("--chain", chainPath, "concatenated raw blocks (wire format)")->required();
    app.add_option("--prev-height", prevHeight, "height of the block before the first in the file")->required();
    app.add_option("--prev-hash", prevHashHex, "hash of the block before the first in the file")->required();
    app.add_option("--prev-time", prevTime, "nTime of the previous block")->required();
    app.add_option("--prev-tick", prevTickOpt, "tick of the previous block (default 600*prev-height)");
    app.add_option("--prev-tau", prevTau, "interval used to mine the previous block (default 600)");
    app.add_option("--prev-next-tau", prevNextTau,
                   "interval the next block will use (default: --prev-tau)");
    app.add_option("--prev-mtp", prevMtpExplicit, "MTP of the checkpoint block");
    app.add_option("--mtp-window", mtpWindowStr,
                   "comma list of up to 11 nTimes ending at the previous block (oldest first)");
    app.add_option("--prevouts", prevoutsPath, "checkpoint prevouts TSV");
    app.add_option("--abla-state", ablaStatePath, "per-block ABLA TSV");
    app.add_option("--headers", headersPath, "per-block header TSV (cross-checks)");
    app.add_option("--schedule", scheduleStr, "explicit 'H:tau,H2:tau2' schedule (entry applies to blocks > H)");

    app.add_option("--abla-epsilon", ablaEpsilon, "ABLA epsilon at the previous block");
    app.add_option("--abla-beta", ablaBeta, "ABLA beta at the previous block");
    app.add_option("--abla-prev-blocksize", ablaPrevBlocksize, "size of the previous block");
    app.add_option("--abla-prev-interval", prevIntervalArg, "blockinterval of the previous block's ABLA state");
    app.add_flag("--abla-inactive", ablaInactive, "ABLA not active at the checkpoint");
    app.add_option("--abla-default-blocksize", ablaDefaultBlocksize, "override 10-min floor");
    app.add_option("--abla-fixed", ablaFixed, "override fixed-size ABLA");
    app.add_option("--abla-activation-height", ablaActivationHeightArg,
                   "expected ABLA activation height");

    app.add_option("--activation-mtp", activationMtp, "override activation MTP");
    app.add_option("--activation-height", activationHeightArg,
                   "2027 activation height H_a; required when the checkpoint is post-activation");
    app.add_option("--anchor-height", anchorHeight, "override ASERT anchor height");
    app.add_option("--anchor-bits", anchorBitsStr, "override ASERT anchor nBits (hex or dec)");
    app.add_option("--anchor-prevtime", anchorPrevTime, "override ASERT anchor parent time");
    app.add_option("--anchor-tick", anchorTick, "override ASERT anchor tick");
    app.add_option("--anchor-interval", anchorInterval, "override ASERT anchor interval");
    app.add_option("--chunks-per-era", chunksPerEra, "override subsidy chunks per era");

    app.add_flag("--check-timelocks", checkTimelocks,
                 "also check height/time-mode locktime, sequence and coinbase maturity");
    app.add_flag("--strict-subsidy", strictSubsidy,
                 "treat coinbase below subsidy (burn) as a failure");
    app.add_flag("--quiet", quiet, "suppress per-block output");
    app.add_option("--max-errors", maxErrors, "stop after this many failures (default 20)");
    app.add_option("--report-every", reportEvery, "progress every N blocks");
    app.add_option("--trace-missing", traceMissing,
                   "print up to N unresolved (txid, vout) pairs");

    CLI11_PARSE(app, argc, argv);

    Verifier v;
    try {
        v.net = networkParams(network);
    } catch (const std::exception &e) {
        std::fprintf(stderr, "%s\n", e.what());
        return 1;
    }
    if (ablaDefaultBlocksize) v.net.ablaDefaultBlockSize = *ablaDefaultBlocksize;
    if (ablaFixed) v.net.ablaFixedSize = *ablaFixed;
    if (chunksPerEra) v.net.chunksPerEra = *chunksPerEra;
    if (anchorHeight) v.net.anchorHeight = *anchorHeight;
    if (anchorPrevTime) v.net.anchorPrevTime = *anchorPrevTime;
    if (anchorTick) v.net.anchorTick = *anchorTick;
    if (anchorInterval) v.net.anchorInterval = *anchorInterval;
    if (anchorBitsStr) {
        try {
            v.net.anchorBits = uint32_t(std::stoul(*anchorBitsStr, nullptr, 0));
        } catch (...) {
            std::fprintf(stderr, "--anchor-bits is not a number: %s\n",
                         anchorBitsStr->c_str());
            return 1;
        }
    }
    v.activationMtp = activationMtp.value_or(v.net.activationMtp);
    v.checkTimelocks = checkTimelocks;
    v.strictSubsidy = strictSubsidy;
    v.quiet = quiet;
    v.maxErrors = maxErrors;
    v.reportEvery = reportEvery;
    v.traceMissing = traceMissing;
    v.ablaDisabled = ablaInactive;

    v.powLimit = arith_uint256(v.net.powLimitHex);
    v.ablaConfig = abla_ticks::Config::MakeDefault(v.net.ablaDefaultBlockSize,
                                                   v.net.ablaFixedSize);
    if (const char *err = nullptr; !v.ablaConfig.IsValid(&err)) {
        std::fprintf(stderr, "invalid ABLA config: %s\n", err ? err : "?");
        return 1;
    }
    v.subsidySched = subsidy_ticks::HalvingSchedule{v.net.chunksPerEra};

    if (!crypto::parseHash(prevHashHex, v.prevHash)) {
        std::fprintf(stderr, "--prev-hash is not a 32-byte hex hash\n");
        return 1;
    }
    v.prevHeight = prevHeight;
    v.prevTime = prevTime;
    v.prevTick = prevTickOpt.value_or(uint64_t(prevHeight) * 600ull);
    v.prevTau = prevTau;
    v.prevNextTau = (prevNextTau >= 0) ? uint64_t(prevNextTau) : prevTau;

    // MTP seed: up to 11 entries, oldest first. No padding: BCHN indexes the
    // sorted window at size / 2 over however many ancestors exist.
    {
        std::vector<int64_t> t;
        for (const auto &s : splitComma(mtpWindowStr)) {
            if (s.empty()) continue;
            try { t.push_back(std::stoll(s)); }
            catch (...) {
                std::fprintf(stderr, "bad --mtp-window value: %s\n", s.c_str());
                return 1;
            }
        }
        if (t.empty()) t.push_back(prevTime);
        if (t.size() > 11) t.erase(t.begin(), t.begin() + (t.size() - 11));
        v.mtpWindow.assign(t.begin(), t.end());
    }
    {
        const int64_t seeded = v.mtpOfWindow();
        if (prevMtpExplicit && seeded != prevMtpExplicit) {
            std::fprintf(stderr, "--prev-mtp %lld != seeded MTP %lld from "
                                 "--mtp-window\n",
                         (long long)prevMtpExplicit, (long long)seeded);
            return 1;
        }
        v.prevMtp = prevMtpExplicit ? prevMtpExplicit : seeded;
    }

    // ---- schedule ----
    try {
        if (activationHeightArg) {
            v.expectedActivation = uint64_t(*activationHeightArg);
            v.activationHeight = v.expectedActivation;
            v.schedule.emplace(std::vector<IntervalChange>{{*v.expectedActivation, 60}});
            std::printf("seeded schedule from --activation-height=%llu\n",
                        (unsigned long long)*v.expectedActivation);
        } else if (!scheduleStr.empty()) {
            std::vector<IntervalChange> entries;
            for (const auto &item : splitComma(scheduleStr)) {
                const auto colon = item.find(':');
                if (colon == std::string::npos) {
                    std::fprintf(stderr, "bad --schedule entry: %s\n", item.c_str());
                    return 1;
                }
                entries.push_back({uint64_t(std::stoull(item.substr(0, colon))),
                                   uint64_t(std::stoull(item.substr(colon + 1)))});
            }
            v.schedule.emplace(entries);
        }
    } catch (const std::exception &e) {
        std::fprintf(stderr, "bad schedule: %s\n", e.what());
        return 1;
    }

    if (v.schedule) {
        const uint64_t wantTick = v.tickAt(uint64_t(prevHeight) + 1);
        const uint64_t wantFromTau = v.prevTick + v.prevNextTau;
        if (wantTick != wantFromTau) {
            std::fprintf(stderr,
                "checkpoint inconsistent: tickAt(prev+1)=%llu but "
                "prevTick+prevNextTau=%llu (prevTick=%llu prevTau=%llu "
                "prevNextTau=%llu)\n",
                (unsigned long long)wantTick,
                (unsigned long long)wantFromTau,
                (unsigned long long)v.prevTick,
                (unsigned long long)v.prevTau,
                (unsigned long long)v.prevNextTau);
            return 1;
        }
    } else if (v.prevNextTau != v.prevTau) {
        std::fprintf(stderr, "checkpoint next interval %llu differs from its own "
                             "interval %llu but no schedule was seeded; pass "
                             "--activation-height\n",
                     (unsigned long long)v.prevNextTau,
                     (unsigned long long)v.prevTau);
        return 1;
    }

    // ---- ABLA checkpoint state ----
    const bool haveAblaState = ablaEpsilon || ablaBeta || ablaPrevBlocksize;
    if (!v.ablaDisabled && !haveAblaState) {
        std::fprintf(stderr, "ABLA is active at the checkpoint but no state was "
                             "supplied (--abla-epsilon/--abla-beta/"
                             "--abla-prev-blocksize), or pass --abla-inactive\n");
        return 1;
    }
    if (!v.ablaDisabled) {
        if (!ablaEpsilon || !ablaBeta || !ablaPrevBlocksize) {
            std::fprintf(stderr, "--abla-epsilon, --abla-beta and "
                                 "--abla-prev-blocksize must be given together\n");
            return 1;
        }
        const uint64_t interval = prevIntervalArg.value_or(v.prevTau);
        v.ablaState.emplace(abla_ticks::State::FromTuple(
            {*ablaPrevBlocksize, *ablaEpsilon, *ablaBeta, interval}));
        if (!v.ablaState->IsValid(v.ablaConfig)) {
            std::fprintf(stderr, "ABLA checkpoint state is invalid\n");
            return 1;
        }
    }
    if (ablaActivationHeightArg) {
        if (v.ablaState) {
            std::fprintf(stderr, "note: --abla-activation-height ignored; the "
                                 "checkpoint already carries ABLA state\n");
        } else {
            v.ablaActivationHeight = uint64_t(*ablaActivationHeightArg);
        }
    }

    // ---- sidecars ----
    {
        std::string err;
        uint64_t loaded = 0;
        if (!prevoutsPath.empty()) {
            if (!loadPrevoutsTsv(prevoutsPath, v.utxos, err, loaded)) {
                std::fprintf(stderr, "prevouts: %s\n", err.c_str());
                return 1;
            }
            std::printf("loaded %llu checkpoint prevouts\n",
                        (unsigned long long)loaded);
        }
        if (!ablaStatePath.empty()) {
            if (!loadAblaTsv(ablaStatePath, v.ablaRows, err)) {
                std::fprintf(stderr, "abla: %s\n", err.c_str());
                return 1;
            }
            std::printf("loaded %zu ABLA rows\n", v.ablaRows.size());
        } else if (!v.ablaDisabled) {
            std::fprintf(stderr, "ABLA is active but --abla-state was not given\n");
            return 1;
        }
        if (!headersPath.empty()) {
            if (!loadHdrTsv(headersPath, v.hdrRows, err)) {
                std::fprintf(stderr, "headers: %s\n", err.c_str());
                return 1;
            }
            std::printf("loaded %zu header rows\n", v.hdrRows.size());
        }
    }

    // Cross-check the checkpoint ABLA row against the CLI state. This catches
    // a dump/--abla-* mismatch before it corrupts every downstream comparison.
    if (v.ablaState && !v.ablaRows.empty()) {
        const auto it = v.ablaRows.find(uint64_t(prevHeight));
        if (it == v.ablaRows.end()) {
            std::fprintf(stderr, "ABLA TSV has no row for checkpoint height %d\n",
                         prevHeight);
            return 1;
        }
        const AblaRow &r = it->second;
        const uint64_t chipLimit = v.ablaState->GetBlockSizeLimit(v.ablaConfig, false);
        if (r.epsilon != v.ablaState->GetControlBlockSize() ||
            r.beta != v.ablaState->GetElasticBufferSize() ||
            r.blocksize != v.ablaState->GetBlockSize() ||
            r.blocksizelimit != chipLimit) {
            std::fprintf(stderr,
                "checkpoint ABLA row disagrees with --abla-* args: "
                "row(eps=%llu beta=%llu bs=%llu limit=%llu) vs "
                "chip(eps=%llu beta=%llu bs=%llu limit=%llu)\n",
                (unsigned long long)r.epsilon, (unsigned long long)r.beta,
                (unsigned long long)r.blocksize,
                (unsigned long long)r.blocksizelimit,
                (unsigned long long)v.ablaState->GetControlBlockSize(),
                (unsigned long long)v.ablaState->GetElasticBufferSize(),
                (unsigned long long)v.ablaState->GetBlockSize(),
                (unsigned long long)chipLimit);
            return 1;
        }
    }

    // ---- raw ----
    std::ifstream in(chainPath, std::ios::binary);
    if (!in) {
        std::fprintf(stderr, "cannot open %s\n", chainPath.c_str());
        return 1;
    }
    std::vector<uint8_t> raw((std::istreambuf_iterator<char>(in)),
                             std::istreambuf_iterator<char>());
    if (raw.empty()) {
        std::fprintf(stderr, "%s is empty\n", chainPath.c_str());
        return 1;
    }

    std::printf("replaying %zu bytes from %s, checkpoint height %d tick %llu "
                "tau %llu->%llu\n",
                raw.size(), chainPath.c_str(), prevHeight,
                (unsigned long long)v.prevTick,
                (unsigned long long)v.prevTau,
                (unsigned long long)v.prevNextTau);

    v.run(raw);
    return v.stats.failures == 0 ? 0 : 1;
}
