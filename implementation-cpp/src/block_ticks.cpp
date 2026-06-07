#include "block_ticks.h"
#include <algorithm>
#include <stdexcept>

void BlockTicks::validate() const {
    uint64_t prev_height = 0;
    bool first = true;
    for (const auto& [h, tau] : intervalChangeSchedule) {
        // height 0 is allowed (sets tau for block 1)
        if (tau < MIN_BLOCK_INTERVAL_TIME || tau > BASE_BLOCK_INTERVAL_TIME) {
            throw std::invalid_argument(
                "Scheduled target block interval out of range");
        }
        if (!first && h <= prev_height) {
            throw std::invalid_argument(
                "Schedule must be strictly ascending in height");
        }
        prev_height = h;
        first = false;
    }
}

uint64_t BlockTicks::GetBlockIntervalTime(uint64_t height) const noexcept {
    if (height == 0) {
        // Genesis block contributes 0 ticks
        return 0;
    }
    // An entry {n, tau} sets the interval for blocks > n,
    // so for block 'height' we look for the last entry with n < height.
    // Equivalent: upper_bound of (height - 1)
    auto it = std::upper_bound(
        intervalChangeSchedule.begin(), intervalChangeSchedule.end(),
        height - 1,
        [](uint64_t h, const std::pair<uint64_t, uint64_t>& e) {
            return h < e.first;
        });
    if (it == intervalChangeSchedule.begin()) {
        return BASE_BLOCK_INTERVAL_TIME;
    }
    --it;
    return it->second;
}

uint64_t BlockTicks::GetNextBlockIntervalTime(uint64_t height) const noexcept {
    return GetBlockIntervalTime(height + 1);
}

uint64_t BlockTicks::HeightToTick(uint64_t height) const noexcept {
    if (height == 0) return 0;

    uint64_t total = 0;
    uint64_t cursor = 1;          // first block contributing ticks
    uint64_t current_tau = BASE_BLOCK_INTERVAL_TIME;

    // Walk overrides that affect blocks ≤ height.
    auto it = intervalChangeSchedule.begin();
    while (it != intervalChangeSchedule.end() && it->first < height) {
        // This override changes tau for blocks > it->first.
        // So blocks from 'cursor' up to 'it->first' (inclusive) use current_tau.
        uint64_t segment_end = it->first;
        if (cursor <= segment_end) {
            uint64_t blocks = segment_end - cursor + 1;
            total += blocks * current_tau;
            cursor = segment_end + 1;
        }
        current_tau = it->second;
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

    uint64_t cumulative = 0;
    uint64_t cursor = 1;
    uint64_t current_tau = BASE_BLOCK_INTERVAL_TIME;

    auto it = intervalChangeSchedule.begin();
    while (it != intervalChangeSchedule.end()) {
        // This override changes tau for blocks > it->first.
        // Blocks from cursor up to it->first (inclusive) use current_tau.
        uint64_t segment_end = it->first;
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
        current_tau = it->second;
        ++it;
    }
    // After the last override, remaining blocks use current_tau.
    return cursor - 1 + (ticks - cumulative) / current_tau;
}
