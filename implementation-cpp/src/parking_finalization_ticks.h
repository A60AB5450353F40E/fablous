// implementation-cpp/src/parking_finalization_ticks.h
//
// Tick-scaled block-parking penalty (automatic unparking threshold) and block
// finalization (rolling checkpoints), reference implementation.
//
// ==== Parking ====
//
// Mirrors the structure of validation.cpp's FindMostWorkChain() parking
// block so the tick-scaled logic slots in with minimal modification:
//
//   // legacy (validation.cpp v29.2.0, informative copy):
//   arith_uint256 requiredWork = pindexTip->nChainWork;
//   switch (pindexTip->nHeight - pindexFork->nHeight) {
//       case 3: case 2: pindexExtraPow = pindexExtraPow->pprev; [[fallthrough]];
//       case 1: requiredWork += (pindexExtraPow->nChainWork
//                                - pindexFork->nChainWork) >> 1; break;
//       default: requiredWork += pindexExtraPow->nChainWork
//                                - pindexFork->nChainWork; break;
//   }
//   if (pindexNew->nChainWork > requiredWork) { UnparkBlock(...); }
//
//   // tick-scaled replacement (this header):
//   const arith_uint256 requiredWork = parking_ticks::RequiredWorkToUnpark(
//       pindexTip->nChainWork,
//       pindexFork->nChainWork,
//       blockTicks.HeightToTick(pindexTip->nHeight)
//           - blockTicks.HeightToTick(pindexFork->nHeight));
//   if (pindexNew->nChainWork > requiredWork) { UnparkBlock(...); }
//
// The divergence depth d is measured in ticks -- the defending branch's tip
// tick minus the fork point's tick, both read on that branch's schedule -- not
// in blocks. Writing D for the defending tip's work since the fork point and E
// for the competing branch's work over the same span, the parked chain is
// accepted iff
//
//   E > D + P,    P = D >> 3   for d < 2400
//                 P = D        for d >= 2400
//
// Two arms, no interpolation: a flat ratio of the defending span short of the
// lock-in, and the whole span at it and beyond. D >> 3 is floor(D / 8) on
// unsigned arithmetic, so floor is the only rounding, it is applied once, and
// a span of fewer than eight units of work carries no penalty at all. The
// comparison is the same strict > as validation.cpp, so exact equality stays
// parked. Expressed on chainwork totals, as validation.cpp does, the test is
// competingChainWork > tipChainWork + P, because the fork's chainwork cancels.
//
// For integer D, floor(9D / 8) == D + floor(D / 8), so E > 9D/8, 8E > 9D and
// E > D + (D >> 3) are the same predicate on integer E. The shift-and-add form
// is the one used here: it needs no division and no widening, and unlike 9 * D
// it cannot wrap for any D the cap arm can also handle.
//
//   d < 2400    ->  P = floor(D / 8)   E must exceed D by 12.5%, rounded down
//   d >= 2400   ->  P = D              the 2x rule, E > 2D
//
// The requirement is therefore never more than E > 2D, and (D + P) / D steps
// once, from 9/8 to 2 at the lock-in, so it never decreases with depth.
//
// With m equal-work blocks of work W on the defending side, D = mW and
// P = floor(mW / 8) reaches W at exactly m = 8 whatever the interval, so the
// eighth block is the first depth at which a one-block lead stops sufficing:
// the competing chain needs 1 + floor(m / 8) more blocks than the defender
// short of the lock-in, and m + 1 more at it.
//
// Integer procedure: one subtraction, one right shift (sub-cap arm only), one
// addition. Nothing is multiplied, so the only way to wrap is the final
// tipChainWork + P, which stays below 2^256 while forkChainWork + 2D does;
// that is a property of the domain (no reachable chainwork approaches 2^255)
// rather than a case to handle, so there is neither a runtime branch nor a
// debug assert for it. The vectors pin D = 2^255 - 1 on both arms to show the
// arithmetic is exact right up to that edge. Reading only (D, d) is the point:
// the rule needs no notion of a block's work or of a block's interval, and a
// span whose depth straddles a schedule entry -- the activation boundary most
// of all -- is still well defined, because d is a difference of two cumulative
// ticks on one branch. A fork at height 999 against a tip at 1001 on the
// 1-minute schedule reads d = 660, not the 120 two 60-tick blocks or the 1,200
// two 600-tick blocks would suggest; a fork four blocks below such a tip reads
// d = 1,860 and is still short of the lock-in, where a block count of four
// would not be.
//
// The deep-reorg parking trigger (AcceptBlock's
// `pindexFork->nHeight + 1 < m_chain.Height()`) remains block-count-based and
// is unchanged by this proposal; only the unpark penalty is tick-scaled.
//
// Activation is branch-local, and the handover is the caller's business: the
// ratio applies once H_a + 1 is part of the defending branch
// (height(def) >= H_a + 1), and the legacy count-keyed penalty applies while
// the tip is still at or below H_a (height(def) <= H_a). Exactly one case is
// therefore out of scope for this module: a defending branch whose tip is at
// or below H_a. The legacy arm is expressible -- it reads the block-count
// depth m and one additional ancestor's chainwork (the tip's parent), both
// available at the call site -- but it is deliberately not modeled here: it
// is a pre-existing rule, specified normatively in the CHIP's "Legacy
// count-keyed penalty" subsection, which restates it for convenience and
// designates BCHN v29.2.0 as authoritative for it:
//   https://gitlab.com/bitcoin-cash-node/bitcoin-cash-node/-/blob/v29.2.0/src/validation.cpp?ref_type=tags#L2691
//   https://gitlab.com/bitcoin-cash-node/bitcoin-cash-node/-/blob/v29.2.0/test/functional/abc-parkedchain.py?ref_type=tags
// Upstream's own tests cover it, so a re-derivation here would add a second
// transcription to drift rather than a second authority. Note the trap the
// equal-work prose hides: at depth 3 the penalty is half the work of the
// first TWO blocks after the fork, not half of the first block alone. A
// caller that must evaluate such a branch applies validation.cpp's switch
// verbatim, as quoted above.
//
// A span that straddles the activation boundary but whose *tip* is
// post-activation is in scope and is covered by the vectors: the branch is on
// the ratio, and d simply sums 600-tick intervals below the seam and 60-tick
// intervals above it.
//
// ==== Finalization ====
//
// Mirrors validation.cpp's FindBlockToFinalize() (see the block in
// ConnectTip). The legacy algorithm finalizes the block exactly maxreorgdepth
// (default 10) below the newly connected tip if that block has aged; if not,
// it walks back to older blocks until it finds one that has aged or it
// reaches the already-finalized block, whichever comes first:
//
//   // legacy (validation.cpp):
//   pindex = pindexNew->GetAncestor(pindexNew->nHeight - maxreorgdepth);
//   if (now < GetStartupTime() + finalizationdelay) return nullptr;   // uptime
//   while (pindex && (pindex != pindexFinalized)) {
//       if (now >= (pindex->GetHeaderReceivedTime() + finalizationdelay))
//           return pindex;
//       pindex = pindex->pprev;
//   }
//
// The tick-scaled version replaces the block-count depth (10) with a 6,000-tick
// gate and keeps everything else: the candidate is the shallowest block b with
// T(tip) - T(b) >= 6000, the walk back to older blocks when the candidate has
// not aged enough, the strict `now >= headerReceivedTime + delay` age test, the
// stop at the already-finalized block, and the headerReceivedTime == 0
// convention that a block loaded from disk is considered already aged.
//
// Important: finalization is checked only when a new block connects
// (ConnectTip), never on a timer. The age gate expiring on its own finalizes
// nothing until the next block triggers the walk. The 120-minute restart
// delay is also enforced as a node startup grace period (the caller's uptime
// precondition below), not as per-block re-aging.
//
// All chainwork arithmetic uses arith_uint256 from asert_common.h; all tick
// arithmetic uses BlockTicks from block_ticks.h.

