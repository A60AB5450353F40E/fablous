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
// The rule under test is E > D + P with P = D >> 3 for d < 2400 and P = D for
// d >= 2400. The pins are: d itself (derived from the height pair through the
// schedule, so a height pair cannot go wrong without a failure), the penalty as
// an exact rational of D (P = D * pNum / pDen with the quotient floored, where
// pNum/pDen is 1/8 on the sub-cap arm and 1/1 on the cap arm, so the pin also
// names the arm), the competitor's span work relative to the threshold
// (relSlack = E - (D + P)), and the accept/reject boolean. Expected penalties
// are computed as (D * pNum) / pDen by integer division, which is deliberately
// not the shift the reference uses, so the two can only agree if the shift is
// the floor of D / 8.
//
// Most vectors sit exactly on the threshold: relSlack = 0 rejects (pinning the
// strict >), relSlack = 1 accepts. A few deliberately do not, and pin their
// margin instead: off-threshold ratios, and three pairs that hold (D, E) fixed
// and move only d across the lock-in, so the verdict flips on depth alone.
//
// Most spans are denominated in units of U = 5,760,000, a multiple of 8 chosen
// only to keep the numbers of earlier revisions of this file; D = k * U makes
// D / 8 integral, so those pins have no flooring to reason about. Vectors with
// D mod 8 of 1, 2, 3, 5 and 7 are included on purpose to pin the floor, one
// with D < 8 pins a zero penalty, and several push D past 64 bits, up to
// 2^255 - 1 on both arms, to pin the 256-bit path at the edge of its domain.
//
// Families:
//
//   - penalty-function depths: depths 1-4 on a uniform 600-tick schedule
//     (d = 600, 1200, 1800 on the sub-cap arm, d = 2400 on the cap arm). These
//     use a never-activated schedule, so they pin ParkingPenalty only and no
//     chain-level verdict follows from them: such a branch is governed by the
//     legacy count-keyed arm, which is out of scope for this module.
//   - 60-tick steady state: one block (d = 60), the shallowest depth the
//     parking trigger reaches (d = 120), the seventh and eighth blocks either
//     side of the first whole-block penalty (d = 420, 480), mid-band depths
//     (d = 1200, 1800), the last sub-cap block (d = 2340) and the lock-in
//     (d = 2400).
//   - Rounding: slack 0 / 1 pairs at D mod 8 of 0, 1 and 7 on small spans, a
//     span of less than eight units (P = 0), and a large span with D mod 8 = 2.
//   - Lock-in probes on a one-tick schedule: d = 2399 / 2400 / 2401 at slack
//     0 / 1 with an odd D, a pair that holds (D, E) fixed across 2399 / 2400,
//     and d = 1.
//   - Activation boundary: the handover itself (fork at H_a, tip at H_a + 1),
//     and true straddles where a fork below H_a meets a tip above it and the
//     span sums 600-tick intervals beneath the seam and 60-tick intervals above.
//     Fork H_a - 3 against tip H_a + 1 reads d = 1860 and is on the sub-cap arm
//     although it is four blocks deep; fork H_a - 4 reads d = 2460 and is on
//     the cap arm. The straddles are the case the (D, d) signature exists for.
//   - Same block count, heavier competitor: the comparison reduces to per-block
//     work, so the threshold is w_c / w_d > 9/8 at every sub-cap depth.
//   - Shorter but heavier competitor: with the competitor k blocks shorter the
//     threshold is (n / (n - k)) * 9/8 per block.
//   - 300-tick segment: the same tick depth as a 60-tick vector yields the same
//     penalty and verdict, and a span straddling the schedule entry reads 2100
//     ticks on one arm and 2400 on the other.
//   - Wide values and fork-base invariance.
//
// The property block re-derives the identities the documents lean on, stated as
// arithmetic on D alone: the sub-cap penalty equals floor(D / 8) and the three
// forms of the predicate agree, the cap penalty equals D at and beyond the
// lock-in, the penalty takes exactly those two values and so is monotone and
// never exceeds D, and the competing lead needed is 1 + floor(m / 8) blocks
// short of the lock-in and m + 1 at it, so a one-block lead stops sufficing at
// the 8th 60-tick block. Two of them are invariance checks rather than
// arithmetic: the fork's chainwork must not affect either the penalty or the
// verdict, and scaling both span works must not change the verdict away from
// the boundary. One is a guard on the straddle arithmetic itself, so the seam
// vectors' notes cannot drift if schedule semantics change, and one pins the
// arithmetic at the edge of the 256-bit domain.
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

// One unit of span work. A multiple of 8, so a span of k units has a sub-cap
// penalty of exactly k * U / 8 with nothing floored away. The value is kept
// from earlier revisions of this file; nothing in the rule depends on it.
constexpr uint64_t U = 5'760'000;
static_assert(U % 8 == 0);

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

// Span works past 64 bits, as 64 hex characters. Each is written out rather
// than computed, so the pins do not lean on the arithmetic under test.
// 2^200 + 7, and its sub-cap threshold D + (D >> 3) = 2^200 + 2^197 + 7.
constexpr const char *WIDE_D_2_200_PLUS_7 =
    "0000000000000100000000000000000000000000000000000000000000000007";
constexpr const char *WIDE_E_2_200_THRESHOLD =
    "0000000000000120000000000000000000000000000000000000000000000007";
constexpr const char *WIDE_E_2_200_THRESHOLD_PLUS_1 =
    "0000000000000120000000000000000000000000000000000000000000000008";
// 2^255 - 1, the largest span for which the cap arm's D + D still fits; its
// sub-cap threshold 2^255 + 2^252 - 2 and its cap threshold 2^256 - 2.
constexpr const char *WIDE_D_2_255_MINUS_1 =
    "7fffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff";
constexpr const char *WIDE_E_2_255_SUB_CAP_THRESHOLD =
    "8ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffe";
constexpr const char *WIDE_E_2_255_SUB_CAP_THRESHOLD_PLUS_1 =
    "8fffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff";
constexpr const char *WIDE_E_2_255_CAP_THRESHOLD =
    "fffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffe";
constexpr const char *WIDE_E_2_255_CAP_THRESHOLD_PLUS_1 =
    "ffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffffff";

