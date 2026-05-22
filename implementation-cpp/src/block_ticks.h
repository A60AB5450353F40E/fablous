#pragma once
#include <cstdint>
#include <utility>
#include <vector>

/*
Height-tick convention
https://gitlab.com/0353F40E/fablous/-/blob/master/readme.md?ref_type=heads#blockchain-height-abstraction

        +-------+ height 1, tick 600
        |       |
        |       |
        |       |
        |       |
        | +600  | block 1, adds 600 ticks to blockchain height
        |       |
        |       |
        |       |
        |       |
        |       |
    ----+-------+---- height 0, tick 0    <-- height is the blockchain height after the block is added
        | +600  |                         <-- genesis block: tick 0 is anchored here, but tau is
        +-------+                             BASE_BLOCK_INTERVAL_TIME by convention (as if extending
                                              from a notional negative height). No ticks are added
                                              to the visible chain at genesis.

Schedule semantics
------------------
The schedule is a (possibly empty) list of overrides to the base block
interval. Each entry {H, tau} means: "the block at height H, and all
subsequent blocks, contribute tau ticks until the next override (if any)."

Height 0 may not appear in the schedule: the genesis block's tau is fixed
by convention at BASE_BLOCK_INTERVAL_TIME.

If the schedule is empty, every block contributes BASE_BLOCK_INTERVAL_TIME.
*/

// Base block interval (ticks = seconds), 600 == 10 minutes
inline constexpr uint64_t BASE_BLOCK_INTERVAL_TIME = 600u;
// Minimum block interval (ticks = seconds), 1 == 1 second
inline constexpr uint64_t MIN_BLOCK_INTERVAL_TIME = 1u;

struct BlockTicks {
    // Sorted by height, strictly ascending. May be empty.
    // Height 0 entries are not permitted.
    std::vector<std::pair<uint64_t, uint64_t>> intervalChangeSchedule;

    // Default: empty schedule, every block uses BASE_BLOCK_INTERVAL_TIME
    BlockTicks() = default;

    // Initialize from a schedule. Heights must be strictly ascending,
    // height 0 is not allowed, and each tau must lie in
    // [MIN_BLOCK_INTERVAL_TIME, BASE_BLOCK_INTERVAL_TIME].
    explicit BlockTicks(std::vector<std::pair<uint64_t, uint64_t>> schedule)
        : intervalChangeSchedule(std::move(schedule)) { validate(); }

    // Throws std::invalid_argument on an ill-formed schedule.
    void validate() const;

    // Based on configured schedule, convert height to tick.
    uint64_t HeightToTick(uint64_t height) const noexcept;

    // Based on configured schedule, convert tick to height.
    // Returns nearest height *below* the tick mark, e.g. with the default
    // schedule, tick 601 returns height 1 (exactly 600 ticks).
    uint64_t TickToHeight(uint64_t ticks) const noexcept;

    // Tick interval (tau) contributed by the block reaching the given height.
    // By convention, the genesis block (height 0) has
    // tau = BASE_BLOCK_INTERVAL_TIME (as if extending from a notional
    // negative height); this keeps the function continuous and avoids a
    // special case at 0.
    uint64_t GetBlockIntervalTime(uint64_t height) const noexcept;

    // Tick interval (tau) that the block coming after this one will have.
    uint64_t GetNextBlockIntervalTime(uint64_t height) const noexcept;
};
