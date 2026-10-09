// implementation-cpp/src/parking_finalization_ticks_test.cpp
//
// Tick-scaled parking penalty and finalization self-test and JSON vector
// generator.
//
// Verifies parking_finalization_ticks.h against hand-derived golden pins and
// emits JSON. Scenarios use a single compact target for every block, so each
// block's work W is constant and chainwork at height h is W * h; parking
// expectations are expressed as rational multiples of W. The pins are: the
// band, the penalty (W*num/den, or D = tipChainWork - forkChainWork for
// band 4), and the accept/reject boolean derived from the strict > comparison
// against requiredWork. Concrete hex values are emitted for
// cross-implementation comparison.
//
// Strict inequality and band boundaries are pinned by reject/accept pairs
// sitting exactly on competingChainWork == requiredWork. The "band 1
// unreachable pre-activation" property is pinned by the legacy depth-1 vector
// landing in band 2.
//
// Finalization vectors pin the candidate (shallowest block at >= 6,000 ticks
// burial), the walk-back-when-not-aged behavior, the inclusive age test, the
// stop at the already-finalized block, the headerReceivedTime==0 (disk-loaded
// = aged) convention, and the mixed-schedule depth gate. The `tip` field is
// the block whose connection triggered the check, exactly as ConnectTip passes
// pindexNew to FindBlockToFinalize.

#include "parking_finalization_ticks.h"

#include <CLI/CLI.hpp>
#include <nlohmann/json.hpp>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <utility>
#include <vector>

using json = nlohmann::ordered_json;