// Designated initialisers throughout, so a dropped or reordered field is a
// compile error rather than a silently shifted pin.
struct ParkVec {
    const char *name;
    const char *schedule;
    uint64_t fork;        // fork point height
    uint64_t defTip;      // defending tip height; d = T(defTip) - T(fork)
    uint64_t tickDepth;   // hand-derived d
    const char *forkWorkHex; // base chainwork at the fork (cancels)
    uint64_t workD = 0;   // defender's span work
    uint64_t workE = 0;   // competitor's span work
    // Spans past 64 bits: 64 hex characters, replacing workD / workE.
    const char *workDHex = nullptr;
    const char *workEHex = nullptr;
    uint64_t pNum;        // P = D * pNum / pDen, floored: 1/8 below the
    uint64_t pDen;        // lock-in, 1/1 at it and beyond
    int64_t relSlack;     // pinned E - (D + P); 0 rejects, 1 accepts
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
        // ratio unconditionally, so these are penalty-function vectors rather
        // than chain-level verdicts: a never-activated branch is governed by
        // the legacy count-keyed arm. With every block carrying U, that arm
        // asks for half a block at depths 1-2, one block at depth 3 and the
        // whole span from depth 4 on, so it agrees at depth 4 and is stricter
        // at depths 1-3, where it would flip the three accepts below.
        {.name = "penalty_depth1_reject", .schedule = "empty", .fork = 1000,
         .defTip = 1001, .tickDepth = 600, .forkWorkHex = BASE_ZERO, .workD = U,
         .workE = 6'480'000, .pNum = 1, .pDen = 8, .relSlack = 0,
         .accept = false,
         .note = "d=600: P = D/8 = U/8 = 720,000, so E == D + P = 6,480,000 "
                 "stays parked. Depth 1 is never parked (the trigger is "
                 "block-count, depth >= 2), so this pins the function only"},
        {.name = "penalty_depth1_accept", .schedule = "empty", .fork = 1000,
         .defTip = 1001, .tickDepth = 600, .forkWorkHex = BASE_ZERO, .workD = U,
         .workE = 6'480'001, .pNum = 1, .pDen = 8, .relSlack = 1,
         .accept = true,
         .note = "one unit above the threshold. The legacy arm would need "
                 "E > D + U/2 = 1.5U at this depth and reject, so the accept "
                 "pins the penalty function only"},
        {.name = "penalty_depth2_reject", .schedule = "empty", .fork = 1000,
         .defTip = 1002, .tickDepth = 1200, .forkWorkHex = BASE_ZERO,
         .workD = 2 * U, .workE = 12'960'000, .pNum = 1, .pDen = 8,
         .relSlack = 0, .accept = false,
         .note = "d=1200: P = D/8 = U/4 = 1,440,000; E == D + P stays parked"},
        {.name = "penalty_depth2_accept", .schedule = "empty", .fork = 1000,
         .defTip = 1002, .tickDepth = 1200, .forkWorkHex = BASE_ZERO,
         .workD = 2 * U, .workE = 12'960'001, .pNum = 1, .pDen = 8,
         .relSlack = 1, .accept = true,
         .note = "one unit above the threshold. The legacy arm would need "
                 "E > D + U/2 = 2.5U and reject, so the accept pins the "
                 "penalty function only"},
        {.name = "penalty_depth3_reject", .schedule = "empty", .fork = 1000,
         .defTip = 1003, .tickDepth = 1800, .forkWorkHex = BASE_ZERO,
         .workD = 3 * U, .workE = 19'440'000, .pNum = 1, .pDen = 8,
         .relSlack = 0, .accept = false,
         .note = "d=1800: P = D/8 = 3U/8 = 2,160,000, still the flat ratio: "
                 "three 600-tick blocks are short of the lock-in"},
        {.name = "penalty_depth3_accept", .schedule = "empty", .fork = 1000,
         .defTip = 1003, .tickDepth = 1800, .forkWorkHex = BASE_ZERO,
         .workD = 3 * U, .workE = 19'440'001, .pNum = 1, .pDen = 8,
         .relSlack = 1, .accept = true,
         .note = "one unit above the threshold. The legacy arm would need "
                 "E > D + U = 4U and reject, so the accept pins the penalty "
                 "function only"},
        {.name = "penalty_depth4_reject", .schedule = "empty", .fork = 1000,
         .defTip = 1004, .tickDepth = 2400, .forkWorkHex = BASE_ZERO,
         .workD = 4 * U, .workE = 46'080'000, .pNum = 1, .pDen = 1,
         .relSlack = 0, .accept = false,
         .note = "d=2400: P = D, the 2x rule; E == 2D stays parked"},
        {.name = "penalty_depth4_accept", .schedule = "empty", .fork = 1000,
         .defTip = 1004, .tickDepth = 2400, .forkWorkHex = BASE_ZERO,
         .workD = 4 * U, .workE = 46'080'001, .pNum = 1, .pDen = 1,
         .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},

        // ---- 60-tick steady state (activation at 1000, fork 1010) ----
        {.name = "t60_depth1_reject", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1011, .tickDepth = 60, .forkWorkHex = BASE_ZERO,
         .workD = 5'760'001, .workE = 6'480'001, .pNum = 1, .pDen = 8,
         .relSlack = 0, .accept = false,
         .note = "d=60, one 60-tick block, D = U + 1 so D mod 8 = 1: "
                 "P = floor(D/8) = 720,000 and the threshold is 6,480,001. "
                 "There is no floor band: the ratio is 1/8 from the first "
                 "tick. Depth 1 is never parked, so this pins the function"},
        {.name = "t60_depth1_accept", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1011, .tickDepth = 60, .forkWorkHex = BASE_ZERO,
         .workD = 5'760'001, .workE = 6'480'002, .pNum = 1, .pDen = 8,
         .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},
        {.name = "t60_depth2_reject", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1012, .tickDepth = 120, .forkWorkHex = BASE_ZERO,
         .workD = 2 * U, .workE = 12'960'000, .pNum = 1, .pDen = 8,
         .relSlack = 0, .accept = false,
         .note = "d=120, the shallowest depth the trigger parks: P = D/8 = "
                 "U/4 = 1,440,000, a quarter of one block's work, so two "
                 "equal-height tips need 12.5% more work across the span and "
                 "the depth-2 tie stays settled by work"},
        {.name = "t60_depth2_accept", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1012, .tickDepth = 120, .forkWorkHex = BASE_ZERO,
         .workD = 2 * U, .workE = 12'960'001, .pNum = 1, .pDen = 8,
         .relSlack = 1, .accept = true,
         .note = "one unit above the threshold: +12.5% per block clears it"},
        {.name = "t60_depth7_reject", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1017, .tickDepth = 420, .forkWorkHex = BASE_ZERO,
         .workD = 7 * U, .workE = 45'360'000, .pNum = 1, .pDen = 8,
         .relSlack = 0, .accept = false,
         .note = "d=420: P = 7U/8 = 5,040,000, still under one block's work, "
                 "so an eighth competing block of work U (E = 8U) would clear "
                 "it: the last depth at which a one-block lead suffices"},
        {.name = "t60_depth7_accept", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1017, .tickDepth = 420, .forkWorkHex = BASE_ZERO,
         .workD = 7 * U, .workE = 45'360'001, .pNum = 1, .pDen = 8,
         .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},
        {.name = "t60_depth8_reject", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1018, .tickDepth = 480, .forkWorkHex = BASE_ZERO,
         .workD = 8 * U, .workE = 51'840'000, .pNum = 1, .pDen = 8,
         .relSlack = 0, .accept = false,
         .note = "d=480, eight blocks: P = 8U/8 = U exactly, one whole block. "
                 "E = 9U is a one-block lead of equal-work blocks and sits "
                 "exactly on the threshold, so it stays parked: the first "
                 "depth at which a one-block lead stops sufficing"},
        {.name = "t60_depth8_accept", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1018, .tickDepth = 480, .forkWorkHex = BASE_ZERO,
         .workD = 8 * U, .workE = 51'840'001, .pNum = 1, .pDen = 8,
         .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},
        {.name = "t60_depth20_reject", .schedule = "activation_1K",
         .fork = 1010, .defTip = 1030, .tickDepth = 1200,
         .forkWorkHex = BASE_ZERO, .workD = 20 * U, .workE = 129'600'000,
         .pNum = 1, .pDen = 8, .relSlack = 0, .accept = false,
         .note = "d=1200: P = D/8 = 2.5U = 14,400,000"},
        {.name = "t60_depth20_accept", .schedule = "activation_1K",
         .fork = 1010, .defTip = 1030, .tickDepth = 1200,
         .forkWorkHex = BASE_ZERO, .workD = 20 * U, .workE = 129'600'001,
         .pNum = 1, .pDen = 8, .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},
        {.name = "t60_depth30_reject", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1040, .tickDepth = 1800, .forkWorkHex = BASE_ZERO,
         .workD = 30 * U, .workE = 194'400'000, .pNum = 1, .pDen = 8,
         .relSlack = 0, .accept = false,
         .note = "d=1800: P = D/8 = 3.75U = 21,600,000, so the threshold is "
                 "194,400,000"},
        {.name = "t60_depth30_accept", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1040, .tickDepth = 1800, .forkWorkHex = BASE_ZERO,
         .workD = 30 * U, .workE = 194'400'001, .pNum = 1, .pDen = 8,
         .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},
        {.name = "t60_depth39_reject", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1049, .tickDepth = 2340, .forkWorkHex = BASE_ZERO,
         .workD = 224'640'007, .workE = 252'720'007, .pNum = 1, .pDen = 8,
         .relSlack = 0, .accept = false,
         .note = "d=2340, the last 60-tick block short of the lock-in, with "
                 "D = 39U + 7 so D mod 8 = 7: P = floor(D/8) = 28,080,000, "
                 "the 7/8 of a unit floored away, not rounded up"},
        {.name = "t60_depth39_accept", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1049, .tickDepth = 2340, .forkWorkHex = BASE_ZERO,
         .workD = 224'640'007, .workE = 252'720'008, .pNum = 1, .pDen = 8,
         .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},
        {.name = "t60_cap2400_reject", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1050, .tickDepth = 2400, .forkWorkHex = BASE_ZERO,
         .workD = 40 * U, .workE = 460'800'000, .pNum = 1, .pDen = 1,
         .relSlack = 0, .accept = false,
         .note = "d=2400, forty 60-tick blocks: P = D = 40U"},
        {.name = "t60_cap2400_accept", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1050, .tickDepth = 2400, .forkWorkHex = BASE_ZERO,
         .workD = 40 * U, .workE = 460'800'001, .pNum = 1, .pDen = 1,
         .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},

