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
// never computed, and the test does not depend on any per-block proof or nBits
// value.
//
// The pins are: d itself (derived from the height pair through the schedule, so
// a height pair cannot go wrong without a failure), the clamped ramp argument
// clamp(d, 600, 2400), the penalty as an exact rational of D (P = D * pNum /
// pDen, floored once after the multiply), the competitor's span work relative to
// the threshold (relSlack = E - (D + P)), and the accept/reject boolean.
// Expected penalties are computed as (D * pNum) / pDen in integer arithmetic,
// which is the same rational as floor(D * rampTicks^2 / 5,760,000), so the pins
// are hand-checkable and schedule-independent while the emitted hex is what a
// cross-implementation check consumes.
//
// Most vectors sit exactly on the threshold: relSlack = 0 rejects (pinning the
// strict >), relSlack = 1 accepts. Two deliberately do not, and pin their
// margin instead: a rejected one comfortably below the threshold and an
// accepted one comfortably above it.
//
// Vector spans are denominated in units of U = 5,760,000, the ramp denominator,
// so that D = k * U makes every ramp fraction integral: the pins then read
// P = k * rampTicks^2 exactly, with no flooring to reason about, and the
// boundary pair E = D + P (reject) / E = D + P + 1 (accept) sits exactly on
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
//   - penalty-function depths: the ramp at depths 1-4 on a uniform 600-tick
//     schedule, reproducing the legacy amounts at depths 2 and 4+ (half a
//     block, then 2x-since-fork) and deliberately stronger at depth 3, where
//     the legacy one-block tier sat flush on a whole-block boundary. These use
//     a never-activated schedule, so they pin ParkingPenalty only and no
//     chain-level verdict follows from them.
//   - 60-tick steady state: the same anchors one tick per block, including the
//     shallowest depth the parking trigger reaches and every interior anchor
//     (d = 660, 720, 900, 1200).
//   - Activation boundary: the handover itself (fork at H_a, tip at H_a + 1, so
//     the first ramp-governed span is a single 60-tick block clamped to the
//     floor), plus true straddles where a fork below H_a meets a tip above it
//     and the span sums 600-tick intervals beneath the seam and 60-tick
//     intervals above. The straddles are the case the (D, d) signature exists
//     for; the flat floor is what keeps such a shallow span from landing below
//     the ramp's own floor.
//   - Same block count, heavier competitor: the comparison reduces to per-block
//     work, so the threshold is w_c / w_d > 1 + r(d) independent of the block
//     count. The pair at the shallowest parked depth is the exact floor, 17/16.
//   - Shorter but heavier competitor: with the competitor k blocks shorter the
//     threshold is (n / (n - k)) * (1 + r(d)), which is what makes a shorter
//     chain's per-block work requirement so much higher, and what makes the
//     cheapest such shape a defender at the top of the floor band.
//   - Knee probes on a one-tick schedule: d = 599/600/601 and 2399/2400/2401
//     pin both knees from either side.
//   - Cross-schedule identity: the same tick depth reached on a 300-tick
//     schedule yields the same penalty and verdict as on a 60-tick one.
//   - Fork-base and scale invariance, and a wide-value case.
//
// The property block re-derives the identities the documents lean on, stated as
// arithmetic on D alone: the floor equals floor(D / 16), the cap equals D, the
// ramp is monotone and never exceeds D, and the first depth at which a one-block
// lead stops sufficing is the 12th 60-tick block. Two of them are invariance
// checks rather than arithmetic: the fork's chainwork must not affect either the
// penalty or the verdict, and scaling both span works must not change the
// verdict away from the boundary. One is a guard on the straddle arithmetic
// itself, so the seam vectors' notes cannot drift if schedule semantics change.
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

