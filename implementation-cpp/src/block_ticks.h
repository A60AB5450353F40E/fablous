#pragma once
#include <cstdint>
#include <stdexcept>
#include <utility>
#include <vector>

/*
Height-tick convention
-----------------------
The genesis block (height 0) ends at tick 0 and contributes no ticks to the
cumulative tick. Its own target interval is the default
BASE_BLOCK_INTERVAL_TIME (600), because no schedule entry precedes it.
Each subsequent block contributes a number of ticks equal to its target
interval tau. The total ticks at height h is the sum of tau for blocks 1..h
(equivalently, T(h) = T(h-1) + tau(h), with T(0) = 0).

The default tau for every block is BASE_BLOCK_INTERVAL_TIME = 600 ticks.

Schedule semantics
------------------
The schedule is a (possibly empty) list of overrides to the default interval.
Each entry {n, tau} means:
  "The block built on top of block n (i.e., block n+1) shall have a target
   interval of tau ticks, and every subsequent block does too until the next
   override (if any)."

Height 0 entries are permitted, setting the interval of block 1.
Entries must be strictly ascending in n.
tau must be in [MIN_BLOCK_INTERVAL_TIME, MAX_BLOCK_INTERVAL_TIME].
tau must divide BASE_BLOCK_INTERVAL_TIME.
BASE_BLOCK_INTERVAL_TIME must divide tick(n)
    (tick(n) inclusive of block n's own interval).
Height of entry must not exceed MAX_HEIGHT.

CHIP correspondence
-------------------
The CHIP denotes by H_a the last block mined under the previous target
interval (tau), and writes the schedule as {H_a, next_tau}. An entry
{n, tau} here is exactly that pair: block n keeps the old interval, block
n + 1 and every following block use tau until the next entry. Equivalently,
for an entry {H_a, next_tau}:
  GetBlockIntervalTime(H_a)     == the previous tau
  GetNextBlockIntervalTime(H_a) == next_tau
Consequently H_a is not arbitrary: the grid rule below ("BASE must divide
tick(n)") requires the CHIP's activation height to be chosen so that the
cumulative tick at H_a is a multiple of BASE_BLOCK_INTERVAL_TIME.
H_a == 0 is permitted (genesis is the last block with the old tau, so block
1 is the first with the new one).
*/

// Maximum block interval (ticks = seconds), 600 == 10 minutes
inline constexpr uint64_t MAX_BLOCK_INTERVAL_TIME  = 600u;
// Base block interval (ticks = seconds), 600 == 10 minutes, default tau
inline constexpr uint64_t BASE_BLOCK_INTERVAL_TIME = 600u;
// Minimum block interval (ticks = seconds), 1 == 1 second
inline constexpr uint64_t MIN_BLOCK_INTERVAL_TIME  = 1u;

// Sanity checks
static_assert(MIN_BLOCK_INTERVAL_TIME <= MAX_BLOCK_INTERVAL_TIME);
static_assert(MIN_BLOCK_INTERVAL_TIME <= BASE_BLOCK_INTERVAL_TIME);
static_assert(BASE_BLOCK_INTERVAL_TIME <= MAX_BLOCK_INTERVAL_TIME);

// ABLA can support MAX_BLOCK_INTERVAL_TIME > BASE_BLOCK_INTERVAL_TIME but overflow guards
// haven't been implemented since above constants satisfy the equality guarded below.
// Before removing this guard, revisit Config::SetMax(), Config::IsValid(), and
// the clamping in State::GetBlockSizeLimit()/NextBlockState().
static_assert(BASE_BLOCK_INTERVAL_TIME == MAX_BLOCK_INTERVAL_TIME);

// Largest height BlockTicks represents: one below the largest height whose cumulative
// tick still fits in uint64_t. The extra -1 keeps MAX_HEIGHT + 1 representable for every
// MAX_BLOCK_INTERVAL_TIME, so callers may probe the first out-of-domain height without
// wrapping (relevant if the BASE == MAX guard is ever relaxed).
// With the default 600-tick interval this is ~3.07e16 blocks, i.e. ~585 billion years at
// 10-minute blocks. That is effectively unreachable, but it makes
// HeightToTick/TickToHeight and the grid check well-defined.
inline constexpr uint64_t MAX_HEIGHT = UINT64_MAX / MAX_BLOCK_INTERVAL_TIME - 1u;
static_assert(MAX_HEIGHT + 1u == UINT64_MAX / MAX_BLOCK_INTERVAL_TIME);
// The -1u must not degenerate into a full-width height (only possible if
// MAX_BLOCK_INTERVAL_TIME were 0 or 1); callers add 1 to probe the boundary.
static_assert(MAX_HEIGHT < UINT64_MAX);