        // ---- rounding of the sub-cap arm (60-tick, fork 1010, d = 120) ----
        // Small spans so the arithmetic is checkable by eye. P = D >> 3 is the
        // floor of D / 8; an implementation that rounds to nearest or up, or
        // that evaluates 9 * D / 8 in a narrower type, lands elsewhere.
        {.name = "round_mod0_reject", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1012, .tickDepth = 120, .forkWorkHex = BASE_ZERO, .workD = 16,
         .workE = 18, .pNum = 1, .pDen = 8, .relSlack = 0, .accept = false,
         .note = "D = 16, D mod 8 = 0: P = 2 exactly, threshold 18; E == 18 "
                 "stays parked"},
        {.name = "round_mod0_accept", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1012, .tickDepth = 120, .forkWorkHex = BASE_ZERO, .workD = 16,
         .workE = 19, .pNum = 1, .pDen = 8, .relSlack = 1, .accept = true,
         .note = "E = 19 is one unit above the threshold"},
        {.name = "round_mod1_reject", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1012, .tickDepth = 120, .forkWorkHex = BASE_ZERO, .workD = 17,
         .workE = 19, .pNum = 1, .pDen = 8, .relSlack = 0, .accept = false,
         .note = "D = 17, D mod 8 = 1: P = floor(17/8) = 2, threshold 19; a "
                 "ceiling would give P = 3 and threshold 20"},
        {.name = "round_mod1_accept", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1012, .tickDepth = 120, .forkWorkHex = BASE_ZERO, .workD = 17,
         .workE = 20, .pNum = 1, .pDen = 8, .relSlack = 1, .accept = true,
         .note = "E = 20 is accepted: 8E = 160 > 9D = 153. A ceiling "
                 "(threshold 20) would keep it parked"},
        {.name = "round_mod7_reject", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1012, .tickDepth = 120, .forkWorkHex = BASE_ZERO, .workD = 23,
         .workE = 25, .pNum = 1, .pDen = 8, .relSlack = 0, .accept = false,
         .note = "D = 23, D mod 8 = 7: P = floor(23/8) = 2, threshold 25; "
                 "8E = 200 < 9D = 207, so E == 25 stays parked"},
        {.name = "round_mod7_accept", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1012, .tickDepth = 120, .forkWorkHex = BASE_ZERO, .workD = 23,
         .workE = 26, .pNum = 1, .pDen = 8, .relSlack = 1, .accept = true,
         .note = "E = 26 is accepted: 8E = 208 > 9D = 207. Rounding to "
                 "nearest or up (P = 3, threshold 26) would keep it parked"},
        {.name = "tiny_span_reject", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1012, .tickDepth = 120, .forkWorkHex = BASE_ZERO, .workD = 7,
         .workE = 7, .pNum = 1, .pDen = 8, .relSlack = 0, .accept = false,
         .note = "D = 7 < 8: P = 0, so the threshold is D itself; E == D "
                 "still stays parked, because the comparison is strict"},
        {.name = "tiny_span_accept", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1012, .tickDepth = 120, .forkWorkHex = BASE_ZERO, .workD = 7,
         .workE = 8, .pNum = 1, .pDen = 8, .relSlack = 1, .accept = true,
         .note = "D = 7, P = 0: E = D + 1 is accepted"},
        {.name = "odd_span_reject", .schedule = "fine1", .fork = 1000,
         .defTip = 1700, .tickDepth = 700, .forkWorkHex = BASE_ZERO,
         .workD = 8'590'065'666ull, .workE = 9'663'823'874ull, .pNum = 1,
         .pDen = 8, .relSlack = 0, .accept = false,
         .note = "D = 8,590,065,666, past 32 bits with D mod 8 = 2, at "
                 "d = 700: P = floor(D/8) = 1,073,758,208 (remainder 2), "
                 "threshold 9,663,823,874"},
        {.name = "odd_span_accept", .schedule = "fine1", .fork = 1000,
         .defTip = 1700, .tickDepth = 700, .forkWorkHex = BASE_ZERO,
         .workD = 8'590'065'666ull, .workE = 9'663'823'875ull, .pNum = 1,
         .pDen = 8, .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},

