// implementation-cpp/src/timelock_ticks_test.cpp
//
// Tick-normalized height-mode time-lock vectors: nLockTime, nSequence, and
// coinbase maturity, self-test and JSON vector generator.
//
// The reference evaluators live in timelock_ticks.h and are shared with
// timelock_cli.cpp, so these vectors pin the exact code the CLI runs.
//
// Height-mode predicates (time-mode and the LOCKTIME_THRESHOLD split are
// unchanged and out of scope):
//
//   nLockTime (strict, absolute):
//     final in block b          iff T(b) > 600 * lockTime
//     mempool-accepted at tip h iff T(h+1) > 600 * lockTime
//
//   nSequence (weak, relative):
//     input mature in block b          iff T(b) - T(fundingBlock) >= 600 * n
//     mempool-mature at tip h          iff T(h+1) - T(fundingBlock) >= 600 * n
//
//   coinbase maturity (weak, absolute):
//     spendable in block b            iff T(b) - T(creationBlock) >= 60,000
//     mempool-spendable at tip h      iff T(h+1) - T(creationBlock) >= 60,000
//
// T(x) is the cumulative tick of block x, inclusive of its own interval, from
// the schedule. The mempool forms use T(tip+1) from the schedule, never
// T(tip) + tau(tip).
//
// BCHN escape clauses are preserved and pinned by dedicated vectors:
//   - nLockTime == 0  -> final everywhere (lock_escape_zero);
//   - every input nSequence == SEQUENCE_FINAL -> final regardless of
//     nLockTime (lock_escape_all_seqfinal). The height-mode locktime only
//     binds when at least one input opts in with a non-final sequence, which
//     is why the binding locktime vectors carry inputSeq = 0xfffffffe.
//
// All expected values are hand-derived golden pins; the shared evaluators are
// verified against them, and the generator refuses to emit on any mismatch.
// All integer values are emitted as decimal strings to preserve full 64-bit
// precision.

#include "block_ticks.h"
#include "timelock_ticks.h"

#include <CLI/CLI.hpp>
#include <nlohmann/json.hpp>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

using json = nlohmann::ordered_json;

