// Copyright (c) 2023 The Bitcoin developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "abla_ticks.h"

#include <algorithm>
#include <cassert>
#include <cstdio>
#include <limits>

namespace abla_ticks {

namespace {

/// Utility function for fixed-point math. Multiplies x by y as uint128's, then divides by z, returning the result.
/// Precondition: z must not be 0; the expression x * y / z must not exceed the 2^64 - 1.
inline uint64_t muldiv(uint64_t x, uint64_t y, uint64_t z) {
    assert(z != 0);
    using u128 = __uint128_t;
    const u128 res = (static_cast<u128>(x) * static_cast<u128>(y)) / static_cast<u128>(z);
    assert(res <= static_cast<u128>(std::numeric_limits<uint64_t>::max()));
    return static_cast<uint64_t>(res);
}

} // namespace

void Config::SetMax() {
    // Derives epsilonMax/betaMax from zeta, gamma, theta, delta.
    // Callers must configure these first (MakeDefault does).
    assert(zeta_xB7 >= B7);        // (zeta_xB7 - B7) must not underflow
    assert(gammaReciprocal != 0);  // the ratio below divides by gammaReciprocal

    const uint64_t maxSafeBlocksizeLimit = std::numeric_limits<uint64_t>::max() / zeta_xB7 * B7;

    // elastic_buffer_ratio_max = (delta * gamma / theta * (zeta - 1)) / (gamma / theta * (zeta - 1) + 1)
    const uint64_t maxElasticBufferRatioNumerator = delta * ((zeta_xB7 - B7) * thetaReciprocal / gammaReciprocal);
    const uint64_t maxElasticBufferRatioDenominator = (zeta_xB7 - B7) * thetaReciprocal / gammaReciprocal + B7;

    epsilonMax = maxSafeBlocksizeLimit / (maxElasticBufferRatioNumerator + maxElasticBufferRatioDenominator) * maxElasticBufferRatioDenominator;
    betaMax = maxSafeBlocksizeLimit - epsilonMax;

#ifndef NDEBUG
    fprintf(stderr, "[ABLA Ticks] Auto-configured epsilonMax: %llu, betaMax: %llu\n",
            (unsigned long long)epsilonMax, (unsigned long long)betaMax);
#endif
}

bool Config::IsValid(const char **err) const {
    if (scalingFactor == 0) {
        if (err) *err = "Error, scalingFactor must be non-zero";
        return false;
    }
    if (scalingFactor > std::numeric_limits<uint64_t>::max() / BASE_BLOCK_INTERVAL_TIME) {
        if (err) *err = "Error, scalingFactor too large (BASE_BLOCK_INTERVAL_TIME * scalingFactor overflow)";
        return false;
    }
    if (epsilonMax > std::numeric_limits<uint64_t>::max() - betaMax) {
        if (err) *err = "Error, epsilonMax + betaMax overflows uint64";
        return false;
    }
    if (epsilon0 > epsilonMax) {
        if (err) *err = "Error, initial control block size limit sanity check failed (epsilonMax)";
        return false;
    }
    if (beta0 > betaMax) {
        if (err) *err = "Error, initial elastic buffer size sanity check failed (betaMax)";
        return false;
    }
    if (zeta_xB7 < MIN_ZETA_XB7 || zeta_xB7 > MAX_ZETA_XB7) {
        if (err) *err = "Error, zeta sanity check failed";
        return false;
    }
    if (gammaReciprocal < MIN_GAMMA_RECIPROCAL || gammaReciprocal > MAX_GAMMA_RECIPROCAL) {
        if (err) *err = "Error, gammaReciprocal sanity check failed";
        return false;
    }
    if (delta + 1u <= MIN_DELTA || delta > MAX_DELTA) {
        if (err) *err = "Error, delta sanity check failed";
        return false;
    }
    if (thetaReciprocal < MIN_THETA_RECIPROCAL || thetaReciprocal > MAX_THETA_RECIPROCAL) {
        if (err) *err = "Error, thetaReciprocal sanity check failed";
        return false;
    }
    if (epsilon0 < muldiv(gammaReciprocal, B7, zeta_xB7 - B7)) {
        // Required due to truncation of integer ops.
        // With this we ensure that the control size can be adjusted for at least 1 byte.
        // Also, with this we ensure that divisor bytesMax in State::NextBlockState() can't be 0.
        if (err) *err = "Error, epsilon0 sanity check failed. Too low relative to gamma and zeta.";
        return false;
    }
    if (err) *err = "";
    return true;
}

bool Config::IsFixedSize() const {
    return epsilon0 == epsilonMax && beta0 == betaMax;
}

/* static */
Config Config::MakeDefault(uint64_t defaultBlockSize, bool fixedSize) {
    Config ret;
    ret.scalingFactor = 1;
    ret.epsilon0 = defaultBlockSize / 2u * ret.scalingFactor;
    ret.beta0 = defaultBlockSize / 2u * ret.scalingFactor;
    ret.gammaReciprocal = 37938;
    ret.zeta_xB7 = 192;
    ret.thetaReciprocal = 37938;
    ret.delta = 10;
    if ( ! fixedSize) {
        // Auto-set epsilonMax and betaMax to huge, 64-bit safe values
        ret.SetMax();
    } else {
        // Fixed-size, rendering this EBAA algorithm a no-op that always returns `defaultBlockSize` (testnets 3 & 4)
        ret.epsilonMax = ret.epsilon0;
        ret.betaMax = ret.beta0;
    }
    return ret;
}

uint64_t State::GetBlockSizeLimit(const Config &config, bool disable2GBCap) const {
    if (disable2GBCap) {
        return muldiv(controlBlockSize + elasticBufferSize, blockIntervalTime, BASE_BLOCK_INTERVAL_TIME * config.scalingFactor);
    } else {
        return std::min<uint64_t>(muldiv(controlBlockSize + elasticBufferSize, blockIntervalTime, BASE_BLOCK_INTERVAL_TIME * config.scalingFactor), MAX_BLOCK_SIZE);
    }
}

State State::NextBlockState(const Config &config, const uint64_t nextBlockSize, const uint64_t nextBlockIntervalTime) const {
    assert(this->blockIntervalTime >= MIN_BLOCK_INTERVAL_TIME &&
           this->blockIntervalTime <= MAX_BLOCK_INTERVAL_TIME);
    assert(nextBlockIntervalTime >= MIN_BLOCK_INTERVAL_TIME &&
           nextBlockIntervalTime <= MAX_BLOCK_INTERVAL_TIME);

    State ret;
    ret.blockSize = nextBlockSize; // save the blocksize for the next block to its State

    // control function

    // internally, we increase precision so we can maintain enough granularity at lower blocksizes
    // with config.scalingFactor = 1000 and default config, the algorithm can respond to increments of ~101 bytes
    const __uint128_t scaledBlockSize = static_cast<__uint128_t>(this->blockSize) * config.scalingFactor;

    // For safety: we clamp this current block's blocksize to the maximum value this algorithm expects. Normally this
    // won't happen unless the node is run with some -excessiveblocksize parameter that permits larger blocks than this
    // algo's current state expects.
    const uint64_t scaledLimit = muldiv(this->controlBlockSize + this->elasticBufferSize, this->blockIntervalTime, BASE_BLOCK_INTERVAL_TIME);
    const uint64_t clampedBlockSize = scaledBlockSize > scaledLimit ? scaledLimit : static_cast<uint64_t>(scaledBlockSize);

    // zeta * x_{n-1}
    // Note: We determine the amplified block size from `clampedBlockSize`, not from `nextBlockSize`.
    const uint64_t amplifiedCurrentBlockSize = muldiv(config.zeta_xB7, muldiv(clampedBlockSize, BASE_BLOCK_INTERVAL_TIME, this->blockIntervalTime), B7);

    // if zeta * x_{n-1} > epsilon_{n-1} then increase
    if (amplifiedCurrentBlockSize > this->controlBlockSize) {
        // zeta * x_{n-1} - epsilon_{n-1}
        const uint64_t bytesToAdd = amplifiedCurrentBlockSize - this->controlBlockSize;

        // zeta * y_{n-1}
        const uint64_t amplifiedBlockSizeLimit = muldiv(config.zeta_xB7, this->controlBlockSize + this->elasticBufferSize, B7);

        // zeta * y_{n-1} - epsilon_{n-1}
        const uint64_t bytesMax = amplifiedBlockSizeLimit - this->controlBlockSize;

        // zeta * beta_{n-1} * (zeta * x_{n-1} - epsilon_{n-1}) / (zeta * y_{n-1} - epsilon_{n-1})
        const uint64_t scalingOffset = muldiv(muldiv(config.zeta_xB7, this->elasticBufferSize, B7),
                                              bytesToAdd, bytesMax);

        // epsilon_n = epsilon_{n-1} + gamma * (zeta * x_{n-1} - epsilon_{n-1} - zeta * beta_{n-1} * (zeta * x_{n-1} - epsilon_{n-1}) / (zeta * y_{n-1} - epsilon_{n-1}))
        ret.controlBlockSize = this->controlBlockSize + muldiv((bytesToAdd - scalingOffset), this->blockIntervalTime, config.gammaReciprocal * BASE_BLOCK_INTERVAL_TIME);
    }
    // if zeta * x_{n-1} <= epsilon_{n-1} then decrease or no change
    else {
        // epsilon_{n-1} - zeta * x_{n-1}
        const uint64_t bytesToRemove = this->controlBlockSize - amplifiedCurrentBlockSize;

        // epsilon_{n-1} + gamma * (zeta * x_{n-1} - epsilon_{n-1})
        // rearranged to:
        // epsilon_{n-1} - gamma * (epsilon_{n-1} - zeta * x_{n-1})
        ret.controlBlockSize = this->controlBlockSize - muldiv(bytesToRemove, this->blockIntervalTime, config.gammaReciprocal * BASE_BLOCK_INTERVAL_TIME);

        // epsilon_n = max(epsilon_{n-1} + gamma * (zeta * x_{n-1} - epsilon_{n-1}), epsilon_0)
        ret.controlBlockSize = std::max(ret.controlBlockSize, config.epsilon0);
    }

    // elastic buffer function

    // beta_{n-1} * theta
    const uint64_t bufferDecay = muldiv(this->elasticBufferSize, this->blockIntervalTime, config.thetaReciprocal * BASE_BLOCK_INTERVAL_TIME);

    // if zeta * x_{n-1} > epsilon_{n-1} then increase
    if (amplifiedCurrentBlockSize > this->controlBlockSize) {
        // (epsilon_{n} - epsilon_{n-1}) * delta
        // Plain multiply is safe: delta <= MAX_DELTA (32), and the control step is gamma-limited to a small fraction of
        // the internal state, so the product stays orders of magnitude below 2^64 even at epsilonMax / betaMax.
        // Mirrors abla_legacy.
        const uint64_t bytesToAdd = (ret.controlBlockSize - this->controlBlockSize) * config.delta;

        // beta_{n-1} - beta_{n-1} * theta + (epsilon_{n} - epsilon_{n-1}) * delta
        ret.elasticBufferSize = this->elasticBufferSize - bufferDecay + bytesToAdd;
    }
    // if zeta * x_{n-1} <= epsilon_{n-1} then decrease or no change
    else {
        // beta_{n-1} - beta_{n-1} * theta
        ret.elasticBufferSize = this->elasticBufferSize - bufferDecay;
    }
    // max(beta_{n-1} - beta_{n-1} * theta + (epsilon_{n} - epsilon_{n-1}) * delta, beta_0) , if zeta * x_{n-1} > epsilon_{n-1}
    // max(beta_{n-1} - beta_{n-1} * theta, beta_0) , if zeta * x_{n-1} <= epsilon_{n-1}
    ret.elasticBufferSize = std::max(ret.elasticBufferSize, config.beta0);

    // clip controlBlockSize to epsilonMax to avoid integer overflow for extreme sizes
    ret.controlBlockSize = std::min(ret.controlBlockSize, config.epsilonMax);
    // clip elasticBufferSize to betaMax to avoid integer overflow for extreme sizes
    ret.elasticBufferSize = std::min(ret.elasticBufferSize, config.betaMax);

    // keep track of block interval time
    ret.blockIntervalTime = nextBlockIntervalTime;

    assert(ret.IsValid(config));
    return ret;
}

uint64_t State::CalcLookaheadBlockSizeLimit(const Config &config, size_t count, bool disable2GBCap) const {
    State lookaheadState{*this};
    for (size_t i = 0; i < count; ++i) {
        const uint64_t tau = lookaheadState.GetBlockIntervalTime();
        const uint64_t maxSize = lookaheadState.GetNextBlockSizeLimit(config, tau, disable2GBCap);
        lookaheadState = lookaheadState.NextBlockState(config, maxSize, tau);
    }
    return lookaheadState.GetBlockSizeLimit(config, disable2GBCap);
}

// Node-local download-buffer sizing bound; not consensus.
inline constexpr uint64_t MAX_DOWNLOAD_TICK_WINDOW = 86'400; // one day of ticks

uint64_t State::CalcDownloadLookahead(const Config &config, uint64_t tickWindow,
                                      bool disable2GBCap) const {
    if (tickWindow == 0) {
        return GetBlockSizeLimit(config, disable2GBCap);
    }

    assert(tickWindow <= MAX_DOWNLOAD_TICK_WINDOW);

    // Window counted in whole base-interval blocks: ceil(tickWindow / 600).
    const uint64_t count =
        tickWindow / BASE_BLOCK_INTERVAL_TIME +
        (tickWindow % BASE_BLOCK_INTERVAL_TIME != 0);

    // The first transition is exact: NextBlockState reads THIS state's stored
    // block size and interval (this->blockSize, this->blockIntervalTime) for
    // the internal computation, so driving one step here -- regardless of the
    // interval stored in the result -- yields the true internal state of the
    // upcoming block. We store the base interval so the rest of the drive and
    // the readback are in base units, and store the full base-interval limit as
    // the assumed size of that upcoming block.
    const uint64_t firstFull =
        GetNextBlockSizeLimit(config, BASE_BLOCK_INTERVAL_TIME, disable2GBCap);
    State s = NextBlockState(config, firstFull, BASE_BLOCK_INTERVAL_TIME);

    // Remaining window blocks: full, at the 600-tick ceiling.
    const uint64_t remaining = count - 1;
    uint64_t result = s.GetBlockSizeLimit(config, disable2GBCap);
    for (uint64_t i = 0; i < remaining &&
         s.GetControlBlockSize() < config.epsilonMax; ++i) {
        const uint64_t full =
            s.GetNextBlockSizeLimit(config, BASE_BLOCK_INTERVAL_TIME, disable2GBCap);
        s = s.NextBlockState(config, full, BASE_BLOCK_INTERVAL_TIME);
        result = s.GetBlockSizeLimit(config, disable2GBCap);
    }
    return result;
}

bool State::IsValid(const Config &config, const char **err) const {
    if (blockIntervalTime < MIN_BLOCK_INTERVAL_TIME || blockIntervalTime > MAX_BLOCK_INTERVAL_TIME) {
        if (err) *err = "Error, invalid blockIntervalTime state. Must be in allowed range [MIN_BLOCK_INTERVAL_TIME, MAX_BLOCK_INTERVAL_TIME].";
        return false;
    }
    if (controlBlockSize < config.epsilon0 || controlBlockSize > config.epsilonMax) {
        if (err) *err = "Error, invalid controlBlockSize state. Can't be below initialization value nor above epsilonMax.";
        return false;
    }
    if (elasticBufferSize < config.beta0 || elasticBufferSize > config.betaMax) {
        if (err) *err = "Error, invalid elasticBufferSize state. Can't be below initialization value nor above betaMax.";
        return false;
    }
    if (err) *err = "";
    return true;
}

} // namespace abla_ticks
