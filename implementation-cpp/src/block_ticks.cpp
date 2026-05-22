#include "block_ticks.h"
#include <algorithm>
#include <stdexcept>

void BlockTicks::validate() const {
    uint64_t prev_height = 0;
    bool first = true;
    for (const auto& [h, tau] : intervalChangeSchedule) {
        if (h == 0) {
            throw std::invalid_argument(
                "Schedule entries at height 0 are not allowed; "
                "genesis tau is fixed by convention");
        }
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
    // Find first override with key > height, step back one.
    auto it = std::upper_bound(
        intervalChangeSchedule.begin(), intervalChangeSchedule.end(), height,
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
    uint64_t current_tau = GetBlockIntervalTime(1);

    // Walk overrides that fall within (1, height].
    auto it = std::upper_bound(
        intervalChangeSchedule.begin(), intervalChangeSchedule.end(),
        uint64_t{1},
        [](uint64_t h, const std::pair<uint64_t, uint64_t>& e) {
            return h < e.first;
        });

    for (; it != intervalChangeSchedule.end() && it->first <= height; ++it) {
        total += (it->first - cursor) * current_tau;
        cursor = it->first;
        current_tau = it->second;
    }
    total += (height - cursor + 1) * current_tau;
    return total;
}

uint64_t BlockTicks::TickToHeight(uint64_t ticks) const noexcept {
    if (ticks == 0) return 0;

    uint64_t cumulative = 0;
    uint64_t cursor = 1;
    uint64_t current_tau = GetBlockIntervalTime(1);

    auto it = std::upper_bound(
        intervalChangeSchedule.begin(), intervalChangeSchedule.end(),
        uint64_t{1},
        [](uint64_t h, const std::pair<uint64_t, uint64_t>& e) {
            return h < e.first;
        });

    for (; it != intervalChangeSchedule.end(); ++it) {
        const uint64_t segment_blocks = it->first - cursor;
        const uint64_t segment_ticks = segment_blocks * current_tau;
        if (cumulative + segment_ticks >= ticks) {
            return cursor - 1 + (ticks - cumulative) / current_tau;
        }
        cumulative += segment_ticks;
        cursor = it->first;
        current_tau = it->second;
    }
    return cursor - 1 + (ticks - cumulative) / current_tau;
}
