// implementation-cpp/src/parking_finalization_ticks_test.cpp
//
// Tick-scaled parking penalty and finalization self-test and JSON vector
// generator.
//
// Verifies parking_finalization_ticks.h against hand-derived golden pins and
// emits JSON. Parking vectors carry the rule's own inputs directly: the fork's
// chainwork (which cancels in the comparison and is varied only to prove that),
// the defender's span work D, the competitor's span work E, and a height pair
// that derives the tick depth d through a schedule. Blocks' work is therefore
// never computed, and the test does not depend on GetBlockProof or on any
// nBits value.
//
// The pins are the clamped ramp argument clamp(d, 600, 2400), the penalty as an
// exact rational of D (P = D * pNum / pDen, floored once after the multiply),
// the competitor's span work relative to the threshold (relSlack = E - (D + P)),
// and the accept/reject boolean. Expected penalties are computed as
// (D * pNum) / pDen in integer arithmetic, which is the same rational as
// floor(D * rampTicks^2 / 5,760,000), so the pins are hand-checkable and
// schedule-independent while the emitted hex is what a cross-implementation
// check consumes.
//
// Most vectors sit exactly on the threshold: relSlack = 0 rejects (pinning the
// strict >), relSlack = 1 accepts. Two deliberately do not: the reachable-drift
// vector is rejected while comfortably below the threshold, and its relSlack
// pins the margin, so the check that keeps vectors from drifting away from the
// boundary does not also swallow the vectors that are meant to sit away from it.
//
// Vector spans are denominated in units of U = 5,760,000, the ramp
// denominator, so that D = k * U makes every ramp fraction integral: the pins
// then read P = k * rampTicks^2 exactly, with no flooring to reason about, and
// the boundary pair E = D + P (reject) / E = D + P + 1 (accept) sits exactly on
// competingChainWork == requiredWork for every anchor including the sub-block
// ones. Vectors with D far from a multiple of U are included on purpose, to pin
// the single floor after the multiply; one vector pushes D past 64 bits to
// exercise the 256-bit path.
//
// Note that the ramp's interior fractions (121/1600 at d = 660, 9/100 at
// d = 720, 9/64 at d = 900) only apply between the knees: every d below 600
// ticks is clamped to the flat floor of 1/16, including very shallow
// divergences, so a two-block competitor against a three-block defender faces
// the floor and not the parabola.
//
// Families:
//
//   - 600-tick legacy equivalence: at a uniform 600-tick cadence the ramp
//     reproduces the legacy amounts at depths 2 and 4+ (half a block, then
//     2x-since-fork) and is deliberately stronger at depth 3, where the legacy
//     one-block tier also sat flush on a whole-block boundary.
//   - 60-tick steady state: the same anchors one tick per block, including the
//     shallowest depth the parking trigger reaches.
//   - Same block count, heavier competitor: the comparison reduces to per-block
//     work, so the threshold is w_c / w_d > 1 + r(d) independent of the block
//     count. The pair at the shallowest parked depth is the exact floor, 17/16.
//   - Shorter but heavier competitor: with the competitor k blocks shorter the
//     threshold is (n / (n - k)) * (1 + r(d)), which is what makes a shorter
//     chain's per-block work requirement so much higher, and what makes the
//     cheapest such shape a defender at the top of the floor band.
//   - Knee probes on a one-tick schedule: d = 599/600/601 and 2399/2400/2401
//     pin both knees from either side.
//   - Fork-base and scale invariance, and a wide-value case.
//
// The property block re-derives the identities the documents lean on, stated as
// arithmetic on D alone: the floor equals floor(D / 16), the cap equals D, the
// ramp is monotone and never exceeds D, and the first depth at which a one-block
// lead stops sufficing is the 12th 60-tick block. Two of them are invariance
// checks rather than arithmetic: the fork's chainwork must not affect either the
// penalty or the verdict, and scaling both span works must not change the
// verdict away from the boundary.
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

// One unit of span work. Chosen equal to PARKING_RAMP_DENOMINATOR so that a
// span of k units has penalty exactly k * rampTicks^2, making every pin an
// integer. Nothing in the rule depends on this choice.
constexpr uint64_t U = 5'760'000;

// A `now` comfortably past the 120-minute delay for "everything aged" cases.
constexpr int64_t NOW = 1'000'000;

// 64 hex characters, no "0x" prefix. A chainwork base that cancels in the
// comparison; varied to prove it does.
constexpr const char *BASE_ZERO =
    "0000000000000000000000000000000000000000000000000000000000000000";
constexpr const char *BASE_HUGE =
    "0100000000000000000000000000000000000000000000000000000000000000";
