// implementation-cpp/src/subsidy_ticks.h
//
// Tick-scaled block subsidy, reference implementation.
//
// Legacy (validation.cpp):
//   halvings = nHeight / chunksPerEra; subsidy = (50 * COIN) >> halvings
// Ticks (CHIP Block Subsidy):
//   halvings = chunk(tick) / chunksPerEra; subsidy = ((50e8 >> halvings) * tau / 600)
//
// where chunk(tick) = ceil(tick / 600) is the 600-tick chunk containing the
// block's interval: the smallest c with tick <= 600 * c. chunksPerEra is a
// network parameter (the CHIP's chunks_per_era): 210,000 on the BCH networks,
// 150 on regtest.
//
// Keying on the chunk — not the raw end tick — is what makes the schedule
// preserve the legacy era totals. Under a 60-tick cadence a chunk holds ten
// blocks but only its last has an end tick on the chunk boundary, so a raw
// tick/(600 * chunksPerEra) key would put nine of the ten in the previous era
// and mint them at double rate. On the uniform 600-tick schedule chunk(h) == h,
// so this reduces exactly to tick/(600 * chunksPerEra) and to the legacy height
// form.
//
// The reduction holds because tau divides 600 and every schedule entry sits on
// the 600-grid: each block's interval lies wholly within one chunk, and every
// multiple of 600 is a block end tick.
//
// The era length is a consensus parameter, not a constant of this module: the
// tick span of an era is derived from chunksPerEra, so nothing here assumes
// 210,000.

#pragma once

#include "block_ticks.h"

#include <cassert>
#include <cstdint>
#include <limits>

namespace subsidy_ticks {

inline constexpr uint64_t COIN = 100'000'000;
inline constexpr uint64_t MAX_HALVINGS = 64;
inline constexpr uint64_t BASE_SUBSIDY = 50;

// Chunks per halving era, per network (the CHIP's chunks_per_era).
inline constexpr uint64_t CHUNKS_PER_ERA_BCH = 210'000;
inline constexpr uint64_t CHUNKS_PER_ERA_REGTEST = 150;

// A network's halving schedule. The era length is kept in chunks rather than
// ticks because chunk keying is what selects the era: a block's chunk decides,
// never its raw end tick, so this parameter must not be pre-multiplied by
// anything schedule-dependent.
struct HalvingSchedule {
    uint64_t chunksPerEra{};

    constexpr explicit HalvingSchedule(uint64_t chunks) noexcept
        : chunksPerEra{chunks} {}

    static constexpr HalvingSchedule BCH() noexcept {
        return HalvingSchedule{CHUNKS_PER_ERA_BCH};
    }
    static constexpr HalvingSchedule Regtest() noexcept {
        return HalvingSchedule{CHUNKS_PER_ERA_REGTEST};
    }

    //! Era length in ticks (126,000,000 on the BCH networks; 90,000 on regtest).
    constexpr uint64_t ticksPerEra() const noexcept {
        return chunksPerEra * BASE_BLOCK_INTERVAL_TIME;
    }

