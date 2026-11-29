// implementation-cpp/src/asert_ticks_test.cpp
// Copyright (c) 2009-2010 Satoshi Nakamoto
// Copyright (c) 2009-2016 The Bitcoin Core developers
// Copyright (c) 2017-2020 The Bitcoin developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

// ASERT (ticks variant) golden-vector self-test and vector generator.
//
// Self-test mode (default) verifies asert_ticks::CalculateASERT against the
// golden vectors reproduced verbatim from BCHN's pow_tests.cpp
// (calculate_asert_test::calculate_args), re-expressed in tick form:
//
//   tickDelta             = 600 * heightDiff
//   anchorIdealBlockTime  = 600
//   nextIdealBlockTime    = 600
//   nTimeDiff             = 600 + timeDiff   (parent_time_diff == 600)
//
// The 600s golden vectors are BCHN's own (independent ground truth).
// The generator additionally derives a 60s variant of every golden vector by
// scaling its expected target by exactly 10 and clamping to powLimit
// (nextIdealBlockTime = 60, everything else unchanged); this exercises the
// 600/60 interval ratio across every golden scenario, including the
// clamp/overflow edge rows. The two underflow-to-zero rows (calc_args[10] and
// calc_args[11], skip60) are exempt: their 600s pre-clamp target underflowed
// to zero and was floored to 1, so the simple 10x derivation does not apply
// (their 60s result is also 1, not 10).
//
// Generator mode (--generate) first runs the self-test, then emits the golden
// vectors plus tick-specific vectors (anchor steady state, activation
// boundary, negative/positive solvetime, testnet half-life, interval-ratio
// overflow guard) and end-to-end wrapper vectors for
// GetNextASERTWorkRequired (testnet min-difficulty boundary, flag gating,
// tickDelta plumbing) as JSON for BCHN to consume. The golden vectors carry
// independent hardcoded expectations; the tick-specific vectors carry
// analytic expectations; the wrapper vectors carry hand-derived nBits pins
// except one testnet-half-life reference row; testnet half-life vectors are
// reference output with no independent golden.
//
// The wrapper vectors pin GetNextASERTWorkRequired as a whole entry point: the
// testnet min-difficulty branch is strict (>) at
// nNextBlockTime > nPrevBlockTime + 2 * nextIdealBlockTime, with the threshold
// derived from the schedule (1200 s at 600-tick, 120 s at 60-tick) rather than
// a constant; the fPowAllowMinDifficultyBlocks gate routes the same timestamp
// to powLimit or to the ASERT path; and tickDelta is derived from nPrevTick
// minus the anchor's stored tick (exercised with both a zero and a non-zero
// anchor tick). The exit targets are exactly powLimit (0x1d00ffff), 2^200
// (0x1a010000), or 10*2^200 (0x1a0a0000).

#include "asert_ticks.h"

#include <CLI/CLI.hpp>
#include <nlohmann/json.hpp>

#include <cstdint>
#include <cstring>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

using namespace asert_ticks;
using json = nlohmann::ordered_json;