        // ---- lock-in probes (one-tick schedule, so d is exact; fork 1000) ----
        // D = U + 1 is odd, so the sub-cap arm floors and the cap arm's 2D is
        // not a multiple of anything convenient.
        {.name = "lockin_2399_reject", .schedule = "fine1", .fork = 1000,
         .defTip = 3399, .tickDepth = 2399, .forkWorkHex = BASE_ZERO,
         .workD = 5'760'001, .workE = 6'480'001, .pNum = 1, .pDen = 8,
         .relSlack = 0, .accept = false,
         .note = "one tick short of the lock-in: still P = floor(D/8) = "
                 "720,000, threshold 6,480,001. Nothing ramps up on approach"},
        {.name = "lockin_2399_accept", .schedule = "fine1", .fork = 1000,
         .defTip = 3399, .tickDepth = 2399, .forkWorkHex = BASE_ZERO,
         .workD = 5'760'001, .workE = 6'480'002, .pNum = 1, .pDen = 8,
         .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},
        {.name = "lockin_2400_reject", .schedule = "fine1", .fork = 1000,
         .defTip = 3400, .tickDepth = 2400, .forkWorkHex = BASE_ZERO,
         .workD = 5'760'001, .workE = 11'520'002, .pNum = 1, .pDen = 1,
         .relSlack = 0, .accept = false,
         .note = "at the lock-in (d >= 2400 is inclusive): P = D, threshold "
                 "2D = 11,520,002"},
        {.name = "lockin_2400_accept", .schedule = "fine1", .fork = 1000,
         .defTip = 3400, .tickDepth = 2400, .forkWorkHex = BASE_ZERO,
         .workD = 5'760'001, .workE = 11'520'003, .pNum = 1, .pDen = 1,
         .relSlack = 1, .accept = true,
         .note = "E = 2D + 1 is accepted"},
        {.name = "lockin_2401_reject", .schedule = "fine1", .fork = 1000,
         .defTip = 3401, .tickDepth = 2401, .forkWorkHex = BASE_ZERO,
         .workD = 5'760'001, .workE = 11'520'002, .pNum = 1, .pDen = 1,
         .relSlack = 0, .accept = false,
         .note = "one tick past the lock-in: P is still exactly D"},
        {.name = "lockin_2401_accept", .schedule = "fine1", .fork = 1000,
         .defTip = 3401, .tickDepth = 2401, .forkWorkHex = BASE_ZERO,
         .workD = 5'760'001, .workE = 11'520'003, .pNum = 1, .pDen = 1,
         .relSlack = 1, .accept = true,
         .note = "E = 2D + 1 is accepted"},
        {.name = "lockin_flip_2399_accepted", .schedule = "fine1", .fork = 1000,
         .defTip = 3399, .tickDepth = 2399, .forkWorkHex = BASE_ZERO,
         .workD = 5'760'001, .workE = 8'640'000, .pNum = 1, .pDen = 8,
         .relSlack = 2'159'999, .accept = true,
         .note = "E = 1.5U lies strictly between D + floor(D/8) = 6,480,001 "
                 "and 2D = 11,520,002: accepted at d = 2399 with 2,159,999 "
                 "of slack. Same D and E as lockin_flip_2400_parked"},
        {.name = "lockin_flip_2400_parked", .schedule = "fine1", .fork = 1000,
         .defTip = 3400, .tickDepth = 2400, .forkWorkHex = BASE_ZERO,
         .workD = 5'760'001, .workE = 8'640'000, .pNum = 1, .pDen = 1,
         .relSlack = -2'880'002, .accept = false,
         .note = "the same D and E one tick deeper: parked, 2,880,002 short "
                 "of 2D. Only d changed, so this pair pins which side of "
                 "2400 the cap arm starts on"},
        {.name = "fine1_depth1_reject", .schedule = "fine1", .fork = 1000,
         .defTip = 1001, .tickDepth = 1, .forkWorkHex = BASE_ZERO,
         .workD = 5'760'007, .workE = 6'480'007, .pNum = 1, .pDen = 8,
         .relSlack = 0, .accept = false,
         .note = "d = 1, the smallest non-zero depth, D = U + 7: P = "
                 "floor(D/8) = 720,000. The ratio does not shrink with depth"},
        {.name = "fine1_depth1_accept", .schedule = "fine1", .fork = 1000,
         .defTip = 1001, .tickDepth = 1, .forkWorkHex = BASE_ZERO,
         .workD = 5'760'007, .workE = 6'480'008, .pNum = 1, .pDen = 8,
         .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},

        // ---- activation boundary (H_a = 1000 on activation_1K) ----
        // The defending tip is at H_a + 1 or later, so the ratio applies; d
        // sums 600-tick intervals below the seam and 60-tick intervals above.
        {.name = "seam_first_block_reject", .schedule = "activation_1K",
         .fork = 1000, .defTip = 1001, .tickDepth = 60,
         .forkWorkHex = BASE_ZERO, .workD = U, .workE = 6'480'000, .pNum = 1,
         .pDen = 8, .relSlack = 0, .accept = false,
         .note = "fork 1000, tip 1001: the first span whose defending tip is "
                 "past the activation block, so the ratio applies; d = T(1001) "
                 "- T(1000) = 60 and P = D/8. A tip at 1000 itself (H_a) "
                 "still takes the legacy count-keyed arm and is out of scope "
                 "here; that one block is what separates the two readings of "
                 "the handover predicate"},
        {.name = "seam_first_block_accept", .schedule = "activation_1K",
         .fork = 1000, .defTip = 1001, .tickDepth = 60,
         .forkWorkHex = BASE_ZERO, .workD = U, .workE = 6'480'001, .pNum = 1,
         .pDen = 8, .relSlack = 1, .accept = true,
         .note = "accept twin of seam_first_block_reject: one unit above "
                 "D + D/8"},
        {.name = "straddle_seam_reject", .schedule = "activation_1K",
         .fork = 999, .defTip = 1001, .tickDepth = 660,
         .forkWorkHex = BASE_ZERO, .workD = U, .workE = 6'480'000, .pNum = 1,
         .pDen = 8, .relSlack = 0, .accept = false,
         .note = "fork 999, tip 1001: d = T(1001) - T(999) = 600,060 - 599,400 "
                 "= 660, because block 1000 contributes 600 ticks and block "
                 "1001 contributes 60. Short of the lock-in, so P = D/8 = "
                 "720,000 at D = U, and E == D + P stays parked"},
        {.name = "straddle_seam_accept", .schedule = "activation_1K",
         .fork = 999, .defTip = 1001, .tickDepth = 660,
         .forkWorkHex = BASE_ZERO, .workD = U, .workE = 6'480'001, .pNum = 1,
         .pDen = 8, .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},
        {.name = "straddle_interior_reject", .schedule = "activation_1K",
         .fork = 998, .defTip = 1002, .tickDepth = 1320,
         .forkWorkHex = BASE_ZERO, .workD = 11'520'003, .workE = 12'960'003,
         .pNum = 1, .pDen = 8, .relSlack = 0, .accept = false,
         .note = "fork 998, tip 1002: d = 600,120 - 598,800 = 1,320, two "
                 "blocks either side of the seam; D = 2U + 3 (D mod 8 = 3), "
                 "so P = floor(D/8) = 1,440,000"},
        {.name = "straddle_interior_accept", .schedule = "activation_1K",
         .fork = 998, .defTip = 1002, .tickDepth = 1320,
         .forkWorkHex = BASE_ZERO, .workD = 11'520'003, .workE = 12'960'004,
         .pNum = 1, .pDen = 8, .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},
        {.name = "seam_fork_minus3_reject", .schedule = "activation_1K",
         .fork = 997, .defTip = 1001, .tickDepth = 1860,
         .forkWorkHex = BASE_ZERO, .workD = 23'040'001, .workE = 25'920'001,
         .pNum = 1, .pDen = 8, .relSlack = 0, .accept = false,
         .note = "fork H_a - 3, tip H_a + 1: d = 3 * 600 + 60 = 1,860, short "
                 "of the lock-in although the span is four blocks deep, so "
                 "the sub-cap arm applies: D = 4U + 1, P = floor(D/8) = "
                 "2,880,000. A rule keyed on a block count of four would "
                 "charge the whole span here"},
        {.name = "seam_fork_minus3_accept", .schedule = "activation_1K",
         .fork = 997, .defTip = 1001, .tickDepth = 1860,
         .forkWorkHex = BASE_ZERO, .workD = 23'040'001, .workE = 25'920'002,
         .pNum = 1, .pDen = 8, .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},
        {.name = "seam_fork_minus4_reject", .schedule = "activation_1K",
         .fork = 996, .defTip = 1001, .tickDepth = 2460,
         .forkWorkHex = BASE_ZERO, .workD = 28'800'001, .workE = 57'600'002,
         .pNum = 1, .pDen = 1, .relSlack = 0, .accept = false,
         .note = "fork H_a - 4, tip H_a + 1: d = 4 * 600 + 60 = 2,460, past "
                 "the lock-in, so the cap arm applies: D = 5U + 1, P = D, "
                 "threshold 2D = 57,600,002"},
        {.name = "seam_fork_minus4_accept", .schedule = "activation_1K",
         .fork = 996, .defTip = 1001, .tickDepth = 2460,
         .forkWorkHex = BASE_ZERO, .workD = 28'800'001, .workE = 57'600'003,
         .pNum = 1, .pDen = 1, .relSlack = 1, .accept = true,
         .note = "E = 2D + 1 is accepted"},
        {.name = "seam_flip_minus3_accepted", .schedule = "activation_1K",
         .fork = 997, .defTip = 1001, .tickDepth = 1860,
         .forkWorkHex = BASE_ZERO, .workD = 4 * U, .workE = 6 * U, .pNum = 1,
         .pDen = 8, .relSlack = 8'640'000, .accept = true,
         .note = "D = 4U, E = 6U at d = 1,860: the threshold is 4.5U, so "
                 "E = 1.5 D is accepted with 1.5U of slack. Same D and E as "
                 "seam_flip_minus4_parked"},
        {.name = "seam_flip_minus4_parked", .schedule = "activation_1K",
         .fork = 996, .defTip = 1001, .tickDepth = 2460,
         .forkWorkHex = BASE_ZERO, .workD = 4 * U, .workE = 6 * U, .pNum = 1,
         .pDen = 1, .relSlack = -11'520'000, .accept = false,
         .note = "the same D and E with the fork one 600-tick block lower: "
                 "d = 2,460, the threshold is 2D = 8U, and E = 6U is parked, "
                 "2U short. The spans are held equal on purpose, so only the "
                 "depth separates the two verdicts"},

