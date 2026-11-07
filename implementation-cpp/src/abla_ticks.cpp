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
    // Carried over verbatim from abla_legacy. The first disjunct is dead (MIN_DELTA == 0 and the
    // expression is unsigned), and is kept only so the two validators stay diffable.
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

namespace {

using u128 = __uint128_t;

// Upper bound on s_k = epsilon_k + beta_k after `k` further transitions, starting from a state whose own block is
// full (blockSize == its limit) at interval `interval`, where every following block is also full and also has that
// interval. Exact for k == 0.
//
// A full block has x' = eps + beta, so the amplified size equals the buffer-inclusive limit, bytesToAdd == bytesMax,
// and the offset cancels: the control step is d = floor(eps * G / D) with G = interval * (zeta - B7) and
// D = 600 * B7 * gamma. Hence
//     eps_{n+1} <= eps_n * (1 + G/D)
//     s_{n+1}   <= s_n + (1 + delta) * (G/D) * eps_n       (elastic buffer decay dropped)
// Both survive the epsilonMax / betaMax clips: a clip only lowers a component, and the gear term is charged from the
// UNCLIPPED step, which is why the sum -- not eps and beta separately -- is the quantity that stays bounded once eps
// is pinned at its maximum.
//
// Summing the geometric series and using AM-GM over k copies of (1 + G/D) and one of (1 - k*G/D), i.e.
// (1 + g)^k * (1 - k*g) <= 1, gives
//     s_k <= s_0 + (1 + delta) * eps_0 * k*G / (D - k*G),    k*G < D
// Every step of the drive truncates downward, so flooring the right-hand side stays an upper bound on the integer s_k.
uint64_t BoundSumAfterFullBlocks(const Config &config, uint64_t interval,
                                 uint64_t s0, uint64_t eps0, uint64_t k) {
    if (k == 0) {
        return s0;
    }

    // G >= 1 always: zeta_xB7 >= MIN_ZETA_XB7 > B7, and interval >= MIN_BLOCK_INTERVAL_TIME == 1.
    const uint64_t G = interval * (config.zeta_xB7 - B7);
    const uint64_t D = BASE_BLOCK_INTERVAL_TIME * B7 * config.gammaReciprocal;
    const u128 sat = u128(config.epsilonMax) + u128(config.betaMax);

    // Past the radius of the AM-GM form the summation has no closed equivalent, so fall back to the trivial maximum:
    // a clip only lowers a component, so eps + beta can never exceed epsilonMax + betaMax. This is a limit of the
    // FORMULA, not a claim that the drive stops -- the exact loop keeps stepping and clipping across the whole span.
    // The guard also keeps D - k*G positive. For the mainnet rates at interval 600, D / G = 75,876.
    if (k >= D / G) {
        return static_cast<uint64_t>(sat);
    }

    const uint64_t kG = k * G;              // < D after the guard
    const u128 inc =
        u128(1 + config.delta) * u128(eps0) * u128(kG) / u128(D - kG)
        // Per-step rounding: the offset above floors a subtracted term, so a
        // step can come up 1 internal unit high. Matches BCHN's
        // BoundSumAfterFullBlocks.
        + u128(k) * u128(1 + config.delta);
    return static_cast<uint64_t>(std::min<u128>(u128(s0) + inc, sat));
}

// Read the internal sum back as a block size limit, mirroring GetBlockSizeLimit: scale by the interval, then apply
// the 2GB cap unless disabled.
uint64_t LimitFromSum(const Config &config, uint64_t sum, uint64_t interval,
                      bool disable2GBCap) {
    const uint64_t limit =
        muldiv(sum, interval, BASE_BLOCK_INTERVAL_TIME * config.scalingFactor);
    return disable2GBCap ? limit : std::min<uint64_t>(limit, MAX_BLOCK_SIZE);
}

} // namespace

uint64_t State::CalcLookaheadBlockSizeLimit(const Config &config, size_t count,
                                            uint64_t interval,
                                            bool disable2GBCap) const {
    if (count == 0) {
        return GetBlockSizeLimit(config, disable2GBCap);
    }

    assert(interval >= MIN_BLOCK_INTERVAL_TIME &&
           interval <= MAX_BLOCK_INTERVAL_TIME);

    // The first transition, exactly: it responds to this state's stored block size and stored interval, and its
    // result -- a full block at `interval` -- is the state the remaining count - 1 blocks start from. Using
    // GetNextBlockSizeLimit to supply the size keeps this identical to the per-block loop's first iteration.
    const State s = NextBlockState(
        config, GetNextBlockSizeLimit(config, interval, disable2GBCap),
        interval);

    const uint64_t bound = BoundSumAfterFullBlocks(
        config, interval, s.GetControlBlockSize() + s.GetElasticBufferSize(),
        s.GetControlBlockSize(), static_cast<uint64_t>(count) - 1);
    return LimitFromSum(config, bound, interval, disable2GBCap);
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
