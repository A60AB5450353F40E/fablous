// implementation-cpp/src/asert_legacy.h
// Copyright (c) 2009-2010 Satoshi Nakamoto
// Copyright (c) 2009-2016 The Bitcoin Core developers
// Copyright (c) 2017-2020 The Bitcoin developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#pragma once

#include "asert_common.h"

#include <cstdint>

namespace asert_legacy {

/// Anchor parameters for the ASERT difficulty adjustment algorithm.
///
/// Mirrors Consensus::Params::ASERTAnchor. The anchor block is the last block
/// mined under the old DAA (one less than the first ASERT block), and
/// nPrevBlockTime is the timestamp of its parent.
struct ASERTAnchor {
    int nHeight;
    uint32_t nBits;
    int64_t nPrevBlockTime;
};

/// Minimal subset of Consensus::Params used by ASERT, so the standalone
/// functions mirror their pow.cpp counterparts without pulling in the whole
/// chain-params machinery.
struct ASERTParams {
    arith_uint256 powLimit;
    bool fPowAllowMinDifficultyBlocks;
    int64_t nPowTargetSpacing;
    int64_t nASERTHalfLife;
    ASERTAnchor asertAnchorParams;
};

/**
 * Compute the next required proof of work using an absolutely scheduled
 * exponentially weighted target (ASERT).
 *
 * With ASERT, we define an ideal schedule for block issuance (e.g. 1 block every 600 seconds), and we calculate the
 * difficulty based on how far the most recent block's timestamp is ahead of or behind that schedule.
 * We set our targets (difficulty) exponentially. For every [nHalfLife] seconds ahead of or behind schedule we get, we
 * double or halve the difficulty.
 */
uint32_t GetNextASERTWorkRequired(int64_t nPrevBlockTime,
                                  int64_t nNextBlockTime, int nPrevHeight,
                                  const ASERTParams &params) noexcept;

// ASERT calculation function.
// Clamps to powLimit.
arith_uint256 CalculateASERT(const arith_uint256 &refTarget,
                             const int64_t nPowTargetSpacing,
                             const int64_t nTimeDiff,
                             const int64_t nHeightDiff,
                             const arith_uint256 &powLimit,
                             const int64_t nHalfLife) noexcept;

} // namespace asert_legacy