    //! Nonzero era length, with a tick span that cannot overflow.
    constexpr bool IsValid() const noexcept {
        return chunksPerEra > 0 &&
               chunksPerEra <= std::numeric_limits<uint64_t>::max() /
                                   BASE_BLOCK_INTERVAL_TIME;
    }
};

// Largest era with a nonzero subsidy for the two named intervals:
// 5e9>>32 = 1 (tau 600), 5e8>>28 = 1 (tau 60). These follow from the base
// subsidy alone and are independent of the era length.
inline constexpr uint64_t LAST_NONZERO_ERA_600 = 32;
inline constexpr uint64_t LAST_NONZERO_ERA_60 = 28;

// 600-tick chunk containing a block whose interval ends at `tick`.
inline uint64_t ChunkOfTick(uint64_t tick) {
    return (tick + (BASE_BLOCK_INTERVAL_TIME - 1)) / BASE_BLOCK_INTERVAL_TIME;
}

// Halving count for a block whose interval ends at `tick`, under `sched`.
inline uint64_t HalvingsOfTick(const HalvingSchedule sched, uint64_t tick) {
    assert(sched.IsValid());
    return ChunkOfTick(tick) / sched.chunksPerEra;
}

// Satoshi subsidy for a block ending at `tick` with target interval `tau`.
//
// Halving is applied before the interval scaling. This order is normative: it
// matches the deployed node, and it makes the truncated-/10 identity hold as
// written. The reverse order (scale, then halve) yields the same value whenever
// tau divides 600, which the schedule constraints guarantee, but that is
// incidental to this order rather than a reason to pick it.
inline uint64_t GetBlockSubsidyTicks(const HalvingSchedule sched, uint64_t tick,
                                     uint64_t tau) {
    const uint64_t halvings = HalvingsOfTick(sched, tick);
    if (halvings >= MAX_HALVINGS) {
        return 0;
    }
    return ((BASE_SUBSIDY * COIN) >> halvings) * tau / BASE_BLOCK_INTERVAL_TIME;
}

// Legacy BCHN form, for the tau-600 equivalence pin.
inline uint64_t GetBlockSubsidyLegacy(const HalvingSchedule sched,
                                      uint64_t height) {
    assert(sched.IsValid());
    const uint64_t halvings = height / sched.chunksPerEra;
    if (halvings >= MAX_HALVINGS) {
        return 0;
    }
    return (BASE_SUBSIDY * COIN) >> halvings;
}

// Largest era with a nonzero subsidy for uniform interval `tau`:
// the largest k with ((50e8 * tau / 600) >> k) > 0.
inline uint64_t LastNonzeroEra(uint64_t tau) {
    const uint64_t base = (BASE_SUBSIDY * COIN * tau) / BASE_BLOCK_INTERVAL_TIME;
    for (uint64_t k = MAX_HALVINGS; k-- > 1;) {
        if ((base >> k) > 0) {
            return k;
        }
    }
    return 0;
}

// Inclusive block range [first, last] of era `era`, whose chunks are
// [chunksPerEra*era, chunksPerEra*(era+1) - 1], i.e. whose end ticks lie in
// (ticksPerEra*era - 600, ticksPerEra*(era+1) - 600].
// Era 0 starts at genesis (height 0).
inline void EraBlockRange(const BlockTicks &bt, const HalvingSchedule sched,
                          uint64_t era, uint64_t &first, uint64_t &last) {
    assert(sched.IsValid());
    const uint64_t lo = era * sched.ticksPerEra();
    const uint64_t hi = (era + 1) * sched.ticksPerEra();
    first = (era == 0) ? 0
                       : bt.TickToHeight(lo - BASE_BLOCK_INTERVAL_TIME) + 1;
    last = bt.TickToHeight(hi - BASE_BLOCK_INTERVAL_TIME);
}

// Total satoshis minted by era `era`, split across any interval change that
// falls inside it (only the era containing the target-time change mixes
// cadences). Every block in the era uses the era's fixed subsidy.
inline uint64_t EraTotalSats(const BlockTicks &bt, const HalvingSchedule sched,
                             uint64_t era) {
    if (era >= MAX_HALVINGS) {
        return 0;
    }
    uint64_t first = 0, last = 0;
    EraBlockRange(bt, sched, era, first, last);
    if (first > last) {
        return 0;
    }
    const uint64_t eraTick = era * sched.ticksPerEra();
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
        total += (segEnd - h + 1) * GetBlockSubsidyTicks(sched, eraTick, tau);
        h = segEnd + 1;
    }
    return total;
}

// Total satoshis minted over the whole schedule.
inline uint64_t TotalSubsidySats(const BlockTicks &bt,
                                 const HalvingSchedule sched) {
    uint64_t total = 0;
    for (uint64_t k = 0; k < MAX_HALVINGS; ++k) {
        total += EraTotalSats(bt, sched, k);
    }
    return total;
}

// Cumulative satoshis minted through the end of era `era` (eras 0..era
// inclusive): the running total after the last block of that era.
inline uint64_t CumulativeSatsThroughEra(const BlockTicks &bt,
                                         const HalvingSchedule sched,
                                         uint64_t era) {
    uint64_t total = 0;
    for (uint64_t k = 0; k <= era && k < MAX_HALVINGS; ++k) {
        total += EraTotalSats(bt, sched, k);
    }
    return total;
}

} // namespace subsidy_ticks
