// implementation-cpp/src/ftl.h
//
// Future time limit (CHIP-2025-03), reference implementation.
//
// A header's timestamp t has a chain-derived lower bound and a node-local upper
// bound. With mtp_prev the median time past of the parent of the block being
// validated and now the validating node's own clock, in Unix seconds, a header
// is accepted iff
//
//   t > mtp_prev   and   t <= MaxTime(mtp_prev, now)
//
//   MaxTime(mtp_prev, now):
//       if the 2027 rules are not yet active on the parent:  return now + 7200
//       if mtp_prev > now + 720:   return min(now + 7200, mtp_prev + 1)
//       otherwise:                 return now + 720
//
// Three arms:
//
//   - legacy: before activation the bound is the old two hours. The floor
//     below does not exist yet, and mtp_prev is not read.
//   - transition floor: after activation, a parent whose median is already
//     more than 720 seconds ahead of the clock admits exactly one timestamp,
//     mtp_prev + 1, so the chain can still be extended while the lead drains.
//     The outer min keeps the old ceiling in force: nothing the legacy bound
//     refused becomes acceptable, and from mtp_prev >= now + 7200 nothing is
//     valid at all, as before the upgrade.
//   - the limit: otherwise now + 720, hard.
//
// By excess x = mtp_prev - now after activation:
//
//   x <= 719          bound now + 720      720 - x valid timestamps
//   x == 720          bound now + 720      none: t must exceed mtp_prev, which
//                                          equals the bound. The dead second.
//   721 <= x <= 7199  bound mtp_prev + 1   exactly one
//   x >= 7200         bound now + 7200     none
//
// The dead second at x == 720 is deliberate: it is what stops a miner walking
// the limit forward one second per block.
//
// Activation: the last two arms apply to the block at H_a + 1 and above; H_a
// and below remain under the first. The predicate reads the parent, so the
// rules are active on the parent iff the parent's height is at least H_a,
// which is BCHN's IsUpgrade2027Enabled(params, pindexPrev) as used by
// GetMaxBlockTime() in validation.cpp.
//
// `now` MUST be the node's own clock, never adjusted by peer reports. That is
// a property of the caller: this module takes the clock as an argument and
// has no notion of peers. Whether a refused header may be retried later, and
// that a peer relaying it must not be penalised, are likewise the caller's.
//
// All arithmetic is on int64_t seconds. Precondition: now + 7200 and
// mtp_prev + 1 do not overflow, which holds for any real clock.

#pragma once

#include <algorithm>
#include <cstdint>

namespace ftl {

//! Pre-activation limit: two hours ahead of the node's clock.
inline constexpr int64_t LEGACY_MAX_FUTURE_BLOCK_TIME = 2 * 60 * 60;

//! Post-activation limit: twelve minutes ahead of the node's clock.
inline constexpr int64_t MAX_FUTURE_BLOCK_TIME = 12 * 60;

static_assert(MAX_FUTURE_BLOCK_TIME < LEGACY_MAX_FUTURE_BLOCK_TIME);

//! Whether the 2027 rules are active on the parent of the block at `height`,
//! i.e. whether that block is H_a + 1 or above. `height` is the height of the
//! block being validated. Written as a comparison on the block's own height
//! rather than on height - 1, so that height 0, which has no parent, reads as
//! not active instead of wrapping.
inline constexpr bool RulesActiveOnParent(uint64_t height,
                                          uint64_t activationHeight) {
    return height > activationHeight;
}

//! The greatest timestamp a header may carry. `rulesActiveOnParent` selects
//! between the legacy arm and the two post-activation arms.
inline constexpr int64_t MaxTime(bool rulesActiveOnParent, int64_t mtpPrev,
                                 int64_t now) {
    const int64_t legacyLimit = now + LEGACY_MAX_FUTURE_BLOCK_TIME;
    if (!rulesActiveOnParent) {
        return legacyLimit;
    }
    const int64_t limit = now + MAX_FUTURE_BLOCK_TIME;
    if (mtpPrev > limit) {
        // Transition floor: one timestamp, capped by the old ceiling.
        return std::min(legacyLimit, mtpPrev + 1);
    }
    return limit;
}

//! The full timestamp test: strictly above the parent's median, and not above
//! the bound. The lower bound is unchanged by the proposal.
inline constexpr bool TimestampAcceptable(bool rulesActiveOnParent,
                                          int64_t mtpPrev, int64_t now,
                                          int64_t t) {
    return t > mtpPrev && t <= MaxTime(rulesActiveOnParent, mtpPrev, now);
}

//! How many timestamps pass the test at this clock reading: the size of
//! (mtp_prev, MaxTime]. Zero means the chain cannot be extended until the
//! clock advances.
inline constexpr int64_t ValidTimestampCount(bool rulesActiveOnParent,
                                             int64_t mtpPrev, int64_t now) {
    const int64_t maxTime = MaxTime(rulesActiveOnParent, mtpPrev, now);
    return maxTime > mtpPrev ? maxTime - mtpPrev : 0;
}

} // namespace ftl