namespace {

using timelock_ticks::SEQUENCE_FINAL;
using timelock_ticks::TxSpec;

constexpr uint64_t HA = 1'000'000; // activation height for the illustration schedule

std::string u64s(uint64_t v) { return std::to_string(v); }

enum class VecKind { Locktime, Sequence, Maturity };

struct SpotCheck {
    uint64_t at; // block (for blockChecks) or tip (for mempoolChecks)
    bool expected;
};

struct TimelockVec {
    const char* name;
    const char* schedule;
    VecKind kind;
    uint64_t a; // lockTime | fundingBlock | creationBlock
    uint64_t n = 0; // relativeLock (Sequence only)
    uint32_t inputSeq = SEQUENCE_FINAL; // input sequence (Locktime escape control)
    uint64_t expectedReleaseBlock; // smallest block where the predicate holds
    std::vector<SpotCheck> blockChecks;   // (block, predicate) spot checks
    std::vector<SpotCheck> mempoolChecks; // (tip, mempool predicate) spot checks
    const char* note;
};

struct NamedSchedule {
    const char* name;
    std::vector<IntervalChange> entries;
};

std::vector<NamedSchedule> makeSchedules() {
    return {
        {"empty", {}},
        {"activation_1M", {{HA, 60}}},
        {"multi",
         {
             {50'000, 300},
             {100'000, 600},
             {150'000, 60},
             {200'000, 600},
         }},
    };
}

// Hand-derived golden table. The `expected*` values below are the normative
// pins; the shared evaluators are what get checked against them.
std::vector<TimelockVec> makeVectors() {
    return {
        // ---- nLockTime escape clauses (pinned first) ----
        {"lock_escape_zero", "activation_1M", VecKind::Locktime, 0, 0,
         /*inputSeq=*/0xfffffffe, 0,
         {{0, true}, {1, true}}, {},
         "nLockTime==0 is final at every block via the BCHN escape, even with a "
         "non-final input sequence"},
        {"lock_escape_all_seqfinal", "activation_1M", VecKind::Locktime,
         1'000'011, 0, /*inputSeq=*/SEQUENCE_FINAL, 0,
         {{0, true}, {1'000'000, true}, {1'000'111, true}}, {},
         "absolute nLockTime is a no-op when every input is SEQUENCE_FINAL; the "
         "CHIP example release at 1,000,111 only holds with a non-final sequence"},

        // ---- nLockTime, default 600-tick schedule (legacy equivalence) ----
        {"lock_pre_L1", "empty", VecKind::Locktime, 1, 0,
         /*inputSeq=*/0xfffffffe, 2,
         {{1, false}, {2, true}}, {},
         "strict: T(b) > 600 means T(1)=600 is still non-final"},
        {"lock_pre_L100", "empty", VecKind::Locktime, 100, 0,
         /*inputSeq=*/0xfffffffe, 101,
         {{100, false}, {101, true}}, {},
         "legacy release block = L+1"},

        // ---- nSequence, default 600-tick schedule ----
        {"seq_pre_n1_c100", "empty", VecKind::Sequence, 100, 1, 0, 101,
         {{100, false}, {101, true}}, {},
         "weak: equality at c+n satisfies"},
        {"seq_pre_n6_c100", "empty", VecKind::Sequence, 100, 6, 0, 106,
         {{105, false}, {106, true}}, {},
         "legacy release block = c+n"},

        // ---- coinbase maturity, default 600-tick schedule ----
        {"mat_pre_c0", "empty", VecKind::Maturity, 0, 0, 0, 100,
         {{99, false}, {100, true}}, {},
         "genesis coinbase: 60,000 ticks = 100 blocks"},
        {"mat_pre_c500000", "empty", VecKind::Maturity, 500'000, 0, 0, 500'100,
         {{500'099, false}, {500'100, true}}, {},
         "legacy release block = c+100"},

        // ---- nLockTime, activation schedule ----
        {"lock_post_doc", "activation_1M", VecKind::Locktime, 1'000'011, 0,
         /*inputSeq=*/0xfffffffe, 1'000'111,
         {{1'000'110, false}, {1'000'111, true}},
         {{1'000'109, false}, {1'000'110, true}},
         "CHIP example: nLocktime=1,000,011 releases at block 1,000,111, the first "
         "block whose tick exceeds 600*1,000,011 = 600,006,600"},
        {"lock_post_600grid", "activation_1M", VecKind::Locktime, 1'000'010, 0,
         /*inputSeq=*/0xfffffffe, 1'000'101,
         {{1'000'100, false}, {1'000'101, true}}, {},
         "strictness where 600*L (600,006,000) is exactly a block tick (block 1,000,100)"},
        {"lock_post_Ha", "activation_1M", VecKind::Locktime, 1'000'000, 0,
         /*inputSeq=*/0xfffffffe, 1'000'001,
         {{1'000'000, false}, {1'000'001, true}}, {},
         "lock naming the activation height releases at the first 1-minute block; "
         "L <= H_a keeps release = L+1"},
        {"lock_post_pre_Ha", "activation_1M", VecKind::Locktime, 999'999, 0,
         /*inputSeq=*/0xfffffffe, 1'000'000,
         {{999'999, false}, {1'000'000, true}}, {},
         "pre-activation lock: release = L+1 exactly as legacy, because blocks <= H_a "
         "are 600-tick"},

        // ---- nSequence, activation schedule ----
        {"seq_post_fund_Ha_n1", "activation_1M", VecKind::Sequence, 1'000'000, 1, 0,
         1'000'010,
         {{1'000'009, false}, {1'000'010, true}},
         {{1'000'000, false}, {1'000'009, true}},
         "one normalized unit (600 ticks) = ten 1-minute blocks; mempool MUST use "
         "T(tip+1) from the schedule, not T(tip)+tau(tip)"},
        {"seq_post_n1_c1000010", "activation_1M", VecKind::Sequence, 1'000'010, 1, 0,
         1'000'020,
         {{1'000'019, false}, {1'000'020, true}}, {},
         "post-activation funding: +10 blocks per normalized unit"},
        {"seq_post_straddle", "activation_1M", VecKind::Sequence, 999'990, 10, 0,
         1'000'000,
         {{999'999, false}, {1'000'000, true}}, {},
         "funded 10 blocks before activation with n=10 releases exactly at activation"},

        // ---- nSequence, multi-entry schedule (off-grid ticks) ----
        {"seq_multi_300tick", "multi", VecKind::Sequence, 50'000, 1, 0, 50'002,
         {{50'001, false}, {50'002, true}}, {},
         "in a 300-tick segment one normalized unit = 2 blocks"},

        // ---- coinbase maturity, activation schedule ----
        {"mat_post_fund_Ha", "activation_1M", VecKind::Maturity, 1'000'000, 0, 0,
         1'001'000,
         {{1'000'999, false}, {1'001'000, true}}, {},
         "coinbase created in the last 600-tick block matures after exactly 1,000 "
         "one-minute blocks"},
        {"mat_post_c1001000", "activation_1M", VecKind::Maturity, 1'001'000, 0, 0,
         1'002'000,
         {{1'001'999, false}, {1'002'000, true}}, {},
         "post-activation coinbase: 60,000 ticks = 1,000 blocks"},
        {"mat_post_straddle", "activation_1M", VecKind::Maturity, 999'900, 0, 0,
         1'000'000,
         {{999'999, false}, {1'000'000, true}}, {},
         "coinbase 100 blocks before activation (60,000 ticks) matures exactly at "
         "activation"},

        // ---- coinbase maturity, multi-entry schedule ----
        {"mat_multi_300tick", "multi", VecKind::Maturity, 60'000, 0, 0, 60'200,
         {{60'199, false}, {60'200, true}}, {},
         "60,000 ticks = 200 blocks in a 300-tick segment"},

        // ---- nLockTime, multi-entry schedule (strictness off-grid) ----
        {"lock_multi_300tick", "multi", VecKind::Locktime, 50'100, 0,
         /*inputSeq=*/0xfffffffe, 50'201,
         {{50'200, false}, {50'201, true}}, {},
         "strictness where 600*L (30,060,000) is exactly a block tick inside a "
         "300-tick segment"},

        // ---- coinbase shape escape ----
        {"lock_coinbase_height_minus_1", "activation_1M", VecKind::Locktime,
         /* a = */ 1'000'001, 0, /* inputSeq = */ 0xfffffffe, /* release = */ 1'000'011,
         {{1'000'002, false}, {1'000'010, false}, {1'000'011, true}}, {},
         "BIP-54 trap: a coinbase template stamping nLockTime = height-1 with a "
         "non-final input sequence. A coinbase in block H_a+1 carries the value "
         "1,000,000, whose 600,000,000-tick boundary T(1,000,001) = 600,000,060 "
         "exceeds, so that block is valid. One block later the value is 1,000,001, "
         "whose 600,000,600-tick boundary T(1,000,002) = 600,000,120 does not exceed, "
         "so block H_a+2 is invalid. The same value only becomes final again at "
         "1,000,011, because 60-tick blocks advance the boundary by one 600-tick "
         "chunk every ten blocks. That fixed value therefore recovers; a template "
         "that keeps stamping height-1 never does, since its value advances once per "
         "block while the boundary advances once per ten. Block 1,000,010 is the "
         "equality case, T(b) == 600 * nLockTime, and must not be final."},

        {"lock_coinbase_height_minus_1_ok", "activation_1M", VecKind::Locktime,
         /* a = */ 1'000'000, 0, /* inputSeq = */ 0xfffffffe, /* release = */ 1'000'001,
         {{1'000'000, false}, {1'000'001, true}}, {},
         "the other half of the BIP-54 trap: the template landing on H_a+1 carries "
         "nLockTime = height-1 = 1,000,000, whose boundary 600 * 1,000,000 = "
         "600,000,000 is exceeded by T(1,000,001) = 600,000,060, so H_a+1 is valid "
         "and the first break is H_a+2."},
    };
}

// Build the TxSpec the shared evaluator consumes.
TxSpec makeTx(VecKind k, uint64_t a, uint64_t n, uint32_t inputSeq) {
    TxSpec tx;
    tx.inputs.resize(1);
    switch (k) {
        case VecKind::Locktime:
            tx.nLockTime = static_cast<uint32_t>(a);
            tx.inputs[0].sequence = inputSeq;
            break;
        case VecKind::Sequence:
            tx.nVersion = 2; // BIP 68 enforcement on
            tx.inputs[0].fundingHeight = a;
            tx.inputs[0].sequence = static_cast<uint32_t>(n);
            break;
        case VecKind::Maturity:
            tx.inputs[0].fundingHeight = a;
            tx.inputs[0].isCoinbase = true;
            break;
    }
    return tx;
}

// Dispatch to the shared evaluators (the thing being pinned).
bool evalTicks(const BlockTicks& bt, VecKind k, const TxSpec& tx, uint64_t b) {
    switch (k) {
        case VecKind::Locktime: return timelock_ticks::IsFinalTxTicks(bt, tx, b, 0);
        case VecKind::Sequence: return timelock_ticks::SequenceMatureTicks(bt, tx, b, 0);
        case VecKind::Maturity: return timelock_ticks::CoinbaseMatureTicks(bt, tx, b);
    }
    std::fprintf(stderr, "bad VecKind\n");
    std::abort();
}

bool evalMempool(const BlockTicks& bt, VecKind k, const TxSpec& tx, uint64_t tip) {
    return evalTicks(bt, k, tx, tip + 1);
}

// Fixed-width, 0x-prefixed hex for 32-bit sequence values. These are hex
// quantities in the vectors ("0xffffffff", "0xfffffffe"), not decimal, so the
// old `"0x" + u64s(v)` form emitted "0x4294967294" -- a hex prefix on decimal
// digits, which is not the value it names and does not read as one.
// Deliberately duplicated in timelock_cli.cpp / timelock_ticks_test.cpp,
// not hoisted into timelock_ticks.h: keeping it in each TU lets the test
// exercise its own copy, and four lines does not justify coupling the
// header to a formatter.
std::string hex32(uint32_t v) {
    char buf[11]; // "0x" + 8 digits + NUL
    std::snprintf(buf, sizeof(buf), "0x%08x", static_cast<unsigned>(v));
    return buf;
}

struct VerifyResult {
    size_t failures = 0;
};

void reportMismatch(VerifyResult& r, const char* name, const char* what,
                    const std::string& expected, const std::string& got) {
    std::fprintf(stderr, "FAIL %s %s: expected=%s got=%s\n", name, what,
                 expected.c_str(), got.c_str());
    ++r.failures;
}

VerifyResult verifyAll(bool verbose) {
    VerifyResult r;
    const auto scheds = makeSchedules();
    const auto vecs = makeVectors();

    auto findSched = [&](const char* name) -> const NamedSchedule& {
        for (const auto& s : scheds) {
            if (std::strcmp(s.name, name) == 0) return s;
        }
        std::fprintf(stderr, "unknown schedule: %s\n", name);
        std::abort();
    };

    if (verbose) {
        std::cout << "timelock vectors:\n";
    }

    for (const auto& v : vecs) {
        const auto& s = findSched(v.schedule);
        BlockTicks bt(s.entries);
        const TxSpec tx = makeTx(v.kind, v.a, v.n, v.inputSeq);
        bool ok = true;

        // First-release scan with the shared evaluator: the first block where
        // the predicate holds must equal the hand-derived release block.
        uint64_t rb = UINT64_MAX;
        for (uint64_t b = 0; b <= v.expectedReleaseBlock; ++b) {
            if (evalTicks(bt, v.kind, tx, b)) {
                rb = b;
                break;
            }
        }
        if (rb != v.expectedReleaseBlock) {
            reportMismatch(r, v.name, "releaseBlock",
                           u64s(v.expectedReleaseBlock),
                           rb == UINT64_MAX ? std::string("none") : u64s(rb));
            ok = false;
        }

        // Lower-bound guard: for the relative predicates (sequence, maturity),
        // the predicate must be false at every block strictly before the
        // funding/creation block. This catches uint64-underflow regressions in
        // T(b) - T(funding) — the bug that previously read as "mature at
        // block 0". HeightToTick is monotone, so correct code never returns
        // true here; the old underflowing code returned true at b=0 for every
        // a > 0.
        if (v.kind == VecKind::Sequence || v.kind == VecKind::Maturity) {
            for (uint64_t b = 0; b < v.a; ++b) {
                if (evalTicks(bt, v.kind, tx, b)) {
                    reportMismatch(r, v.name, "preFundingGuard", "false",
                                   "true at block " + u64s(b));
                    ok = false;
                    break; // one true below the funding block is enough to signal
                }
            }
        }

        for (const auto& sc : v.blockChecks) {
            const bool got = evalTicks(bt, v.kind, tx, sc.at);
            if (got != sc.expected) {
                reportMismatch(r, v.name, "block",
                               sc.expected ? "true" : "false",
                               got ? "true" : "false");
                ok = false;
            }
        }
        for (const auto& sc : v.mempoolChecks) {
            const bool got = evalMempool(bt, v.kind, tx, sc.at);
            if (got != sc.expected) {
                reportMismatch(r, v.name, "mempool",
                               sc.expected ? "true" : "false",
                               got ? "true" : "false");
                ok = false;
            }
        }

        if (verbose) {
            std::cout << (ok ? "PASS " : "FAIL ") << v.name << "\n";
        }
    }

    return r;
}

int runSelfTest() {
    const VerifyResult r = verifyAll(/*verbose=*/true);
    if (r.failures == 0) {
        std::cout << "ALL PASS\n";
        return 0;
    }
    std::cout << "FAILURES: " << r.failures << "\n";
    return 1;
}

json schedJson(const std::vector<IntervalChange>& s) {
    json arr = json::array();
    for (const auto& e : s) {
        arr.push_back({{"height", u64s(e.height)}, {"tau", u64s(e.tau)}});
    }
    return arr;
}

json vecJson(const TimelockVec& v) {
    json j;
    j["name"] = v.name;
    j["schedule"] = v.schedule;

    json args;
    switch (v.kind) {
        case VecKind::Locktime:
            j["kind"] = "locktime";
            args = {{"lockTime", u64s(v.a)},
                    {"inputSequence", hex32(v.inputSeq)}};
            break;
        case VecKind::Sequence:
            j["kind"] = "sequence";
            args = {{"fundingBlock", u64s(v.a)}, {"relativeLock", u64s(v.n)}};
            break;
        case VecKind::Maturity:
            j["kind"] = "maturity";
            args = {{"creationBlock", u64s(v.a)}};
            break;
    }
    j["args"] = args;

    json expected;
    expected["releaseBlock"] = u64s(v.expectedReleaseBlock);

    json bcs = json::array();
    for (const auto& sc : v.blockChecks) {
        bcs.push_back({{"block", u64s(sc.at)}, {"result", sc.expected}});
    }
    expected["blocks"] = bcs;

    json mcs = json::array();
    for (const auto& sc : v.mempoolChecks) {
        mcs.push_back({{"tip", u64s(sc.at)}, {"result", sc.expected}});
    }
    expected["mempool"] = mcs;

    j["expected"] = expected;
    j["note"] = v.note;
    return j;
}

int runGenerator(const std::string& outPath) {
    const VerifyResult r = verifyAll(/*verbose=*/false);
    if (r.failures != 0) {
        std::cerr << "refusing to emit: " << r.failures
                  << " golden/identity vectors failed\n";
        return 1;
    }

    const auto scheds = makeSchedules();
    const auto vecs = makeVectors();

    json out;
    out["description"] =
        "Tick-normalized height-mode time-lock vectors: nLockTime, nSequence, "
        "and coinbase maturity. T(x) is the cumulative tick of block x, "
        "inclusive of its own interval, from the schedule. Height-mode "
        "predicates: nLockTime is strict and absolute — final in block b iff "
        "T(b) > 600*lockTime; nSequence is weak and relative — mature in block "
        "b iff T(b) - T(fundingBlock) >= 600*relativeLock; coinbase maturity is "
        "weak and absolute — spendable in block b iff T(b) - T(creationBlock) "
        ">= 60,000. Mempool forms use T(tip+1) from the schedule, never "
        "T(tip)+tau(tip). BCHN escape clauses: nLockTime==0 is final "
        "everywhere; every-input-SEQUENCE_FINAL is final regardless of "
        "nLockTime. MTP-mode comparison and the LOCKTIME_THRESHOLD split are "
        "unchanged and out of scope. Every expected value is a hand-derived "
        "golden pin; the generator verifies the shared reference evaluators "
        "(timelock_ticks.h) against the pins and refuses to emit on any "
        "mismatch. All integer values are decimal strings to preserve full "
        "64-bit precision.";
    out["constants"] = {
        {"BASE_BLOCK_INTERVAL_TIME", u64s(BASE_BLOCK_INTERVAL_TIME)},
        {"LOCK_UNIT_TICKS", u64s(timelock_ticks::LOCK_UNIT_TICKS)},
        {"COINBASE_MATURITY_TICKS", u64s(timelock_ticks::COINBASE_MATURITY_TICKS)},
        {"ACTIVATION_HEIGHT_ILLUSTRATION", u64s(HA)},
    };

    json schedArr = json::array();
    for (const auto& s : scheds) {
        schedArr.push_back({{"name", s.name}, {"schedule", schedJson(s.entries)}});
    }
    out["schedules"] = schedArr;

    json vecArr = json::array();
    for (const auto& v : vecs) {
        vecArr.push_back(vecJson(v));
    }
    out["vectors"] = vecArr;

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

int main(int argc, char** argv) {
    CLI::App app{"Timelock (nLockTime / nSequence / coinbase maturity) "
                 "self-test / vector generator"};
    bool generate = false;
    std::string outPath;
    app.add_flag("--generate", generate,
                 "Emit vectors as JSON (self-test is the default mode)");
    app.add_option("--out", outPath, "Output JSON path (default: stdout)");
    CLI11_PARSE(app, argc, argv);

    if (generate) {
        return runGenerator(outPath);
    }
    return runSelfTest();
}
