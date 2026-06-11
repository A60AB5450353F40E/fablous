#pragma once
#include <cstdint>
#include <utility>
#include <vector>

/*
Height-tick convention
-----------------------
Genesis block (height 0) contributes 0 ticks.
Each subsequent block contributes a number of ticks equal to its target
interval τ (tau). The total ticks at height h is the sum of τ for blocks
1…h.

The default τ for every block is BASE_BLOCK_INTERVAL_TIME = 600 ticks.

Schedule semantics
------------------
The schedule is a (possibly empty) list of overrides to the default interval.
Each entry {n, tau} means:
  "The block built on top of block n (i.e., block n+1) shall have a target
   interval of tau ticks, and every subsequent block does too until the next
   override (if any)."

Height 0 entries are permitted, setting the interval of block 1.
Entries must be strictly ascending in n. tau must be in
[MIN_BLOCK_INTERVAL_TIME, BASE_BLOCK_INTERVAL_TIME].
*/

// Maximum block interval (ticks = seconds), 1800 == 30 minutes
inline constexpr uint64_t MAX_BLOCK_INTERVAL_TIME = 1800u;
// Base block interval (ticks = seconds), 600 == 10 minutes
inline constexpr uint64_t BASE_BLOCK_INTERVAL_TIME = 600u;
// Minimum block interval (ticks = seconds), 1 == 1 second
inline constexpr uint64_t MIN_BLOCK_INTERVAL_TIME = 1u;

struct BlockTicks {
    // Sorted by height, strictly ascending. May be empty.
    // Each entry {n, tau} sets the interval for blocks > n
    // (i.e., block n+1 and onwards) to tau, until the next override.
    std::vector<std::pair<uint64_t, uint64_t>> intervalChangeSchedule;

    // Default: empty schedule, every block uses BASE_BLOCK_INTERVAL_TIME
    BlockTicks() = default;

    // Initialize from a schedule. Heights must be strictly ascending,
    // tau must be in [MIN_BLOCK_INTERVAL_TIME, BASE_BLOCK_INTERVAL_TIME].
    explicit BlockTicks(std::vector<std::pair<uint64_t, uint64_t>> schedule)
        : intervalChangeSchedule(std::move(schedule)) { validate(); }

    // Throws std::invalid_argument on an ill-formed schedule.
    void validate() const;

    // Based on configured schedule, convert height to tick.
    // Height 0 → 0 ticks. For h > 0, sum tau of blocks 1…h.
    uint64_t HeightToTick(uint64_t height) const noexcept;

    // Based on configured schedule, convert tick to height.
    // Returns the highest height whose cumulative ticks ≤ ticks.
    // (Tick 0 → height 0.)
    uint64_t TickToHeight(uint64_t ticks) const noexcept;

    // Tick interval (tau) contributed by the block reaching `height`.
    // Genesis (height 0) returns 0.
    uint64_t GetBlockIntervalTime(uint64_t height) const noexcept;

    // Tick interval (tau) that the block coming after this one will have.
    // Equivalent to GetBlockIntervalTime(height + 1).
    uint64_t GetNextBlockIntervalTime(uint64_t height) const noexcept;
};