namespace {

struct ParkVec {
    const char *name;
    const char *schedule;
    uint64_t fork;
    uint64_t defTip;
    uint64_t compTip;
    uint32_t defBits;
    uint32_t compBits;
    int expectedBand;
    uint64_t pNum;
    uint64_t pDen; // 0/0 means P = D (band 4)
    bool accept;
    const char *note;
};

// Finalization vector. received[] is sparse: (height, headerReceivedTime);
// heights not listed carry headerReceivedTime 0 (disk-loaded = aged).
struct FinalizationVec {
    const char *name;
    const char *schedule;
    uint64_t tip;              // block whose connection triggers the check
    uint64_t alreadyFinalized; // NO_BLOCK if none yet
    int64_t now;
    int64_t finalizationDelay;
    std::vector<std::pair<uint64_t, int64_t>> received;
    uint64_t expectedCandidate;
    bool expectFinalized;
    uint64_t expectedBlock;    // valid iff expectFinalized; NO_BLOCK otherwise
    const char *note;
};

struct NamedSchedule {
    const char *name;
    std::vector<IntervalChange> entries;
};

// Mainnet pow limit compact target; any valid target works, this keeps block
// work uniform so expectations are whole multiples of W.
constexpr uint32_t BITS = 0x1d00ffffu;

// A `now` comfortably past the 120-minute delay for "everything aged" cases.
constexpr int64_t NOW = 1'000'000;

std::vector<NamedSchedule> makeSchedules() {
    return {
        {"empty", {}},
        {"activation_1K", {{1000, 60}}},
        {"mixed300", {{100, 300}}},
    };
}

const NamedSchedule &findSched(const std::vector<NamedSchedule> &scheds,
                               const char *name) {
    for (const auto &s : scheds) {
        if (std::strcmp(s.name, name) == 0) {
            return s;
        }
    }
    std::fprintf(stderr, "unknown schedule: %s\n", name);
    std::abort();
}

std::vector<ParkVec> makeParkingVectors() {
    return {
        // ---- legacy (600-tick) equivalence ----
        {"legacy_depth1_reject", "empty", 1000, 1001, 1001, BITS, BITS, 2, 1, 2, false,
         "d=600 lands in band 2, not band 1 (band 1 unreachable pre-activation); strict E > D + W/2"},
        {"legacy_depth1_accept", "empty", 1000, 1001, 1002, BITS, BITS, 2, 1, 2, true,
         "one extra block clears the half-block excess"},
        {"legacy_depth2_accept", "empty", 1000, 1002, 1003, BITS, BITS, 2, 1, 2, true,
         "depth 2 still in the half-block band"},
        {"legacy_depth3_reject", "empty", 1000, 1003, 1004, BITS, BITS, 3, 1, 1, false,
         "d=1800: band 3, P = W; strict: E=4W is not > 3W + W"},
        {"legacy_depth3_accept", "empty", 1000, 1003, 1005, BITS, BITS, 3, 1, 1, true, ""},
        {"legacy_depth4_reject", "empty", 1000, 1004, 1008, BITS, BITS, 4, 0, 0, false,
         "d=2400: band 4, P = D = 4W; strict: E=8W is not > 8W"},
        {"legacy_depth4_accept", "empty", 1000, 1004, 1009, BITS, BITS, 4, 0, 0, true, ""},

        // ---- 60-tick steady state (activation at 1000) ----
        {"t60_depth9_reject", "activation_1K", 1010, 1019, 1019, BITS, BITS, 1, 1, 2, false,
         "d=540 < 600: band 1, half of a 60-tick block's work"},
        {"t60_depth9_accept", "activation_1K", 1010, 1019, 1020, BITS, BITS, 1, 1, 2, true, ""},
        {"t60_depth10_reject", "activation_1K", 1010, 1020, 1025, BITS, BITS, 2, 5, 1, false,
         "d=600: band 2, P = W*300/60 = 5W"},
        {"t60_depth10_accept", "activation_1K", 1010, 1020, 1026, BITS, BITS, 2, 5, 1, true, ""},
        {"t60_depth30_reject", "activation_1K", 1010, 1040, 1050, BITS, BITS, 3, 10, 1, false,
         "d=1800: band 3, P = W*600/60 = 10W; strict at E=40W"},
        {"t60_depth30_accept", "activation_1K", 1010, 1040, 1051, BITS, BITS, 3, 10, 1, true, ""},
        {"t60_depth40_reject", "activation_1K", 1010, 1050, 1090, BITS, BITS, 4, 0, 0, false,
         "d=2400: band 4, P = D = 40W; strict at E=80W"},
        {"t60_depth40_accept", "activation_1K", 1010, 1050, 1091, BITS, BITS, 4, 0, 0, true, ""},

        // ---- straddling the activation boundary ----
        {"straddle_999_1001_reject", "activation_1K", 999, 1001, 1006, BITS, BITS, 2, 5, 1, false,
         "fork pre-activation, tip post-activation: d=660; P = W*300/60 = 5W; E=7W not > 2W + 5W"},
        {"straddle_999_1001_accept", "activation_1K", 999, 1001, 1007, BITS, BITS, 2, 5, 1, true, ""},
        {"actfork_depth1_reject", "activation_1K", 1000, 1001, 1001, BITS, BITS, 1, 1, 2, false,
         "fork at the activation block itself: d=60, band 1"},
        {"actfork_depth1_accept", "activation_1K", 1000, 1001, 1002, BITS, BITS, 1, 1, 2, true, ""},

        // ---- mixed 300-tick segment ----
        {"mixed_band1", "mixed300", 101, 102, 103, BITS, BITS, 1, 1, 2, true,
         "d=300 < 600: band 1"},
        {"mixed_band2_reject", "mixed300", 101, 103, 104, BITS, BITS, 2, 1, 1, false,
         "d=600: band 2, P = W*300/300 = W; strict at E=3W"},
        {"mixed_band2_accept", "mixed300", 101, 103, 105, BITS, BITS, 2, 1, 1, true, ""},
        {"mixed_band3_reject", "mixed300", 101, 107, 109, BITS, BITS, 3, 2, 1, false,
         "d=1800: band 3, P = W*600/300 = 2W; strict at E=8W"},
        {"mixed_band3_accept", "mixed300", 101, 107, 110, BITS, BITS, 3, 2, 1, true, ""},
        {"mixed_band4_reject", "mixed300", 101, 109, 117, BITS, BITS, 4, 0, 0, false,
         "d=2400: band 4, P = D = 8W; strict at E=16W"},
        {"mixed_band4_accept", "mixed300", 101, 109, 118, BITS, BITS, 4, 0, 0, true, ""},
    };
}

std::vector<FinalizationVec> makeFinalizationVectors() {
    // All blocks unlisted in `received` are disk-loaded (receive time 0), i.e.
    // already aged once now >= finalizationDelay.
    return {
        // ---- legacy (600-tick) depth 10, all aged: candidate = tip - 10 ----
        {"fin_legacy_depth10_aged", "empty", 110, parking_ticks::NO_BLOCK,
         NOW, parking_ticks::DEFAULT_FINALIZATION_DELAY, {}, 100, true, 100,
         "candidate = tip - 10 = block 100; everything disk-loaded and aged"},

        // ---- walk back when the candidate has not aged ----
        {"fin_legacy_walkback", "empty", 110, parking_ticks::NO_BLOCK,
         NOW, parking_ticks::DEFAULT_FINALIZATION_DELAY, {{100, NOW}}, 100, true, 99,
         "block 100 received 'now' so not aged; walk back to block 99 (aged)"},

        // ---- inclusive age test at the exact boundary ----
        {"fin_legacy_age_exact", "empty", 110, parking_ticks::NO_BLOCK,
         107200, parking_ticks::DEFAULT_FINALIZATION_DELAY, {{100, 100000}}, 100, true, 100,
         "now == receiveTime + delay is aged (>= is inclusive)"},
        {"fin_legacy_age_one_short", "empty", 110, parking_ticks::NO_BLOCK,
         107199, parking_ticks::DEFAULT_FINALIZATION_DELAY, {{100, 100000}}, 100, true, 99,
         "one second short of the age gate walks back instead"},

        // ---- stop at the already-finalized block ----
        {"fin_legacy_already_finalized", "empty", 110, 100,
         NOW, parking_ticks::DEFAULT_FINALIZATION_DELAY, {}, 100, false,
         parking_ticks::NO_BLOCK,
         "candidate 100 is already finalized; the walk stops; blocks below are disk-loaded and aged, so walking past would have finalized 99"},

        // ---- nothing aged: no finalization ----
        {"fin_legacy_none_aged", "empty", 20, parking_ticks::NO_BLOCK,
         NOW, parking_ticks::DEFAULT_FINALIZATION_DELAY,
         {{0, NOW}, {1, NOW}, {2, NOW}, {3, NOW}, {4, NOW}, {5, NOW},
          {6, NOW}, {7, NOW}, {8, NOW}, {9, NOW}, {10, NOW}},
         10, false, parking_ticks::NO_BLOCK,
         "candidate 10 and every block below it received 'now'; walk terminates at genesis with nothing"},

        // ---- 60-tick: 100 blocks = 6,000 ticks ----
        {"fin_t60_depth100_aged", "activation_1K", 1150, parking_ticks::NO_BLOCK,
         NOW, parking_ticks::DEFAULT_FINALIZATION_DELAY, {}, 1050, true, 1050,
         "tip 1150: candidate = 100 one-minute blocks back = block 1050"},

        // ---- candidate landing exactly on the activation block ----
        {"fin_t60_straddle_activation", "activation_1K", 1100, parking_ticks::NO_BLOCK,
         NOW, parking_ticks::DEFAULT_FINALIZATION_DELAY, {}, 1000, true, 1000,
         "T(1100) - 6000 = 600,000 = T(1000): candidate is the activation block"},
        {"fin_t60_candidate_preactivation", "activation_1K", 1090, parking_ticks::NO_BLOCK,
         NOW, parking_ticks::DEFAULT_FINALIZATION_DELAY, {}, 999, true, 999,
         "T(1090) - 6000 = 599,400 = T(999): candidate sits below activation"},

        // ---- walkback crossing the activation boundary ----
        {"fin_t60_walkback_cross_activation", "activation_1K", 1100,
         parking_ticks::NO_BLOCK, NOW, parking_ticks::DEFAULT_FINALIZATION_DELAY,
         {{1000, NOW}}, 1000, true, 999,
         "candidate 1000 (activation block) not aged; walk back to pre-activation block 999"},

        // ---- mixed 300-tick segment ----
        {"fin_mixed_mid600", "mixed300", 101, parking_ticks::NO_BLOCK,
         NOW, parking_ticks::DEFAULT_FINALIZATION_DELAY, {}, 90, true, 90,
         "T(101)=60,300; block 91 is only 5,700 ticks deep, so candidate is block 90 (6,300 deep)"},
        {"fin_mixed_300region", "mixed300", 140, parking_ticks::NO_BLOCK,
         NOW, parking_ticks::DEFAULT_FINALIZATION_DELAY, {}, 120, true, 120,
         "20 blocks of 300 ticks = 6,000 ticks: candidate = block 120"},

        // ---- walkback to genesis ----
        {"fin_legacy_short_chain", "empty", 5, parking_ticks::NO_BLOCK,
         NOW, parking_ticks::DEFAULT_FINALIZATION_DELAY, {},
         parking_ticks::NO_BLOCK, false, parking_ticks::NO_BLOCK,
         "T(5) = 3,000 < 6,000: chain shallower than the depth gate has no candidate "
         "(legacy GetAncestor returns nullptr); nothing finalizes even though every "
         "block is disk-loaded and aged"},
    };
}

struct VerifyResult {
    size_t failures = 0;
};

void reportMismatch(VerifyResult &r, const char *name, const char *what,
                    const std::string &expected, const std::string &got) {
    std::fprintf(stderr, "FAIL %s %s: expected=%s got=%s\n", name, what,
                 expected.c_str(), got.c_str());
    ++r.failures;
}

// Run one parking vector against the reference evaluator; fills derived
// values.
struct ParkDerived {
    arith_uint256 Wdef, Wcomp;
    arith_uint256 forkChainWork, tipChainWork, competingChainWork;
    arith_uint256 D, penalty, requiredWork;
    uint64_t tickDepth = 0;
    uint64_t tipIntervalTime = 0;
    int band = 0;
    bool accept = false;
};

ParkDerived computePark(const BlockTicks &bt, const ParkVec &v) {
    ParkDerived d;
    d.Wdef = parking_ticks::GetBlockProof(v.defBits);
    d.Wcomp = parking_ticks::GetBlockProof(v.compBits);
    // Uniform nBits: chainwork at height h is W * h.
    d.forkChainWork = d.Wdef * uint32_t(v.fork);
    d.tipChainWork = d.Wdef * uint32_t(v.defTip);
    d.competingChainWork = d.Wcomp * uint32_t(v.compTip);
    d.D = d.tipChainWork - d.forkChainWork;
    d.tickDepth = bt.HeightToTick(v.defTip) - bt.HeightToTick(v.fork);
    d.tipIntervalTime = bt.GetBlockIntervalTime(v.defTip);
    d.band = parking_ticks::ParkingBand(d.tickDepth);
    d.requiredWork = parking_ticks::RequiredWorkToUnpark(
        d.tipChainWork, d.forkChainWork, d.Wdef, d.tipIntervalTime,
        d.tickDepth);
    d.penalty = d.requiredWork - d.tipChainWork;
    d.accept = parking_ticks::CanUnpark(d.competingChainWork, d.requiredWork);
    return d;
}

struct FinDerived {
    uint64_t candidate = 0;
    bool finalized = false;
    uint64_t finalizedBlock = parking_ticks::NO_BLOCK;
};

FinDerived computeFin(const BlockTicks &bt, const FinalizationVec &v) {
    std::vector<int64_t> rec(v.tip + 1, 0); // default: disk-loaded = aged
    for (const auto &[h, t] : v.received) {
        rec[h] = t;
    }
    FinDerived d;
    d.candidate = parking_ticks::FinalizationCandidate(
        bt, v.tip, parking_ticks::FINALIZATION_DEPTH_TICKS);
    uint64_t out = parking_ticks::NO_BLOCK;
    d.finalized = parking_ticks::FindBlockToFinalize(
        bt, v.tip, rec, v.now, v.finalizationDelay, v.alreadyFinalized, out);
    if (d.finalized) {
        d.finalizedBlock = out;
    }
    return d;
}

VerifyResult verifyAll(bool verbose) {
    VerifyResult r;
    const auto scheds = makeSchedules();
    const auto parkVecs = makeParkingVectors();
    const auto finVecs = makeFinalizationVectors();

    if (verbose) {
        std::cout << "parking vectors:\n";
    }
    for (const auto &v : parkVecs) {
        const auto &s = findSched(scheds, v.schedule);
        BlockTicks bt(s.entries);
        const ParkDerived d = computePark(bt, v);
        bool ok = true;

        if (d.band != v.expectedBand) {
            reportMismatch(r, v.name, "band", std::to_string(v.expectedBand),
                           std::to_string(d.band));
            ok = false;
        }
        const arith_uint256 Pexp =
            v.pDen == 0 ? d.D
                        : (d.Wdef * uint32_t(v.pNum)) /
                              arith_uint256(v.pDen);
        if (!(d.penalty == Pexp)) {
            reportMismatch(r, v.name, "penalty", Pexp.GetHex(),
                           d.penalty.GetHex());
            ok = false;
        }
        if (d.accept != v.accept) {
            reportMismatch(r, v.name, "accept", v.accept ? "true" : "false",
                           d.accept ? "true" : "false");
            ok = false;
        }
        if (verbose) {
            std::cout << (ok ? "PASS " : "FAIL ") << v.name << "\n";
        }
    }

    if (verbose) {
        std::cout << "finalization vectors:\n";
    }
    for (const auto &v : finVecs) {
        const auto &s = findSched(scheds, v.schedule);
        BlockTicks bt(s.entries);
        const FinDerived d = computeFin(bt, v);
        bool ok = true;

        if (d.candidate != v.expectedCandidate) {
            reportMismatch(r, v.name, "candidate",
                           std::to_string(v.expectedCandidate),
                           std::to_string(d.candidate));
            ok = false;
        }
        if (d.finalized != v.expectFinalized) {
            reportMismatch(r, v.name, "finalized",
                           v.expectFinalized ? "true" : "false",
                           d.finalized ? "true" : "false");
            ok = false;
        }
        if (d.finalized && d.finalizedBlock != v.expectedBlock) {
            reportMismatch(r, v.name, "finalizedBlock",
                           std::to_string(v.expectedBlock),
                           std::to_string(d.finalizedBlock));
            ok = false;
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

std::string u64s(uint64_t v) { return std::to_string(v); }

std::string bitsHex(uint32_t v) {
    char buf[16];
    std::snprintf(buf, sizeof(buf), "0x%08x", v);
    return buf;
}

json schedJson(const std::vector<IntervalChange> &s) {
    json arr = json::array();
    for (const auto &e : s) {
        arr.push_back({{"height", u64s(e.height)}, {"tau", u64s(e.tau)}});
    }
    return arr;
}

int runGenerator(const std::string &outPath) {
    const VerifyResult r = verifyAll(/*verbose=*/false);
    if (r.failures != 0) {
        std::cerr << "refusing to emit: " << r.failures
                  << " golden/identity vectors failed\n";
        return 1;
    }

    const auto scheds = makeSchedules();
    const auto parkVecs = makeParkingVectors();
    const auto finVecs = makeFinalizationVectors();

    json out;
    out["description"] =
        "Tick-scaled block-parking (automatic unparking) and finalization "
        "(rolling checkpoints) vectors, mirroring validation.cpp's "
        "FindMostWorkChain and FindBlockToFinalize structures. Parking: "
        "requiredWork = tipChainWork + penalty, accepted iff the competing "
        "tip's chainwork strictly exceeds requiredWork; penalty P = W/2 for "
        "tickDepth < 600, (W*300)/tau for 600 <= d < 1800, (W*600)/tau for "
        "1800 <= d < 2400, and D (tipChainWork - forkChainWork) for d >= 2400, "
        "with W = GetBlockProof(tip) and tau = GetBlockIntervalTime(tip). "
        "Finalization: candidate is the shallowest block at >= 6,000 ticks "
        "burial; the walk finalizes the candidate if now >= receiveTime + "
        "delay (inclusive) else walks back one block at a time, stopping at "
        "the already-finalized block; receiveTime 0 means disk-loaded = aged. "
        "The finalization check runs only when a new block connects (the `tip` "
        "field); the node startup grace period is a caller precondition, not "
        "a vector. Reject/accept pairs sit exactly on the strict boundary. "
        "penaltyNum/penaltyDen express P as W*num/den; 0/0 means P = D. "
        "Chainwork uses arith_uint256; hex fields are 64-char big-endian.";
    out["constants"] = {
        {"BASE_BLOCK_INTERVAL_TIME", u64s(BASE_BLOCK_INTERVAL_TIME)},
        {"BAND2_EDGE", "600"},
        {"BAND3_EDGE", "1800"},
        {"BAND4_EDGE", "2400"},
        {"FINALIZATION_DEPTH_TICKS",
         u64s(parking_ticks::FINALIZATION_DEPTH_TICKS)},
        {"DEFAULT_FINALIZATION_DELAY",
         std::to_string(parking_ticks::DEFAULT_FINALIZATION_DELAY)},
        {"nBits", bitsHex(BITS)},
    };

    json schedArr = json::array();
    for (const auto &s : scheds) {
        schedArr.push_back({{"name", s.name}, {"schedule", schedJson(s.entries)}});
    }
    out["schedules"] = schedArr;

    json parkArr = json::array();
    for (const auto &v : parkVecs) {
        const auto &s = findSched(scheds, v.schedule);
        BlockTicks bt(s.entries);
        const ParkDerived d = computePark(bt, v);

        parkArr.push_back({
            {"name", v.name},
            {"schedule", v.schedule},
            {"fork", u64s(v.fork)},
            {"defenderTip", u64s(v.defTip)},
            {"competitorTip", u64s(v.compTip)},
            {"defenderNBits", bitsHex(v.defBits)},
            {"competitorNBits", bitsHex(v.compBits)},
            {"tickDepth", u64s(d.tickDepth)},
            {"tipIntervalTime", u64s(d.tipIntervalTime)},
            {"tipChainWork", d.tipChainWork.GetHex()},
            {"forkChainWork", d.forkChainWork.GetHex()},
            {"competingChainWork", d.competingChainWork.GetHex()},
            {"penalty", d.penalty.GetHex()},
            {"requiredWork", d.requiredWork.GetHex()},
            {"band", d.band},
            {"penaltyNum", u64s(v.pNum)},
            {"penaltyDen", u64s(v.pDen)},
            {"accept", d.accept},
            {"note", v.note},
        });
    }
    out["parking"] = parkArr;

    json finArr = json::array();
    for (const auto &v : finVecs) {
        const auto &s = findSched(scheds, v.schedule);
        BlockTicks bt(s.entries);
        const FinDerived d = computeFin(bt, v);

        json rec = json::array();
        for (const auto &[h, t] : v.received) {
            rec.push_back({{"height", u64s(h)}, {"receiveTime", t}});
        }

        finArr.push_back({
            {"name", v.name},
            {"schedule", v.schedule},
            {"tip", u64s(v.tip)},
            {"alreadyFinalized",
             v.alreadyFinalized == parking_ticks::NO_BLOCK
                 ? json("none")
                 : json(u64s(v.alreadyFinalized))},
            {"now", v.now},
            {"finalizationDelay", v.finalizationDelay},
            {"received", rec},
            {"candidate", d.candidate == parking_ticks::NO_BLOCK
                              ? json("none") : json(u64s(d.candidate))},
            {"finalizedBlock",
             d.finalized ? json(u64s(d.finalizedBlock)) : json("none")},
            {"note", v.note},
        });
    }
    out["finalization"] = finArr;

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
    CLI::App app{"Parking + finalization self-test / vector generator"};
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
