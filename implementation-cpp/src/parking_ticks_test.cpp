// implementation-cpp/src/parking_ticks_test.cpp
//
// Tick-scaled parking penalty self-test and JSON vector generator.
//
// Verifies parking_ticks.h against hand-derived golden pins and emits JSON.
// Scenarios use a single compact target for every block, so each block's work
// W is constant and chainwork at height h is W * h; expectations are expressed
// as rational multiples of W. The pins are: the band, the penalty (W*num/den,
// or defenderWork for band 4), and the accept/reject boolean derived from the
// strict > comparison against requiredWork. Concrete hex values are emitted
// for cross-implementation comparison.
//
// Strict inequality and band boundaries are pinned by reject/accept pairs
// sitting exactly on competingChainWork == requiredWork. The "band 1
// unreachable pre-activation" property is pinned by the legacy depth-1 vector
// landing in band 2.

#include "parking_ticks.h"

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

struct NamedSchedule {
    const char *name;
    std::vector<IntervalChange> entries;
};

// Mainnet pow limit compact target; any valid target works, this keeps block
// work uniform so expectations are whole multiples of W.
constexpr uint32_t BITS = 0x1d00ffffu;

std::vector<NamedSchedule> makeSchedules() {
    return {
        {"empty", {}},
        {"activation_1K", {{1000, 60}}},
        {"mixed300", {{100, 300}}},
    };
}

std::vector<ParkVec> makeVectors() {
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

struct VerifyResult {
    size_t failures = 0;
};

void reportMismatch(VerifyResult &r, const char *name, const char *what,
                    const std::string &expected, const std::string &got) {
    std::fprintf(stderr, "FAIL %s %s: expected=%s got=%s\n", name, what,
                 expected.c_str(), got.c_str());
    ++r.failures;
}

// Run one vector against the shared evaluator; fills the derived quantities.
struct Derived {
    arith_uint256 Wdef, Wcomp;
    arith_uint256 forkChainWork, tipChainWork, competingChainWork;
    arith_uint256 D, penalty, requiredWork;
    uint64_t tickDepth = 0;
    uint64_t tipIntervalTime = 0;
    int band = 0;
    bool accept = false;
};

Derived compute(const BlockTicks &bt, const ParkVec &v) {
    Derived d;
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

VerifyResult verifyAll(bool verbose) {
    VerifyResult r;
    const auto scheds = makeSchedules();
    const auto vecs = makeVectors();

    auto findSched = [&](const char *name) -> const NamedSchedule & {
        for (const auto &s : scheds) {
            if (std::strcmp(s.name, name) == 0) {
                return s;
            }
        }
        std::fprintf(stderr, "unknown schedule: %s\n", name);
        std::abort();
    };

    if (verbose) {
        std::cout << "parking vectors:\n";
    }

    for (const auto &v : vecs) {
        const auto &s = findSched(v.schedule);
        BlockTicks bt(s.entries);
        const Derived d = compute(bt, v);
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
    const auto vecs = makeVectors();

    json out;
    out["description"] =
        "Tick-scaled block-parking (automatic unparking) vectors. Mirrors "
        "validation.cpp's FindMostWorkChain structure: requiredWork = "
        "tipChainWork + penalty, and the competing tip is accepted iff its "
        "chainwork strictly exceeds requiredWork. Penalty P = W/2 for "
        "tickDepth < 600, (W*300)/tau for 600 <= d < 1800, (W*600)/tau for "
        "1800 <= d < 2400, and D (tipChainWork - forkChainWork) for d >= 2400, "
        "where W = GetBlockProof(tip) and tau = GetBlockIntervalTime(tip). "
        "Reject/accept pairs sit exactly on competingChainWork == requiredWork "
        "to pin the strict >. penaltyNum/penaltyDen express P as W*num/den "
        "(hand-derived pins); 0/0 means P = D. Band 1 is unreachable "
        "pre-activation because one 600-tick block is already d=600. Chainwork "
        "uses arith_uint256; hex fields are 64-char big-endian.";
    out["constants"] = {
        {"BASE_BLOCK_INTERVAL_TIME", u64s(BASE_BLOCK_INTERVAL_TIME)},
        {"BAND2_EDGE", "600"},
        {"BAND3_EDGE", "1800"},
        {"BAND4_EDGE", "2400"},
        {"nBits", bitsHex(BITS)},
    };

    json schedArr = json::array();
    for (const auto &s : scheds) {
        schedArr.push_back({{"name", s.name}, {"schedule", schedJson(s.entries)}});
    }
    out["schedules"] = schedArr;

    json vecArr = json::array();
    for (const auto &v : vecs) {
        const auto &s = *[&] {
            for (const auto &x : scheds) {
                if (std::strcmp(x.name, v.schedule) == 0) {
                    return &x;
                }
            }
            std::abort();
        }();
        BlockTicks bt(s.entries);
        const Derived d = compute(bt, v);

        vecArr.push_back({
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

int main(int argc, char **argv) {
    CLI::App app{"Parking penalty self-test / vector generator"};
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