constexpr const char *BASE_HUGE_ODD =
    "0100000000000000000000000000000000000000000000000000000000000001";

struct ParkVec {
    const char *name;
    const char *schedule;
    uint64_t fork;
    uint64_t defTip;
    uint64_t compTip;        // annotation: blocks in the competitor's span
    const char *forkWorkHex; // base chainwork at the fork (cancels)
    uint64_t d;              // defender's span work
    uint64_t e;              // competitor's span work
    uint32_t rampTicks;      // hand-derived clamp(d, PARKING_FLOOR, LOCK_IN)
    uint64_t pNum;           // P = d * pNum / pDen, exact and floored
    uint64_t pDen;
    int64_t relSlack;        // pinned E - (d + P); 0 rejects, 1 accepts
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

std::vector<NamedSchedule> makeSchedules() {
    return {
        {"empty", {}},
        {"activation_1K", {{1000, 60}}},
        {"mixed300", {{100, 300}}},
        {"fine1", {{1000, 1}}},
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

arith_uint256 parseWork(const char *hex) {
    arith_uint256 w;
    w.SetHex(hex);
    return w;
}

// P = D * clamp(d,600,2400)^2 / 5,760,000, hand-reduced to pNum/pDen. With
// D = k * U the penalty is exactly k * rampTicks^2, which is what the notes
// below quote; the pins are written as literals so they cannot follow the code.
std::vector<ParkVec> makeParkingVectors() {
    return {
        // ---- 600-tick schedule, legacy equivalence (fork 1000) ----
        // Legacy amounts are quoted in units of one 600-tick block's work,
        // which is U here. The old rule was half a block at depths 1-2, one
        // block at depth 3, and twice the defending span from depth 4 on.
        {"legacy_depth1_reject", "empty", 1000, 1001, 1001, BASE_ZERO,
         U, 6'120'000, 600, 1, 16, 0, false,
         "d=600: P = D/16 = U/16. The legacy depth-1 tier was half a block; the "
         "ramp deliberately differs, and depth 1 is never parked anyway (the "
         "trigger is block-count, depth >= 2), so this tier exists only so the "
         "ramp is defined and continuous at its own knee"},
        {"legacy_depth1_accept", "empty", 1000, 1001, 1002, BASE_ZERO,
         U, 6'120'001, 600, 1, 16, 1, true, "one unit above the threshold"},
        {"legacy_depth2_reject", "empty", 1000, 1002, 1002, BASE_ZERO,
         2 * U, 14'400'000, 1200, 1, 4, 0, false,
         "d=1200: P = D/4 = U/2, reproducing the legacy depth-2 half-block "
         "exactly; E == D + P stays parked"},
        {"legacy_depth2_accept", "empty", 1000, 1002, 1003, BASE_ZERO,
         2 * U, 14'400'001, 1200, 1, 4, 1, true, "one unit above the threshold"},
        {"legacy_depth3_reject", "empty", 1000, 1003, 1003, BASE_ZERO,
         3 * U, 27'000'000, 1800, 9, 16, 0, false,
         "d=1800: P = 9D/16 = 1.6875 U. The legacy tier was one whole block, so "
         "the ramp is stronger here, and 1.6875 U clears the whole-block "
         "boundary that difficulty drift used to decide at this depth"},
        {"legacy_depth3_accept", "empty", 1000, 1003, 1004, BASE_ZERO,
         3 * U, 27'000'001, 1800, 9, 16, 1, true, "one unit above the threshold"},
        {"legacy_depth4_reject", "empty", 1000, 1004, 1004, BASE_ZERO,
         4 * U, 46'080'000, 2400, 1, 1, 0, false,
         "d=2400: P = D, the 2x rule; E == 2D stays parked"},
        {"legacy_depth4_accept", "empty", 1000, 1004, 1005, BASE_ZERO,
         4 * U, 46'080'001, 2400, 1, 1, 1, true, "one unit above the threshold"},

        // ---- 60-tick steady state (activation at 1000, fork 1010) ----
        // Same block counts on both sides, so the threshold is a per-block work
        // ratio of 1 + r(d).
        {"t60_depth2_floor_reject", "activation_1K", 1010, 1012, 1012,
         BASE_ZERO, 2 * U, 12'240'000, 600, 1, 16, 0, false,
         "d=120, the shallowest depth the trigger parks: clamped, so P = D/16 = "
         "U/8. A tip pinned at the future-time limit carries ~2.9% less "
         "difficulty per block than baseline and can only walk its clock back "
         "~5 minutes per block, so the widest durable gap two tips can hold is "
         "~3%, below this 6.25% floor: the depth-2 tie stays settled by work"},
        {"t60_depth2_floor_accept", "activation_1K", 1010, 1012, 1013,
         BASE_ZERO, 2 * U, 12'240'001, 600, 1, 16, 1, true,
         "one unit above the threshold: +6.25% per block clears it"},
        {"t60_depth12_reject", "activation_1K", 1010, 1022, 1022, BASE_ZERO,
         12 * U, 75'340'800, 720, 9, 100, 0, false,
         "d=720: P = 9D/100 = 6.22 U. This is the first depth at which a "
         "one-block lead stops sufficing, because r(d) = 0.09 has grown past "
         "1/12"},
        {"t60_depth12_accept", "activation_1K", 1010, 1022, 1023, BASE_ZERO,
         12 * U, 75'340'801, 720, 9, 100, 1, true, "one unit above the threshold"},
        {"t60_quarter1200_reject", "activation_1K", 1010, 1030, 1030,
         BASE_ZERO, 20 * U, 144'000'000, 1200, 1, 4, 0, false,
         "d=1200: P = D/4 = 5U"},
        {"t60_quarter1200_accept", "activation_1K", 1010, 1030, 1031,
         BASE_ZERO, 20 * U, 144'000'001, 1200, 1, 4, 1, true,
         "one unit above the threshold"},
        {"t60_depth30_reject", "activation_1K", 1010, 1040, 1040, BASE_ZERO,
         30 * U, 270'000'000, 1800, 9, 16, 0, false,
         "d=1800: P = 9D/16 = 97,200,000, so the threshold is 270,000,000"},
        {"t60_depth30_accept", "activation_1K", 1010, 1040, 1041, BASE_ZERO,
         30 * U, 270'000'001, 1800, 9, 16, 1, true, "one unit above the threshold"},
        {"t60_cap2400_reject", "activation_1K", 1010, 1050, 1050, BASE_ZERO,
         40 * U, 460'800'000, 2400, 1, 1, 0, false, "d=2400: P = D = 40U"},
        {"t60_cap2400_accept", "activation_1K", 1010, 1050, 1051, BASE_ZERO,
         40 * U, 460'800'001, 2400, 1, 1, 1, true, "one unit above the threshold"},

        // ---- same block count, heavier competitor ----
        {"same_count_3pct_rejected", "activation_1K", 1010, 1012, 1012,
         BASE_ZERO, 2 * U, 11'865'600, 600, 1, 16, -374'400, false,
         "E/D = 1.03 per block, the widest durable differential two tips can "
         "hold on timestamps alone, against a 1.0625 requirement: rejected, and "
         "rejected at every depth, because r(d) only grows from here. The slack "
         "pin is E - (D + P) = -374,400, i.e. 3.25% of D short of the threshold"},
        {"same_count_floor_reject", "activation_1K", 1010, 1012, 1012,
         BASE_ZERO, 2 * U, 12'240'000, 600, 1, 16, 0, false,
         "the exact threshold at the shallowest parked depth: +6.25% per block, "
         "i.e. 17/16, and no more is needed because both spans hold two blocks"},
        {"same_count_floor_accept", "activation_1K", 1010, 1012, 1013,
         BASE_ZERO, 2 * U, 12'240'001, 600, 1, 16, 1, true,
         "one unit above the threshold"},

        // ---- shorter but heavier competitor ----
        {"short_span2_of_depth3_reject", "activation_1K", 1010, 1013, 1012,
         BASE_ZERO, 3 * U, 18'360'000, 600, 1, 16, 0, false,
         "defender at depth 3, competitor holds 2 blocks. d = 180 is inside the "
         "flat floor band, so the requirement is (3/2) * 17/16 = 51/32, i.e. "
         "each competitor block must average ~59.4% more work than the "
         "defender's. Deeper shorter-chain shapes are cheaper, see below"},
        {"short_span2_of_depth3_accept", "activation_1K", 1010, 1013, 1013,
         BASE_ZERO, 3 * U, 18'360'001, 600, 1, 16, 1, true,
         "one unit above the threshold"},
        {"short_span9_of_depth10_reject", "activation_1K", 1010, 1020, 1019,
         BASE_ZERO, 10 * U, 61'200'000, 600, 1, 16, 0, false,
         "the cheapest shorter-chain shape: defender at depth 10 against a "
         "9-block competitor needs E > 1.0625 D, i.e. (10/9) * 17/16 = 1.1806, "
         "or ~18.1% more work per competitor block"},
        {"short_span9_of_depth10_accept", "activation_1K", 1010, 1020, 1020,
         BASE_ZERO, 10 * U, 61'200'001, 600, 1, 16, 1, true,
         "one unit above the threshold"},

        // ---- knee probes (one-tick schedule, so d is exact) ----
        {"knee_599_reject", "fine1", 1000, 1599, 1599, BASE_ZERO,
         U, 6'120'000, 600, 1, 16, 0, false,
         "one tick below the floor: clamped to 600, P = D/16 = U/16"},
        {"knee_600_reject", "fine1", 1000, 1600, 1600, BASE_ZERO,
         U, 6'120'000, 600, 1, 16, 0, false,
         "at the floor: same value as 599, so the clamp is continuous"},
        {"knee_601_reject", "fine1", 1000, 1601, 1601, BASE_ZERO,
         U, 6'121'201, 601, 361201, 5760000, 0, false,
         "one tick above the floor: unclamped, P = D * 601^2/5,760,000, "
         "strictly greater than D/16"},
        {"knee_2399_reject", "fine1", 1000, 3399, 3399, BASE_ZERO,
         U, 11'515'201, 2399, 5755201, 5760000, 0, false,
         "one tick below the cap: P = D * 2399^2/5,760,000, strictly less "
         "than D"},
        {"knee_2400_reject", "fine1", 1000, 3400, 3400, BASE_ZERO,
         U, 11'520'000, 2400, 1, 1, 0, false, "at the cap: P = D"},
        {"knee_2401_reject", "fine1", 1000, 3401, 3401, BASE_ZERO,
         U, 11'520'000, 2400, 1, 1, 0, false,
         "one tick past the cap: clamped, so P is still D and not the "
         "extrapolated D * 2401^2/5,760,000"},

        // ---- wide values and awkward spans ----
        {"wide_span_reject", "activation_1K", 1010, 1012, 1012, BASE_ZERO,
         16'000'000'000'000'000'000ull, 17'000'000'000'000'000'000ull,
         600, 1, 16, 0, false,
         "D = 1.6e19: the intermediate D * 600^2 is around 2^82, well past 64 "
         "bits, and the penalty is still exactly D/16"},
        {"wide_span_accept", "activation_1K", 1010, 1012, 1013, BASE_ZERO,
         16'000'000'000'000'000'000ull, 17'000'000'000'000'000'001ull,
         600, 1, 16, 1, true, "one unit above the threshold"},
        {"odd_span_ramp_reject", "fine1", 1000, 1700, 1700, BASE_ZERO,
         8'590'065'666ull, 9'320'817'779ull, 700, 49, 576, 0, false,
         "D not a multiple of the denominator and d off the anchors: "
         "P = floor(D * 49/576) = 730,752,113, which pins the single floor "
         "after the multiply"},
        {"odd_span_ramp_accept", "fine1", 1000, 1700, 1701, BASE_ZERO,
         8'590'065'666ull, 9'320'817'780ull, 700, 49, 576, 1, true,
         "one unit above the threshold"},

        // ---- the fork's chainwork cancels ----
        {"base_huge_reject", "activation_1K", 1010, 1012, 1012, BASE_HUGE,
         2 * U, 12'240'000, 600, 1, 16, 0, false,
         "same spans and depth as t60_depth2_floor_reject with a huge base: "
         "same penalty, same verdict"},
        {"base_huge_odd_reject", "activation_1K", 1010, 1012, 1012,
         BASE_HUGE_ODD, 2 * U, 12'240'000, 600, 1, 16, 0, false,
         "and with the base's low bit set, so the subtraction cannot be "
         "truncating anywhere"},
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
         NOW, parking_ticks::DEFAULT_FINALIZATION_DELAY, {{100, NOW}}, 100,
         true, 99,
         "block 100 received 'now' so not aged; walk back to block 99 (aged)"},

        // ---- inclusive age test at the exact boundary ----
        {"fin_legacy_age_exact", "empty", 110, parking_ticks::NO_BLOCK,
         107200, parking_ticks::DEFAULT_FINALIZATION_DELAY, {{100, 100000}},
         100, true, 100,
         "now == receiveTime + delay is aged (>= is inclusive)"},
        {"fin_legacy_age_one_short", "empty", 110, parking_ticks::NO_BLOCK,
         107199, parking_ticks::DEFAULT_FINALIZATION_DELAY, {{100, 100000}},
         100, true, 99, "one second short of the age gate walks back instead"},

        // ---- stop at the already-finalized block ----
        {"fin_legacy_already_finalized", "empty", 110, 100,
         NOW, parking_ticks::DEFAULT_FINALIZATION_DELAY, {}, 100, false,
         parking_ticks::NO_BLOCK,
         "candidate 100 is already finalized; the walk stops; blocks below are "
         "disk-loaded and aged, so walking past would have finalized 99"},

        // ---- nothing aged: no finalization ----
        {"fin_legacy_none_aged", "empty", 20, parking_ticks::NO_BLOCK,
         NOW, parking_ticks::DEFAULT_FINALIZATION_DELAY,
         {{0, NOW}, {1, NOW}, {2, NOW}, {3, NOW}, {4, NOW}, {5, NOW},
          {6, NOW}, {7, NOW}, {8, NOW}, {9, NOW}, {10, NOW}},
         10, false, parking_ticks::NO_BLOCK,
         "candidate 10 and every block below it received 'now'; walk terminates "
         "at genesis with nothing"},

        // ---- 60-tick: 100 blocks = 6,000 ticks ----
        {"fin_t60_depth100_aged", "activation_1K", 1150,
         parking_ticks::NO_BLOCK, NOW,
         parking_ticks::DEFAULT_FINALIZATION_DELAY, {}, 1050, true, 1050,
         "tip 1150: candidate = 100 one-minute blocks back = block 1050"},

        // ---- candidate landing exactly on the activation block ----
        {"fin_t60_straddle_activation", "activation_1K", 1100,
         parking_ticks::NO_BLOCK, NOW,
         parking_ticks::DEFAULT_FINALIZATION_DELAY, {}, 1000, true, 1000,
         "T(1100) - 6000 = 600,000 = T(1000): candidate is the activation "
         "block"},
        {"fin_t60_candidate_preactivation", "activation_1K", 1090,
         parking_ticks::NO_BLOCK, NOW,
         parking_ticks::DEFAULT_FINALIZATION_DELAY, {}, 999, true, 999,
         "T(1090) - 6000 = 599,400 = T(999): candidate sits below activation"},

        // ---- walkback crossing the activation boundary ----
        {"fin_t60_walkback_cross_activation", "activation_1K", 1100,
         parking_ticks::NO_BLOCK, NOW,
         parking_ticks::DEFAULT_FINALIZATION_DELAY, {{1000, NOW}}, 1000,
         true, 999,
         "candidate 1000 (activation block) not aged; walk back to "
         "pre-activation block 999"},

        // ---- mixed 300-tick segment ----
        {"fin_mixed_mid600", "mixed300", 101, parking_ticks::NO_BLOCK,
         NOW, parking_ticks::DEFAULT_FINALIZATION_DELAY, {}, 90, true, 90,
         "T(101)=60,300; block 91 is only 5,700 ticks deep, so candidate is "
         "block 90 (6,300 deep)"},
        {"fin_mixed_300region", "mixed300", 140, parking_ticks::NO_BLOCK,
         NOW, parking_ticks::DEFAULT_FINALIZATION_DELAY, {}, 120, true, 120,
         "20 blocks of 300 ticks = 6,000 ticks: candidate = block 120"},

        // ---- walkback to genesis ----
        {"fin_legacy_short_chain", "empty", 5, parking_ticks::NO_BLOCK,
         NOW, parking_ticks::DEFAULT_FINALIZATION_DELAY, {},
         parking_ticks::NO_BLOCK, false, parking_ticks::NO_BLOCK,
         "T(5) = 3,000 < 6,000: chain shallower than the depth gate has no "
         "candidate (legacy GetAncestor returns nullptr); nothing finalizes "
         "even though every block is disk-loaded and aged"},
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

void expectTrue(VerifyResult &r, const char *name, const char *what,
                bool cond) {
    if (!cond) {
        std::fprintf(stderr, "FAIL %s %s\n", name, what);
        ++r.failures;
    }
}

// Run one parking vector against the reference evaluator; fills derived
// values.
struct ParkDerived {
    arith_uint256 forkChainWork, tipChainWork, competingChainWork;
    arith_uint256 D, E, penalty, requiredWork;
    uint64_t tickDepth = 0;
    uint32_t rampTicks = 0;
    bool accept = false;
};

ParkDerived computePark(const BlockTicks &bt, const ParkVec &v) {
    ParkDerived d;
    d.forkChainWork = parseWork(v.forkWorkHex);
    d.D = arith_uint256(v.d);
    d.E = arith_uint256(v.e);
    // The fork's chainwork cancels, but the evaluator takes absolute totals,
    // so it is carried explicitly rather than assumed zero.
    d.tipChainWork = d.forkChainWork + d.D;
    d.competingChainWork = d.forkChainWork + d.E;
    d.tickDepth = bt.HeightToTick(v.defTip) - bt.HeightToTick(v.fork);
    d.rampTicks = parking_ticks::ParkingRampTicks(d.tickDepth);
    d.penalty = parking_ticks::ParkingPenalty(d.tipChainWork, d.forkChainWork,
                                              d.tickDepth);
    d.requiredWork = parking_ticks::RequiredWorkToUnpark(
        d.tipChainWork, d.forkChainWork, d.tickDepth);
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

// Structural identities the documents depend on, re-derived here so a formula
// change cannot silently invalidate the prose. All of them are stated as
// arithmetic on D alone: the rule is scale-free in the span work, so no
// per-block work is needed to state any of them.
void verifyProperties(VerifyResult &r) {
    const arith_uint256 den(uint64_t(parking_ticks::PARKING_RAMP_DENOMINATOR));
    const arith_uint256 sixteen(uint64_t(16));
    const uint32_t floorSq = uint32_t(parking_ticks::PARKING_FLOOR_TICKS *
                                      parking_ticks::PARKING_FLOOR_TICKS);
    const uint32_t capSq = uint32_t(parking_ticks::PARKING_LOCK_IN_TICKS *
                                    parking_ticks::PARKING_LOCK_IN_TICKS);

    // The clamped form and the piecewise form are the same rule: below the
    // floor the numerator is exactly 1/16, so the clamped expression floors to
    // floor(D / 16). The last two spans are chosen odd and huge.
    for (uint64_t dSpan : {1ull, 2ull, 7ull, 12345ull, 8'590'065'666ull,
                           16'000'000'000'000'000'000ull}) {
        const arith_uint256 D = arith_uint256(dSpan) * uint64_t(U);
        expectTrue(r, "prop_floor_is_one_sixteenth",
                   "floor(D * 600^2 / 5,760,000) == floor(D / 16)",
                   (D * floorSq) / den == D / sixteen);
    }
    // At and above the cap the same expression is exactly D.
    for (uint64_t dSpan : {1ull, 7ull, 41ull, 999ull,
                           16'000'000'000'000'000'000ull}) {
        const arith_uint256 D = arith_uint256(dSpan) * uint64_t(U);
        expectTrue(r, "prop_cap_is_D",
                   "floor(D * 2400^2 / 5,760,000) == D",
                   (D * capSq) / den == D);
    }

    // The clamp edges themselves: flat below 600, exact in between, flat again
    // above 2400, and total.
    expectTrue(r, "prop_clamp_below_floor",
               "ParkingRampTicks returns 600 for d in [0, 599]",
               parking_ticks::ParkingRampTicks(0) == 600 &&
                   parking_ticks::ParkingRampTicks(599) == 600);
    expectTrue(r, "prop_clamp_continuous_at_floor",
               "ParkingRampTicks(600) == 600 and ParkingRampTicks(601) == 601",
               parking_ticks::ParkingRampTicks(600) == 600 &&
                   parking_ticks::ParkingRampTicks(601) == 601);
    expectTrue(r, "prop_clamp_continuous_at_cap",
               "ParkingRampTicks(2400) == ParkingRampTicks(2401) == 2400",
               parking_ticks::ParkingRampTicks(2400) == 2400 &&
                   parking_ticks::ParkingRampTicks(2401) == 2400);
    expectTrue(r, "prop_clamp_saturates",
               "ParkingRampTicks(UINT64_MAX) == 2400",
               parking_ticks::ParkingRampTicks(UINT64_MAX) == 2400);

    // Monotone in depth and never more than D, swept tick by tick.
    const arith_uint256 D = arith_uint256(U);
    arith_uint256 prevPenalty;
    arith_uint256 penaltyAt660, penaltyAt720;
    bool monotone = true;
    bool bounded = true;
    for (uint64_t d = 1; d <= 2500; ++d) {
        const arith_uint256 p =
            parking_ticks::ParkingPenalty(D, arith_uint256{}, d);
        if (d > 1 && p < prevPenalty) {
            monotone = false;
        }
        if (p > D) {
            bounded = false;
        }
        prevPenalty = p;
        if (d == 660) {
            penaltyAt660 = p;
        }
        if (d == 720) {
            penaltyAt720 = p;
        }
    }
    expectTrue(r, "prop_monotone_in_depth",
               "penalty is non-decreasing in depth", monotone);
    expectTrue(r, "prop_penalty_never_exceeds_D",
               "penalty <= D for every depth", bounded);

    // The first depth at which a one-block lead stops sufficing, stated without
    // any per-block work: a competitor one block longer wins iff r(d) < 1 / n,
    // which fails first at n = 12.
    for (uint64_t n : {11ull, 12ull}) {
        const arith_uint256 span = arith_uint256(U) * uint32_t(n);
        const arith_uint256 oneMore = arith_uint256(U) * uint32_t(n + 1);
        const arith_uint256 p =
            parking_ticks::ParkingPenalty(span, arith_uint256{}, 60 * n);
        const bool wins = parking_ticks::CanUnpark(oneMore, span + p);
        expectTrue(r, "prop_first_whole_block_crossing",
                   "a one-block lead wins at n = 11 and loses at n = 12",
                   wins == (n == 11));
    }
    expectTrue(r, "prop_ramp_at_660_and_720",
               "r(660) = 121/1600 and r(720) = 9/100",
               penaltyAt660 * uint64_t(1600) == D * uint64_t(121) &&
                   penaltyAt720 * uint64_t(100) == D * uint64_t(9));

    // Same tick depth, different schedule, same fraction of the span: the ramp
    // is keyed to ticks, not to block counts.
    const BlockTicks legacy(std::vector<IntervalChange>{});
    const BlockTicks mixed({{100, 300}});
    const BlockTicks fast({{1000, 60}});
    const uint64_t dLegacy = legacy.HeightToTick(2) - legacy.HeightToTick(0);
    const uint64_t dMixed = mixed.HeightToTick(105) - mixed.HeightToTick(101);
    const uint64_t dFast = fast.HeightToTick(1030) - fast.HeightToTick(1010);
    const arith_uint256 DCross = arith_uint256(U) * uint32_t(20);
    expectTrue(r, "prop_quarter_anchor_cross_schedule",
               "d = 1200 gives D/4 on the 600-tick, 300-tick and 60-tick "
               "schedules",
               dLegacy == 1200 && dMixed == 1200 && dFast == 1200 &&
                   parking_ticks::ParkingPenalty(DCross, arith_uint256{},
                                                 dLegacy) ==
                       DCross / arith_uint256(uint64_t(4)) &&
                   parking_ticks::ParkingPenalty(DCross, arith_uint256{},
                                                 dMixed) ==
                       DCross / arith_uint256(uint64_t(4)) &&
                   parking_ticks::ParkingPenalty(DCross, arith_uint256{},
                                                 dFast) ==
                       DCross / arith_uint256(uint64_t(4)));

    // The fork's chainwork must not affect the penalty or the verdict, at any
    // base, including one whose low bits are set.
    const arith_uint256 spanD = arith_uint256(U) * uint32_t(2);
    const arith_uint256 spanE = spanD + spanD / sixteen;
    for (const char *baseHex : {BASE_ZERO, BASE_HUGE, BASE_HUGE_ODD}) {
        const arith_uint256 base = parseWork(baseHex);
        const arith_uint256 p =
            parking_ticks::ParkingPenalty(base + spanD, base, 120);
        const bool accept = parking_ticks::CanUnpark(
            base + spanE,
            parking_ticks::RequiredWorkToUnpark(base + spanD, base, 120));
        expectTrue(r, "prop_fork_base_cancels",
                   "penalty and verdict are independent of the fork's work",
                   p == spanD / sixteen && accept == false);
    }

    // Scaling both spans must not move a comfortable verdict.
    for (uint64_t k : {1ull, 3ull, 97ull}) {
        const arith_uint256 dScaled = arith_uint256(U) * uint32_t(2) * k;
        const arith_uint256 eScaled = dScaled * uint64_t(103) / uint64_t(100);
        const arith_uint256 p =
            parking_ticks::ParkingPenalty(dScaled, arith_uint256{}, 120);
        expectTrue(r, "prop_span_scaling_invariance",
                   "a 1.03 ratio is rejected at every scale",
                   parking_ticks::CanUnpark(arith_uint256{}, dScaled + p) ==
                           false &&
                       eScaled < dScaled + p);
    }
}

VerifyResult verifyAll(bool verbose) {
    VerifyResult r;
    const auto scheds = makeSchedules();
    const auto parkVecs = makeParkingVectors();
    const auto finVecs = makeFinalizationVectors();

    if (verbose) {
        std::cout << "properties:\n";
    }
    const size_t beforeProps = r.failures;
    verifyProperties(r);
    if (verbose) {
        std::cout << (r.failures == beforeProps ? "PASS" : "FAIL")
                  << " property block\n";
    }

    if (verbose) {
        std::cout << "parking vectors:\n";
    }
    for (const auto &v : parkVecs) {
        const auto &s = findSched(scheds, v.schedule);
        BlockTicks bt(s.entries);
        const ParkDerived d = computePark(bt, v);
        bool ok = true;

        if (d.rampTicks != v.rampTicks) {
            reportMismatch(r, v.name, "rampTicks", std::to_string(v.rampTicks),
                           std::to_string(d.rampTicks));
            ok = false;
        }
        if (d.D != arith_uint256(v.d) || d.E != arith_uint256(v.e)) {
            reportMismatch(r, v.name, "spanWork", std::to_string(v.d),
                           d.D.GetHex());
            ok = false;
        }
        const arith_uint256 Pexp =
            (arith_uint256(v.d) * uint32_t(v.pNum)) / arith_uint256(v.pDen);
        if (!(d.penalty == Pexp)) {
            reportMismatch(r, v.name, "penalty", Pexp.GetHex(),
                           d.penalty.GetHex());
            ok = false;
        }
        // The competitor's span work is pinned relative to the threshold, so a
        // vector cannot drift away from the boundary and still pass. Signed, so
        // subtract in the direction that cannot wrap.
        const arith_uint256 boundary = d.D + d.penalty;
        bool slackOk = false;
        if (v.relSlack >= 0) {
            slackOk = (d.E - boundary) ==
                      arith_uint256(uint64_t(v.relSlack));
        } else {
            slackOk = (boundary - d.E) ==
                      arith_uint256(uint64_t(-v.relSlack));
        }
        if (!slackOk) {
            reportMismatch(r, v.name, "relSlack",
                           std::to_string(v.relSlack), d.E.GetHex());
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
        "tip's chainwork strictly exceeds requiredWork; penalty "
        "P = D * clamp(tickDepth, 600, 2400)^2 / 5,760,000 with the quotient "
        "floored, where D = tipChainWork - forkChainWork and tickDepth is the "
        "divergence depth in ticks on the defending branch's schedule. The "
        "rule reads only (D, tickDepth), so the vectors carry the fork's "
        "chainwork (which cancels), the defender's span work and the "
        "competitor's span work directly, and heights only serve to derive the "
        "tick depth through a schedule. No block's work is computed and no "
        "nBits value is used. Equivalently, P = D/16 below 600 ticks, "
        "P = D * tickDepth^2 / 5,760,000 from 600 up to 2400, and P = D from "
        "2400 onward. penaltyNum/penaltyDen express P as D*num/den with the "
        "quotient floored, and slackVsThreshold pins "
        "competingWorkSinceFork - (D + penalty): the vectors that sit on the "
        "threshold use 0 to reject (pinning the strict >) and 1 to accept, "
        "while vectors that deliberately sit away from it pin their margin. "
        "Finalization: candidate is the shallowest block at >= 6,000 ticks "
        "burial; the walk finalizes the candidate if now >= receiveTime + delay "
        "(inclusive) else walks back one block at a time, stopping at the "
        "already-finalized block; receiveTime 0 means disk-loaded = aged. The "
        "finalization check runs only when a new block connects (the `tip` "
        "field); the node startup grace period is a caller precondition, not a "
        "vector. Chainwork uses arith_uint256; hex fields are 64-char "
        "big-endian.";
    out["constants"] = {
        {"BASE_BLOCK_INTERVAL_TIME", u64s(BASE_BLOCK_INTERVAL_TIME)},
        {"PARKING_FLOOR_TICKS",
         u64s(parking_ticks::PARKING_FLOOR_TICKS)},
        {"PARKING_LOCK_IN_TICKS",
         u64s(parking_ticks::PARKING_LOCK_IN_TICKS)},
        {"PARKING_RAMP_DENOMINATOR",
         u64s(parking_ticks::PARKING_RAMP_DENOMINATOR)},
        {"FINALIZATION_DEPTH_TICKS",
         u64s(parking_ticks::FINALIZATION_DEPTH_TICKS)},
        {"DEFAULT_FINALIZATION_DELAY",
         std::to_string(parking_ticks::DEFAULT_FINALIZATION_DELAY)},
        {"UNIT_OF_SPAN_WORK", u64s(U)},
    };

    json schedArr = json::array();
    for (const auto &s : scheds) {
        schedArr.push_back(
            {{"name", s.name}, {"schedule", schedJson(s.entries)}});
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
            {"tickDepth", u64s(d.tickDepth)},
            {"rampTicks", d.rampTicks},
            {"forkChainWork", d.forkChainWork.GetHex()},
            {"tipChainWork", d.tipChainWork.GetHex()},
            {"competingChainWork", d.competingChainWork.GetHex()},
            {"workSinceFork", d.D.GetHex()},
            {"competingWorkSinceFork", d.E.GetHex()},
            {"penalty", d.penalty.GetHex()},
            {"requiredWork", d.requiredWork.GetHex()},
            {"penaltyNum", u64s(v.pNum)},
            {"penaltyDen", u64s(v.pDen)},
            {"slackVsThreshold", std::to_string(v.relSlack)},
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
                              ? json("none")
                              : json(u64s(d.candidate))},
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
