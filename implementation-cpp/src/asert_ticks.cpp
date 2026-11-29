// implementation-cpp/src/asert_ticks.cpp
// Copyright (c) 2009-2010 Satoshi Nakamoto
// Copyright (c) 2009-2016 The Bitcoin Core developers
// Copyright (c) 2017-2020 The Bitcoin developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "asert_ticks.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>

namespace asert_ticks {

uint32_t GetNextASERTWorkRequired(const int64_t nPrevBlockTime,
                                  const int64_t nNextBlockTime,
                                  const int64_t nPrevTick,
                                  const int64_t nextIdealBlockTime,
                                  const ASERTParams &params) noexcept {
    // This cannot handle the genesis block and early blocks in general.
    // nPrevTick >= T(anchor) is the tick analog of
    // pindexPrev->nHeight >= anchorParams.nHeight. A conforming node rejects
    // a header with tick_delta < 0 before calling (the CHIP's DAA rule), so
    // reaching here below the anchor is a caller bug, not chain data this
    // function should price. Fail-stop, as with the interval guard in
    // CalculateASERT: refusing to answer cannot fork, whereas a fallback
    // answer could diverge or hide the bug.
    assert(nPrevTick >= params.asertAnchorParams.nTick);
    if (nPrevTick < params.asertAnchorParams.nTick) {
        fprintf(stderr, "GetNextASERTWorkRequired: prev tick below anchor.");
        std::abort();
    }

    // Interval of the block being computed must be positive (a zero interval
    // would divide by zero in the ratio below).
    assert(nextIdealBlockTime > 0);

    // Special difficulty rule for testnet
    // If the new block's timestamp is more than 2 * target block time then
    // allow mining of a min-difficulty block. The threshold follows the tick
    // schedule: 2 * nextIdealBlockTime (not the anchor's interval).
    if (params.fPowAllowMinDifficultyBlocks &&
        (nNextBlockTime > nPrevBlockTime + 2 * nextIdealBlockTime)) {
        return params.powLimit.GetCompact();
    }

    const arith_uint256 powLimit = params.powLimit;

    // For nTimeDiff calculation, the timestamp of the parent to the anchor
    // block is used, as per the absolute formulation of ASERT.
    // This is somewhat counterintuitive since it is referred to as the anchor
    // timestamp, but as per the formula the timestamp of block M-1 must be
    // used if the anchor is M.
    const arith_uint256 refBlockTarget =
        arith_uint256().SetCompact(params.asertAnchorParams.nBits);

    // Time difference is from anchor block's parent block's timestamp
    const int64_t nTimeDiff =
        nPrevBlockTime - params.asertAnchorParams.nPrevBlockTime;

    // Tick difference is from the anchor block to the current block, inclusive
    // of the current block's own interval. Derived from the caller-supplied
    // nPrevTick and the anchor's stored tick -- no schedule assumption here.
    const int64_t tickDelta = nPrevTick - params.asertAnchorParams.nTick;

    // Do the actual target adaptation calculation in separate
    // CalculateASERT() function
    arith_uint256 nextTarget = CalculateASERT(refBlockTarget, nTimeDiff,
                                              tickDelta,
                                              params.asertAnchorParams.nBlockIntervalTime,
                                              nextIdealBlockTime, powLimit,
                                              params.nASERTHalfLife);

    // CalculateASERT() already clamps to powLimit.
    return nextTarget.GetCompact();
}

// ASERT calculation function.
// Clamps to powLimit.
arith_uint256 CalculateASERT(const arith_uint256 &refTarget,
                             const int64_t nTimeDiff,
                             const int64_t tickDelta,
                             const int64_t anchorIdealBlockTime,
                             const int64_t nextIdealBlockTime,
                             const arith_uint256 &powLimit,
                             const int64_t nHalfLife) noexcept {

    // Input target must never be zero nor exceed powLimit.
    assert(refTarget > 0 && refTarget <= powLimit);

    // We need some leading zero bits in powLimit in order to have room to handle
    // overflows easily. 32 leading zero bits is more than enough.
    assert((powLimit >> 224) == 0);

    // Tick delta must not be negative: the same caller obligation, and the
    // same fail-stop, as the wrapper's anchor check.
    assert(tickDelta >= 0);
    if (tickDelta < 0) {
        fprintf(stderr, "CalculateASERT: negative tick delta.");
        std::abort();
    }

    // Intervals must be positive (zero would divide by zero below).
    assert(anchorIdealBlockTime > 0);
    assert(nextIdealBlockTime > 0);

    // nHalfLife is a caller obligation, documented in the header; assert it
    // here too since it divides the exponent below.
    assert(nHalfLife != 0);

    // It will be helpful when reading what follows, to remember that
    // nextTarget is adapted from anchor block target value.

    // Ultimately, we want to approximate the following ASERT formula, using only integer (fixed-point) math:
    //     new_target = old_target * 2^((blocks_time - IDEAL_BLOCK_TIME * (height_diff + 1)) / nHalfLife)
    // Re-expressed in ticks: the legacy height_diff + 1 becomes
    // tickDelta + anchorIdealBlockTime, where anchorIdealBlockTime is the
    // anchor block's own interval (the "+1").
    //     new_target = old_target * 2^((blocks_time - (tick_delta + anchor_ideal_block_time)) / nHalfLife)

    // First, we'll calculate the exponent:
    assert( llabs(nTimeDiff - tickDelta) < (1ll << (63 - 16)) );
    const int64_t exponent = ((nTimeDiff - (tickDelta + anchorIdealBlockTime)) * 65536) / nHalfLife;

    // Next, we use the 2^x = 2 * 2^(x-1) identity to shift our exponent into the [0, 1) interval.
    // The truncated exponent tells us how many shifts we need to do
    // Note1: This needs to be a right shift. Right shift rounds downward (floored division),
    //        whereas integer division in C++ rounds towards zero (truncated division).
    // Note2: This algorithm uses arithmetic shifts of negative numbers. This
    //        is unpecified but very common behavior for C++ compilers before
    //        C++20, and standard with C++20. We must check this behavior e.g.
    //        using static_assert.
    static_assert(int64_t(-1) >> 1 == int64_t(-1),
                  "ASERT algorithm needs arithmetic shift support");

    // Now we compute an approximated target * 2^(exponent/65536.0)

    // First decompose exponent into 'integer' and 'fractional' parts:
    int64_t shifts = exponent >> 16;
    const auto frac = uint16_t(exponent);
    assert(exponent == (shifts * 65536) + frac);

    // multiply target by 65536 * 2^(fractional part)
    // 2^x ~= (1 + 0.695502049*x + 0.2262698*x**2 + 0.0782318*x**3) for 0 <= x < 1
    // Error versus actual 2^x is less than 0.013%.
    const uint32_t factor = 65536 + ((
        + 195766423245049ull * frac
        + 971821376ull * frac * frac
        + 5127ull * frac * frac * frac
        + (1ull << 47)
        ) >> 48);
    // this is always < 2^241 since refTarget < 2^224
    arith_uint256 nextTarget = refTarget * factor;

    // multiply by 2^(integer part) / 65536
    shifts -= 16;
    if (shifts <= 0) {
        nextTarget >>= -shifts;
    } else {
        // Detect overflow that would discard high bits
        const auto nextTargetShifted = nextTarget << shifts;
        if ((nextTargetShifted >> shifts) != nextTarget) {
            // If we had wider integers, the final value of nextTarget would
            // be >= 2^256 so it would have just ended up as powLimit anyway.
            nextTarget = powLimit;
        } else {
            // Shifting produced no overflow, can assign value
            nextTarget = nextTargetShifted;
        }
    }

    // Apply the interval ratio anchor_ideal / next_ideal before the final
    // clamp. anchorIdealBlockTime is the anchor block's own interval (from the
    // anchor struct); nextIdealBlockTime is the interval of the block being
    // computed. When the two are equal (uniform schedule) this is a no-op and
    // the result is identical to the legacy ASERT.
    //
    // On a conforming schedule the anchor sits at the 600-tick base interval
    // and every tau divides 600, so the ratio is a whole number k in [1, 600]
    // and anchorIdealBlockTime == k * nextIdealBlockTime. Multiplying by k is
    // therefore exactly (nextTarget * anchorIdealBlockTime) /
    // nextIdealBlockTime: an integer scale, not a general rational rescale.
    if (nextIdealBlockTime != anchorIdealBlockTime) {
        // Contract (see header): both intervals positive, and the anchor
        // interval a whole multiple of the candidate interval, so the ratio
        // below is an exact integer upscale. Order matters: the modulo must
        // not be evaluated with a zero divisor.
        const bool conforming =
            nextIdealBlockTime > 0 &&
            anchorIdealBlockTime > 0 &&
            anchorIdealBlockTime % nextIdealBlockTime == 0;
        // Debug: readable message. Release: the abort below is the
        // enforcement, since the assert compiles out.
        assert(conforming && "CalculateASERT: non-conforming intervals");

        // Fail-stop, not fail-open. A non-conforming pair is a schedule
        // configuration bug, not attacker-controlled input: both intervals
        // come from consensus params, and BlockTicks::validate() already
        // rejects any tau that does not divide the base interval. Every
        // conforming node halts at the same height, which is the safe
        // failure: refusing to answer cannot fork, whereas a fallback
        // answer could either diverge or hide the bug.
        if (!conforming) {
            fprintf(stderr, "CalculateASERT: non-conforming intervals.");
            std::abort();
        }

        const uint64_t k = uint64_t(anchorIdealBlockTime) /
                           uint64_t(nextIdealBlockTime);   // >= 1
        // nextTarget * k is exact and cannot wrap: when
        // nextTarget <= powLimit / k (integer division) the product is at
        // most powLimit < 2^224, and when it exceeds that, the true product
        // is strictly above powLimit, so clamping here is exactly what the
        // final clamp would do.
        if (nextTarget > powLimit / arith_uint256(k)) {
            nextTarget = powLimit;
        } else {
            nextTarget = nextTarget * uint32_t(k);
        }
    }

    if (nextTarget == 0) {
        // 0 is not a valid target, but 1 is.
        nextTarget = arith_uint256(1);
    } else if (nextTarget > powLimit) {
        nextTarget = powLimit;
    }

    // we return from only 1 place for copy elision
    return nextTarget;
}

} // namespace asert_ticks
