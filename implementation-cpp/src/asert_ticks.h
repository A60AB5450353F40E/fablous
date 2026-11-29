// implementation-cpp/src/asert_ticks.h
// Copyright (c) 2009-2010 Satoshi Nakamoto
// Copyright (c) 2009-2016 The Bitcoin Core developers
// Copyright (c) 2017-2020 The Bitcoin developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#pragma once

#include "asert_common.h"

#include <cstdint>

namespace asert_ticks {

/// Anchor parameters for the ASERT difficulty adjustment algorithm.
///
/// Mirrors Consensus::Params::ASERTAnchor, extended with the anchor's
/// cumulative tick and its own block interval. Carrying these explicitly (as
/// abla_ticks extends Config/State) lets the wrapper derive tickDelta without
/// assuming the anchor sits on a uniform 600-tick schedule; the anchor's own
/// interval supplies the legacy "+1" offset.
///
/// The anchor interval must still be a whole multiple of the candidate
/// block's interval for CalculateASERT's ratio step. Every conforming schedule
/// satisfies that, because the anchor sits at the 600-tick base interval and
/// every tau divides 600.
struct ASERTAnchor {
    int nHeight;              ///< anchor block height (identity/reference)
    uint32_t nBits;           ///< anchor block nBits
    int64_t nPrevBlockTime;   ///< timestamp of the anchor's parent
    int64_t nTick;            ///< T(anchor): cumulative tick incl. own interval
    int64_t nBlockIntervalTime; ///< anchor's own interval (replaces the legacy +1)
};

/// Minimal subset of Consensus::Params used by ASERT, so the standalone
/// functions mirror their pow.cpp counterparts without pulling in the whole
/// chain-params machinery.
///
/// Note: nPowTargetSpacing is NOT carried here. The two ideal intervals ASERT
/// needs -- the anchor's own interval (the legacy "+1") and the next block's
/// interval -- are supplied by the anchor struct and the per-call
/// nextIdealBlockTime, respectively. This is the tick-aware generalization.
struct ASERTParams {
    arith_uint256 powLimit;
    bool fPowAllowMinDifficultyBlocks;
    int64_t nASERTHalfLife;
    ASERTAnchor asertAnchorParams;
};

/**
 * Compute the next required proof of work using an absolutely scheduled
 * exponentially weighted target (ASERT).
 *
 * With ASERT, we define an ideal schedule for block issuance (e.g. 1 block
 * every 600 seconds), and we calculate the difficulty based on how far the
 * most recent block's timestamp is ahead of or behind that schedule.
 * We set our targets (difficulty) exponentially. For every [nHalfLife] seconds
 * ahead of or behind schedule we get, we double or halve the difficulty.
 *
 * nPrevTick = T(prev), the tip block's cumulative tick, inclusive of its own
 * interval. The wrapper derives tickDelta = nPrevTick - T(anchor) internally,
 * mirroring how the legacy wrapper derives nHeightDiff from the tip height.
 * Requires nPrevTick >= T(anchor): a conforming node rejects a header with
 * tick_delta < 0 before calling. The reference asserts this in debug builds
 * and fail-stops (aborts) in every build, as with the interval-ratio guard.
 *
 * nextIdealBlockTime is the target interval (in ticks/seconds) of the block
 * being computed, obtained from the tick schedule.
 *
 * nNextBlockTime is the *candidate* block's header timestamp (already known:
 * stamped before mining, or read from the received header). It feeds only the
 * testnet min-difficulty rule below; the ASERT exponent uses nPrevBlockTime.
 *
 * The anchor's interval and nextIdealBlockTime are subject to the same
 * whole-multiple contract documented on CalculateASERT.
 */
uint32_t GetNextASERTWorkRequired(int64_t nPrevBlockTime,
                                  int64_t nNextBlockTime,
                                  int64_t nPrevTick,
                                  int64_t nextIdealBlockTime,
                                  const ASERTParams &params) noexcept;

// ASERT calculation function.
// Clamps to powLimit and floors at 1.
//
// Preconditions, all of which are the caller's obligation:
//   - nHalfLife is non-zero;
//   - tickDelta is non-negative;
//   - anchorIdealBlockTime and nextIdealBlockTime are positive;
//   - anchorIdealBlockTime is a whole multiple of nextIdealBlockTime, making
//     the interval-ratio step an exact integer scale rather than a general
//     rational rescale.
// The reference asserts nHalfLife's non-zero value and the positivity in debug
// builds, and checks the non-negative tickDelta and the divisibility at run
// time, aborting on a violation.
//
// Every schedule conforming to the CHIP satisfies the divisibility
// precondition: the anchor sits at the 600-tick base interval and every tau
// divides 600, so the ratio is a whole number k in [1, 600], and at least 2
// whenever the two intervals differ -- i.e. whenever the ratio step runs.
// The divisor rule is what makes this an exact integer scale. A schedule
// that relaxes the divisor rule -- or moves the anchor off the 600-tick
// base interval -- is out of contract for this function.
arith_uint256 CalculateASERT(const arith_uint256 &refTarget,
                             const int64_t nTimeDiff,
                             const int64_t tickDelta,
                             const int64_t anchorIdealBlockTime,
                             const int64_t nextIdealBlockTime,
                             const arith_uint256 &powLimit,
                             const int64_t nHalfLife) noexcept;

} // namespace asert_ticks
