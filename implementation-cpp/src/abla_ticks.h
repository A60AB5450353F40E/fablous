// Copyright (c) 2023 The Bitcoin developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#pragma once

#include <algorithm>
#include <cstdint>
#include <tuple>

#include "block_ticks.h"

/// ABLA, the Adaptive Blocksize-Limit Algorithm
///
/// Algorithm and data types for dynamically adjusting the block size limit permitted on the Bitcoin Cash
/// network.
///
/// Originally written by bitcoincashautist but adapted to C++ and to fit into the BCHN sources by Calin Culianu.
namespace abla_ticks {

// Default block size - was DEFAULT_CONSENSUS_BLOCK_SIZE
inline constexpr uint64_t DEFAULT_BLOCK_SIZE = 32'000'000u;
// Max block size (2 GB) - was MAX_CONSENSUS_BLOCK_SIZE
inline constexpr uint64_t MAX_BLOCK_SIZE = 2'000'000'000u;

// Recommended ceiling on BLOCK_DOWNLOAD_TICK_WINDOW; node policy, not consensus.
// NOT enforced by CalcDownloadLookahead: its closed form stays valid past this
// because beyond k = D / G base blocks it falls back to the trivial maximum
// (epsilonMax + betaMax), so only the buffer sizing is affected, never block
// validity.
inline constexpr uint64_t MAX_DOWNLOAD_TICK_WINDOW = 86'400; // one day of ticks
static_assert(MAX_DOWNLOAD_TICK_WINDOW % BASE_BLOCK_INTERVAL_TIME == 0);

/// Algorithm configuration -- this should be a part of a chain's consensus params.
struct Config {
    /// Initial control block size value, also used as floor value
    uint64_t epsilon0{};
    /// Initial elastic buffer size value, also used as floor value
    uint64_t beta0{};
    /// Reciprocal of control function "forget factor" value
    uint64_t gammaReciprocal{};
    /// Control function "asymmetry factor" value
    uint64_t zeta_xB7{};
    /// Reciprocal of elastic buffer decay rate
    uint64_t thetaReciprocal{};
    /// Elastic buffer "gear factor"
    uint64_t delta{};
    /// Maximum control block size value
    uint64_t epsilonMax{};
    /// Maximum elastic buffer size value
    uint64_t betaMax{};
    /// Scaling factor to apply when computing blocksize limit from internal state
    uint64_t scalingFactor{};

    /// Set epsilonMax and betaMax such that algo's internal arithmetic ops can't overflow UINT64_MAX
    void SetMax();

    /// Returns true if the configuration is valid and/or sane. On false return optional out `*err` is set to point to
    /// a constant string explaining the reason that it is invalid.
    [[nodiscard]] bool IsValid(const char **err = nullptr) const;

    /// Returns true if the configuration renders the algorithm as a 'no-op' that will always return a fixed size.
    /// This can only be true iff `epsilon0 == epsilonMax && beta0 == betaMax` (testnets 3 & 4 have this as true).
    [[nodiscard]] bool IsFixedSize() const;

    /// Returns a default configuration for mainnet, etc as suggested in the ABLA spec: https://gitlab.com/0353F40E/ebaa
    /// @param fixedSize - if `true`, set `epsilonMax = epsilon0`, `betaMax = beta0`, thus making the ABLA algorithm
    ///        a no-op that always returns `defaultBlockSize` as the static max block size. This is normally set to
    ///        `true` for testnet3 and testnet4 (where we do not want the max block size to grow over time).
    static Config MakeDefault(uint64_t defaultBlockSize = DEFAULT_BLOCK_SIZE,
                              bool fixedSize = false);
};

/// Algorithm's internal state
///
/// Intended to be used such that this State is associated with block N, and the block size limit for block N is to
/// be given by `state_N.GetBlockSizeLimit()`. Thus, when checking the limit for the next block N + 1, given the state
/// for N, one must do: `state_N.NextBlockState().GetBlockSizeLimit()`
///
/// Default is not a valid consensus state; use State(config, size) or FromTuple
class State {
    /// Saved with the state -- the actual block size in bytes for this block
    uint64_t blockSize{};

    /// Control function state
    uint64_t controlBlockSize{};
    /// Elastic buffer function state
    uint64_t elasticBufferSize{};

    /// Saved with the state -- the actual target block interval time in ticks for this block (1 tick = 1 ideal second)
    uint64_t blockIntervalTime{};

public:
    State() : blockIntervalTime(BASE_BLOCK_INTERVAL_TIME) {}

    /// Construct a state using defaults from Config (suitable for all blocks before ABLA activation)
    State(const Config &config, uint64_t blkSize)
        : blockSize(blkSize), controlBlockSize(config.epsilon0), elasticBufferSize(config.beta0), blockIntervalTime(BASE_BLOCK_INTERVAL_TIME) {}

    /// Get the block size limit for this block -- note this is capped at MAX_BLOCK_SIZE == 2GB unless
    /// `disable2GBCap` is set to true.
    uint64_t GetBlockSizeLimit(const Config &config, bool disable2GBCap = false) const;

    /// Return the block size limit for the next block after this one. This is a utility method for consensus code
    /// to quickly know the limit to apply to the next block, given the current tip's defined State.
    uint64_t GetNextBlockSizeLimit(const Config &config, uint64_t nextBlockIntervalTime, bool disable2GBCap = false) const {
        return NextBlockState(config, 0, nextBlockIntervalTime).GetBlockSizeLimit(config, disable2GBCap);
    }