// Designated initialisers throughout, so a dropped or reordered field is a
// compile error rather than a silently shifted pin.
struct ParkVec {
    const char *name;
    const char *schedule;
    uint64_t fork;        // fork point height
    uint64_t defTip;      // defending tip height; d = T(defTip) - T(fork)
    uint64_t tickDepth;   // hand-derived d
    const char *forkWorkHex; // base chainwork at the fork (cancels)
    uint64_t workD;       // defender's span work
    uint64_t workE;       // competitor's span work
    uint32_t rampTicks;   // hand-derived clamp(d, PARKING_FLOOR, LOCK_IN)
    uint64_t pNum;        // P = workD * pNum / pDen, exact and floored
    uint64_t pDen;
    int64_t relSlack;     // pinned workE - (workD + P); 0 rejects, 1 accepts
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

std::vector<ParkVec> makeParkingVectors() {
    return {
        // ---- penalty function at depths 1-4, 600-tick schedule (fork 1000) ----
        // The `empty` schedule is never activated, and the module evaluates the
        // ramp unconditionally, so these are penalty-function vectors rather
        // than chain-level verdicts: a never-activated branch is governed by
        // the legacy arm, which flips the depth-1 accept and the depth-3
        // reject. Legacy amounts are quoted in units of one 600-tick block's
        // work, U: half a block at depths 1-2, one block at depth 3, and twice
        // the defending span from depth 4 on. Depths 2 and 4 agree exactly.
        {.name = "penalty_depth1_reject", .schedule = "empty", .fork = 1000,
         .defTip = 1001, .tickDepth = 600, .forkWorkHex = BASE_ZERO, .workD = U,
         .workE = 6'120'000, .rampTicks = 600, .pNum = 1, .pDen = 16,
         .relSlack = 0, .accept = false,
         .note = "d=600: P = D/16 = U/16. The legacy depth-1 tier was half a "
                 "block; the ramp deliberately differs, and depth 1 is never "
                 "parked anyway (the trigger is block-count, depth >= 2), so "
                 "this tier exists only so the ramp is defined and continuous "
                 "at its own knee"},
        {.name = "penalty_depth1_accept", .schedule = "empty", .fork = 1000,
         .defTip = 1001, .tickDepth = 600, .forkWorkHex = BASE_ZERO, .workD = U,
         .workE = 6'120'001, .rampTicks = 600, .pNum = 1, .pDen = 16,
         .relSlack = 1, .accept = true,
         .note = "one unit above the ramp threshold. The legacy arm would need "
                 "D + W/2 = 3U/2 at this depth and reject E = 1.0625U, so the "
                 "accept pins the penalty function only"},
        {.name = "penalty_depth2_reject", .schedule = "empty", .fork = 1000,
         .defTip = 1002, .tickDepth = 1200, .forkWorkHex = BASE_ZERO,
         .workD = 2 * U, .workE = 14'400'000, .rampTicks = 1200, .pNum = 1,
         .pDen = 4, .relSlack = 0, .accept = false,
         .note = "d=1200: P = D/4 = U/2, reproducing the legacy depth-2 "
                 "half-block exactly; E == D + P stays parked"},
        {.name = "penalty_depth2_accept", .schedule = "empty", .fork = 1000,
         .defTip = 1002, .tickDepth = 1200, .forkWorkHex = BASE_ZERO,
         .workD = 2 * U, .workE = 14'400'001, .rampTicks = 1200, .pNum = 1,
         .pDen = 4, .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},
        {.name = "penalty_depth3_reject", .schedule = "empty", .fork = 1000,
         .defTip = 1003, .tickDepth = 1800, .forkWorkHex = BASE_ZERO,
         .workD = 3 * U, .workE = 27'000'000, .rampTicks = 1800, .pNum = 9,
         .pDen = 16, .relSlack = 0, .accept = false,
         .note = "d=1800: P = 9D/16 = 1.6875 U. The legacy tier was one whole "
                 "block, so the ramp is stronger here, and 1.6875 U clears the "
                 "whole-block boundary that difficulty drift used to decide at "
                 "this depth. The legacy arm would need D + W = 4U and accept "
                 "E = 4.6875U, so the reject pins the penalty function only"},
        {.name = "penalty_depth3_accept", .schedule = "empty", .fork = 1000,
         .defTip = 1003, .tickDepth = 1800, .forkWorkHex = BASE_ZERO,
         .workD = 3 * U, .workE = 27'000'001, .rampTicks = 1800, .pNum = 9,
         .pDen = 16, .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},
        {.name = "penalty_depth4_reject", .schedule = "empty", .fork = 1000,
         .defTip = 1004, .tickDepth = 2400, .forkWorkHex = BASE_ZERO,
         .workD = 4 * U, .workE = 46'080'000, .rampTicks = 2400, .pNum = 1,
         .pDen = 1, .relSlack = 0, .accept = false,
         .note = "d=2400: P = D, the 2x rule; E == 2D stays parked"},
        {.name = "penalty_depth4_accept", .schedule = "empty", .fork = 1000,
         .defTip = 1004, .tickDepth = 2400, .forkWorkHex = BASE_ZERO,
         .workD = 4 * U, .workE = 46'080'001, .rampTicks = 2400, .pNum = 1,
         .pDen = 1, .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},

        // ---- 60-tick steady state (activation at 1000, fork 1010) ----
        // Same block counts on both sides, so the threshold is a per-block work
        // ratio of 1 + r(d).
        {.name = "t60_depth2_floor_reject", .schedule = "activation_1K",
         .fork = 1010, .defTip = 1012, .tickDepth = 120,
         .forkWorkHex = BASE_ZERO, .workD = 2 * U, .workE = 12'240'000,
         .rampTicks = 600, .pNum = 1, .pDen = 16, .relSlack = 0,
         .accept = false,
         .note = "d=120, the shallowest depth the trigger parks: clamped, so "
                 "P = D/16 = U/8. A tip pinned at the future-time limit carries "
                 "~2.9% less difficulty per block than baseline and can only "
                 "walk its clock back ~5 minutes per block, so the widest "
                 "durable gap two tips can hold is ~3%, below this 6.25% floor: "
                 "the depth-2 tie stays settled by work"},
        {.name = "t60_depth2_floor_accept", .schedule = "activation_1K",
         .fork = 1010, .defTip = 1012, .tickDepth = 120,
         .forkWorkHex = BASE_ZERO, .workD = 2 * U, .workE = 12'240'001,
         .rampTicks = 600, .pNum = 1, .pDen = 16, .relSlack = 1, .accept = true,
         .note = "one unit above the threshold: +6.25% per block clears it"},
        {.name = "t60_depth11_reject", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1021, .tickDepth = 660, .forkWorkHex = BASE_ZERO,
         .workD = 11 * U, .workE = 68'151'600, .rampTicks = 660, .pNum = 121,
         .pDen = 1600, .relSlack = 0, .accept = false,
         .note = "d=660: P = 121D/1600 = 0.831875 U, still under one block, so "
                 "a one-block lead clears it (see prop_first_whole_block_"
                 "crossing). The continuous crossing P = W sits between this "
                 "depth and the next, at d = 702"},
        {.name = "t60_depth11_accept", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1021, .tickDepth = 660, .forkWorkHex = BASE_ZERO,
         .workD = 11 * U, .workE = 68'151'601, .rampTicks = 660, .pNum = 121,
         .pDen = 1600, .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},
        {.name = "t60_depth12_reject", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1022, .tickDepth = 720, .forkWorkHex = BASE_ZERO,
         .workD = 12 * U, .workE = 75'340'800, .rampTicks = 720, .pNum = 9,
         .pDen = 100, .relSlack = 0, .accept = false,
         .note = "d=720: P = 9D/100 = 1.08 U, the first depth at which P > W, "
                 "so a one-block lead stops sufficing here (r(d) = 0.09 has "
                 "grown past 1/12)"},
        {.name = "t60_depth12_accept", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1022, .tickDepth = 720, .forkWorkHex = BASE_ZERO,
         .workD = 12 * U, .workE = 75'340'801, .rampTicks = 720, .pNum = 9,
         .pDen = 100, .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},
        {.name = "t60_depth15_reject", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1025, .tickDepth = 900, .forkWorkHex = BASE_ZERO,
         .workD = 15 * U, .workE = 98'550'000, .rampTicks = 900, .pNum = 9,
         .pDen = 64, .relSlack = 0, .accept = false,
         .note = "d=900: P = 9D/64 = 2.109375 U"},
        {.name = "t60_depth15_accept", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1025, .tickDepth = 900, .forkWorkHex = BASE_ZERO,
         .workD = 15 * U, .workE = 98'550'001, .rampTicks = 900, .pNum = 9,
         .pDen = 64, .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},
        {.name = "t60_quarter1200_reject", .schedule = "activation_1K",
         .fork = 1010, .defTip = 1030, .tickDepth = 1200,
         .forkWorkHex = BASE_ZERO, .workD = 20 * U, .workE = 144'000'000,
         .rampTicks = 1200, .pNum = 1, .pDen = 4, .relSlack = 0,
         .accept = false, .note = "d=1200: P = D/4 = 5U"},
        {.name = "t60_quarter1200_accept", .schedule = "activation_1K",
         .fork = 1010, .defTip = 1030, .tickDepth = 1200,
         .forkWorkHex = BASE_ZERO, .workD = 20 * U, .workE = 144'000'001,
         .rampTicks = 1200, .pNum = 1, .pDen = 4, .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},
        {.name = "t60_depth30_reject", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1040, .tickDepth = 1800, .forkWorkHex = BASE_ZERO,
         .workD = 30 * U, .workE = 270'000'000, .rampTicks = 1800, .pNum = 9,
         .pDen = 16, .relSlack = 0, .accept = false,
         .note = "d=1800: P = 9D/16 = 97,200,000, so the threshold is "
                 "270,000,000"},
        {.name = "t60_depth30_accept", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1040, .tickDepth = 1800, .forkWorkHex = BASE_ZERO,
         .workD = 30 * U, .workE = 270'000'001, .rampTicks = 1800, .pNum = 9,
         .pDen = 16, .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},
        {.name = "t60_cap2400_reject", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1050, .tickDepth = 2400, .forkWorkHex = BASE_ZERO,
         .workD = 40 * U, .workE = 460'800'000, .rampTicks = 2400, .pNum = 1,
         .pDen = 1, .relSlack = 0, .accept = false,
         .note = "d=2400: P = D = 40U"},
        {.name = "t60_cap2400_accept", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1050, .tickDepth = 2400, .forkWorkHex = BASE_ZERO,
         .workD = 40 * U, .workE = 460'800'001, .rampTicks = 2400, .pNum = 1,
         .pDen = 1, .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},

        // ---- divergence straddling the activation boundary (H_a in the span) ----
        // The branch's tip is post-activation, so the ramp applies; d sums
        // 600-tick intervals below the seam and 60-tick intervals above it.
        {.name = "straddle_seam_reject", .schedule = "activation_1K",
         .fork = 999, .defTip = 1001, .tickDepth = 660,
         .forkWorkHex = BASE_ZERO, .workD = U, .workE = 6'195'600,
         .rampTicks = 660, .pNum = 121, .pDen = 1600, .relSlack = 0,
         .accept = false,
         .note = "fork 999, tip 1001: d = T(1001) - T(999) = 600,060 - 599,400 "
                 "= 660, because block 1000 contributes 600 ticks and block "
                 "1001 contributes 60. Two 60-tick blocks would read 720 and "
                 "two 600-tick blocks would read 1,200; the ramp must read "
                 "neither. r(660) = 121/1600, so P = 435,600 at D = U, and "
                 "E == D + P stays parked"},
        {.name = "straddle_seam_accept", .schedule = "activation_1K",
         .fork = 999, .defTip = 1001, .tickDepth = 660,
         .forkWorkHex = BASE_ZERO, .workD = U, .workE = 6'195'601,
         .rampTicks = 660, .pNum = 121, .pDen = 1600, .relSlack = 1,
         .accept = true, .note = "one unit above the threshold"},
        {.name = "straddle_interior_reject", .schedule = "activation_1K",
         .fork = 998, .defTip = 1002, .tickDepth = 1320,
         .forkWorkHex = BASE_ZERO, .workD = U, .workE = 7'502'400,
         .rampTicks = 1320, .pNum = 121, .pDen = 400, .relSlack = 0,
         .accept = false,
         .note = "fork 998, tip 1002: d = 600,120 - 598,800 = 1,320, an "
                 "interior straddle point; r = 121/400, so P = 1,742,400 at "
                 "D = U"},
        {.name = "straddle_interior_accept", .schedule = "activation_1K",
         .fork = 998, .defTip = 1002, .tickDepth = 1320,
         .forkWorkHex = BASE_ZERO, .workD = U, .workE = 7'502'401,
         .rampTicks = 1320, .pNum = 121, .pDen = 400, .relSlack = 1,
         .accept = true, .note = "one unit above the threshold"},
        {.name = "seam_first_ramp_block", .schedule = "activation_1K",
         .fork = 1000, .defTip = 1001, .tickDepth = 60,
         .forkWorkHex = BASE_ZERO, .workD = U, .workE = 6'120'000,
         .rampTicks = 600, .pNum = 1, .pDen = 16, .relSlack = 0,
         .accept = false,
         .note = "fork 1000, tip 1001: the first span whose defending tip is past "
                 "the activation block, so the ramp applies; d = T(1001) - T(1000) "
                 "= 60, clamped to the 600-tick floor, so P = D/16 = U/16. A tip "
                 "at 1000 itself (H_a) still takes the legacy count-keyed arm and "
                 "is out of scope here; that one block is what separates the two "
                 "readings of the handover predicate"},
        {.name = "seam_first_ramp_block_accept", .schedule = "activation_1K",
         .fork = 1000, .defTip = 1001, .tickDepth = 60,
         .forkWorkHex = BASE_ZERO, .workD = U, .workE = 6'120'001,
         .rampTicks = 600, .pNum = 1, .pDen = 16, .relSlack = 1,
         .accept = true,
         .note = "accept twin of seam_first_ramp_block, completing the file's "
                 "on-threshold pair for the handover boundary: one unit above "
                 "P = D/16 accepts, one unit below rejects"},

        // ---- same block count, heavier competitor ----
        {.name = "same_count_3pct_rejected", .schedule = "activation_1K",
         .fork = 1010, .defTip = 1012, .tickDepth = 120,
         .forkWorkHex = BASE_ZERO, .workD = 2 * U, .workE = 11'865'600,
         .rampTicks = 600, .pNum = 1, .pDen = 16, .relSlack = -374'400,
         .accept = false,
         .note = "E/D = 1.03 per block, the widest durable differential two "
                 "tips can hold on timestamps alone, against a 1.0625 "
                 "requirement: rejected, and rejected at every depth, because "
                 "r(d) only grows from here. The slack pin is E - (D + P) = "
                 "-374,400, i.e. 3.25% of D short of the threshold"},
        {.name = "same_count_floor_reject", .schedule = "activation_1K",
         .fork = 1010, .defTip = 1012, .tickDepth = 120,
         .forkWorkHex = BASE_ZERO, .workD = 2 * U, .workE = 12'240'000,
         .rampTicks = 600, .pNum = 1, .pDen = 16, .relSlack = 0,
         .accept = false,
         .note = "the exact threshold at the shallowest parked depth: +6.25% "
                 "per block, i.e. 17/16, and no more is needed because both "
                 "spans hold two blocks"},
        {.name = "same_count_floor_accept", .schedule = "activation_1K",
         .fork = 1010, .defTip = 1012, .tickDepth = 120,
         .forkWorkHex = BASE_ZERO, .workD = 2 * U, .workE = 12'240'001,
         .rampTicks = 600, .pNum = 1, .pDen = 16, .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},
        {.name = "same_count_9p5pct_accepted", .schedule = "activation_1K",
         .fork = 1010, .defTip = 1012, .tickDepth = 120,
         .forkWorkHex = BASE_ZERO, .workD = 2 * U, .workE = 12'614'400,
         .rampTicks = 600, .pNum = 1, .pDen = 16, .relSlack = 374'400,
         .accept = true,
         .note = "E/D = 1.095 per block against a 1.0625 requirement: accepted "
                 "with 374,400 of slack, the mirror of the 3.25% rejection "
                 "above and the second deliberately off-boundary vector"},

        // ---- shorter but heavier competitor ----
        {.name = "short_span2_of_depth3_reject", .schedule = "activation_1K",
         .fork = 1010, .defTip = 1013, .tickDepth = 180,
         .forkWorkHex = BASE_ZERO, .workD = 3 * U, .workE = 18'360'000,
         .rampTicks = 600, .pNum = 1, .pDen = 16, .relSlack = 0,
         .accept = false,
         .note = "defender at depth 3, competitor holds 2 blocks. d = 180 is "
                 "inside the flat floor band, so the requirement is "
                 "(3/2) * 17/16 = 51/32, i.e. each competitor block must "
                 "average ~59.4% more work than the defender's. Deeper "
                 "shorter-chain shapes are cheaper, see below"},
        {.name = "short_span2_of_depth3_accept", .schedule = "activation_1K",
         .fork = 1010, .defTip = 1013, .tickDepth = 180,
         .forkWorkHex = BASE_ZERO, .workD = 3 * U, .workE = 18'360'001,
         .rampTicks = 600, .pNum = 1, .pDen = 16, .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},
        {.name = "short_span9_of_depth10_reject", .schedule = "activation_1K",
         .fork = 1010, .defTip = 1020, .tickDepth = 600,
         .forkWorkHex = BASE_ZERO, .workD = 10 * U, .workE = 61'200'000,
         .rampTicks = 600, .pNum = 1, .pDen = 16, .relSlack = 0,
         .accept = false,
         .note = "the cheapest shorter-chain shape: defender at depth 10 "
                 "against a 9-block competitor needs E > 1.0625 D, i.e. "
                 "(10/9) * 17/16 = 1.1806, or ~18.1% more work per competitor "
                 "block"},
        {.name = "short_span9_of_depth10_accept", .schedule = "activation_1K",
         .fork = 1010, .defTip = 1020, .tickDepth = 600,
         .forkWorkHex = BASE_ZERO, .workD = 10 * U, .workE = 61'200'001,
         .rampTicks = 600, .pNum = 1, .pDen = 16, .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},

        // ---- cross-schedule identity: 300-tick segment ----
        // Same (D, d) as t60_quarter1200_reject, reached on a different
        // schedule: the ramp reads ticks, so penalty and verdict are identical.
        {.name = "mixed300_quarter1200_reject", .schedule = "mixed300",
         .fork = 101, .defTip = 105, .tickDepth = 1200,
         .forkWorkHex = BASE_ZERO, .workD = 20 * U, .workE = 144'000'000,
         .rampTicks = 1200, .pNum = 1, .pDen = 4, .relSlack = 0,
         .accept = false,
         .note = "d = T(105) - T(101) = 61,500 - 60,300 = 1,200 on a 300-tick "
                 "segment: identical penalty and verdict to "
                 "t60_quarter1200_reject at the same tick depth on a 60-tick "
                 "schedule"},
        {.name = "mixed300_quarter1200_accept", .schedule = "mixed300",
         .fork = 101, .defTip = 105, .tickDepth = 1200,
         .forkWorkHex = BASE_ZERO, .workD = 20 * U, .workE = 144'000'001,
         .rampTicks = 1200, .pNum = 1, .pDen = 4, .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},

        // ---- knee probes (one-tick schedule, so d is exact) ----
        {.name = "knee_599_reject", .schedule = "fine1", .fork = 1000,
         .defTip = 1599, .tickDepth = 599, .forkWorkHex = BASE_ZERO, .workD = U,
         .workE = 6'120'000, .rampTicks = 600, .pNum = 1, .pDen = 16,
         .relSlack = 0, .accept = false,
         .note = "one tick below the floor: clamped to 600, P = D/16 = U/16"},
        {.name = "knee_600_reject", .schedule = "fine1", .fork = 1000,
         .defTip = 1600, .tickDepth = 600, .forkWorkHex = BASE_ZERO, .workD = U,
         .workE = 6'120'000, .rampTicks = 600, .pNum = 1, .pDen = 16,
         .relSlack = 0, .accept = false,
         .note = "at the floor: same value as 599, so the clamp is continuous"},
        {.name = "knee_601_reject", .schedule = "fine1", .fork = 1000,
         .defTip = 1601, .tickDepth = 601, .forkWorkHex = BASE_ZERO, .workD = U,
         .workE = 6'121'201, .rampTicks = 601, .pNum = 361'201,
         .pDen = 5'760'000, .relSlack = 0, .accept = false,
         .note = "one tick above the floor: unclamped, "
                 "P = D * 601^2/5,760,000, strictly greater than D/16"},
        {.name = "knee_2399_reject", .schedule = "fine1", .fork = 1000,
         .defTip = 3399, .tickDepth = 2399, .forkWorkHex = BASE_ZERO,
         .workD = U, .workE = 11'515'201, .rampTicks = 2399, .pNum = 5'755'201,
         .pDen = 5'760'000, .relSlack = 0, .accept = false,
         .note = "one tick below the cap: P = D * 2399^2/5,760,000, strictly "
                 "less than D"},
        {.name = "knee_2400_reject", .schedule = "fine1", .fork = 1000,
         .defTip = 3400, .tickDepth = 2400, .forkWorkHex = BASE_ZERO,
         .workD = U, .workE = 11'520'000, .rampTicks = 2400, .pNum = 1,
         .pDen = 1, .relSlack = 0, .accept = false, .note = "at the cap: P = D"},
        {.name = "knee_2401_reject", .schedule = "fine1", .fork = 1000,
         .defTip = 3401, .tickDepth = 2401, .forkWorkHex = BASE_ZERO,
         .workD = U, .workE = 11'520'000, .rampTicks = 2400, .pNum = 1,
         .pDen = 1, .relSlack = 0, .accept = false,
         .note = "one tick past the cap: clamped, so P is still D and not the "
                 "extrapolated D * 2401^2/5,760,000"},

        // ---- wide values and awkward spans ----
        {.name = "wide_span_reject", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1012, .tickDepth = 120, .forkWorkHex = BASE_ZERO,
         .workD = 16'000'000'000'000'000'000ull,
         .workE = 17'000'000'000'000'000'000ull, .rampTicks = 600, .pNum = 1,
         .pDen = 16, .relSlack = 0, .accept = false,
         .note = "D = 1.6e19: the intermediate D * 600^2 is around 2^82, well "
                 "past 64 bits, and the penalty is still exactly D/16"},
        {.name = "wide_span_accept", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1012, .tickDepth = 120, .forkWorkHex = BASE_ZERO,
         .workD = 16'000'000'000'000'000'000ull,
         .workE = 17'000'000'000'000'000'001ull, .rampTicks = 600, .pNum = 1,
         .pDen = 16, .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},
        {.name = "odd_span_ramp_reject", .schedule = "fine1", .fork = 1000,
         .defTip = 1700, .tickDepth = 700, .forkWorkHex = BASE_ZERO,
         .workD = 8'590'065'666ull, .workE = 9'320'817'779ull, .rampTicks = 700,
         .pNum = 49, .pDen = 576, .relSlack = 0, .accept = false,
         .note = "D not a multiple of the denominator and d off the anchors: "
                 "P = floor(D * 49/576) = 730,752,113 (remainder 546), which "
                 "pins the single floor after the multiply"},
        {.name = "odd_span_ramp_accept", .schedule = "fine1", .fork = 1000,
         .defTip = 1700, .tickDepth = 700, .forkWorkHex = BASE_ZERO,
         .workD = 8'590'065'666ull, .workE = 9'320'817'780ull, .rampTicks = 700,
         .pNum = 49, .pDen = 576, .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},

        // ---- the fork's chainwork cancels ----
        {.name = "base_huge_reject", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1012, .tickDepth = 120, .forkWorkHex = BASE_HUGE,
         .workD = 2 * U, .workE = 12'240'000, .rampTicks = 600, .pNum = 1,
         .pDen = 16, .relSlack = 0, .accept = false,
         .note = "same spans and depth as t60_depth2_floor_reject with a huge "
                 "base: same penalty, same verdict"},
        {.name = "base_huge_odd_reject", .schedule = "activation_1K",
         .fork = 1010, .defTip = 1012, .tickDepth = 120,
         .forkWorkHex = BASE_HUGE_ODD, .workD = 2 * U, .workE = 12'240'000,
         .rampTicks = 600, .pNum = 1, .pDen = 16, .relSlack = 0,
         .accept = false,
         .note = "and with the base's low bit set, so the subtraction cannot "
                 "be truncating anywhere"},
    };
}

std::vector<FinalizationVec> makeFinalizationVectors() {
    // All blocks unlisted in `received` are disk-loaded (receive time 0), i.e.
    // already aged once now >= finalizationDelay.
    constexpr int64_t DELAY = parking_ticks::DEFAULT_FINALIZATION_DELAY;
    constexpr uint64_t NONE = parking_ticks::NO_BLOCK;
    return {
        // ---- legacy (600-tick) depth 10, all aged: candidate = tip - 10 ----
        {.name = "fin_legacy_depth10_aged", .schedule = "empty", .tip = 110,
         .alreadyFinalized = NONE, .now = NOW, .finalizationDelay = DELAY,
         .received = {}, .expectedCandidate = 100, .expectFinalized = true,
         .expectedBlock = 100,
         .note = "candidate = tip - 10 = block 100; everything disk-loaded and "
                 "aged"},

        // ---- walk back when the candidate has not aged ----
        {.name = "fin_legacy_walkback", .schedule = "empty", .tip = 110,
         .alreadyFinalized = NONE, .now = NOW, .finalizationDelay = DELAY,
         .received = {{100, NOW}}, .expectedCandidate = 100,
         .expectFinalized = true, .expectedBlock = 99,
         .note = "block 100 received 'now' so not aged; walk back to block 99 "
                 "(aged)"},

        // ---- inclusive age test at the exact boundary ----
        {.name = "fin_legacy_age_exact", .schedule = "empty", .tip = 110,
         .alreadyFinalized = NONE, .now = 107200, .finalizationDelay = DELAY,
         .received = {{100, 100000}}, .expectedCandidate = 100,
         .expectFinalized = true, .expectedBlock = 100,
         .note = "now == receiveTime + delay is aged (>= is inclusive)"},
        {.name = "fin_legacy_age_one_short", .schedule = "empty", .tip = 110,
         .alreadyFinalized = NONE, .now = 107199, .finalizationDelay = DELAY,
         .received = {{100, 100000}}, .expectedCandidate = 100,
         .expectFinalized = true, .expectedBlock = 99,
         .note = "one second short of the age gate walks back instead"},

        // ---- stop at the already-finalized block ----
        {.name = "fin_legacy_already_finalized", .schedule = "empty", .tip = 110,
         .alreadyFinalized = 100, .now = NOW, .finalizationDelay = DELAY,
         .received = {}, .expectedCandidate = 100, .expectFinalized = false,
         .expectedBlock = NONE,
         .note = "candidate 100 is already finalized; the walk stops; blocks "
                 "below are disk-loaded and aged, so walking past would have "
                 "finalized 99"},

        // ---- nothing aged: no finalization ----
        {.name = "fin_legacy_none_aged", .schedule = "empty", .tip = 20,
         .alreadyFinalized = NONE, .now = NOW, .finalizationDelay = DELAY,
         .received = {{0, NOW}, {1, NOW}, {2, NOW}, {3, NOW}, {4, NOW},
                      {5, NOW}, {6, NOW}, {7, NOW}, {8, NOW}, {9, NOW},
                      {10, NOW}},
         .expectedCandidate = 10, .expectFinalized = false,
         .expectedBlock = NONE,
         .note = "candidate 10 and every block below it received 'now'; walk "
                 "terminates at genesis with nothing"},

        // ---- 60-tick: 100 blocks = 6,000 ticks ----
        {.name = "fin_t60_depth100_aged", .schedule = "activation_1K",
         .tip = 1150, .alreadyFinalized = NONE, .now = NOW,
         .finalizationDelay = DELAY, .received = {}, .expectedCandidate = 1050,
         .expectFinalized = true, .expectedBlock = 1050,
         .note = "tip 1150: candidate = 100 one-minute blocks back = block "
                 "1050"},

        // ---- candidate landing exactly on the activation block ----
        {.name = "fin_t60_straddle_activation", .schedule = "activation_1K",
         .tip = 1100, .alreadyFinalized = NONE, .now = NOW,
         .finalizationDelay = DELAY, .received = {}, .expectedCandidate = 1000,
         .expectFinalized = true, .expectedBlock = 1000,
         .note = "T(1100) - 6000 = 600,000 = T(1000): candidate is the "
                 "activation block"},
        {.name = "fin_t60_candidate_preactivation", .schedule = "activation_1K",
         .tip = 1090, .alreadyFinalized = NONE, .now = NOW,
         .finalizationDelay = DELAY, .received = {}, .expectedCandidate = 999,
         .expectFinalized = true, .expectedBlock = 999,
         .note = "T(1090) - 6000 = 599,400 = T(999): candidate sits below "
                 "activation"},

        // ---- walkback crossing the activation boundary ----
        {.name = "fin_t60_walkback_cross_activation", .schedule = "activation_1K",
         .tip = 1100, .alreadyFinalized = NONE, .now = NOW,
         .finalizationDelay = DELAY, .received = {{1000, NOW}},
         .expectedCandidate = 1000, .expectFinalized = true,
         .expectedBlock = 999,
         .note = "candidate 1000 (activation block) not aged; walk back to "
                 "pre-activation block 999"},

        // ---- mixed 300-tick segment ----
        {.name = "fin_mixed_mid600", .schedule = "mixed300", .tip = 101,
         .alreadyFinalized = NONE, .now = NOW, .finalizationDelay = DELAY,
         .received = {}, .expectedCandidate = 90, .expectFinalized = true,
         .expectedBlock = 90,
         .note = "T(101)=60,300; block 91 is only 5,700 ticks deep, so "
                 "candidate is block 90 (6,300 deep)"},
        {.name = "fin_mixed_300region", .schedule = "mixed300", .tip = 140,
         .alreadyFinalized = NONE, .now = NOW, .finalizationDelay = DELAY,
         .received = {}, .expectedCandidate = 120, .expectFinalized = true,
         .expectedBlock = 120,
         .note = "20 blocks of 300 ticks = 6,000 ticks: candidate = block 120"},

        // ---- chain shorter than the depth gate ----
        {.name = "fin_legacy_short_chain", .schedule = "empty", .tip = 5,
         .alreadyFinalized = NONE, .now = NOW, .finalizationDelay = DELAY,
         .received = {}, .expectedCandidate = NONE, .expectFinalized = false,
         .expectedBlock = NONE,
         .note = "T(5) = 3,000 < 6,000: chain shallower than the depth gate has "
                 "no candidate (legacy GetAncestor returns nullptr); nothing "
                 "finalizes even though every block is disk-loaded and aged"},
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
// values. The variable is `derived` rather than `d` because `d` is the tick
// depth everywhere else in this file.
struct ParkDerived {
    arith_uint256 forkChainWork, tipChainWork, competingChainWork;
    arith_uint256 spanWorkD, spanWorkE, penalty, requiredWork;
    uint64_t tickDepth = 0;
    uint32_t rampTicks = 0;
    bool accept = false;
};

ParkDerived computePark(const BlockTicks &bt, const ParkVec &v) {
    ParkDerived derived;
    derived.forkChainWork = parseWork(v.forkWorkHex);
    derived.spanWorkD = arith_uint256(v.workD);
    derived.spanWorkE = arith_uint256(v.workE);
    // The fork's chainwork cancels, but the evaluator takes absolute totals,
    // so it is carried explicitly rather than assumed zero.
    derived.tipChainWork = derived.forkChainWork + derived.spanWorkD;
    derived.competingChainWork = derived.forkChainWork + derived.spanWorkE;
    derived.tickDepth = bt.HeightToTick(v.defTip) - bt.HeightToTick(v.fork);
    derived.rampTicks = parking_ticks::ParkingRampTicks(derived.tickDepth);
    derived.penalty = parking_ticks::ParkingPenalty(
        derived.tipChainWork, derived.forkChainWork, derived.tickDepth);
    derived.requiredWork = parking_ticks::RequiredWorkToUnpark(
        derived.tipChainWork, derived.forkChainWork, derived.tickDepth);
    derived.accept =
        parking_ticks::CanUnpark(derived.competingChainWork,
                                 derived.requiredWork);
    return derived;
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
    FinDerived derived;
    derived.candidate = parking_ticks::FinalizationCandidate(
        bt, v.tip, parking_ticks::FINALIZATION_DEPTH_TICKS);
    uint64_t out = parking_ticks::NO_BLOCK;
    derived.finalized = parking_ticks::FindBlockToFinalize(
        bt, v.tip, rec, v.now, v.finalizationDelay, v.alreadyFinalized, out);
    if (derived.finalized) {
        derived.finalizedBlock = out;
    }
    return derived;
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
    const arith_uint256 zero{};

    // The clamped form and the piecewise form are the same rule: below the
    // floor the numerator is exactly 1/16, so the clamped expression floors to
    // floor(D / 16). The last two spans are chosen odd and huge.
    for (uint64_t k : {1ull, 2ull, 7ull, 12345ull, 8'590'065'666ull,
                       16'000'000'000'000'000'000ull}) {
        const arith_uint256 D = arith_uint256(k) * uint64_t(U);
        expectTrue(r, "prop_floor_is_one_sixteenth",
                   "floor(D * 600^2 / 5,760,000) == floor(D / 16)",
                   (D * floorSq) / den == D / sixteen);
    }
    // At and above the cap the same expression is exactly D.
    for (uint64_t k : {1ull, 7ull, 41ull, 999ull,
                       16'000'000'000'000'000'000ull}) {
        const arith_uint256 D = arith_uint256(k) * uint64_t(U);
        expectTrue(r, "prop_cap_is_D", "floor(D * 2400^2 / 5,760,000) == D",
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
        const arith_uint256 p = parking_ticks::ParkingPenalty(D, zero, d);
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
    expectTrue(r, "prop_ramp_at_660_and_720",
               "r(660) = 121/1600 and r(720) = 9/100",
               penaltyAt660 * uint64_t(1600) == D * uint64_t(121) &&
                   penaltyAt720 * uint64_t(100) == D * uint64_t(9));

    // The first depth at which a one-block lead stops sufficing, stated without
    // any per-block work: a competitor one block longer wins iff r(d) < 1 / n,
    // which fails first at n = 12. Pinned on both sides of the crossing.
    for (uint64_t n : {10ull, 11ull, 12ull, 13ull}) {
        const arith_uint256 span = arith_uint256(U) * uint32_t(n);
        const arith_uint256 oneMore = arith_uint256(U) * uint32_t(n + 1);
        const arith_uint256 p =
            parking_ticks::ParkingPenalty(span, zero, 60 * n);
        const bool wins = parking_ticks::CanUnpark(oneMore, span + p);
        expectTrue(r, "prop_first_whole_block_crossing",
                   "a one-block lead wins at n = 10 and 11, loses at n = 12 "
                   "and 13",
                   wins == (n <= 11));
    }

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
                   parking_ticks::ParkingPenalty(DCross, zero, dLegacy) ==
                       DCross / arith_uint256(uint64_t(4)) &&
                   parking_ticks::ParkingPenalty(DCross, zero, dMixed) ==
                       DCross / arith_uint256(uint64_t(4)) &&
                   parking_ticks::ParkingPenalty(DCross, zero, dFast) ==
                       DCross / arith_uint256(uint64_t(4)));

    // The straddle arithmetic the seam vectors rest on: on the 1-minute
    // schedule a span with H_a inside it sums 600-tick intervals below the seam
    // and 60-tick intervals above. Guards the notes against schedule drift.
    const uint64_t dSeam = fast.HeightToTick(1001) - fast.HeightToTick(999);
    const uint64_t dInterior =
        fast.HeightToTick(1002) - fast.HeightToTick(998);
    expectTrue(r, "prop_straddle_depth",
               "T(1001)-T(999) == 660 and T(1002)-T(998) == 1320",
               dSeam == 660 && dInterior == 1320);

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
        const arith_uint256 dScaled = arith_uint256(U) * uint32_t(2) * uint32_t(k);
        const arith_uint256 eScaled = dScaled * uint64_t(103) / uint64_t(100);
        const arith_uint256 p =
            parking_ticks::ParkingPenalty(dScaled, zero, 120);
        expectTrue(r, "prop_span_scaling_invariance",
                   "a 1.03 ratio is rejected at every scale",
                   parking_ticks::CanUnpark(zero, dScaled + p) == false &&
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
        const ParkDerived derived = computePark(bt, v);
        bool ok = true;

        if (derived.tickDepth != v.tickDepth) {
            reportMismatch(r, v.name, "tickDepth",
                           std::to_string(v.tickDepth),
                           std::to_string(derived.tickDepth));
            ok = false;
        }
        if (derived.rampTicks != v.rampTicks) {
            reportMismatch(r, v.name, "rampTicks",
                           std::to_string(v.rampTicks),
                           std::to_string(derived.rampTicks));
            ok = false;
        }
        const arith_uint256 expectedPenalty =
            (arith_uint256(v.workD) * arith_uint256(v.pNum)) /
            arith_uint256(v.pDen);
        if (!(derived.penalty == expectedPenalty)) {
            reportMismatch(r, v.name, "penalty", expectedPenalty.GetHex(),
                           derived.penalty.GetHex());
            ok = false;
        }
        // The competitor's span work is pinned relative to the threshold, so a
        // vector cannot drift away from the boundary and still pass. Signed, so
        // subtract in the direction that cannot wrap.
        const arith_uint256 boundary = derived.spanWorkD + derived.penalty;
        bool slackOk = false;
        if (v.relSlack >= 0) {
            slackOk = (derived.spanWorkE - boundary) ==
                      arith_uint256(uint64_t(v.relSlack));
        } else {
            slackOk = (boundary - derived.spanWorkE) ==
                      arith_uint256(uint64_t(-v.relSlack));
        }
        if (!slackOk) {
            reportMismatch(r, v.name, "relSlack", std::to_string(v.relSlack),
                           derived.spanWorkE.GetHex());
            ok = false;
        }
        if (derived.accept != v.accept) {
            reportMismatch(r, v.name, "accept", v.accept ? "true" : "false",
                           derived.accept ? "true" : "false");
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
        const FinDerived derived = computeFin(bt, v);
        bool ok = true;

        if (derived.candidate != v.expectedCandidate) {
            reportMismatch(r, v.name, "candidate",
                           std::to_string(v.expectedCandidate),
                           std::to_string(derived.candidate));
            ok = false;
        }
        if (derived.finalized != v.expectFinalized) {
            reportMismatch(r, v.name, "finalized",
                           v.expectFinalized ? "true" : "false",
                           derived.finalized ? "true" : "false");
            ok = false;
        }
        if (derived.finalized && derived.finalizedBlock != v.expectedBlock) {
            reportMismatch(r, v.name, "finalizedBlock",
                           std::to_string(v.expectedBlock),
                           std::to_string(derived.finalizedBlock));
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
        "while vectors that deliberately sit away from it pin their margin. The "
        "penalty_depth* vectors use the never-activated `empty` schedule, so they "
        "pin the penalty function only: a chain-level verdict at those depths "
        "comes from the legacy arm, which would flip penalty_depth1_accept and "
        "penalty_depth3_reject. A span may straddle a schedule entry, including "
        "the activation boundary, as long as H_a + 1 is part of the defending "
        "branch (height(def) >= H_a + 1); the legacy count-keyed penalty for a "
        "tip still at or below H_a (height(def) <= H_a) is out of scope here. "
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
        {"PARKING_FLOOR_TICKS", u64s(parking_ticks::PARKING_FLOOR_TICKS)},
        {"PARKING_LOCK_IN_TICKS", u64s(parking_ticks::PARKING_LOCK_IN_TICKS)},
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
        const ParkDerived derived = computePark(bt, v);

        parkArr.push_back({
            {"name", v.name},
            {"schedule", v.schedule},
            {"fork", u64s(v.fork)},
            {"defenderTip", u64s(v.defTip)},
            {"tickDepth", u64s(derived.tickDepth)},
            {"rampTicks", derived.rampTicks},
            {"forkChainWork", derived.forkChainWork.GetHex()},
            {"tipChainWork", derived.tipChainWork.GetHex()},
            {"competingChainWork", derived.competingChainWork.GetHex()},
            {"workSinceFork", derived.spanWorkD.GetHex()},
            {"competingWorkSinceFork", derived.spanWorkE.GetHex()},
            {"penalty", derived.penalty.GetHex()},
            {"requiredWork", derived.requiredWork.GetHex()},
            {"penaltyNum", u64s(v.pNum)},
            {"penaltyDen", u64s(v.pDen)},
            {"slackVsThreshold", std::to_string(v.relSlack)},
            {"accept", derived.accept},
            {"note", v.note},
        });
    }
    out["parking"] = parkArr;

    json finArr = json::array();
    for (const auto &v : finVecs) {
        const auto &s = findSched(scheds, v.schedule);
        BlockTicks bt(s.entries);
        const FinDerived derived = computeFin(bt, v);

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
            {"candidate", derived.candidate == parking_ticks::NO_BLOCK
                              ? json("none")
                              : json(u64s(derived.candidate))},
            {"finalizedBlock",
             derived.finalized ? json(u64s(derived.finalizedBlock))
                               : json("none")},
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
