// implementation-cpp/src/subsidy_ticks.h
//
// Tick-scaled block subsidy, reference implementation.
//
// Legacy (validation.cpp):
//   halvings = nHeight / 210,000; subsidy = (50 * COIN) >> halvings
// Ticks (CHIP Block Subsidy):
//   halvings = chunk(tick) / 210,000; subsidy = ((50e8 * tau / 600)) >> halvings
//
// where chunk(tick) = ceil(tick / 600) is the 600-tick chunk containing the
// block's interval: the smallest c with tick <= 600 * c.
//
// Keying on the chunk — not the raw end tick — is what makes the schedule
// preserve the legacy era totals. Under a 60-tick cadence a chunk holds ten
// blocks but only its last has an end tick on the chunk boundary, so a raw
// tick/126,000,000 key would put nine of the ten in the previous era and mint
// them at double rate. On the uniform 600-tick schedule chunk(h) == h, so this
// reduces exactly to tick / 126,000,000 and to the legacy height form.
//
// The reduction holds because tau divides 600 and every schedule entry sits on
// the 600-grid: each block's interval lies wholly within one chunk, and every
// multiple of 600 is a block end tick.

#pragma once

#include "block_ticks.h"

#include <cstdint>

namespace subsidy_ticks {

inline constexpr uint64_t SUBSIDY_HALVING_INTERVAL = 126'000'000; // ticks
inline constexpr uint64_t LEGACY_HALVING_INTERVAL = 210'000;      // chunks
inline constexpr uint64_t COIN = 100'000'000;
inline constexpr uint64_t MAX_HALVINGS = 64;
inline constexpr uint64_t BASE_SUBSIDY = 50;

// Largest era with a nonzero subsidy for the two named intervals:
// 5e9>>32 = 1 (tau 600), 5e8>>28 = 1 (tau 60).
inline constexpr uint64_t LAST_NONZERO_ERA_600 = 32;
inline constexpr uint64_t LAST_NONZERO_ERA_60 = 28;

// 600-tick chunk containing a block whose interval ends at `tick`.
inline uint64_t ChunkOfTick(uint64_t tick) {
    return (tick + (BASE_BLOCK_INTERVAL_TIME - 1)) / BASE_BLOCK_INTERVAL_TIME;
}

// Halving count for a block whose interval ends at `tick`.
// Equals (tick + 599) / 126,000,000 since 600 * 210,000 == 126,000,000.
inline uint64_t HalvingsOfTick(uint64_t tick) {
    return ChunkOfTick(tick) / LEGACY_HALVING_INTERVAL;
}

// Satoshi subsidy for a block ending at `tick` with target interval `tau`.
inline uint64_t GetBlockSubsidyTicks(uint64_t tick, uint64_t tau) {
    const uint64_t halvings = HalvingsOfTick(tick);
    if (halvings >= MAX_HALVINGS) {
        return 0;
    }
    // Halve first, then scale by the interval ratio. The reverse order gives the
    // same value (nested floor), but this order matches the deployed node and
    // GetBlockSubsidyLegacy() below, so the two forms differ only in the scale step.
    return ((BASE_SUBSIDY * COIN) >> halvings) * tau / 600;
}

// Legacy BCHN form, for the tau-600 equivalence pin.
inline uint64_t GetBlockSubsidyLegacy(uint64_t height) {
    const uint64_t halvings = height / LEGACY_HALVING_INTERVAL;
    if (halvings >= MAX_HALVINGS) {
        return 0;
    }
    return (BASE_SUBSIDY * COIN) >> halvings;
}

// Largest era with a nonzero subsidy for uniform interval `tau`:
// the largest k with ((50e8 * tau / 600) >> k) > 0.
inline uint64_t LastNonzeroEra(uint64_t tau) {
    const uint64_t base = (BASE_SUBSIDY * COIN * tau) / 600;
    for (uint64_t k = MAX_HALVINGS; k-- > 1;) {
        if ((base >> k) > 0) {
            return k;
        }
    }
    return 0;
}

// Inclusive block range [first, last] of era `era`, whose chunks are
// [210,000*era, 210,000*(era+1) - 1], i.e. whose end ticks lie in
// (126,000,000*era - 600, 126,000,000*(era+1) - 600].
// Era 0 starts at genesis (height 0).
inline void EraBlockRange(const BlockTicks &bt, uint64_t era, uint64_t &first,
                          uint64_t &last) {
    const uint64_t lo = era * SUBSIDY_HALVING_INTERVAL;
    const uint64_t hi = (era + 1) * SUBSIDY_HALVING_INTERVAL;
    first = (era == 0) ? 0
                       : bt.TickToHeight(lo - BASE_BLOCK_INTERVAL_TIME) + 1;
    last = bt.TickToHeight(hi - BASE_BLOCK_INTERVAL_TIME);
}

// Total satoshis minted by era `era`, split across any interval change that
// falls inside it (only the era containing the target-time change mixes
// cadences). Every block in the era uses the era's fixed subsidy.
inline uint64_t EraTotalSats(const BlockTicks &bt, uint64_t era) {
    if (era >= MAX_HALVINGS) {
        return 0;
    }
    uint64_t first = 0, last = 0;
    EraBlockRange(bt, era, first, last);
    if (first > last) {
        return 0;
    }
    const uint64_t eraTick = era * SUBSIDY_HALVING_INTERVAL;
    uint64_t total = 0, h = first;
    while (h <= last) {
        const uint64_t tau = bt.GetBlockIntervalTime(h);
        uint64_t segEnd = last;
        for (const auto &e : bt.GetSchedule()) {
            const uint64_t c = e.height + 1; // interval set for blocks > e.height
            if (c > h && c - 1 < segEnd) {
                segEnd = c - 1;
            }
        }
        total += (segEnd - h + 1) * GetBlockSubsidyTicks(eraTick, tau);
        h = segEnd + 1;
    }
    return total;
}

// Total satoshis minted over the whole schedule.
inline uint64_t TotalSubsidySats(const BlockTicks &bt) {
    uint64_t total = 0;
    for (uint64_t k = 0; k < MAX_HALVINGS; ++k) {
        total += EraTotalSats(bt, k);
    }
    return total;
}

// Cumulative satoshis minted through the end of era `era` (eras 0..era
// inclusive): the running total after the last block of that era.
inline uint64_t CumulativeSatsThroughEra(const BlockTicks &bt, uint64_t era) {
    uint64_t total = 0;
    for (uint64_t k = 0; k <= era && k < MAX_HALVINGS; ++k) {
        total += EraTotalSats(bt, k);
    }
    return total;
}

} // namespace subsidy_ticks