namespace {

// Hex literals are chunked in 8-nibble groups so the length is auditable.
// Every group after the first "00000000" holds 8 nibbles; the final short
// group balances the total to 64 characters (256 bits).

constexpr const char* POW_LIMIT_HEX =
    "00000000"
    "ffffffff" "ffffffff" "ffffffff" "ffffffff"
    "ffffffff" "ffffffff" "ffffffff";

// powLimit >> 1
constexpr const char* POW_1_HEX =
    "00000000"
    "7fffffff"
    "ffffffff" "ffffffff" "ffffffff"
    "ffffffff" "ffffffff" "ffffffff";

// powLimit >> 2
constexpr const char* POW_2_HEX =
    "00000000"
    "3fffffff"
    "ffffffff" "ffffffff" "ffffffff"
    "ffffffff" "ffffffff" "ffffffff";

// powLimit >> 3
constexpr const char* POW_3_HEX =
    "00000000"
    "1fffffff"
    "ffffffff" "ffffffff" "ffffffff"
    "ffffffff" "ffffffff" "ffffffff";

// powLimit >> 4
constexpr const char* POW_4_HEX =
    "00000000"
    "0fffffff"
    "ffffffff" "ffffffff" "ffffffff"
    "ffffffff" "ffffffff" "ffffffff";

constexpr const char* ONE_HEX =
    "00000000" "00000000" "00000000" "00000000"
    "00000000" "00000000" "00000000" "00000001";

constexpr const char* TWO_HEX =
    "00000000" "00000000" "00000000" "00000000"
    "00000000" "00000000" "00000000" "00000002";

constexpr const char* THREE_HEX =
    "00000000" "00000000" "00000000" "00000000"
    "00000000" "00000000" "00000000" "00000003";

// BCHN SINGLE_300_TARGET (300s behind schedule at heightDiff 1).
constexpr const char* SINGLE_300_HEX =
    "00000000"
    "ffb1ffff"
    "ffffffff" "ffffffff" "ffffffff"
    "ffffffff" "ffffffff" "ffffffff";

// BCHN FUNNY_REF_TARGET, verbatim (60 hex chars; SetHex zero-pads the high
// 16 bits). Input only, so it is exempt from the 64-char guard.
constexpr const char* FUNNY_REF_HEX =
    "000000008000000000000000000fffffffffffffffffffffffffffffffffffff";

// 0xffff8 << 204 == 2^224 - 2^207 (nibbles 55..51 = "ffff8").
constexpr const char* ROW18_HEX =
    "00000000"   // nibbles 63..56
    "ffff8"      // nibbles 55..51
    "00000000"   // nibbles 50..43
    "00000000"   // nibbles 42..35
    "00000000"   // nibbles 34..27
    "00000000"   // nibbles 26..19
    "00000000"   // nibbles 18..11
    "00000000"   // nibbles 10..3
    "000";       // nibbles 2..0

// 2^200 (byte 25 = 0x01)
constexpr const char* REF_2_200_HEX =
    "00000000"
    "0000"
    "01"
    "00000000" "00000000" "00000000"
    "00000000" "00000000" "00000000"
    "00";

// 10 * 2^200 == 2^203 + 2^201 (byte 25 = 0x0a)
constexpr const char* REF_10X2_200_HEX =
    "00000000"
    "0000"
    "0a"
    "00000000" "00000000" "00000000"
    "00000000" "00000000" "00000000"
    "00";

// 2^199 (byte 24 = 0x80)
constexpr const char* REF_2_199_HEX =
    "00000000"
    "000000"
    "80"
    "00000000" "00000000" "00000000"
    "00000000" "00000000" "00000000";

// 2^201 (byte 25 = 0x02)
constexpr const char* REF_2_201_HEX =
    "00000000"
    "0000"
    "02"
    "00000000" "00000000" "00000000"
    "00000000" "00000000" "00000000"
    "00";

// Compact (nBits) forms of the three exit targets the wrapper vectors use.
// Hand-derived: 2^200 -> 0x1a010000, 10*2^200 -> 0x1a0a0000, powLimit ->
// 0x1d00ffff.
constexpr uint32_t NBITS_2_200    = 0x1a010000u;
constexpr uint32_t NBITS_10X2_200 = 0x1a0a0000u;
constexpr uint32_t NBITS_POWLIMIT = 0x1d00ffffu;

struct Vec {
    const char* name;
    const char* refTarget;
    int64_t nTimeDiff;
    int64_t tickDelta;
    int64_t anchorIdealBlockTime;
    int64_t nextIdealBlockTime;
    int64_t nHalfLife;
    const char* expectedTarget;
    uint32_t expectednBits;
    // Underflow-to-zero rows: the 600s pre-clamp target was 0 and was floored
    // to 1, so the 10x 60s derivation does not apply (0 * 10 also floors to 1).
    bool skip60 = false;
};

// BCHN pow_tests.cpp calculate_args, re-expressed in tick form. All rows use
// mainnet half-life 172800 and uniform 600-tick intervals. nTimeDiff already
// includes the parent_time_diff of 600.
const std::vector<Vec> GOLDEN_VECS = {
    {"calc_args[00]", POW_LIMIT_HEX,      600,  172800, 600, 600, 172800, POW_1_HEX,      0x1c7fffff},
    {"calc_args[01]", POW_LIMIT_HEX,      600,  345600, 600, 600, 172800, POW_2_HEX,      0x1c3fffff},
    {"calc_args[02]", POW_1_HEX,          600,  172800, 600, 600, 172800, POW_2_HEX,      0x1c3fffff},
    {"calc_args[03]", POW_2_HEX,          600,  172800, 600, 600, 172800, POW_3_HEX,      0x1c1fffff},
    {"calc_args[04]", POW_3_HEX,          600,  172800, 600, 600, 172800, POW_4_HEX,      0x1c0fffff},
    {"calc_args[05]", POW_LIMIT_HEX,      600, 38361600, 600, 600, 172800, THREE_HEX,     0x01030000},
    {"calc_args[06]", POW_LIMIT_HEX,      600, 38433000, 600, 600, 172800, THREE_HEX,     0x01030000},
    {"calc_args[07]", POW_LIMIT_HEX,      600, 38433600, 600, 600, 172800, TWO_HEX,       0x01020000},
    {"calc_args[08]", POW_LIMIT_HEX,      600, 38533800, 600, 600, 172800, TWO_HEX,       0x01020000},
    {"calc_args[09]", POW_LIMIT_HEX,      600, 38534400, 600, 600, 172800, ONE_HEX,       0x01010000},
    {"calc_args[10]", POW_LIMIT_HEX,      600, 38707200, 600, 600, 172800, ONE_HEX,       0x01010000, true},
    {"calc_args[11]", ONE_HEX,            600, 38707200, 600, 600, 172800, ONE_HEX,       0x01010000, true},
    {"calc_args[12]", POW_LIMIT_HEX,   138840,        0, 600, 600, 172800, POW_LIMIT_HEX, 0x1d00ffff},
    {"calc_args[13]", ONE_HEX,        38707800,        0, 600, 600, 172800, POW_LIMIT_HEX, 0x1d00ffff},
    {"calc_args[14]", POW_LIMIT_HEX,      900,      600, 600, 600, 172800, SINGLE_300_HEX,0x1d00ffb1},
    {"calc_args[15]", FUNNY_REF_HEX,  5703000,        0, 600, 600, 172800, POW_LIMIT_HEX, 0x1d00ffff},
    {"calc_args[16]", ONE_HEX,        44237400,        0, 600, 600, 172800, POW_LIMIT_HEX, 0x1d00ffff},
    {"calc_args[17]", ONE_HEX,        38707799,        0, 600, 600, 172800, ROW18_HEX,     0x1d00ffff},
};

// Tick-specific vectors with analytic (hand-derivable) expectations.
// All tickDelta >= 0, matching asert_ticks' assert (== BCHN's nHeightDiff >= 0).
const std::vector<Vec> TICK_VECS = {
    // Anchor steady state: prev = anchor (tickDelta = 0), anchor mined on
    // schedule (nTimeDiff == its own interval), next interval == anchor
    // interval -> no drift. Proves the "+1" is the anchor's OWN interval: if
    // the base 600 (or a differing parent interval) were wrongly used, the
    // exponent would be non-zero and the target would drift.
    {"anchor_steady_600", REF_2_200_HEX, 600, 0, 600, 600, 172800,
     REF_2_200_HEX, 0x1a010000},
    {"anchor_steady_60", REF_2_200_HEX, 60, 0, 60, 60, 172800,
     REF_2_200_HEX, 0x1a010000},
    // Activation boundary: first 60-tick block after a 600-tick anchor, on
    // schedule -> exponent 0, ratio 600/60 -> target x10.
    {"activation_600_to_60", REF_2_200_HEX, 660, 60, 600, 60, 172800,
     REF_10X2_200_HEX, 0x1a0a0000},
    // Negative solvetime: 2 days behind schedule -> target halves.
    {"negative_solvetime_halve", REF_2_200_HEX, -172200, 0, 600, 600, 172800,
     REF_2_199_HEX, 0x1a008000},
    // Positive solvetime: 2 days ahead of schedule -> target doubles.
    {"positive_solvetime_double", REF_2_200_HEX, 173400, 0, 600, 600, 172800,
     REF_2_201_HEX, 0x1a020000},
    // Ratio guard, discriminating case. k = 600/75 = 8 is a power of two, so
    // the unguarded product is exactly 2^256 and wraps to 0; the floor then
    // yields target 1 (0x01010000). The guarded form clamps to powLimit.
    {"ratio_guard_wrap_low", REF_2_200_HEX, 9'159'000, 0, 600, 75, 172800,
     POW_LIMIT_HEX, 0x1d00ffff},
};

// End-to-end wrapper vectors for GetNextASERTWorkRequired. The anchor nBits is
// always 2^200 (0x1a010000) and the anchor's parent timestamp is always 0, so
// nTimeDiff == nPrevBlockTime. anchorTick is 0 except in the last vector,
// which exercises tickDelta = nPrevTick - anchor.nTick with a non-zero anchor
// tick.
struct WrapperVec {
    const char* name;
    bool allowMin;
    int64_t prevTime;
    int64_t nextTime;
    int64_t prevTick;
    int64_t nextIdeal;
    int64_t anchorTick;
    uint32_t anchorNBits;
    int64_t halfLife;
    uint32_t expectedNBits;
    const char* note;
};

const std::vector<WrapperVec> WRAPPER_VECS = {
    {"wrapper_min_600_below", true, 600, 1799, 0, 600, 0, NBITS_2_200, 172800, NBITS_2_200,
     "nextTime one second inside 2*600=1200: strict > routes to ASERT, on-schedule identity"},
    {"wrapper_min_600_at", true, 600, 1800, 0, 600, 0, NBITS_2_200, 172800, NBITS_2_200,
     "nextTime == prevTime + 2*600: not >, so ASERT path (reject side of the boundary)"},
    {"wrapper_min_600_above", true, 600, 1801, 0, 600, 0, NBITS_2_200, 172800, NBITS_POWLIMIT,
     "nextTime == prevTime + 2*600 + 1: min-difficulty, returns powLimit"},
    {"wrapper_min_600_off", false, 600, 1801, 0, 600, 0, NBITS_2_200, 172800, NBITS_2_200,
     "same over-threshold timestamp with the flag off: ASERT path, not powLimit"},
    {"wrapper_min_60_at", true, 600, 720, 0, 60, 0, NBITS_2_200, 172800, NBITS_10X2_200,
     "threshold is 2*60=120 from the schedule, not a constant 1200; on-boundary -> ASERT, ratio x10"},
    {"wrapper_min_60_above", true, 600, 721, 0, 60, 0, NBITS_2_200, 172800, NBITS_POWLIMIT,
     "60-tick block one second past 2*60=120: min-difficulty"},
    {"wrapper_min_60_off", false, 600, 721, 0, 60, 0, NBITS_2_200, 172800, NBITS_10X2_200,
     "over-threshold 60-tick timestamp with the flag off: ASERT path (ratio x10)"},
    {"wrapper_plumb_tickdelta60", false, 660, 721, 60, 60, 0, NBITS_2_200, 172800, NBITS_10X2_200,
     "tickDelta derived from nPrevTick (60), not from height; on-schedule -> ratio x10"},
    {"wrapper_anchor_nonzero_tick", false, 1200, 1260, 600000600, 60, 600000000, NBITS_2_200, 172800, NBITS_10X2_200,
     "anchor tick 600,000,000: tickDelta = 600; on-schedule -> ratio x10"},
};

std::string nbitsHex(uint32_t n) {
    std::ostringstream ss;
    ss << "0x" << std::hex << std::setw(8) << std::setfill('0') << n;
    return ss.str();
}

bool verify(const Vec& v, const arith_uint256& powLimit, bool verbose) {
    arith_uint256 expected(v.expectedTarget);
    arith_uint256 actual = CalculateASERT(
        arith_uint256(v.refTarget), v.nTimeDiff, v.tickDelta,
        v.anchorIdealBlockTime, v.nextIdealBlockTime, powLimit, v.nHalfLife);
    const uint32_t actualNBits = actual.GetCompact();
    const bool ok = (actual == expected) && (actualNBits == v.expectednBits);

    if (verbose) {
        std::cout << (ok ? "PASS " : "FAIL ") << v.name << "\n";
        if (!ok) {
            std::cout << "  actual   target=" << actual.GetHex()
                      << " nBits=" << nbitsHex(actualNBits) << "\n";
            std::cout << "  expected target=" << expected.GetHex()
                      << " nBits=" << nbitsHex(v.expectednBits) << "\n";
        }
    }
    return ok;
}

// 60s variant of a golden 600s vector: identical inputs except
// nextIdealBlockTime = 60. The expected target is clamp(target600 * 10,
// powLimit), because the ratio step multiplies by anchorIdeal/nextIdeal = 10
// before the final clamp. This is exact for every row except the two whose
// 600s pre-clamp target underflowed to zero and was floored to 1
// (calc_args[10] and [11]); those are skipped (skip60), since 0 * 10 = 0
// also floors to 1, so the simple 10x derivation does not apply.
bool verify60(const Vec& v, const arith_uint256& powLimit, bool verbose) {
    if (v.skip60) {
        if (verbose) {
            std::cout << "SKIP " << v.name
                      << "_60s (underflow-to-zero row; 600s target floored 0->1, 10x not applicable)\n";
        }
        return true;
    }

    arith_uint256 expected(v.expectedTarget);
    expected *= uint32_t(10);
    if (expected > powLimit) {
        expected = powLimit;
    }

    arith_uint256 actual = CalculateASERT(
        arith_uint256(v.refTarget), v.nTimeDiff, v.tickDelta,
        v.anchorIdealBlockTime, /*nextIdealBlockTime=*/60, powLimit,
        v.nHalfLife);
    const uint32_t actualNBits = actual.GetCompact();
    const uint32_t expectedNBits = expected.GetCompact();
    const bool ok = (actual == expected) && (actualNBits == expectedNBits);

    if (verbose) {
        const std::string name = std::string(v.name) + "_60s";
        std::cout << (ok ? "PASS " : "FAIL ") << name << "\n";
        if (!ok) {
            std::cout << "  actual   target=" << actual.GetHex()
                      << " nBits=" << nbitsHex(actualNBits) << "\n";
            std::cout << "  expected target=" << expected.GetHex()
                      << " nBits=" << nbitsHex(expectedNBits) << "\n";
        }
    }
    return ok;
}

// Build the ASERTParams a wrapper vector names. The anchor's parent timestamp
// is always 0 (so nTimeDiff == nPrevBlockTime) and its interval is always 600;
// only its tick varies between 0 and 600,000,000.
ASERTParams makeWrapperParams(const WrapperVec& v,
                              const arith_uint256& powLimit) {
    ASERTParams p;
    p.powLimit = powLimit;
    p.fPowAllowMinDifficultyBlocks = v.allowMin;
    p.nASERTHalfLife = v.halfLife;
    p.asertAnchorParams = {
        static_cast<int>(v.anchorTick / 600),   // nHeight (identity only)
        v.anchorNBits,                          // nBits
        /*nPrevBlockTime=*/int64_t{0},
        v.anchorTick,                           // nTick
        /*nBlockIntervalTime=*/int64_t{600},
    };
    return p;
}

bool verifyWrapper(const WrapperVec& v, const arith_uint256& powLimit,
                   bool verbose) {
    const ASERTParams params = makeWrapperParams(v, powLimit);
    const uint32_t actual = GetNextASERTWorkRequired(
        v.prevTime, v.nextTime, v.prevTick, v.nextIdeal, params);
    const bool ok = (actual == v.expectedNBits);

    if (verbose) {
        std::cout << (ok ? "PASS " : "FAIL ") << v.name << "\n";
        if (!ok) {
            std::cout << "  actual nBits=" << nbitsHex(actual)
                      << " expected=" << nbitsHex(v.expectedNBits) << "\n";
        }
    }
    return ok;
}

bool runEquivalenceCheck(const arith_uint256& powLimit) {
    // Activation at height 1,000,000 (last 600-tick block) used as the local
    // anchor: T(1M) = 600,000,000, interval 600, nPrevBlockTime = 0 (parent
    // of 1M), block 1M mined on schedule at t = 600.
    //
    // Scenario 1 (no faster blocks): block 1,000,001 is a 600-tick block that
    // arrives 30 min after 1M (t = 2400), i.e. 20 min late.
    // Scenario 2 (faster blocks): ten 60-tick blocks after 1M; the 10th
    // (block 1,000,010) arrives at the same t = 2400.
    //
    // Both prev blocks sit at T = 600,000,600 and t = 2400, so the schedule
    // drift is identical:
    //   nTimeDiff = 2400 - 0                   = 2400
    //   tickDelta = 600,000,600 - 600,000,000  = 600
    //   drift     = 2400 - (600 + 600)         = 1200 (20 min late)
    // The only difference is the next block's interval (600 vs 60), so the
    // target must be exactly 10x (difficulty exactly 1/10).
    const arith_uint256 ref(REF_2_200_HEX);
    const int64_t nTimeDiff = 2400;
    const int64_t tickDelta = 600;
    const int64_t anchorIdeal = 600;
    const int64_t halfLife = 172800;

    const arith_uint256 target600 = CalculateASERT(
        ref, nTimeDiff, tickDelta, anchorIdeal, /*nextIdeal=*/600, powLimit,
        halfLife);
    const arith_uint256 target60 = CalculateASERT(
        ref, nTimeDiff, tickDelta, anchorIdeal, /*nextIdeal=*/60, powLimit,
        halfLife);

    // Same ratio step the algorithm applies: * anchorIdeal / nextIdeal.
    const arith_uint256 expected =
        target600 * uint32_t(600) / arith_uint256(uint64_t(60));
    const bool ok = (target60 == expected);

    std::cout << (ok ? "PASS " : "FAIL ") << "equiv_activation_1M\n";
    std::cout << "  target_600 = " << target600.GetHex()
              << " nBits=" << nbitsHex(target600.GetCompact())
              << " difficulty=" << std::setprecision(16)
              << GetDifficulty(target600.GetCompact()) << "\n";
    std::cout << "  target_60  = " << target60.GetHex()
              << " nBits=" << nbitsHex(target60.GetCompact())
              << " difficulty=" << std::setprecision(16)
              << GetDifficulty(target60.GetCompact()) << "\n";
    if (!ok) {
        std::cout << "  expected (x10) = " << expected.GetHex() << "\n";
    }
    return ok;
}

int runSelfTest() {
    const arith_uint256 powLimit(POW_LIMIT_HEX);
    int failures = 0;

    // Catch any transcription error in the expected-target literals early.
    for (const Vec& v : GOLDEN_VECS) {
        if (std::strlen(v.expectedTarget) != 64) {
            std::cerr << "BAD LITERAL: " << v.name << " expectedTarget len "
                      << std::strlen(v.expectedTarget) << "\n";
            ++failures;
        }
    }
    for (const Vec& v : TICK_VECS) {
        if (std::strlen(v.expectedTarget) != 64) {
            std::cerr << "BAD LITERAL: " << v.name << " expectedTarget len "
                      << std::strlen(v.expectedTarget) << "\n";
            ++failures;
        }
    }

    std::cout << "golden vectors (600s, half-life 172800):\n";
    for (const Vec& v : GOLDEN_VECS) {
        if (!verify(v, powLimit, /*verbose=*/true)) {
            ++failures;
        }
    }
    std::cout << "golden vectors (60s, derived x10 from 600s):\n";
    for (const Vec& v : GOLDEN_VECS) {
        if (!verify60(v, powLimit, /*verbose=*/true)) {
            ++failures;
        }
    }
    std::cout << "tick-specific identity vectors:\n";
    for (const Vec& v : TICK_VECS) {
        if (!verify(v, powLimit, /*verbose=*/true)) {
            ++failures;
        }
    }
    std::cout << "wrapper (GetNextASERTWorkRequired) vectors:\n";
    for (const WrapperVec& v : WRAPPER_VECS) {
        if (!verifyWrapper(v, powLimit, /*verbose=*/true)) {
            ++failures;
        }
    }

    std::cout << "equivalence (activation at height 1,000,000):\n";
    if (!runEquivalenceCheck(powLimit)) {
        ++failures;
    }

    std::cout << (failures == 0
                      ? "ALL PASS\n"
                      : "FAILURES: " + std::to_string(failures) + "\n");
    return failures == 0 ? 0 : 1;
}

json makeVector(const char* name, const char* refHex, int64_t nTimeDiff,
                int64_t tickDelta, int64_t anchorIdeal, int64_t nextIdeal,
                int64_t halfLife, const arith_uint256& powLimit) {
    const arith_uint256 ref(refHex);
    const arith_uint256 target = CalculateASERT(
        ref, nTimeDiff, tickDelta, anchorIdeal, nextIdeal, powLimit, halfLife);
    return json{
        {"name", name},
        {"refTarget", ref.GetHex()},
        {"nTimeDiff", nTimeDiff},
        {"tickDelta", tickDelta},
        {"anchorIdealBlockTime", anchorIdeal},
        {"nextIdealBlockTime", nextIdeal},
        {"nHalfLife", halfLife},
        {"expectedTarget", target.GetHex()},
        {"expectednBits", nbitsHex(target.GetCompact())},
    };
}

json makeWrapperObject(const WrapperVec& v, uint32_t expectedNBits) {
    return json{
        {"name", v.name},
        {"fPowAllowMinDifficultyBlocks", v.allowMin},
        {"nPrevBlockTime", v.prevTime},
        {"nNextBlockTime", v.nextTime},
        {"nPrevTick", v.prevTick},
        {"nextIdealBlockTime", v.nextIdeal},
        {"anchor", {{"nHeight", v.anchorTick / 600},
                    {"nBits", nbitsHex(v.anchorNBits)},
                    {"nPrevBlockTime", 0},
                    {"nTick", v.anchorTick},
                    {"nBlockIntervalTime", 600}}},
        {"nASERTHalfLife", v.halfLife},
        {"expectednBits", nbitsHex(expectedNBits)},
        {"note", v.note},
    };
}

int runGenerator(const std::string& outPath) {
    const arith_uint256 powLimit(POW_LIMIT_HEX);

    // Never emit vectors unless the reference reproduces the golden pins.
    for (const Vec& v : GOLDEN_VECS) {
        if (!verify(v, powLimit, /*verbose=*/false)) {
            std::cerr << "golden vector failed, refusing to emit: " << v.name
                      << "\n";
            return 1;
        }
        if (!verify60(v, powLimit, /*verbose=*/false)) {
            std::cerr << "golden vector 60s variant failed, refusing to emit: "
                      << v.name << "\n";
            return 1;
        }
    }
    for (const Vec& v : TICK_VECS) {
        if (!verify(v, powLimit, /*verbose=*/false)) {
            std::cerr << "identity vector failed, refusing to emit: " << v.name
                      << "\n";
            return 1;
        }
    }
    for (const WrapperVec& v : WRAPPER_VECS) {
        if (!verifyWrapper(v, powLimit, /*verbose=*/false)) {
            std::cerr << "wrapper vector failed, refusing to emit: " << v.name
                      << "\n";
            return 1;
        }
    }

    json out;
    out["description"] =
        "ASERT (ticks variant) vectors generated by the reference "
        "implementation. powLimit and all targets are canonical 64-char hex; "
        "expectednBits is compact-format hex. The calc_args[*] vectors are "
        "BCHN's pow_tests golden vectors (600-tick); each except calc_args[10] "
        "and calc_args[11] has a calc_args[*]_60s sibling with "
        "nextIdealBlockTime = 60 whose target is exactly 10x the 600s target, "
        "clamped to powLimit. calc_args[10]/[11] have no 60s sibling: their "
        "600s pre-clamp target underflowed to zero and was floored to 1, so the "
        "10x derivation does not apply (their 60s result is also 1). The "
        "equiv_1M_600s / equiv_1M_60s pair share every input except "
        "nextIdealBlockTime; a consumer MUST additionally assert "
        "target(equiv_1M_60s) == target(equiv_1M_600s) * 10 exactly.";
    out["description"] = out["description"].get<std::string>() +
        " The wrapper array exercises GetNextASERTWorkRequired end-to-end: "
        "the testnet min-difficulty branch (strict > at nNextBlockTime > "
        "nPrevBlockTime + 2*nextIdealBlockTime, with the threshold derived "
        "from the schedule — 1200 s at 600-tick, 120 s at 60-tick), the "
        "fPowAllowMinDifficultyBlocks gate, tickDelta derivation from "
        "nPrevTick (including a non-zero anchor tick), and the anchor-interval "
        "ratio through the full entry point. Wrapper expectednBits are "
        "hand-derived golden pins; wrapper_testnet_halflife_fast is reference "
        "output with no independent golden. A consumer MUST NOT pass a prev "
        "tick before the anchor tick; the reference fail-stops on "
        "nPrevTick < anchor.nTick (and on a negative tickDelta), as with the "
        "interval-ratio guard -- a conforming node rejects such a header "
        "before calling.";
    out["description"] = out["description"].get<std::string>() +
        " The ratio_guard_wrap_low vector pins the interval-ratio overflow "
        "guard with a case that neither the shift guard nor the final clamp "
        "absorbs. Its shift step leaves nextTarget == 2^253, which passes the "
        "shift guard, and k = 600/75 = 8 is a power of two, so the unguarded "
        "product is exactly 2^256 and wraps to 0; the floor then yields target "
        "1 (0x01010000), below powLimit, which the final clamp does not "
        "correct. The guarded reference returns powLimit (0x1d00ffff) instead, "
        "so a consumer MUST NOT accept 0x01010000 for this row. This is the "
        "discriminating case: an implementation that drops the pre-ratio guard "
        "fails this row, whereas a wrap landing above powLimit would be "
        "silently repaired by the final clamp. The guard relies on the "
        "schedule constraints (anchor interval 600, tau divides 600), which "
        "keep k a whole number in [1, 600]; schedules that relax the divisor "
        "rule are out of contract.";
    out["powLimit"] = POW_LIMIT_HEX;

    json arr = json::array();
    for (const Vec& v : GOLDEN_VECS) {
        arr.push_back(makeVector(v.name, v.refTarget, v.nTimeDiff, v.tickDelta,
                                 v.anchorIdealBlockTime,
                                 v.nextIdealBlockTime, v.nHalfLife, powLimit));
    }
    for (const Vec& v : GOLDEN_VECS) {
        if (v.skip60) {
            continue;
        }
        const std::string name = std::string(v.name) + "_60s";
        arr.push_back(makeVector(name.c_str(), v.refTarget, v.nTimeDiff,
                                 v.tickDelta, v.anchorIdealBlockTime,
                                 /*nextIdealBlockTime=*/60, v.nHalfLife,
                                 powLimit));
    }
    for (const Vec& v : TICK_VECS) {
        arr.push_back(makeVector(v.name, v.refTarget, v.nTimeDiff, v.tickDelta,
                                 v.anchorIdealBlockTime,
                                 v.nextIdealBlockTime, v.nHalfLife, powLimit));
    }

    // Equivalence pair: same prev state (20 min late at T = 600,000,600),
    // next interval 600 vs 60. Consumers must assert target_60 == target_600
    // * 10 (difficulty exactly 1/10).
    arr.push_back(makeVector("equiv_1M_600s", REF_2_200_HEX, 2400, 600, 600,
                             600, 172800, powLimit));
    arr.push_back(makeVector("equiv_1M_60s", REF_2_200_HEX, 2400, 600, 600,
                             60, 172800, powLimit));

    // Testnet half-life (3600). Reference output; no independent golden.
    arr.push_back(makeVector("testnet_halflife_steady", REF_2_200_HEX,
                             1200, 600, 600, 600, 3600, powLimit));
    arr.push_back(makeVector("testnet_halflife_fast", REF_2_200_HEX,
                             2400, 600, 600, 600, 3600, powLimit));
    arr.push_back(makeVector("testnet_halflife_60tick", REF_2_200_HEX,
                             660, 60, 600, 60, 3600, powLimit));

    out["vectors"] = arr;

    // Wrapper vectors (GetNextASERTWorkRequired end-to-end).
    json wArr = json::array();
    for (const WrapperVec& v : WRAPPER_VECS) {
        wArr.push_back(makeWrapperObject(v, v.expectedNBits));
    }
    // Reference-only wrapper row at the testnet half-life (3600), off-schedule.
    {
        const WrapperVec ref{"wrapper_testnet_halflife_fast", false, 2400, 2460,
                             600, 600, 0, NBITS_2_200, 3600, NBITS_2_200,
                             "reference output; no independent golden"};
        const ASERTParams params = makeWrapperParams(ref, powLimit);
        const uint32_t actual = GetNextASERTWorkRequired(
            ref.prevTime, ref.nextTime, ref.prevTick, ref.nextIdeal, params);
        wArr.push_back(makeWrapperObject(ref, actual));
    }
    out["wrapper"] = wArr;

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
    CLI::App app{"ASERT ticks golden-vector self-test / generator"};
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