        // ---- same block count, heavier competitor ----
        {.name = "same_count_3pct_rejected", .schedule = "activation_1K",
         .fork = 1010, .defTip = 1012, .tickDepth = 120,
         .forkWorkHex = BASE_ZERO, .workD = 2 * U, .workE = 11'865'600,
         .pNum = 1, .pDen = 8, .relSlack = -1'094'400, .accept = false,
         .note = "E/D = 1.03 per block against a 1.125 requirement: rejected, "
                 "and rejected at every depth, because the ratio never falls. "
                 "The slack pin is E - (D + P) = -1,094,400, i.e. 9.5% of D "
                 "short of the threshold"},
        {.name = "same_count_15pct_accepted", .schedule = "activation_1K",
         .fork = 1010, .defTip = 1012, .tickDepth = 120,
         .forkWorkHex = BASE_ZERO, .workD = 2 * U, .workE = 13'248'000,
         .pNum = 1, .pDen = 8, .relSlack = 288'000, .accept = true,
         .note = "E/D = 1.15 per block against a 1.125 requirement: accepted "
                 "with 288,000 of slack, 2.5% of D above the threshold"},

        // ---- shorter but heavier competitor ----
        {.name = "short_span2_of_depth3_reject", .schedule = "activation_1K",
         .fork = 1010, .defTip = 1013, .tickDepth = 180,
         .forkWorkHex = BASE_ZERO, .workD = 3 * U, .workE = 19'440'000,
         .pNum = 1, .pDen = 8, .relSlack = 0, .accept = false,
         .note = "defender at depth 3, competitor holds 2 blocks. The "
                 "requirement is E > 9D/8, i.e. (3/2) * 9/8 = 27/16 per "
                 "block: each competitor block must average 68.75% more work "
                 "than the defender's"},
        {.name = "short_span2_of_depth3_accept", .schedule = "activation_1K",
         .fork = 1010, .defTip = 1013, .tickDepth = 180,
         .forkWorkHex = BASE_ZERO, .workD = 3 * U, .workE = 19'440'001,
         .pNum = 1, .pDen = 8, .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},
        {.name = "short_span9_of_depth10_reject", .schedule = "activation_1K",
         .fork = 1010, .defTip = 1020, .tickDepth = 600,
         .forkWorkHex = BASE_ZERO, .workD = 10 * U, .workE = 64'800'000,
         .pNum = 1, .pDen = 8, .relSlack = 0, .accept = false,
         .note = "defender at depth 10 against a 9-block competitor: "
                 "E > 9D/8 is (10/9) * 9/8 = 1.25 per block, 25% more work "
                 "per competitor block. d = 600 is not a boundary of the "
                 "rule: the penalty is D/8 on both sides of it"},
        {.name = "short_span9_of_depth10_accept", .schedule = "activation_1K",
         .fork = 1010, .defTip = 1020, .tickDepth = 600,
         .forkWorkHex = BASE_ZERO, .workD = 10 * U, .workE = 64'800'001,
         .pNum = 1, .pDen = 8, .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},

        // ---- 300-tick segment ----
        // Same (D, d) as t60_depth20_reject, reached on a different schedule:
        // the rule reads ticks, so penalty and verdict are identical.
        {.name = "mixed300_depth4_reject", .schedule = "mixed300", .fork = 101,
         .defTip = 105, .tickDepth = 1200, .forkWorkHex = BASE_ZERO,
         .workD = 20 * U, .workE = 129'600'000, .pNum = 1, .pDen = 8,
         .relSlack = 0, .accept = false,
         .note = "d = T(105) - T(101) = 61,500 - 60,300 = 1,200 on a 300-tick "
                 "segment: identical penalty and verdict to "
                 "t60_depth20_reject at the same tick depth on a 60-tick "
                 "schedule"},
        {.name = "mixed300_depth4_accept", .schedule = "mixed300", .fork = 101,
         .defTip = 105, .tickDepth = 1200, .forkWorkHex = BASE_ZERO,
         .workD = 20 * U, .workE = 129'600'001, .pNum = 1, .pDen = 8,
         .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},
        // A span straddling the schedule entry at 100: two 600-tick blocks
        // below it, then 300-tick blocks.
        {.name = "mixed300_straddle_2100_reject", .schedule = "mixed300",
         .fork = 98, .defTip = 103, .tickDepth = 2100,
         .forkWorkHex = BASE_ZERO, .workD = 40'320'005, .workE = 45'360'005,
         .pNum = 1, .pDen = 8, .relSlack = 0, .accept = false,
         .note = "d = T(103) - T(98) = 60,900 - 58,800 = 2,100 = 2 * 600 + "
                 "3 * 300, five blocks deep and short of the lock-in: "
                 "D = 7U + 5 (D mod 8 = 5), P = floor(D/8) = 5,040,000"},
        {.name = "mixed300_straddle_2100_accept", .schedule = "mixed300",
         .fork = 98, .defTip = 103, .tickDepth = 2100,
         .forkWorkHex = BASE_ZERO, .workD = 40'320'005, .workE = 45'360'006,
         .pNum = 1, .pDen = 8, .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},
        {.name = "mixed300_straddle_2400_reject", .schedule = "mixed300",
         .fork = 98, .defTip = 104, .tickDepth = 2400,
         .forkWorkHex = BASE_ZERO, .workD = 40'320'005, .workE = 80'640'010,
         .pNum = 1, .pDen = 1, .relSlack = 0, .accept = false,
         .note = "one 300-tick block deeper: d = 61,200 - 58,800 = 2,400, "
                 "exactly the lock-in, reached in six blocks: P = D, "
                 "threshold 2D = 80,640,010"},
        {.name = "mixed300_straddle_2400_accept", .schedule = "mixed300",
         .fork = 98, .defTip = 104, .tickDepth = 2400,
         .forkWorkHex = BASE_ZERO, .workD = 40'320'005, .workE = 80'640'011,
         .pNum = 1, .pDen = 1, .relSlack = 1, .accept = true,
         .note = "E = 2D + 1 is accepted"},

