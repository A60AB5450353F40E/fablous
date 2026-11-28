// implementation-cpp/src/bip34_test.cpp
//
// Coinbase duplicate-prevention self-test and JSON vector generator.
//
//   grid   48 rows: nVersion {1,2} x nLockTime {0,1} x valueOut {25 BCH - 1
//          sat, 25 BCH} x nSequence {0xffffffff, 0xfffffffe, 0x00000000},
//          each emitted once against the mainnet shape gate and once against an
//          illustrative H_a. Nothing outside the four arms changes a verdict,
//          so 24 combinations per gate is complete coverage.
//   gate   the exact forbidden shape at each gate's last exempt height.
//   census real pre-BIP-34 shapes at a governed height, with field flips.
//   txid   the mainnet named transaction: hit, misses either side, one-bit
//          flip, empty ban set, and a substituted table.
//
// The mainnet coinbase is embedded verbatim and checked rather than
// transcribed: the test derives its txid with sha256.h and reads the height out
// of its scriptSig, so a wrong literal fails instead of passing silently.
//
// Only invalid/valid is pinned. A rejection reason is node-local diagnostic
// text: a conforming implementation may order its tests differently.

#include "bip34.h"
#include "sha256.h"

#include <CLI/CLI.hpp>
#include <nlohmann/json.hpp>

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <limits>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

using json = nlohmann::ordered_json;

