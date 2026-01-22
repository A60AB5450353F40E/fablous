#include <cassert>
#include <stdexcept>
#include "block_ticks.h"

void BlockTicks::validate() const {
    // Must be non-empty
    if (intervalChangeSchedule.empty()) {
        throw std::invalid_argument("Schedule must be non-empty");
    }
    // First entry must be for height 0
    if (intervalChangeSchedule.begin()->first != 0) {
        throw std::invalid_argument("First entry in the schedule must be for height 0");
    }
    // Range check for each tau
    for (const auto& entry : intervalChangeSchedule) {
        if (entry.second < MIN_BLOCK_INTERVAL_TIME || entry.second > BASE_BLOCK_INTERVAL_TIME) {
            throw std::invalid_argument("Scheduled target block interval out of range");
        }
    }
}

// Based on configured schedule, convert height to tick
uint64_t BlockTicks::HeightToTick(uint64_t height) const {
    if (height == 0) {
        return 0;
    }

    uint64_t total_ticks = 0;
    auto it = intervalChangeSchedule.begin();
    assert(!intervalChangeSchedule.empty()); // schedule must have at least 1 datum
    assert(it->first == 0); // schedule must start at height 0
    uint64_t prev_height = it->first; // = 0;
    uint64_t current_tau = it->second;
    ++it;
    for (; it != intervalChangeSchedule.end(); ++it) {
        uint64_t next_height = it->first;
        if (height < next_height) {
            // Partial interval up to height
            total_ticks += (height - prev_height) * current_tau;
            return total_ticks;
        }
        // Full interval up to next_height
        total_ticks += (next_height - prev_height) * current_tau;
        prev_height = next_height;
        current_tau = it->second;
    }

    // If height is beyond the last schedule point
    total_ticks += (height - prev_height) * current_tau;
    return total_ticks;
}

uint64_t BlockTicks::TickToHeight(uint64_t ticks) const {
    if (ticks == 0) {
        return 0;
    }

    uint64_t cumulative_ticks = 0;
    auto it = intervalChangeSchedule.begin();
    assert(!intervalChangeSchedule.empty()); // schedule must have at least 1 datum
    assert(it->first == 0); // schedule must start at height 0
    uint64_t prev_height = it->first; // = 0;
    uint64_t current_tau = it->second;
    ++it;
    for (; it != intervalChangeSchedule.end(); ++it) {
        uint64_t next_height = it->first;
        uint64_t delta_height = next_height - prev_height;
        uint64_t ticks_in_interval = delta_height * current_tau;
        if (cumulative_ticks + ticks_in_interval >= ticks) {
            // Partial segment in this interval
            return prev_height + (ticks - cumulative_ticks) / current_tau;
        }
        // Full interval
        cumulative_ticks += ticks_in_interval;
        prev_height = next_height;
        current_tau = it->second;
    }

    // Beyond the last schedule point
    return prev_height + (ticks - cumulative_ticks) / current_tau;
}


// Returns the tick interval (tau) contributed by the block reaching given height
uint64_t BlockTicks::GetBlockIntervalTime(uint64_t height) const noexcept {
    assert(!intervalChangeSchedule.empty()); // schedule must have at least 1 datum
    assert(intervalChangeSchedule.begin()->first == 0); // schedule must start at height 0
    if (height == 0) {
        return 0;
    }
    auto it = intervalChangeSchedule.lower_bound(height);
    --it;
    return it->second;
}

// Returns the tick interval (tau) that the block coming after this one will have
uint64_t BlockTicks::GetNextBlockIntervalTime(uint64_t height) const noexcept {
    return GetBlockIntervalTime(height + 1);
}