        // ---- wide values ----
        {.name = "wide_span_reject", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1012, .tickDepth = 120, .forkWorkHex = BASE_ZERO,
         .workD = 16'000'000'000'000'000'000ull,
         .workE = 18'000'000'000'000'000'000ull, .pNum = 1, .pDen = 8,
         .relSlack = 0, .accept = false,
         .note = "D = 1.6e19, close to 2^64: P = D/8 = 2e18 exactly and the "
                 "threshold 1.8e19 still fits 64 bits, where 9 * D would not"},
        {.name = "wide_span_accept", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1012, .tickDepth = 120, .forkWorkHex = BASE_ZERO,
         .workD = 16'000'000'000'000'000'000ull,
         .workE = 18'000'000'000'000'000'001ull, .pNum = 1, .pDen = 8,
         .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},
        {.name = "wide_2_200_reject", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1012, .tickDepth = 120, .forkWorkHex = BASE_ZERO,
         .workDHex = WIDE_D_2_200_PLUS_7, .workEHex = WIDE_E_2_200_THRESHOLD,
         .pNum = 1, .pDen = 8, .relSlack = 0, .accept = false,
         .note = "D = 2^200 + 7 (D mod 8 = 7): P = floor(D/8) = 2^197, "
                 "threshold 2^200 + 2^197 + 7. The shift crosses limb "
                 "boundaries and the low 7 is floored away"},
        {.name = "wide_2_200_accept", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1012, .tickDepth = 120, .forkWorkHex = BASE_ZERO,
         .workDHex = WIDE_D_2_200_PLUS_7,
         .workEHex = WIDE_E_2_200_THRESHOLD_PLUS_1, .pNum = 1, .pDen = 8,
         .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},
        {.name = "wide_2_255_sub_cap_reject", .schedule = "activation_1K",
         .fork = 1010, .defTip = 1012, .tickDepth = 120,
         .forkWorkHex = BASE_ZERO, .workDHex = WIDE_D_2_255_MINUS_1,
         .workEHex = WIDE_E_2_255_SUB_CAP_THRESHOLD, .pNum = 1, .pDen = 8,
         .relSlack = 0, .accept = false,
         .note = "D = 2^255 - 1 (D mod 8 = 7) on the sub-cap arm: P = "
                 "2^252 - 1, threshold 2^255 + 2^252 - 2. Shift-and-add is "
                 "exact here; 9 * D would wrap 256 bits"},
        {.name = "wide_2_255_sub_cap_accept", .schedule = "activation_1K",
         .fork = 1010, .defTip = 1012, .tickDepth = 120,
         .forkWorkHex = BASE_ZERO, .workDHex = WIDE_D_2_255_MINUS_1,
         .workEHex = WIDE_E_2_255_SUB_CAP_THRESHOLD_PLUS_1, .pNum = 1,
         .pDen = 8, .relSlack = 1, .accept = true,
         .note = "one unit above the threshold"},
        {.name = "wide_2_255_cap_reject", .schedule = "activation_1K",
         .fork = 1010, .defTip = 1050, .tickDepth = 2400,
         .forkWorkHex = BASE_ZERO, .workDHex = WIDE_D_2_255_MINUS_1,
         .workEHex = WIDE_E_2_255_CAP_THRESHOLD, .pNum = 1, .pDen = 1,
         .relSlack = 0, .accept = false,
         .note = "D = 2^255 - 1 on the cap arm, the largest span whose 2D "
                 "fits: threshold 2D = 2^256 - 2, no wrap; E == 2D stays "
                 "parked"},
        {.name = "wide_2_255_cap_accept", .schedule = "activation_1K",
         .fork = 1010, .defTip = 1050, .tickDepth = 2400,
         .forkWorkHex = BASE_ZERO, .workDHex = WIDE_D_2_255_MINUS_1,
         .workEHex = WIDE_E_2_255_CAP_THRESHOLD_PLUS_1, .pNum = 1, .pDen = 1,
         .relSlack = 1, .accept = true,
         .note = "E = 2D + 1 = 2^256 - 1, the largest representable "
                 "chainwork, is accepted"},