namespace {

using namespace bip34;

//! Illustrative non-mainnet activation height H_a. The shape rule is exempt at
//! or below H_a and governs from H_a + 1 -- the same block the rest of the
//! upgraded rule set switches on at, which is why this gate coincides with the
//! upgrade predicate here. On mainnet it does NOT: see H_txid / H_shape.
constexpr uint64_t HA = 1'003'670;

// The mainnet coinbase gates are independent of the upgrade predicate: both
// sit after the illustrative H_a, and neither equals it. A shape rule routed
// through the upgrade predicate would fire decades early on mainnet.
static_assert(MAINNET_NAMED_TXID_HEIGHT > HA);
static_assert(MAINNET_SHAPE_FIRST_GOVERNED > HA);
static_assert(MAINNET_SHAPE_FIRST_GOVERNED > MAINNET_NAMED_TXID_HEIGHT);

//! The block 164,384 coinbase, wire format, verbatim. Kept on one line so there
//! are no line-boundary transcription hazards; the checks below are what make
//! the contents trustworthy.
// clang-format off
inline constexpr std::string_view MAINNET_NAMED_COINBASE_HEX =
    "01000000010000000000000000000000000000000000000000000000000000000000000000ffffffff0803d6441e014b0136ffffffff078374661e000000001976a914f27b35cd5c2b18e326f1e3fcad8f9fa2184112c188ac21a11811000000001976a9142530550534e1cc699b057b5e8220b47a472106c588acbfb64500000000001976a91447cdb6c6b736771d2e6f426652950faed88f66d688ac40823d00000000001976a9146ce5a0ba4be98813d630355c07d19a04173a14f988aca844d47c020000001976a914a046c6fbfa3cafcf8b80464a487304e3808a361c88ac1c778d0c000000001976a914a324583efbfee0e490947670012976bf8cf7700c88acb935f73b010000001976a914c02052ef85d5c7144c6bcc32d047897840efbf2d88ac00000000";
// clang-format on

// ---------------------------------------------------------------------------
// bytes
// ---------------------------------------------------------------------------

int HexNibble(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

bool HexToBytes(std::string_view s, std::vector<uint8_t> &out) {
    if (s.size() % 2 != 0) return false;
    out.clear();
    out.reserve(s.size() / 2);
    for (size_t i = 0; i < s.size(); i += 2) {
        const int hi = HexNibble(s[i]);
        const int lo = HexNibble(s[i + 1]);
        if (hi < 0 || lo < 0) return false;
        out.push_back(uint8_t((hi << 4) | lo));
    }
    return true;
}

class Reader {
public:
    explicit Reader(std::span<const uint8_t> b) : b_(b) {}

    bool atEnd() const { return i_ == b_.size(); }

    bool u8(uint8_t &v) {
        if (!have(1)) return false;
        v = b_[i_++];
        return true;
    }
    bool u16(uint16_t &v) {
        if (!have(2)) return false;
        v = uint16_t(uint16_t(b_[i_]) | uint16_t(b_[i_ + 1]) << 8);
        i_ += 2;
        return true;
    }
    bool u32(uint32_t &v) {
        if (!have(4)) return false;
        v = uint32_t(b_[i_]) | uint32_t(b_[i_ + 1]) << 8 |
            uint32_t(b_[i_ + 2]) << 16 | uint32_t(b_[i_ + 3]) << 24;
        i_ += 4;
        return true;
    }
    bool i32(int32_t &v) {
        uint32_t raw;
        if (!u32(raw)) return false;
        v = static_cast<int32_t>(raw);
        return true;
    }
    bool u64(uint64_t &v) {
        if (!have(8)) return false;
        v = 0;
        for (int k = 0; k < 8; ++k) v |= uint64_t(b_[i_ + k]) << (8 * k);
        i_ += 8;
        return true;
    }
    bool skip(size_t n) {
        if (!have(n)) return false;
        i_ += n;
        return true;
    }
    bool take(size_t n, std::span<const uint8_t> &out) {
        if (!have(n)) return false;
        out = b_.subspan(i_, n);
        i_ += n;
        return true;
    }
    bool varint(uint64_t &v) {
        uint8_t f;
        if (!u8(f)) return false;
        if (f < 0xfd) {
            v = f;
            return true;
        }
        if (f == 0xfd) {
            uint16_t x;
            if (!u16(x)) return false;
            v = x;
            return true;
        }
        if (f == 0xfe) {
            uint32_t x;
            if (!u32(x)) return false;
            v = x;
            return true;
        }
        return u64(v);
    }

private:
    bool have(size_t n) const { return n <= b_.size() - i_; }

    std::span<const uint8_t> b_;
    size_t i_ = 0;
};

// ---------------------------------------------------------------------------
// coinbase parsing
// ---------------------------------------------------------------------------

struct ParsedCoinbase {
    CbShape shape{};
    std::vector<uint8_t> scriptSig;
    uint64_t inputCount = 0;
    uint64_t outputCount = 0;
    bool ok = false;
    std::string err;
};

//! Parse the coinbase framing far enough to read the four shape arms, the
//! single input's scriptSig, and to confirm the whole buffer was consumed.
bool ParseCoinbase(std::span<const uint8_t> tx, ParsedCoinbase &out) {
    Reader r(tx);

    int32_t version;
    if (!r.i32(version)) {
        out.err = "truncated nVersion";
        return false;
    }

    uint64_t nin;
    if (!r.varint(nin)) {
        out.err = "truncated input count";
        return false;
    }
    if (nin != 1) {
        out.err = "expected exactly one input";
        return false;
    }

    std::span<const uint8_t> prevHash;
    if (!r.take(32, prevHash)) {
        out.err = "truncated outpoint hash";
        return false;
    }
    uint32_t prevN;
    if (!r.u32(prevN)) {
        out.err = "truncated outpoint index";
        return false;
    }
    if (prevN != 0xffffffffu) {
        out.err = "input does not spend the null outpoint index";
        return false;
    }
    for (uint8_t b : prevHash) {
        if (b != 0) {
            out.err = "input does not spend the null outpoint hash";
            return false;
        }
    }

    uint64_t scriptLen;
    if (!r.varint(scriptLen)) {
        out.err = "truncated scriptSig length";
        return false;
    }
    std::span<const uint8_t> script;
    if (!r.take(size_t(scriptLen), script)) {
        out.err = "scriptSig overruns the transaction";
        return false;
    }
    out.scriptSig.assign(script.begin(), script.end());

    uint32_t sequence;
    if (!r.u32(sequence)) {
        out.err = "truncated nSequence";
        return false;
    }

    uint64_t nout;
    if (!r.varint(nout)) {
        out.err = "truncated output count";
        return false;
    }
    if (nout > tx.size()) {
        out.err = "absurd output count";
        return false;
    }

    uint64_t sum = 0;
    for (uint64_t k = 0; k < nout; ++k) {
        uint64_t value;
        if (!r.u64(value)) {
            out.err = "truncated output value";
            return false;
        }
        if (value > uint64_t(std::numeric_limits<int64_t>::max())) {
            out.err = "output value exceeds int64";
            return false;
        }
        if (sum > std::numeric_limits<uint64_t>::max() - value) {
            out.err = "output sum overflows";
            return false;
        }
        sum += value;
        uint64_t spkLen;
        if (!r.varint(spkLen)) {
            out.err = "truncated scriptPubKey length";
            return false;
        }
        if (!r.skip(size_t(spkLen))) {
            out.err = "scriptPubKey overruns the transaction";
            return false;
        }
    }

    uint32_t locktime;
    if (!r.u32(locktime)) {
        out.err = "truncated nLockTime";
        return false;
    }
    if (!r.atEnd()) {
        out.err = "trailing bytes after the transaction";
        return false;
    }

    out.shape = CbShape{version, locktime, sum, sequence};
    out.inputCount = nin;
    out.outputCount = nout;
    out.ok = true;
    out.err.clear();
    return true;
}

// ---------------------------------------------------------------------------
// scriptSig height push
// ---------------------------------------------------------------------------

//! Minimal script-number decoding, positive only. Rejects a sign bit, a
//! redundant trailing zero, and a non-minimal zero.
bool DecodeMinimalPositive(std::span<const uint8_t> b, uint64_t &out,
                           std::string &err) {
    if (b.empty()) {
        err = "empty push";
        return false;
    }
    if (b.size() > 8) {
        err = "push longer than 8 bytes";
        return false;
    }
    if ((b.back() & 0x80) != 0) {
        err = "negative script number";
        return false;
    }
    if (b.size() == 1 && b[0] == 0x00) {
        err = "zero encoded as 0x00 rather than an empty push";
        return false;
    }
    if (b.size() > 1 && b.back() == 0x00) {
        err = "non-minimal encoding (trailing zero byte)";
        return false;
    }
    uint64_t v = 0;
    for (size_t i = 0; i < b.size(); ++i) v |= uint64_t(b[i]) << (8 * i);
    out = v;
    return true;
}

//! Decode the first push of `script` as a minimal script number.
bool FirstPushScriptNumber(std::span<const uint8_t> script, uint64_t &out,
                           std::string &err) {
    if (script.empty()) {
        err = "empty scriptSig";
        return false;
    }

    const uint8_t op = script[0];
    std::span<const uint8_t> push;

    if (op > 0x00 && op < 0x4c) {
        if (script.size() - 1 < op) {
            err = "direct push overruns the scriptSig";
            return false;
        }
        push = script.subspan(1, op);
    } else if (op == 0x4c || op == 0x4d || op == 0x4e) {
        const size_t lenBytes = op == 0x4c ? 1 : (op == 0x4d ? 2 : 4);
        if (script.size() - 1 < lenBytes) {
            err = "truncated push length";
            return false;
        }
        uint64_t n = 0;
        for (size_t k = 0; k < lenBytes; ++k) {
            n |= uint64_t(script[1 + k]) << (8 * k);
        }
        if (script.size() - 1 - lenBytes < n) {
            err = "push overruns the scriptSig";
            return false;
        }
        push = script.subspan(1 + lenBytes, size_t(n));
    } else {
        err = "first opcode is not a push";
        return false;
    }

    return DecodeMinimalPositive(push, out, err);
}

// ---------------------------------------------------------------------------
// vectors
// ---------------------------------------------------------------------------

enum class Family { Grid, Gate, Census };

const char *FamilyName(Family f) {
    switch (f) {
        case Family::Grid:   return "grid";
        case Family::Gate:   return "gate";
        case Family::Census: return "census";
    }
    return "?";
}

struct ShapeVec {
    std::string name;
    Family family;
    CbShape cb;
    uint64_t height;
    uint64_t lastExempt;
    bool expectInvalid;
    bool locktimeEscape;
    std::string note;
};

struct TxidVec {
    std::string name;
    Txid txid;
    uint64_t height;
    std::vector<NamedTxidBan> bans;
    bool usesDefaultBans;
    bool expectInvalid;
    std::string note;
};

std::string U64(uint64_t v) { return std::to_string(v); }

std::string SeqHex(uint32_t v) {
    char buf[11];
    std::snprintf(buf, sizeof(buf), "0x%08x", static_cast<unsigned>(v));
    return buf;
}

std::string EscapeList(int32_t version, uint32_t locktime, uint64_t valueOut,
                       uint32_t sequence) {
    std::string s;
    auto add = [&s](const char *n) {
        if (!s.empty()) s += ", ";
        s += n;
    };
    if (version != FORBIDDEN_VERSION) add("version");
    if (locktime != FORBIDDEN_LOCKTIME) add("locktime");
    if (valueOut < MIN_FORBIDDEN_VALUE) add("value");
    if (sequence != FORBIDDEN_SEQUENCE) add("sequence");
    return s;
}

bool IsForbiddenShape(const CbShape &cb) {
    return cb.version == FORBIDDEN_VERSION &&
           cb.locktime == FORBIDDEN_LOCKTIME &&
           cb.valueOut >= MIN_FORBIDDEN_VALUE &&
           cb.sequence == FORBIDDEN_SEQUENCE;
}

//! 24 combinations per gate; each row is one block past that gate.
std::vector<ShapeVec> makeGridVectors() {
    constexpr uint64_t LO = MIN_FORBIDDEN_VALUE - 1;
    constexpr uint64_t HI = MIN_FORBIDDEN_VALUE;

    const struct GateSpec {
        const char *tag;
        uint64_t lastExempt;
    } gates[] = {
        {"mainnet", MAINNET_SHAPE_LAST_EXEMPT},
        {"ha", HA},
    };

    const struct SeqSpec {
        uint32_t value;
        const char *tag;
    } seqs[] = {
        {FORBIDDEN_SEQUENCE, "final"},
        {0xfffffffeu, "nonfinal"},
        {0x00000000u, "zero"},
    };

    std::vector<ShapeVec> out;
    for (const auto &gate : gates) {
        for (int32_t version : {1, 2}) {
            for (uint32_t locktime : {0u, 1u}) {
                for (uint64_t valueOut : {LO, HI}) {
                    for (const auto &seq : seqs) {
                        CbShape cb{version, locktime, valueOut, seq.value};
                        const std::string escapes =
                            EscapeList(version, locktime, valueOut, seq.value);
                        const auto hexVersion = escapes.empty()
                                                    ? std::string()
                                                    : "escapes via " + escapes;

                        out.push_back(ShapeVec{
                            "grid_" + std::string(gate.tag) + "_v" +
                                std::to_string(version) + "_lt" +
                                std::to_string(locktime) + "_val" +
                                (valueOut == HI ? "min" : "min-1") + "_seq" +
                                seq.tag,
                            Family::Grid,
                            cb,
                            gate.lastExempt + 1,
                            gate.lastExempt,
                            IsForbiddenShape(cb),
                            version == FORBIDDEN_VERSION &&
                                locktime != FORBIDDEN_LOCKTIME,
                            escapes.empty()
                                ? std::string("all four arms hold: the exact "
                                              "forbidden shape")
                                : hexVersion,
                        });
                    }
                }
            }
        }
    }
    return out;
}

//! The exact forbidden shape at each gate's last exempt height: nothing is
//! forbidden there, and the grid covers the governed side.
std::vector<ShapeVec> makeGateVectors() {
    const CbShape forbidden{FORBIDDEN_VERSION, FORBIDDEN_LOCKTIME,
                            MIN_FORBIDDEN_VALUE, FORBIDDEN_SEQUENCE};
    // An illustrative activation delayed past both mainnet gates: blocks at
    // or below H_a keep their pre-upgrade validity, so the caller passes
    // max(H_a, MAINNET_SHAPE_LAST_EXEMPT) and the fixed height never bites.
    constexpr uint64_t DELAYED_HA = 4'000'000;
    static_assert(DELAYED_HA > MAINNET_SHAPE_FIRST_GOVERNED);
    return {
        {"gate_mainnet_exempt", Family::Gate, forbidden,
         MAINNET_SHAPE_LAST_EXEMPT, MAINNET_SHAPE_LAST_EXEMPT, false, false,
         "mainnet: the forbidden shape at 3,708,178 is exempt"},
        {"gate_ha_exempt", Family::Gate, forbidden, HA, HA, false, false,
         "H_a: the forbidden shape at the last pre-activation block is exempt"},
        {"gate_delayed_ha_exempt", Family::Gate, forbidden,
         MAINNET_SHAPE_FIRST_GOVERNED, DELAYED_HA, false, false,
         "delayed activation: the forbidden shape at 3,708,179 is exempt "
         "when H_a is 4,000,000 — the fixed gate is a lower bound, never "
         "applied below H_a"},
    };
}

struct CensusRow {
    const char *originalHeight;
    const char *script;
    uint64_t firstCollidableHeight;
    uint64_t valueOut;
    const char *note;
};

std::vector<CensusRow> censusRows() {
    return {
        {"164384", "03d6441e014b0136", 1'983'702, 17'001'300'000,
         "170.013 BCH; its first push names 1,983,702, the last reachable "
         "collision before the shape rule"},
        {"169895", "031395380280070136", 3'708'179, 5'002'000'010,
         "50.02000010 BCH, seven-byte first push"},
        {"171896", "03dea73802180e0107", 3'712'990, 5'005'370'306,
         "50.05370306 BCH, seven-byte first push"},
    };
}

std::vector<ShapeVec> makeCensusVectors() {
    std::vector<ShapeVec> out;
    const auto rows = censusRows();
    const uint64_t governed = MAINNET_SHAPE_LAST_EXEMPT + 1;

    for (size_t i = 0; i < rows.size(); ++i) {
        const auto &row = rows[i];
        const std::string p = "census_" + std::string(row.originalHeight);
        // The shape rule governs from the gate, not from the row's own first
        // push; use whichever is later. Only row 0 has a push below the gate.
        const uint64_t height = std::max(row.firstCollidableHeight, governed);
        const std::string provenance =
            std::string("block ") + row.originalHeight + ", script " +
            row.script + ": " + row.note + ".";

        out.push_back(ShapeVec{p + "_as_found", Family::Census,
                               CbShape{1, 0, row.valueOut, FORBIDDEN_SEQUENCE},
                               height, MAINNET_SHAPE_LAST_EXEMPT, true, false,
                               provenance + " All four arms hold."});

        out.push_back(ShapeVec{p + "_v2", Family::Census,
                               CbShape{2, 0, row.valueOut, FORBIDDEN_SEQUENCE},
                               height, MAINNET_SHAPE_LAST_EXEMPT, false, false,
                               provenance + " nVersion 2 leaves the shape "
                                            "unconditionally."});

        if (i == 0) {
            out.push_back(ShapeVec{
                p + "_lt1", Family::Census,
                CbShape{1, 1, row.valueOut, FORBIDDEN_SEQUENCE}, height,
                MAINNET_SHAPE_LAST_EXEMPT, false, true,
                provenance +
                    " nLockTime 1 leaves this rule, and the coinbase "
                    "exemption makes the block final regardless, so this "
                    "escape is free to take."});

            out.push_back(ShapeVec{
                p + "_val_min-1", Family::Census,
                CbShape{1, 0, MIN_FORBIDDEN_VALUE - 1, FORBIDDEN_SEQUENCE},
                height, MAINNET_SHAPE_LAST_EXEMPT, false, false,
                provenance + " Outputs trimmed one satoshi below 25 BCH."});

            out.push_back(ShapeVec{
                p + "_seq_nonfinal", Family::Census,
                CbShape{1, 0, row.valueOut, 0xfffffffeu}, height,
                MAINNET_SHAPE_LAST_EXEMPT, false, false,
                provenance +
                    " nSequence 0xfffffffe leaves the shape; 3,819 pre-BIP-34 "
                    "coinbases take this escape."});

            // At its own first push the shape rule does not yet govern.
            out.push_back(ShapeVec{
                p + "_pre_gate", Family::Census,
                CbShape{1, 0, row.valueOut, FORBIDDEN_SEQUENCE},
                row.firstCollidableHeight, MAINNET_SHAPE_LAST_EXEMPT, false,
                false,
                provenance +
                    " At height 1,983,702 the shape rule is not yet in force, "
                    "so this coinbase is only reachable through the named-txid "
                    "ban, which the txid family pins."});
        }
    }

    out.push_back(ShapeVec{
        "census_synthetic_exact_25bch", Family::Census,
        CbShape{1, 0, MIN_FORBIDDEN_VALUE, FORBIDDEN_SEQUENCE}, governed,
        MAINNET_SHAPE_LAST_EXEMPT, true, false,
        "Synthetic: exactly 25 BCH, the collidable set's minimum, so the >= "
        "bound carries no margin."});

    return out;
}

std::vector<NamedTxidBan> ShippedMainnetBans() {
    return std::vector<NamedTxidBan>(MAINNET_TXID_BANS.begin(),
                                     MAINNET_TXID_BANS.end());
}

std::vector<TxidVec> makeTxidVectors() {
    Txid flipped = MAINNET_NAMED_TXID;
    flipped[0] ^= 0x01;

    std::vector<NamedTxidBan> substituted{{42, flipped}};

    return {
        // Default-table rows carry the shipped table too, so the span form and
        // the two-arg overload are checked against the same data.
        {"txid_named_at_ban", MAINNET_NAMED_TXID, MAINNET_NAMED_TXID_HEIGHT,
         ShippedMainnetBans(), true, true,
         "The named coinbase at its own height is invalid."},
        {"txid_named_below", MAINNET_NAMED_TXID,
         MAINNET_NAMED_TXID_HEIGHT - 1, ShippedMainnetBans(), true, false,
         "One block earlier the ban does not apply."},
        {"txid_named_above", MAINNET_NAMED_TXID,
         MAINNET_NAMED_TXID_HEIGHT + 1, ShippedMainnetBans(), true, false,
         "One block later, for the same reason: the ban names a single "
         "height."},
        {"txid_named_flipped", flipped, MAINNET_NAMED_TXID_HEIGHT,
         ShippedMainnetBans(), true, false,
         "One bit off: the ban names a transaction, not a shape."},
        {"txid_named_no_bans", MAINNET_NAMED_TXID, MAINNET_NAMED_TXID_HEIGHT,
         {}, false, false,
         "Empty set: unconstrained, which is the answer on every non-mainnet "
         "network."},
        {"txid_substituted_table", flipped, 42, substituted, false, true,
         "A caller-supplied table is honoured."},
    };
}

// ---------------------------------------------------------------------------
// raw coinbase verification
// ---------------------------------------------------------------------------

struct RawCoinbaseCheck {
    bool ok = false;
    std::vector<std::string> failures;
    ParsedCoinbase parsed;
    Txid txid{};
    uint64_t heightPush = 0;
    bool heightPushOk = false;
    bool hashOk = false;
};

RawCoinbaseCheck CheckRawCoinbase() {
    RawCoinbaseCheck c;

    std::vector<uint8_t> raw;
    if (!HexToBytes(MAINNET_NAMED_COINBASE_HEX, raw)) {
        c.failures.push_back("coinbase literal is not valid hex");
        return c;
    }

    crypto::dsha256(raw.data(), raw.size(), c.txid.data());
    if (c.txid != MAINNET_NAMED_TXID) {
        c.failures.push_back("dsha256(coinbase) is " +
                             crypto::hashHex(c.txid.data()) +
                             ", expected the bytes of MAINNET_NAMED_TXID");
    } else {
        c.hashOk = true;
    }

    if (!ParseCoinbase(raw, c.parsed)) {
        c.failures.push_back("parse: " + c.parsed.err);
        return c;
    }

    std::string err;
    if (!FirstPushScriptNumber(c.parsed.scriptSig, c.heightPush, err)) {
        c.failures.push_back("scriptSig first push: " + err);
    } else if (c.heightPush != MAINNET_NAMED_TXID_HEIGHT) {
        c.failures.push_back("scriptSig first push is " + U64(c.heightPush) +
                             ", expected " + U64(MAINNET_NAMED_TXID_HEIGHT));
    } else {
        c.heightPushOk = true;
    }

    if (!IsCbShapeInvalid(c.parsed.shape, MAINNET_SHAPE_LAST_EXEMPT + 1,
                          MAINNET_SHAPE_LAST_EXEMPT)) {
        c.failures.push_back(
            "parsed coinbase is not in the forbidden shape at the gate");
    }

    // The audit's census row is a second, independently written description of
    // this same transaction; they must agree.
    const auto rows = censusRows();
    const auto &row = rows.front();
    if (c.parsed.shape.valueOut != row.valueOut ||
        c.parsed.shape.version != 1 ||
        c.parsed.shape.locktime != FORBIDDEN_LOCKTIME ||
        c.parsed.shape.sequence != FORBIDDEN_SEQUENCE) {
        c.failures.push_back(
            "parsed shape disagrees with census row " +
            std::string(row.originalHeight) + ": version " +
            std::to_string(c.parsed.shape.version) + ", locktime " +
            U64(c.parsed.shape.locktime) + ", valueOut " +
            U64(c.parsed.shape.valueOut) + ", sequence " +
            SeqHex(c.parsed.shape.sequence));
    }

    // The txid the bytes produce must trip the ban table it is registered in.
    if (!IsCbTxidInvalid(c.txid, MAINNET_NAMED_TXID_HEIGHT)) {
        c.failures.push_back("derived txid is not named by the shipped ban "
                             "table at " +
                             U64(MAINNET_NAMED_TXID_HEIGHT));
    }

    c.ok = c.failures.empty();
    return c;
}

// ---------------------------------------------------------------------------
// verification
// ---------------------------------------------------------------------------

struct VerifyResult {
    size_t failures = 0;
};

void ReportMismatch(VerifyResult &r, const std::string &name,
                    const std::string &what, const std::string &expected,
                    const std::string &got) {
    std::fprintf(stderr, "FAIL %s %s: expected=%s got=%s\n", name.c_str(),
                 what.c_str(), expected.c_str(), got.c_str());
    ++r.failures;
}

void VerifyShapeVectors(const std::vector<ShapeVec> &vecs, VerifyResult &r,
                        bool verbose, std::vector<size_t> &perFamily) {
    for (const auto &v : vecs) {
        const CbShapeResult got =
            EvaluateCbShape(v.cb, v.height, v.lastExempt);
        const bool gotInvalid = got == CbShapeResult::InvalidShape;

        if (gotInvalid != v.expectInvalid) {
            ReportMismatch(r, v.name, "invalid",
                           v.expectInvalid ? "true" : "false",
                           gotInvalid ? "true" : "false");
        }

        // The convenience predicate must agree with the diagnostic one.
        if (IsCbShapeInvalid(v.cb, v.height, v.lastExempt) !=
            v.expectInvalid) {
            ReportMismatch(r, v.name, "invalid_predicate",
                           v.expectInvalid ? "true" : "false",
                           IsCbShapeInvalid(v.cb, v.height, v.lastExempt)
                               ? "true"
                               : "false");
        }

        ++perFamily[size_t(v.family)];

        if (verbose) {
            std::cout << (gotInvalid == v.expectInvalid ? "PASS " : "FAIL ")
                      << v.name << "  (" << CbShapeResultName(got) << ")\n";
        }
    }
}

void VerifyTxidVectors(const std::vector<TxidVec> &vecs, VerifyResult &r,
                       bool verbose) {
    for (const auto &v : vecs) {
        const bool got = IsCbTxidInvalid(v.txid, v.height, v.bans);
        if (got != v.expectInvalid) {
            ReportMismatch(r, v.name, "txid_invalid",
                           v.expectInvalid ? "true" : "false",
                           got ? "true" : "false");
        }

        // A default-table row must carry the shipped table, so the two forms
        // cannot legitimately disagree. If they do, the row's data is wrong --
        // which is how the empty-set rows were caught.
        if (v.usesDefaultBans) {
            const bool gotDefault = IsCbTxidInvalid(v.txid, v.height);
            if (gotDefault != got) {
                ReportMismatch(r, v.name, "span_vs_default_table",
                               gotDefault ? "true" : "false",
                               got ? "true" : "false");
            }
            if (gotDefault != v.expectInvalid) {
                ReportMismatch(r, v.name, "txid_invalid_default_table",
                               v.expectInvalid ? "true" : "false",
                               gotDefault ? "true" : "false");
            }
        }

        if (verbose) {
            std::cout << (got == v.expectInvalid ? "PASS " : "FAIL ") << v.name
                      << "\n";
        }
    }
}

void VerifyRawCoinbase(const RawCoinbaseCheck &c, VerifyResult &r,
                       bool verbose) {
    for (const auto &f : c.failures) ReportMismatch(r, "raw_coinbase", "check",
                                                    "pass", f);
    if (verbose) {
        std::cout << (c.ok ? "PASS " : "FAIL ") << "raw_coinbase\n";
        if (c.parsed.ok) {
            std::cout << "  txid       " << crypto::hashHex(c.txid.data())
                      << "\n  scriptSig  "
                      << crypto::hex(c.parsed.scriptSig.data(),
                                     c.parsed.scriptSig.size())
                      << "\n  height     " << U64(c.heightPush) << "\n";
        }
    }
}

VerifyResult VerifyAll(bool verbose) {
    VerifyResult r;

    const auto grid = makeGridVectors();
    const auto gates = makeGateVectors();
    const auto census = makeCensusVectors();
    const auto txids = makeTxidVectors();

    std::vector<ShapeVec> shapes;
    shapes.reserve(grid.size() + gates.size() + census.size());
    for (const auto *group : {&grid, &gates, &census}) {
        for (const auto &v : *group) shapes.push_back(v);
    }

    std::vector<size_t> perFamily(3, 0);

    if (verbose) std::cout << "shape vectors:\n";
    VerifyShapeVectors(shapes, r, verbose, perFamily);

    if (verbose) std::cout << "txid vectors:\n";
    VerifyTxidVectors(txids, r, verbose);

    if (verbose) std::cout << "raw coinbase:\n";
    const RawCoinbaseCheck raw = CheckRawCoinbase();
    VerifyRawCoinbase(raw, r, verbose);

    // Counts are pinned so a dropped generator row cannot pass as reduced
    // coverage. 2 gates x 2 versions x 2 locktimes x 2 values x 3 sequences.
    const size_t expectGrid = 48, expectGate = 3, expectCensus = 11;
    if (perFamily[0] != expectGrid) {
        ReportMismatch(r, "grid_size", "count", U64(expectGrid),
                       U64(perFamily[0]));
    }
    if (perFamily[1] != expectGate) {
        ReportMismatch(r, "gate_size", "count", U64(expectGate),
                       U64(perFamily[1]));
    }
    if (perFamily[2] != expectCensus) {
        ReportMismatch(r, "census_size", "count", U64(expectCensus),
                       U64(perFamily[2]));
    }
    if (txids.size() != 6) {
        ReportMismatch(r, "txid_size", "count", "6", U64(txids.size()));
    }

    if (verbose) {
        std::cout << "  families: grid=" << perFamily[0]
                  << " gate=" << perFamily[1] << " census=" << perFamily[2]
                  << " txid=" << txids.size() << "\n";
    }

    return r;
}

int RunSelfTest() {
    const VerifyResult r = VerifyAll(/*verbose=*/true);
    if (r.failures == 0) {
        std::cout << "ALL PASS\n";
        return 0;
    }
    std::cout << "FAILURES: " << r.failures << "\n";
    return 1;
}

// ---------------------------------------------------------------------------
// JSON
// ---------------------------------------------------------------------------

json ShapeVecJson(const ShapeVec &v) {
    json j;
    j["name"] = v.name;
    j["family"] = FamilyName(v.family);
    j["coinbase"] = {
        // Signed: nVersion is int32_t, so a negative value must not serialize
        // as its two's-complement uint64 form.
        {"version", std::to_string(v.cb.version)},
        {"locktime", U64(v.cb.locktime)},
        {"valueOut", U64(v.cb.valueOut)},
        {"sequence", SeqHex(v.cb.sequence)},
    };
    j["block"] = {
        {"height", U64(v.height)},
        {"lastExemptHeight", U64(v.lastExempt)},
    };
    j["expected"] = {{"invalid", v.expectInvalid}};
    if (v.locktimeEscape) j["expected"]["locktimeEscape"] = true;
    j["note"] = v.note;
    return j;
}

json TxidVecJson(const TxidVec &v) {
    json bans = json::array();
    for (const auto &b : v.bans) {
        bans.push_back({{"height", U64(b.height)},
                        {"txid", crypto::hashHex(b.txid.data())}});
    }
    return json{
        {"name", v.name},
        {"txid", crypto::hashHex(v.txid.data())},
        {"height", U64(v.height)},
        {"bans", bans},
        {"defaultBans", v.usesDefaultBans},
        {"expected", {{"invalid", v.expectInvalid}}},
        {"note", v.note},
    };
}

json RawCoinbaseJson(const RawCoinbaseCheck &c) {
    const auto rows = censusRows();
    const auto &row = rows.front();
    json j;
    j["hex"] = std::string(MAINNET_NAMED_COINBASE_HEX);
    j["txid"] = crypto::hashHex(c.txid.data());
    j["scriptSig"] =
        crypto::hex(c.parsed.scriptSig.data(), c.parsed.scriptSig.size());
    j["heightPush"] = U64(c.heightPush);
    j["expectedHeightPush"] = U64(MAINNET_NAMED_TXID_HEIGHT);
    j["expectedOriginalBlock"] = row.originalHeight;
    j["expectedScript"] = row.script;
    if (c.parsed.ok) {
        j["parsed"] = {
            {"version", std::to_string(c.parsed.shape.version)},
            {"locktime", U64(c.parsed.shape.locktime)},
            {"valueOut", U64(c.parsed.shape.valueOut)},
            {"sequence", SeqHex(c.parsed.shape.sequence)},
            {"inputCount", U64(c.parsed.inputCount)},
            {"outputCount", U64(c.parsed.outputCount)},
        };
    }
    j["expected"] = {
        {"txidMatchesMainnetNamedBan", true},
        {"scriptSigFirstPush", U64(MAINNET_NAMED_TXID_HEIGHT)},
        {"forbiddenShapeAtGate", true},
        {"bannedAtOwnHeight", true},
    };
    return j;
}

int RunGenerator(const std::string &outPath) {
    const VerifyResult r = VerifyAll(/*verbose=*/false);
    if (r.failures != 0) {
        std::cerr << "refusing to emit: " << r.failures
                  << " golden/identity vectors failed\n";
        return 1;
    }

    const auto grid = makeGridVectors();
    const auto gates = makeGateVectors();
    const auto census = makeCensusVectors();
    const auto txids = makeTxidVectors();
    const RawCoinbaseCheck raw = CheckRawCoinbase();

    json out;
    out["description"] =
        "Coinbase duplicate-prevention vectors (CHIP-2025-03, BIP-34 "
        "mitigation). Two mechanisms, both independent of the tick schedule. "
        "1) Named transaction: at height 1,983,702 on mainnet the coinbase "
        "3aa03753fc238b38f4db9e5889362f3a6f0900d602baa8c9a7e789cb13ca1462 is "
        "invalid. A coinbase is valid at exactly one height, so naming a "
        "transaction names a single block. 2) Forbidden shape: a coinbase is "
        "invalid if nVersion == 1 AND nLockTime == 0 AND the sum of its outputs "
        "is at least 25 BCH (2,500,000,000 satoshis) AND its single input's "
        "nSequence is 0xffffffff. On mainnet the shape rule governs from "
        "height 3,708,179 and every block at or below 3,708,178 is exempt; on "
        "every other network it governs from H_a + 1, with H_a exempt. "
        "The rule reads only those four transaction fields plus the block "
        "height's position relative to the gate, so it does not read the "
        "coinbase script, the output count, the block's tick or the block's "
        "timestamp, and is independent of the target block time. "
        "`coinbase.version` is the coinbase *transaction* version, not the "
        "block version: BIP-34 itself concerns block version 2, which is "
        "unrelated. `expected.invalid` is the only normative field. A "
        "rejection reason is node-local diagnostic text and is deliberately "
        "not pinned, because a conforming implementation may order its tests "
        "differently. "
        "Families: `grid` is exhaustive over the shape predicate's own domain "
        "(nVersion {1,2} x nLockTime {0,1} x valueOut {25 BCH - 1 sat, 25 BCH} "
        "x nSequence {0xffffffff, 0xfffffffe, 0x00000000}), 24 combinations "
        "emitted once against the mainnet gate and once against an "
        "illustrative H_a, for 48 rows; `gate` pins the exact forbidden shape "
        "at each gate's last exempt height, plus the delayed-activation case "
        "where H_a sits above the fixed mainnet gate: the fixed heights are "
        "lower bounds, never applied below H_a, so a caller passes "
        "max(H_a, MAINNET_SHAPE_LAST_EXEMPT) as lastExemptHeight; `census` "
        "samples real pre-BIP-34 shapes at a governed height with field "
        "flips that must pass; `txid` pins the named-transaction ban, its "
        "misses either side, a one-bit flip, an empty ban set, and a "
        "caller-substituted table. "
        "`rawCoinbase` embeds the block 164,384 coinbase verbatim and records "
        "what the reference derives from it: the txid from double-SHA256, the "
        "height decoded from the first push of its scriptSig, and the shape "
        "arms. These are derivations, not pins, so a transcription error in "
        "the literal fails the self-test rather than passing silently. "
        "Locktime finality is not decided here. Every height these vectors "
        "evaluate is at or above the block-time activation block, and every "
        "locktimeEscape row is strictly above it, so the exemption is in force "
        "wherever an escape is asserted: a coinbase is final whatever its nLockTime and whatever the "
        "nSequence of its single input, and a shape escaped via nLockTime != 0 is "
        "valid on that count as well. At or before H_a both fields bind. "
        "`expected.locktimeEscape` records which arm was taken rather than a "
        "contingent verdict; the exemption and its boundary are pinned by "
        "timelock_ticks_test's coinbase vectors. "
        "Both mechanisms are necessary conditions, not sufficient: a "
        "byte-identical TXID collision additionally requires the historical "
        "first push to be the minimal script-number encoding of the future "
        "height. Exhaustive coverage of the census is "
        "extras/bip-34/census_sweep.sql, not here: the rule does not read the "
        "script, so one vector per census row would assert the same boolean "
        "192,401 times while varying a field the rule ignores. That sweep also "
        "measures the rule's over-coverage: of 227,931 pre-BIP-34 coinbases, "
        "224,110 match the forbidden shape, 192,401 of them collidable and "
        "31,709 not; 3,819 of the 3,821 rows outside the shape escape on "
        "nSequence and 2 on nVersion. All integer values are decimal strings; "
        "sequence values are 0x-prefixed 32-bit hex.";

    out["constants"] = {
        {"MIN_FORBIDDEN_VALUE_SATS", U64(MIN_FORBIDDEN_VALUE)},
        {"FORBIDDEN_VERSION", std::to_string(FORBIDDEN_VERSION)},
        {"FORBIDDEN_LOCKTIME", U64(FORBIDDEN_LOCKTIME)},
        {"FORBIDDEN_SEQUENCE", SeqHex(FORBIDDEN_SEQUENCE)},
        {"COIN_SATS", U64(COIN)},
        {"MAINNET_SHAPE_LAST_EXEMPT", U64(MAINNET_SHAPE_LAST_EXEMPT)},
        {"MAINNET_NAMED_TXID_HEIGHT", U64(MAINNET_NAMED_TXID_HEIGHT)},
        {"ACTIVATION_HEIGHT_ILLUSTRATION", U64(HA)},
    };

    json shapes = json::array();
    for (const auto &v : grid) shapes.push_back(ShapeVecJson(v));
    for (const auto &v : gates) shapes.push_back(ShapeVecJson(v));
    for (const auto &v : census) shapes.push_back(ShapeVecJson(v));
    out["vectors"] = shapes;

    json txidArr = json::array();
    for (const auto &v : txids) txidArr.push_back(TxidVecJson(v));
    out["txidVectors"] = txidArr;

    out["rawCoinbase"] = RawCoinbaseJson(raw);

    const std::string text = out.dump(2) + "\n";
    if (outPath.empty()) {
        std::cout << text;
    } else {
        std::ofstream of(outPath);
        if (!of) {
            std::cerr << "cannot write " << outPath << "\n";
            return 1;
        }
        of << text;
        std::cout << "wrote: " << outPath << "\n";
    }
    return 0;
}

} // namespace

int main(int argc, char **argv) {
    CLI::App app{"Coinbase duplicate-prevention self-test / vector generator"};
    bool generate = false;
    std::string outPath;
    app.add_flag("--generate", generate,
                 "Emit vectors as JSON (self-test is the default mode)");
    app.add_option("--out", outPath, "Output JSON path (default: stdout)");
    CLI11_PARSE(app, argc, argv);

    if (generate) {
        return RunGenerator(outPath);
    }
    return RunSelfTest();
}
