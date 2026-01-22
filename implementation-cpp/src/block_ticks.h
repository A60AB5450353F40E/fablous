#pragma once
#include <cstdint>
#include <map>

/*
Height-tick convention
https://gitlab.com/0353F40E/fablous/-/blob/master/readme.md?ref_type=heads#blockchain-height-abstraction

        +-------+ height 1, tick 600,000
        |       |
        |       |
        |       |
        |       |
        | +600k | block 1, adds 600k ticks to blockchain height
        |       |
        |       |
        |       |
        |       |
        |       |
    ----+-------+---- height 0, tick 0                    <-- height is the blockchain height after the block is added
        |   0   |                                         <-- genesis block reaches height 0, tick 0
        +-------+

*/

// Base block interval (ticks = milliseconds), 600k == 10 minutes
inline constexpr uint64_t BASE_BLOCK_INTERVAL_TIME = 600'000u;
// Minimum block interval (ticks = milliseconds), 1k == 1 second
inline constexpr uint64_t MIN_BLOCK_INTERVAL_TIME = 1'000u;

struct BlockTicks {
    // Interval time change schedule in the form of: block height, next block's interval time
    const std::map<uint64_t, uint64_t> intervalChangeSchedule;

    // Default schedule: constant 10-minute target time
    BlockTicks() : intervalChangeSchedule({{0, 600'000}}) { validate(); }

    // Initialize by providing a schedule as std::map<uint64_t, uint64_t>
    BlockTicks(std::map<uint64_t, uint64_t> schedule) : intervalChangeSchedule(std::move(schedule)) { validate(); }

    // Schedule must be non-empty, first entry must be for height 0, and interval time must be in a sane range, throws on invalid schedule
    void validate() const;

    // Based on configured schedule, convert height to tick
    uint64_t HeightToTick(uint64_t height) const;
    // Based on configured schedule, convert tick to height
    // Returns nearest height *below* the tick mark e.g. 601k returns height 1 (exactly 600k ticks)
    uint64_t TickToHeight(uint64_t ticks) const;

    // Returns the tick interval (tau) contributed by the block reaching given height
    uint64_t GetBlockIntervalTime(uint64_t height) const noexcept;

    // Returns the tick interval (tau) that the block coming after this one will have
    uint64_t GetNextBlockIntervalTime(uint64_t height) const noexcept;
};