        // ---- the fork's chainwork cancels ----
        {.name = "base_huge_reject", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1012, .tickDepth = 120, .forkWorkHex = BASE_HUGE,
         .workD = 2 * U, .workE = 12'960'000, .pNum = 1, .pDen = 8,
         .relSlack = 0, .accept = false,
         .note = "same spans and depth as t60_depth2_reject with a huge "
                 "base: same penalty, same verdict"},
        {.name = "base_huge_accept", .schedule = "activation_1K", .fork = 1010,
         .defTip = 1012, .tickDepth = 120, .forkWorkHex = BASE_HUGE,
         .workD = 2 * U, .workE = 12'960'001, .pNum = 1, .pDen = 8,
         .relSlack = 1, .accept = true,
         .note = "same spans and depth as t60_depth2_accept with a huge "
                 "base: the penalty is a share of the span, not of the total"},
        {.name = "base_huge_odd_reject", .schedule = "activation_1K",
         .fork = 1010, .defTip = 1012, .tickDepth = 120,
         .forkWorkHex = BASE_HUGE_ODD, .workD = 2 * U, .workE = 12'960'000,
         .pNum = 1, .pDen = 8, .relSlack = 0, .accept = false,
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
    bool accept = false;
};

ParkDerived computePark(const BlockTicks &bt, const ParkVec &v) {
    ParkDerived derived;
    derived.forkChainWork = parseWork(v.forkWorkHex);
    derived.spanWorkD =
        v.workDHex ? parseWork(v.workDHex) : arith_uint256(v.workD);
    derived.spanWorkE =
        v.workEHex ? parseWork(v.workEHex) : arith_uint256(v.workE);
    // The fork's chainwork cancels, but the evaluator takes absolute totals,
    // so it is carried explicitly rather than assumed zero.
    derived.tipChainWork = derived.forkChainWork + derived.spanWorkD;
    derived.competingChainWork = derived.forkChainWork + derived.spanWorkE;
    derived.tickDepth = bt.HeightToTick(v.defTip) - bt.HeightToTick(v.fork);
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
    const arith_uint256 eight(uint64_t(8));
    const arith_uint256 zero{};
    const uint64_t lockIn = parking_ticks::PARKING_LOCK_IN_TICKS;

    // Spans the arithmetic identities are checked on: every residue mod 8,
    // values either side of 2^32 and 2^64, and the edge of the domain.
    std::vector<arith_uint256> spans;
    for (uint64_t k : {0ull, 1ull, 7ull, 8ull, 9ull, 15ull, 16ull, 17ull,
                       18ull, 19ull, 20ull, 21ull, 22ull, 23ull, 12345ull,
                       4'294'967'295ull, 4'294'967'296ull, 8'590'065'666ull,
                       16'000'000'000'000'000'000ull,
                       18'446'744'073'709'551'615ull}) {
        spans.push_back(arith_uint256(k));
    }
    spans.push_back(parseWork(WIDE_D_2_200_PLUS_7));
    spans.push_back(parseWork(WIDE_D_2_255_MINUS_1));

    // Short of the lock-in the penalty is floor(D / 8), stated here with a
    // division so it does not lean on the shift, at the first tick, the last
    // tick before the lock-in and in between.
    for (const arith_uint256 &D : spans) {
        for (uint64_t d : {0ull, 1ull, 60ull, 599ull, 600ull, 601ull, 2399ull}) {
            expectTrue(r, "prop_sub_cap_is_floor_eighth",
                       "penalty == floor(D / 8) for d < 2400",
                       parking_ticks::ParkingPenalty(D, zero, d) == D / eight);
        }
    }
    // At the lock-in and beyond it is exactly D, however deep.
    for (const arith_uint256 &D : spans) {
        for (uint64_t d : {2400ull, 2401ull, 6000ull, 1'000'000'000ull,
                           18'446'744'073'709'551'615ull}) {
            expectTrue(r, "prop_cap_is_D", "penalty == D for d >= 2400",
                       parking_ticks::ParkingPenalty(D, zero, d) == D);
        }
    }

    // The three forms of the sub-cap predicate are one predicate: for integer
    // D and E, E > D + (D >> 3), E > floor(9D / 8) and 8E > 9D agree.
    // Exhaustive on a small grid that covers every residue of D mod 8 and
    // every E from 0 past 2D.
    bool formsAgree = true;
    for (uint64_t D = 0; D <= 80; ++D) {
        const arith_uint256 threshold = parking_ticks::RequiredWorkToUnpark(
            arith_uint256(D), zero, 120);
        if (!(threshold == arith_uint256((9 * D) / 8))) {
            formsAgree = false;
        }
        for (uint64_t E = 0; E <= 2 * D + 2; ++E) {
            const bool viaShift =
                parking_ticks::CanUnpark(arith_uint256(E), threshold);
            if (viaShift != (8 * E > 9 * D) || viaShift != (E > (9 * D) / 8)) {
                formsAgree = false;
            }
        }
    }
    expectTrue(r, "prop_predicate_forms_agree",
               "E > D + (D >> 3), E > floor(9D/8) and 8E > 9D agree",
               formsAgree);

    // Two arms and nothing else, swept tick by tick across the lock-in with an
    // odd span: no floor band, no interpolation, one step. Monotone in depth
    // and never more than D follow, and are checked directly as well.
    const arith_uint256 D = arith_uint256(U + 5);
    arith_uint256 prevPenalty;
    bool twoArms = true;
    bool monotone = true;
    bool bounded = true;
    for (uint64_t d = 0; d <= 2500; ++d) {
        const arith_uint256 p = parking_ticks::ParkingPenalty(D, zero, d);
        if (!(p == (d < lockIn ? D / eight : D))) {
            twoArms = false;
        }
        if (d > 0 && p < prevPenalty) {
            monotone = false;
        }
        if (p > D) {
            bounded = false;
        }
        prevPenalty = p;
    }
    expectTrue(r, "prop_two_arms_only",
               "penalty is floor(D/8) for every d < 2400 and D for every "
               "d >= 2400",
               twoArms);
    expectTrue(r, "prop_monotone_in_depth",
               "penalty is non-decreasing in depth", monotone);
    expectTrue(r, "prop_penalty_never_exceeds_D",
               "penalty <= D for every depth", bounded);

    // The competing lead needed, stated in whole equal-work blocks at 60 ticks:
    // against a defending span of m blocks the shortest competing span that is
    // accepted is m + 1 + floor(m / 8) blocks short of the lock-in (m < 40)
    // and 2m + 1 blocks at it. A one-block lead therefore suffices for m <= 7
    // and stops sufficing at the 8th block.
    bool leadOk = true;
    bool oneBlockLeadOk = true;
    for (uint64_t m = 1; m <= 45; ++m) {
        const arith_uint256 span = arith_uint256(U) * uint32_t(m);
        const arith_uint256 required =
            parking_ticks::RequiredWorkToUnpark(span, zero, 60 * m);
        uint64_t f = m;
        while (!parking_ticks::CanUnpark(arith_uint256(U) * uint32_t(f),
                                         required)) {
            ++f;
        }
        const uint64_t expectedLead = (m < 40) ? 1 + m / 8 : m + 1;
        if (f - m != expectedLead) {
            leadOk = false;
        }
        const bool oneMoreWins = parking_ticks::CanUnpark(
            arith_uint256(U) * uint32_t(m + 1), required);
        if (oneMoreWins != (m <= 7)) {
            oneBlockLeadOk = false;
        }
    }
    expectTrue(r, "prop_competing_lead",
               "lead needed is 1 + floor(m/8) blocks for m < 40 and m + 1 "
               "from m = 40",
               leadOk);
    expectTrue(r, "prop_first_whole_block_crossing",
               "a one-block lead wins for m <= 7 and loses from m = 8",
               oneBlockLeadOk);

    // Same tick depth, different schedule, same fraction of the span: the rule
    // is keyed to ticks, not to block counts.
    const BlockTicks legacy(std::vector<IntervalChange>{});
    const BlockTicks mixed({{100, 300}});
    const BlockTicks fast({{1000, 60}});
    const uint64_t dLegacy = legacy.HeightToTick(2) - legacy.HeightToTick(0);
    const uint64_t dMixed = mixed.HeightToTick(105) - mixed.HeightToTick(101);
    const uint64_t dFast = fast.HeightToTick(1030) - fast.HeightToTick(1010);
    const arith_uint256 DCross = arith_uint256(U) * uint32_t(20);
    expectTrue(r, "prop_same_depth_cross_schedule",
               "d = 1200 gives floor(D/8) on the 600-tick, 300-tick and "
               "60-tick schedules",
               dLegacy == 1200 && dMixed == 1200 && dFast == 1200 &&
                   parking_ticks::ParkingPenalty(DCross, zero, dLegacy) ==
                       DCross / eight &&
                   parking_ticks::ParkingPenalty(DCross, zero, dMixed) ==
                       DCross / eight &&
                   parking_ticks::ParkingPenalty(DCross, zero, dFast) ==
                       DCross / eight);

    // The lock-in is a tick amount, so the block count that reaches it depends
    // on the schedule: 4 blocks at 600 ticks, 8 at 300, 40 at 60.
    expectTrue(r, "prop_lock_in_block_counts",
               "2400 ticks is 4, 8 and 40 blocks on the 600-, 300- and "
               "60-tick schedules",
               legacy.HeightToTick(4) - legacy.HeightToTick(0) == lockIn &&
                   legacy.HeightToTick(3) - legacy.HeightToTick(0) < lockIn &&
                   mixed.HeightToTick(109) - mixed.HeightToTick(101) == lockIn &&
                   mixed.HeightToTick(108) - mixed.HeightToTick(101) < lockIn &&
                   fast.HeightToTick(1050) - fast.HeightToTick(1010) == lockIn &&
                   fast.HeightToTick(1049) - fast.HeightToTick(1010) < lockIn);

    // The straddle arithmetic the seam vectors rest on: on the 1-minute
    // schedule a span with H_a inside it sums 600-tick intervals below the seam
    // and 60-tick intervals above. Guards the notes against schedule drift.
    expectTrue(r, "prop_straddle_depth",
               "T(1001)-T(999) == 660, T(1002)-T(998) == 1320, "
               "T(1001)-T(997) == 1860 and T(1001)-T(996) == 2460",
               fast.HeightToTick(1001) - fast.HeightToTick(999) == 660 &&
                   fast.HeightToTick(1002) - fast.HeightToTick(998) == 1320 &&
                   fast.HeightToTick(1001) - fast.HeightToTick(997) == 1860 &&
                   fast.HeightToTick(1001) - fast.HeightToTick(996) == 2460);

    // The fork's chainwork must not affect the penalty or the verdict, at any
    // base, including one whose low bits are set.
    const arith_uint256 spanD = arith_uint256(U) * uint32_t(2);
    const arith_uint256 spanE = spanD + spanD / eight;
    for (const char *baseHex : {BASE_ZERO, BASE_HUGE, BASE_HUGE_ODD}) {
        const arith_uint256 base = parseWork(baseHex);
        const arith_uint256 p =
            parking_ticks::ParkingPenalty(base + spanD, base, 120);
        const arith_uint256 required =
            parking_ticks::RequiredWorkToUnpark(base + spanD, base, 120);
        expectTrue(r, "prop_fork_base_cancels",
                   "penalty and verdict are independent of the fork's work",
                   p == spanD / eight &&
                       parking_ticks::CanUnpark(base + spanE, required) ==
                           false &&
                       parking_ticks::CanUnpark(base + spanE + arith_uint256(1),
                                                required) == true);
    }

    // Scaling both spans must not move a comfortable verdict.
    for (uint64_t k : {1ull, 3ull, 97ull}) {
        const arith_uint256 dScaled = arith_uint256(U) * uint32_t(2) * uint32_t(k);
        const arith_uint256 eRejected = dScaled * uint64_t(103) / uint64_t(100);
        const arith_uint256 eAccepted = dScaled * uint64_t(115) / uint64_t(100);
        const arith_uint256 required =
            parking_ticks::RequiredWorkToUnpark(dScaled, zero, 120);
        expectTrue(r, "prop_span_scaling_invariance",
                   "a 1.03 ratio is rejected and a 1.15 ratio accepted at "
                   "every scale",
                   parking_ticks::CanUnpark(eRejected, required) == false &&
                       parking_ticks::CanUnpark(eAccepted, required) == true);
    }

    // The edge of the 256-bit domain: with the fork at zero and D = 2^255 - 1,
    // the cap arm's threshold is 2^256 - 2 and the sub-cap arm's is
    // 2^255 + 2^252 - 2, both exact, against hex written out by hand.
    const arith_uint256 dEdge = parseWork(WIDE_D_2_255_MINUS_1);
    expectTrue(r, "prop_domain_edge_exact",
               "D = 2^255 - 1 gives thresholds 2^255 + 2^252 - 2 and "
               "2^256 - 2 without wrapping",
               parking_ticks::RequiredWorkToUnpark(dEdge, zero, 2399) ==
                       parseWork(WIDE_E_2_255_SUB_CAP_THRESHOLD) &&
                   parking_ticks::RequiredWorkToUnpark(dEdge, zero, 2400) ==
                       parseWork(WIDE_E_2_255_CAP_THRESHOLD) &&
                   parking_ticks::RequiredWorkToUnpark(dEdge, zero, 2400) >
                       dEdge);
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
        // The arm is pinned by hand and must match the depth pinned by hand:
        // 1/8 short of the lock-in, 1/1 at it and beyond.
        const bool subCap = v.tickDepth < 2400;
        if (v.pNum != 1 || v.pDen != (subCap ? 8u : 1u)) {
            reportMismatch(r, v.name, "penalty ratio", subCap ? "1/8" : "1/1",
                           std::to_string(v.pNum) + "/" +
                               std::to_string(v.pDen));
            ok = false;
        }
        // By division, not by the shift the reference uses. pNum is 1, so the
        // product cannot wrap whatever the span.
        const arith_uint256 expectedPenalty =
            (derived.spanWorkD * arith_uint256(v.pNum)) /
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
        "tip's chainwork strictly exceeds requiredWork; penalty P = D >> 3, "
        "i.e. floor(D / 8), for tickDepth < 2400 and P = D for "
        "tickDepth >= 2400, where D = tipChainWork - forkChainWork and "
        "tickDepth is the divergence depth in ticks on the defending branch's "
        "schedule. Equivalently, with E the competing branch's work since the "
        "fork, accepted iff E > D + P. The rule reads only (D, tickDepth), so "
        "the vectors carry the fork's chainwork (which cancels), the "
        "defender's span work and the competitor's span work directly, and "
        "heights only serve to derive the tick depth through a schedule. No "
        "block's work is computed and no nBits value is used. "
        "penaltyNum/penaltyDen express P as D*num/den with the quotient "
        "floored, 1/8 short of the lock-in and 1/1 at it and beyond, so they "
        "also name the arm; slackVsThreshold pins "
        "competingWorkSinceFork - (D + penalty): the vectors that sit on the "
        "threshold use 0 to reject (pinning the strict >) and 1 to accept, "
        "while vectors that deliberately sit away from it pin their margin. "
        "The lockin_flip_*, seam_flip_* pairs hold D and E fixed and change "
        "only the depth. The penalty_depth* vectors use the never-activated "
        "`empty` schedule, so they pin the penalty function only: a "
        "chain-level verdict at those depths comes from the legacy arm, which "
        "would flip penalty_depth1_accept, penalty_depth2_accept and "
        "penalty_depth3_accept. Every other parking vector has its defending "
        "tip above its schedule's entry height. A span may straddle a schedule "
        "entry, including the activation boundary, as long as H_a + 1 is part "
        "of the defending branch (height(def) >= H_a + 1); the legacy "
        "count-keyed penalty for a tip still at or below H_a "
        "(height(def) <= H_a) is out of scope here. The wide_2_255_* vectors "
        "use D = 2^255 - 1 with the fork at zero, the largest span for which "
        "tipChainWork + D does not exceed 256 bits. "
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
        {"PARKING_LOCK_IN_TICKS", u64s(parking_ticks::PARKING_LOCK_IN_TICKS)},
        {"PARKING_SUB_CAP_SHIFT", u64s(parking_ticks::PARKING_SUB_CAP_SHIFT)},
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