    /// Advance the algorithm's state to the next block (N + 1), given the next block (N + 1) block size,
    /// algorithm state for this block (N), and global algorithm configuration.
    ///
    /// nextBlockIntervalTime must be > 0.
    State NextBlockState(const Config &config, uint64_t nextBlockSize, uint64_t nextBlockIntervalTime) const;

    /// Returns an integer upper bound on the block size limit reached by driving `count` full blocks at THIS
    /// state's own interval, expressed in that interval's units.
    ///
    /// O(1). Under a full block the buffer-dependent offset cancels and the control step reduces to
    /// floor(eps * G / D), with G = tau * (zeta - B7) and D = 600 * B7 * gammaReciprocal, so epsilon grows
    /// geometrically while every block also adds at most delta times that increment to beta. Bounding epsilon
    /// and beta as one sum is what keeps the form valid after either clip -- notably once epsilon is pinned at
    /// epsilonMax, where the gear term keeps charging beta from the unclipped control step and a bound on
    /// epsilon alone cannot capture it. See BoundSumAfterFull in abla_ticks.cpp for the derivation.
    ///
    /// The result is guaranteed to be >= what the exact per-block drive returns, and is within the dropped
    /// per-block decay of it (a few hundred bytes over a 2-hour window). Callers MUST NOT assume it equals the
    /// exact drive; a node implementing the exact drive may compare its answer with this one using >=.
    uint64_t CalcLookaheadBlockSizeLimit(const Config &config, size_t count, bool disable2GBCap = false) const;

    /// Upper bound on the per-block block size limit anywhere within the next
    /// `tickWindow` ticks, for download-buffer sizing. Schedule-agnostic: derived
    /// from the base interval alone.
    ///
    /// Counts ceil(tickWindow / 600) whole base-interval blocks. The first is driven
    /// out of this state at its own mined size and interval (the exact state of the
    /// upcoming block); the rest are assumed full at the base interval and are
    /// bounded in closed form rather than stepped. O(1), and valid for every
    /// tickWindow > 0 -- the closed form does not need the window capped, because
    /// past k = D / G base blocks it falls back to the trivial maximum
    /// (epsilonMax + betaMax), which is conservative rather than a saturation claim.
    ///
    /// The bound is an upper bound, not the in-window peak: it drops the buffer's
    /// per-block decay, which can only make it larger. Exact on a 600-tick chain
    /// modulo that slack; on a shorter-interval chain the limit is read back in the
    /// larger base unit, so the value over-estimates the in-force limit by at least
    /// the base/next ratio (~10x at a 60-tick target). It fails open: it can only
    /// over-size the download buffer, never reject a valid block.
    ///
    /// Note:
    ///   - tickWindow == 0 returns this state's own limit (the window holds no
    ///     block); every tickWindow >= 1 drives at least one block.
    uint64_t CalcDownloadLookahead(const Config &config, uint64_t tickWindow, bool disable2GBCap = false) const;

    /// Query this block's size
    uint64_t GetBlockSize() const { return blockSize; }
    /// Query this state's "control block size"
    uint64_t GetControlBlockSize() const { return controlBlockSize; }
    /// Query this state's "elastic buffer size"
    uint64_t GetElasticBufferSize() const { return elasticBufferSize; }
    /// Query this state's block interval time (ticks)
    uint64_t GetBlockIntervalTime() const { return blockIntervalTime; }

    /// Returns true if this state is valid relative to `config`. On false return, optional out `err` is set
    /// to point to a constant string explaining the reason that this state is invalid.
    [[nodiscard]] bool IsValid(const Config &config, const char **err = nullptr) const;

    // -- To/From a tuple (mainly used by tests) --

    auto ToTuple() const { return std::tuple(blockSize, controlBlockSize, elasticBufferSize, blockIntervalTime); }
    static State FromTuple(const std::tuple<uint64_t, uint64_t, uint64_t, uint64_t> &tup) {
        State ret;
        std::tie(ret.blockSize, ret.controlBlockSize, ret.elasticBufferSize, ret.blockIntervalTime) = tup;
        return ret;
    }

    // -- Minimal comparison ops --

    bool operator<(const State &o) const { return ToTuple() < o.ToTuple(); }
    bool operator==(const State &o) const { return ToTuple() == o.ToTuple(); }
    bool operator!=(const State &o) const { return ToTuple() != o.ToTuple(); }
};

// --- Some constants ---
// These are exposed here for unit tests, normally client code shouldn't need these.

/**
 * Constant 2^7, used as fixed precision for algorithm's "asymmetry factor" configuration value, e.g. we will
 * store the real number 1.5 as integer 192 so when we want to multiply or divide an integer with value of 1.5,
 * we will do muldiv(value, 192, B7) or muldiv(value, B7, 192).
 */
inline constexpr uint64_t B7 = 1u << 7u;

// Sanity ranges for configuration values
inline constexpr uint64_t MIN_ZETA_XB7 = 129u; ///< zeta real value of 1.0078125
inline constexpr uint64_t MAX_ZETA_XB7 = 256u; ///< zeta real value of 2.0000000
inline constexpr uint64_t MIN_GAMMA_RECIPROCAL = 9484u;
inline constexpr uint64_t MAX_GAMMA_RECIPROCAL = 151744u;
inline constexpr uint64_t MIN_DELTA = 0u;
inline constexpr uint64_t MAX_DELTA = 32u;
inline constexpr uint64_t MIN_THETA_RECIPROCAL = 9484u;
inline constexpr uint64_t MAX_THETA_RECIPROCAL = 151744u;

} // namespace abla_ticks