#pragma once

#include "asert_common.h"
#include "block_ticks.h"

#include <cstdint>
#include <vector>

namespace parking_ticks {

// ---------------------------------------------------------------------------
// Parking
// ---------------------------------------------------------------------------

// The lock-in depth, in ticks: four 600-tick blocks, forty 60-tick blocks. It
// is an absolute tick amount, so it is the same wall-clock milestone on every
// schedule. Short of it the penalty is the defending span shifted right by
// PARKING_SUB_CAP_SHIFT, i.e. floor(D / 8); at it and beyond, the whole span.
inline constexpr uint64_t PARKING_LOCK_IN_TICKS = 2400;
inline constexpr unsigned int PARKING_SUB_CAP_SHIFT = 3;

// The depth-dependent penalty P alone, in the units the acceptance test uses.
// Exposed separately so vectors can pin `penalty` and `requiredWork` as distinct
// values, and so callers can report the handicap without re-deriving it.
//
// Precondition: tipChainWork >= forkChainWork, since the fork point is an
// ancestor of the tip and the subtraction must not underflow. Nothing here can
// wrap: the result is at most D.
inline arith_uint256 ParkingPenalty(const arith_uint256 &tipChainWork,
                                    const arith_uint256 &forkChainWork,
                                    uint64_t tickDepth) {
    arith_uint256 penalty = tipChainWork - forkChainWork;   // D
    if (tickDepth < PARKING_LOCK_IN_TICKS) {
        // Short of the lock-in: floor(D / 8), one shift, no division.
        penalty >>= PARKING_SUB_CAP_SHIFT;
    }
    // At the lock-in and beyond: the whole span, unshifted.
    return penalty;
}

// The automatic-unparking threshold, in the exact shape validation.cpp uses:
// the defending tip's full chainwork plus the depth-dependent penalty. Reads
// only the two chainwork totals and the divergence depth in ticks.
//
// Preconditions as for ParkingPenalty above, plus the domain bound from the
// file header: forkChainWork + 2D < 2^256, so the addition cannot wrap.
inline arith_uint256 RequiredWorkToUnpark(const arith_uint256 &tipChainWork,
                                          const arith_uint256 &forkChainWork,
                                          uint64_t tickDepth) {
    return tipChainWork +
           ParkingPenalty(tipChainWork, forkChainWork, tickDepth);
}

// Accept iff the competing tip's chainwork strictly exceeds the threshold
// (the strict > from validation.cpp, which is what keeps exact equality
// parked).
inline bool CanUnpark(const arith_uint256 &competingChainWork,
                      const arith_uint256 &requiredWork) {
    return competingChainWork > requiredWork;
}

// ---------------------------------------------------------------------------
// Finalization
// ---------------------------------------------------------------------------

// Nominal finalization depth in ticks: 6,000 ticks = 10 ten-minute blocks =
// 100 one-minute blocks, the tick equivalent of the legacy maxreorgdepth of 10.
inline constexpr uint64_t FINALIZATION_DEPTH_TICKS = 6000;

// Default finalization delay in seconds: the legacy 120-minute aging gate
// (`-finalizationdelay`).
inline constexpr int64_t DEFAULT_FINALIZATION_DELAY = 2 * 60 * 60;

// Sentinel for "no block": nothing finalized yet, or no candidate exists.
// Unambiguous as a height because every real height is <= MAX_TICK_HEIGHT,
// far below UINT64_MAX.
inline constexpr uint64_t NO_BLOCK = UINT64_MAX;

// Shallowest block whose tick-depth below `tip` is at least `depthTicks`.
// Returns NO_BLOCK when the whole chain is shallower than `depthTicks`
// (T(tip) < depthTicks), mirroring legacy GetAncestor's nullptr for a chain
// shorter than maxreorgdepth: no finalization candidate exists.
inline uint64_t FinalizationCandidate(const BlockTicks &bt, uint64_t tip,
                                      uint64_t depthTicks) {
    const uint64_t tipTick = bt.HeightToTick(tip);
    if (tipTick < depthTicks) {
        return NO_BLOCK;
    }
    return bt.TickToHeight(tipTick - depthTicks);
}

// The finalization decision for the block that just connected at `tip`.
//
// Mirrors validation.cpp's FindBlockToFinalize() exactly, with the depth gate
// re-expressed in ticks:
//
//   - start at the candidate (shallowest block at >= depthTicks burial);
//   - if the candidate is the already-finalized block, finalize nothing;
//   - otherwise, if it has not aged enough, walk back one block at a time;
//   - a block is aged iff now >= headerReceivedTime[height] + finalizationDelay;
//   - headerReceivedTime[height] == 0 means "loaded from disk", i.e. already
//     aged once the caller's uptime precondition holds;
//   - the walk ends at the already-finalized block or at genesis, whichever it
//     reaches first, and if nothing along the way is aged, nothing is
//     finalized.
//
// The caller MUST NOT call this with a `now` that fails the node's startup
// grace period: validation.cpp checks `now < GetStartupTime() + delay` and
// finalizes nothing for that window. That gate is node-local (not chain
// state), so it is modeled as a precondition here rather than a parameter.
//
// `headerReceivedTime` must be indexed by height up to and including `tip`;
// entries default to 0 (disk-loaded) in the caller's container.
// `alreadyFinalized` is the height of the currently finalized block, or
// NO_BLOCK if nothing is finalized yet. On success the finalized height is
// written to `out` and true is returned; on failure `out` is left untouched
// and false is returned.
inline bool FindBlockToFinalize(const BlockTicks &bt, uint64_t tip,
                                const std::vector<int64_t> &headerReceivedTime,
                                int64_t now, int64_t finalizationDelay,
                                uint64_t alreadyFinalized, uint64_t &out) {
    uint64_t pindex = FinalizationCandidate(bt, tip, FINALIZATION_DEPTH_TICKS);
    if (pindex == NO_BLOCK) {
        return false;   // legacy: GetAncestor returned nullptr, walk never ran
    }
    // Legacy loop shape: while (pindex && pindex != pindexFinalized)
    while (pindex != alreadyFinalized) {
        if (now >= headerReceivedTime[pindex] + finalizationDelay) {
            out = pindex;
            return true;
        }
        if (pindex == 0) {
            return false;
        }
        --pindex;
    }
    return false;       // reached the already-finalized block
}

} // namespace parking_ticks
