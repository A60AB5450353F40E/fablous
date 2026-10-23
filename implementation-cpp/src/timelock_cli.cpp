// implementation-cpp/src/timelock_cli.cpp
//
// Timelock legacy-vs-ticks comparator.
//
// Uses the shared evaluators in timelock_ticks.h — the exact reference the
// test vectors pin — to evaluate a transaction under both legacy (BCHN)
// height semantics and the tick-normalized semantics. This is a
// comparison/exploration tool, not a normative vector generator.

#include "block_ticks.h"
#include "timelock_ticks.h"

#include <CLI/CLI.hpp>
#include <nlohmann/json.hpp>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

using json = nlohmann::ordered_json;
using namespace timelock_ticks;

namespace {

enum class Predicate { Locktime, Sequence, Maturity, Overall };

const char* predName(Predicate p) {
    switch (p) {
        case Predicate::Locktime: return "locktime";
        case Predicate::Sequence: return "sequence";
        case Predicate::Maturity: return "maturity";
        case Predicate::Overall:  return "overall";
    }
    return "?";
}

bool legacyPred(const TxSpec& tx, Predicate p, int64_t b, int64_t blockTime,
                int64_t prevMTP) {
    switch (p) {
        case Predicate::Locktime: return IsFinalTxLegacy(tx, b, blockTime);
        case Predicate::Sequence:
            return EvaluateSequenceLocksLegacy(CalculateSequenceLocksLegacy(tx),
                                               b, prevMTP);
        case Predicate::Maturity: return CoinbaseMatureLegacy(tx, b);
        case Predicate::Overall:
            return IsFinalTxLegacy(tx, b, blockTime) &&
                   EvaluateSequenceLocksLegacy(CalculateSequenceLocksLegacy(tx),
                                               b, prevMTP) &&
                   CoinbaseMatureLegacy(tx, b);
    }
    return false;
}

bool ticksPred(const BlockTicks& bt, const TxSpec& tx, Predicate p, uint64_t b,
               int64_t blockTime, int64_t prevMTP) {
    switch (p) {
        case Predicate::Locktime: return IsFinalTxTicks(bt, tx, b, blockTime);
        case Predicate::Sequence: return SequenceMatureTicks(bt, tx, b, prevMTP);
        case Predicate::Maturity: return CoinbaseMatureTicks(bt, tx, b);
        case Predicate::Overall:
            return IsFinalTxTicks(bt, tx, b, blockTime) &&
                   SequenceMatureTicks(bt, tx, b, prevMTP) &&
                   CoinbaseMatureTicks(bt, tx, b);
    }
    return false;
}

// ---- parsing helpers ----

std::vector<std::string> split(const std::string& s, char delim) {
    std::vector<std::string> out;
    std::string cur;
    for (char c : s) {
        if (c == delim) {
            out.push_back(cur);
            cur.clear();
        } else {
            cur += c;
        }
    }
    out.push_back(cur);
    return out;
}

bool parseU64(const std::string& s, uint64_t& out) {
    try {
        out = std::stoull(s, nullptr, 0);
        return true;
    } catch (...) {
        return false;
    }
}

bool parseI64(const std::string& s, int64_t& out) {
    try {
        out = std::stoll(s, nullptr, 0);
        return true;
    } catch (...) {
        return false;
    }
}

bool parseU32(const std::string& s, uint32_t& out) {
    try {
        unsigned long v = std::stoul(s, nullptr, 0);
        out = static_cast<uint32_t>(v);
        return true;
    } catch (...) {
        return false;
    }
}

std::optional<IntervalChange> parseEntry(const std::string& s) {
    const auto colon = s.find(':');
    if (colon == std::string::npos) {
        return std::nullopt;
    }
    uint64_t h, tau;
    if (!parseU64(s.substr(0, colon), h) ||
        !parseU64(s.substr(colon + 1), tau)) {
        return std::nullopt;
    }
    return IntervalChange{h, tau};
}

std::optional<InputSpec> parseInput(const std::string& s) {
    const auto parts = split(s, ':');
    if (parts.size() < 2) {
        return std::nullopt;
    }
    InputSpec in;
    if (!parseU64(parts[0], in.fundingHeight) ||
        !parseU32(parts[1], in.sequence)) {
        return std::nullopt;
    }
    if (parts.size() >= 3 && !parts[2].empty()) {
        uint64_t cb = 0;
        if (!parseU64(parts[2], cb)) {
            return std::nullopt;
        }
        in.isCoinbase = (cb != 0);
    }
    if (parts.size() >= 4 && !parts[3].empty()) {
        if (!parseI64(parts[3], in.fundingMTP)) {
            return std::nullopt;
        }
    }
    return in;
}

// Deliberately duplicated in timelock_cli.cpp / timelock_ticks_test.cpp,
// not hoisted into timelock_ticks.h: keeping it in each TU lets the test
// exercise its own copy, and four lines does not justify coupling the
// header to a formatter.
std::string hex32(uint32_t v) {
    std::ostringstream ss;
    ss << "0x" << std::hex << std::setw(8) << std::setfill('0') << v;
    return ss.str();
}

std::string schedStr(const std::vector<IntervalChange>& s) {
    if (s.empty()) {
        return "(empty)";
    }
    std::string out;
    for (size_t i = 0; i < s.size(); ++i) {
        if (i) {
            out += ", ";
        }
        out += std::to_string(s[i].height) + "->" + std::to_string(s[i].tau);
    }
    return out;
}

// ---- reporting ----

struct Release {
    bool found = false;
    uint64_t block = 0;
};

Release firstRelease(const TxSpec& tx, const BlockTicks& bt, Predicate p,
                     uint64_t from, uint64_t to, bool ticks, int64_t blockTime,
                     int64_t prevMTP) {
    for (uint64_t b = from; b <= to; ++b) {
        const bool ok = ticks
            ? ticksPred(bt, tx, p, b, blockTime, prevMTP)
            : legacyPred(tx, p, static_cast<int64_t>(b), blockTime, prevMTP);
        if (ok) {
            return {true, b};
        }
        if (b == to) {
            break;
        }
    }
    return {false, 0};
}

int run(const TxSpec& tx, const BlockTicks& bt, uint64_t block,
        const std::optional<uint64_t>& scanFrom,
        const std::optional<uint64_t>& scanTo, bool jsonOut) {
    const uint64_t tick = bt.HeightToTick(block);
    const Predicate preds[] = {Predicate::Locktime, Predicate::Sequence,
                               Predicate::Maturity, Predicate::Overall};

    if (jsonOut) {
        json out;
        out["tx"] = {
            {"nLockTime", tx.nLockTime},
            {"nVersion", tx.nVersion},
            {"blockTime", tx.blockTime},
            {"prevMTP", tx.prevMTP},
        };
        json ins = json::array();
        for (const auto& in : tx.inputs) {
            ins.push_back({
                {"fundingHeight", std::to_string(in.fundingHeight)},
                {"sequence", hex32(in.sequence)},
                {"isCoinbase", in.isCoinbase},
                {"fundingMTP", in.fundingMTP},
            });
        }
        out["tx"]["inputs"] = ins;

        out["schedule"] = json::array();
        for (const auto& e : bt.GetSchedule()) {
            out["schedule"].push_back(
                {{"height", std::to_string(e.height)},
                 {"tau", std::to_string(e.tau)}});
        }

        out["block"] = std::to_string(block);
        out["tick"] = std::to_string(tick);

        json verdicts = json::array();
        for (Predicate p : preds) {
            const bool l = legacyPred(tx, p, static_cast<int64_t>(block),
                                      tx.blockTime, tx.prevMTP);
            const bool t = ticksPred(bt, tx, p, block, tx.blockTime, tx.prevMTP);
            verdicts.push_back({
                {"predicate", predName(p)},
                {"legacy", l},
                {"ticks", t},
                {"equal", l == t},
            });
        }
        out["verdicts"] = verdicts;

        if (scanFrom && scanTo) {
            json rel = json::array();
            for (Predicate p : preds) {
                const Release rl = firstRelease(tx, bt, p, *scanFrom, *scanTo,
                                                /*ticks=*/false, tx.blockTime,
                                                tx.prevMTP);
                const Release rt = firstRelease(tx, bt, p, *scanFrom, *scanTo,
                                               /*ticks=*/true, tx.blockTime,
                                               tx.prevMTP);
                rel.push_back({
                    {"predicate", predName(p)},
                    {"legacyFirst", rl.found ? std::to_string(rl.block) : std::string("none")},
                    {"ticksFirst", rt.found ? std::to_string(rt.block) : std::string("none")},
                    {"equal", rl.found && rt.found && rl.block == rt.block},
                });
            }
            out["firstRelease"] = rel;
        }

        std::cout << out.dump(2) << "\n";
        return 0;
    }

    // human output
    std::cout << "schedule: " << schedStr(bt.GetSchedule()) << "\n";
    std::cout << "tx: nLockTime=" << tx.nLockTime
              << " version=" << tx.nVersion
              << " blockTime=" << tx.blockTime
              << " prevMTP=" << tx.prevMTP << "\n";
    for (size_t i = 0; i < tx.inputs.size(); ++i) {
        const auto& in = tx.inputs[i];
        std::cout << "  input[" << i << "] fundingHeight=" << in.fundingHeight
                  << " sequence=" << hex32(in.sequence)
                  << " coinbase=" << (in.isCoinbase ? 1 : 0)
                  << " fundingMTP=" << in.fundingMTP << "\n";
    }
    std::cout << "\n";

    std::cout << "At block " << block << " (tick " << tick << "):\n";
    for (Predicate p : preds) {
        const bool l = legacyPred(tx, p, static_cast<int64_t>(block),
                                  tx.blockTime, tx.prevMTP);
        const bool t = ticksPred(bt, tx, p, block, tx.blockTime, tx.prevMTP);
        std::cout << "  " << std::left << std::setw(10) << predName(p)
                  << " legacy=" << std::boolalpha << l
                  << "  ticks=" << t
                  << "  " << (l == t ? "(equal)" : "(DIVERGENT)") << "\n";
    }

    if (scanFrom && scanTo) {
        std::cout << "\nFirst release block in [" << *scanFrom << ", "
                  << *scanTo << "]:\n";
        for (Predicate p : preds) {
            const Release rl = firstRelease(tx, bt, p, *scanFrom, *scanTo,
                                            /*ticks=*/false, tx.blockTime,
                                            tx.prevMTP);
            const Release rt = firstRelease(tx, bt, p, *scanFrom, *scanTo,
                                            /*ticks=*/true, tx.blockTime,
                                            tx.prevMTP);
            const std::string ls = rl.found ? std::to_string(rl.block) : "none";
            const std::string ts = rt.found ? std::to_string(rt.block) : "none";
            const bool eq = rl.found && rt.found && rl.block == rt.block;
            std::cout << "  " << std::left << std::setw(10) << predName(p)
                      << " legacy=" << ls << "  ticks=" << ts
                      << "  " << (eq ? "(equal)" : "(DIVERGENT)") << "\n";
        }
    }

    return 0;
}

} // namespace

