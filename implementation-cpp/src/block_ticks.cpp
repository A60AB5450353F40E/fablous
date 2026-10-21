#include "block_ticks.h"

#include <algorithm>
#include <stdexcept>
#include <string>

BlockTicks::BlockTicks() {
    // Empty schedule: every block contributes BASE_BLOCK_INTERVAL_TIME, so this
    // is HeightToTick(MAX_HEIGHT) for the default mapping.
    tickAtMaxHeight_ = HeightToTick(MAX_HEIGHT);
}

void BlockTicks::validate() const {
    uint64_t prev_height = 0;                        // previous entry's height
    uint64_t prev_tau = BASE_BLOCK_INTERVAL_TIME;    // interval in force up to current entry
    uint64_t prev_tick = 0;                          // tick(prev_height)
    bool first = true;

    for (const IntervalChange& e : intervalChangeSchedule) {
        if (e.tau < MIN_BLOCK_INTERVAL_TIME || e.tau > MAX_BLOCK_INTERVAL_TIME) {
            throw std::invalid_argument(
                "scheduled block interval " + std::to_string(e.tau) +
                " out of range at entry height " + std::to_string(e.height));
        }
        if (BASE_BLOCK_INTERVAL_TIME % e.tau != 0) {
            throw std::invalid_argument(
                "scheduled block interval " + std::to_string(e.tau) +
                " does not divide BASE_BLOCK_INTERVAL_TIME at entry height " +
                std::to_string(e.height));
        }
        if (e.height > MAX_HEIGHT) {
            throw std::invalid_argument(
                "schedule entry height " + std::to_string(e.height) +
                " exceeds MAX_HEIGHT " + std::to_string(MAX_HEIGHT));
        }
        if (!first && e.height <= prev_height) {
            throw std::invalid_argument(
                "schedule entry height " + std::to_string(e.height) +
                " not greater than previous entry height " +
                std::to_string(prev_height));
        }

        // tick(e.height) = tick(prev_height) + (e.height - prev_height) * prev_tau.
        // Blocks prev_height+1 .. e.height use prev_tau (the interval in force before this entry takes effect),
        // so block e.height's own interval is prev_tau -- matching the "inclusive of its own interval" grid rule.
        uint64_t tick = prev_tick + (e.height - prev_height) * prev_tau;
        if (tick % BASE_BLOCK_INTERVAL_TIME != 0) {
            throw std::invalid_argument(
                "schedule entry height " + std::to_string(e.height) +
                " has tick " + std::to_string(tick) +
                ", not a multiple of BASE_BLOCK_INTERVAL_TIME " +
                std::to_string(BASE_BLOCK_INTERVAL_TIME));
        }

        prev_height = e.height;
        prev_tau = e.tau;
        prev_tick = tick;
        first = false;
    }
}

uint64_t BlockTicks::GetBlockIntervalTime(uint64_t height) const noexcept {
    if (height == 0) {
        // Genesis block: no schedule entry precedes it, so the default
        // target interval applies. (Handled explicitly because the lookup
        // below would underflow height - 1.)
        return BASE_BLOCK_INTERVAL_TIME;
    }
    // An entry {height, tau} sets the interval for blocks > height, so for block `height` we look for
    // the last entry with n < height.
    // Equivalent: upper_bound of (height - 1).
    auto it = std::upper_bound(
        intervalChangeSchedule.begin(), intervalChangeSchedule.end(),
        height - 1,
        [](uint64_t h, const IntervalChange& e) {
            return h < e.height;
        });
    if (it == intervalChangeSchedule.begin()) {
        return BASE_BLOCK_INTERVAL_TIME;
    }
    --it;
    return it->tau;
}

uint64_t BlockTicks::GetNextBlockIntervalTime(uint64_t height) const noexcept {
    if (height == UINT64_MAX) {
        // No next block exists; the interval in force for the last block carries forward (final schedule segment).
        return GetBlockIntervalTime(UINT64_MAX);
    }
    return GetBlockIntervalTime(height + 1);
}

uint64_t BlockTicks::HeightToTick(uint64_t height) const noexcept {
    if (height == 0) return 0;
    // Domain clamp, part of the documented contract: heights above MAX_HEIGHT
    // saturate. For the default schedule this is exactly where the sum would
    // overflow; for a smaller final tau it is conservative.
    if (height > MAX_HEIGHT) return MAX_TICK;

    uint64_t total = 0;
    uint64_t cursor = 1;          // first block contributing ticks
    uint64_t current_tau = BASE_BLOCK_INTERVAL_TIME;

    // Walk overrides that affect blocks <= height.
    auto it = intervalChangeSchedule.begin();
    while (it != intervalChangeSchedule.end() && it->height < height) {
        // This override changes tau for blocks > it->height.
        // So blocks from 'cursor' up to 'it->height' (inclusive) use current_tau.
        uint64_t segment_end = it->height;
        if (cursor <= segment_end) {
            uint64_t blocks = segment_end - cursor + 1;
            total += blocks * current_tau;
            cursor = segment_end + 1;
        }
        current_tau = it->tau;
        ++it;
    }
    // Remaining blocks up to 'height'
    if (cursor <= height) {
        total += (height - cursor + 1) * current_tau;
    }
    return total;
}

uint64_t BlockTicks::TickToHeight(uint64_t ticks) const noexcept {
    if (ticks == 0) return 0;

    // Beyond this point the answer would exceed the representable height domain;
    // clamp to the maximum rather than wrap in the final division.
    if (ticks >= tickAtMaxHeight_) {
        return MAX_HEIGHT;
    }

    uint64_t cumulative = 0;
    uint64_t cursor = 1;
    uint64_t current_tau = BASE_BLOCK_INTERVAL_TIME;

    auto it = intervalChangeSchedule.begin();
    while (it != intervalChangeSchedule.end()) {
        // This override changes tau for blocks > it->height.
        // Blocks from cursor up to it->height (inclusive) use current_tau.
        uint64_t segment_end = it->height;
        if (cursor <= segment_end) {
            uint64_t blocks = segment_end - cursor + 1;
            uint64_t segment_ticks = blocks * current_tau;
            if (cumulative + segment_ticks >= ticks) {
                // The tick mark falls inside this segment.
                return cursor - 1 + (ticks - cumulative) / current_tau;
            }
            cumulative += segment_ticks;
        }
        cursor = segment_end + 1;
        // Interval in force for blocks > it->height. Applies even when the entry's own segment
        // was empty (cursor > segment_end), e.g. a height-0 entry with cursor already at 1.
        current_tau = it->tau;
        ++it;
    }
    // After the last override, remaining blocks use current_tau.
    return cursor - 1 + (ticks - cumulative) / current_tau;
}