// Largest cumulative tick BlockTicks will represent: the tick of MAX_HEIGHT when every
// block uses MAX_BLOCK_INTERVAL_TIME. This is a domain bound, not solely an overflow
// bound: with a final tau below MAX_BLOCK_INTERVAL_TIME, heights above MAX_HEIGHT are
// still clamped even though their true tick would fit. Consequently HeightToTick and
// TickToHeight are inverses only within the MAX_HEIGHT domain.
inline constexpr uint64_t MAX_TICK = MAX_HEIGHT * MAX_BLOCK_INTERVAL_TIME;

struct IntervalChange {
    uint64_t height; // CHIP's H_a: last block with the previous tau;
                     //   entry applies to blocks > height
    uint64_t tau;    // ticks contributed by each such block
};

struct BlockTicks {
    // Default: empty schedule, every block uses BASE_BLOCK_INTERVAL_TIME
    BlockTicks();

    // Initialize from a schedule. Constraints are as documented at the top;
    // throws std::invalid_argument on violation.
    //
    // Rejecting here is a reference-implementation choice, not a consensus
    // requirement: the CHIP's schedule constraints bound the schedules for
    // which the dependent mechanisms are specified, and an implementation need
    // not detect a violation. Checking anyway is encouraged -- the tests are
    // cheap and fail fast -- because a violating schedule silently voids every
    // guarantee this module's callers rely on.
    explicit BlockTicks(std::vector<IntervalChange> schedule)
        : intervalChangeSchedule(std::move(schedule)) {
        validate();
        tickAtMaxHeight_ = HeightToTick(MAX_HEIGHT);
    }

    // Read-only view of the schedule (sorted, validated). Cannot be mutated
    // through this interface.
    [[nodiscard]] const std::vector<IntervalChange>& GetSchedule() const noexcept {
        return intervalChangeSchedule;
    }

    // Based on configured schedule, convert height to tick.
    // Height 0 -> 0 ticks. For h > 0, sum tau of blocks 1..h.
    // Heights above MAX_HEIGHT are outside the representable domain and
    // saturate to MAX_TICK, even when the schedule's final tau would keep
    // the true tick below UINT64_MAX.
    [[nodiscard]] uint64_t HeightToTick(uint64_t height) const noexcept;

    // Based on configured schedule, convert tick to height.
    // Returns the highest height whose cumulative ticks <= ticks.
    // (Tick 0 -> height 0.)
    // Inputs at or beyond HeightToTick(MAX_HEIGHT) saturate to MAX_HEIGHT,
    // since larger heights are not representable.
    [[nodiscard]] uint64_t TickToHeight(uint64_t ticks) const noexcept;

    // Target interval (tau) of the block at `height`.
    // Genesis (height 0) returns the default BASE_BLOCK_INTERVAL_TIME, since no
    // schedule entry precedes it.
    [[nodiscard]] uint64_t GetBlockIntervalTime(uint64_t height) const noexcept;

    // Tick interval (tau) that the block coming after this one will have.
    // Equivalent to GetBlockIntervalTime(height + 1).
    // At height == UINT64_MAX the next block does not exist; returns the interval of the final schedule segment
    // (the interval in force for block UINT64_MAX).
    [[nodiscard]] uint64_t GetNextBlockIntervalTime(uint64_t height) const noexcept;

private:
    // Sorted by height, strictly ascending. May be empty.
    // Each entry {height, tau} sets the interval for blocks > height
    // (i.e., block height+1 and onwards) to tau, until the next override.
    // Invariant maintained by the constructor via validate().
    std::vector<IntervalChange> intervalChangeSchedule;

    // Cached HeightToTick(MAX_HEIGHT) for this schedule: the tick at or above
    // which TickToHeight saturates. <= MAX_TICK, with equality only when the
    // final segment's tau is MAX_BLOCK_INTERVAL_TIME. Set once by the
    // constructors; the schedule is immutable afterwards.
    uint64_t tickAtMaxHeight_ = 0;

    // Throws std::invalid_argument on an ill-formed schedule. See the
    // constructor note: performing these checks is encouraged but not
    // required, and other implementations may legitimately accept a
    // violating schedule.
    void validate() const;
};