int main(int argc, char** argv) {
    CLI::App app{"Timelock legacy-vs-ticks comparator "
                 "(nLockTime / nSequence / coinbase maturity)"};

    uint32_t locktime = 0;
    int32_t version = 1;
    std::vector<std::string> inputSpecs;
    int64_t blockTime = 0;
    int64_t prevMTP = 0;
    std::vector<std::string> entrySpecs;
    std::optional<uint64_t> activationHeight;
    uint64_t block = 0;
    std::optional<uint64_t> scanFrom, scanTo;
    bool jsonOut = false;

    app.add_option("--locktime", locktime, "tx nLockTime (default 0)");
    app.add_option("--version", version,
                   "tx version (default 1; >=2 enables BIP 68)");
    app.add_option("--input", inputSpecs,
                   "input H:SEQ[:CB[:MTP]] (H=funding height, SEQ=sequence "
                   "hex/dec, CB=0/1 coinbase, MTP=funding block's parent MTP "
                   "for time-mode sequence). Repeatable. Default: 0:0xffffffff");
    app.add_option("--block-time", blockTime,
                   "nBlockTime of the validated block (time-mode locktime)");
    app.add_option("--prev-mtp", prevMTP,
                   "MTP of the validated block's parent (time-mode sequence)");
    app.add_option("--entry", entrySpecs,
                   "schedule entry H:TAU (repeatable; BlockTicks semantics)");
    app.add_option("--activation-height", activationHeight,
                   "sugar for --entry H:60");
    app.add_option("--block", block, "evaluation block height (default 0)");
    app.add_option("--scan-from", scanFrom,
                   "scan start for first-release reporting");
    app.add_option("--scan-to", scanTo,
                   "scan end for first-release reporting");
    app.add_flag("--json", jsonOut, "emit JSON instead of human text");

    CLI11_PARSE(app, argc, argv);

    TxSpec tx;
    tx.nLockTime = locktime;
    tx.nVersion = version;
    tx.blockTime = blockTime;
    tx.prevMTP = prevMTP;

    if (inputSpecs.empty()) {
        tx.inputs.push_back({});
    } else {
        for (const auto& s : inputSpecs) {
            const auto in = parseInput(s);
            if (!in) {
                std::cerr << "invalid --input: " << s << "\n";
                return 1;
            }
            tx.inputs.push_back(*in);
        }
    }

    std::vector<IntervalChange> entries;
    for (const auto& s : entrySpecs) {
        const auto e = parseEntry(s);
        if (!e) {
            std::cerr << "invalid --entry: " << s << "\n";
            return 1;
        }
        entries.push_back(*e);
    }
    if (activationHeight) {
        entries.push_back({*activationHeight, 60});
    }

    BlockTicks bt;
    try {
        bt = BlockTicks(entries);
    } catch (const std::invalid_argument& e) {
        std::cerr << "invalid schedule: " << e.what() << "\n";
        return 1;
    }

    if (scanFrom || scanTo) {
        if (!scanFrom || !scanTo) {
            std::cerr << "--scan-from and --scan-to must be given together\n";
            return 1;
        }
        if (*scanTo < *scanFrom) {
            std::cerr << "--scan-to must be >= --scan-from\n";
            return 1;
        }
        constexpr uint64_t kMaxScanSpan = 10'000'000ull;
        if (*scanTo - *scanFrom > kMaxScanSpan) {
            std::cerr << "scan span too large (max " << kMaxScanSpan << ")\n";
            return 1;
        }
    }

    return run(tx, bt, block, scanFrom, scanTo, jsonOut);
}
