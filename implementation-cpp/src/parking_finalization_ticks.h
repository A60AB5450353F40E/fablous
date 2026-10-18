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
//   // legacy (validation.cpp):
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
// in blocks. Writing D for the defending tip's work since the fork point, the
// penalty P added on top of the defending tip's chainwork is the saturated
// parabola
//
//   P = D * clamp(d, 600, 2400)^2 / 5,760,000
//
// with the quotient floored, which is the same rule as
//
//   P = D / 16                  for d < 600
//   P = D * d^2 / 5,760,000     for 600 <= d < 2400
//   P = D                       for d >= 2400
//
// because 600^2 / 5,760,000 is exactly 1/16, so the clamped form floors to
// floor(D / 16) below the knee and to D at and above the cap. The competing
// chain is accepted iff its chainwork strictly exceeds tipChainWork + P (the
// same strict > as validation.cpp, so exact equality stays parked).
//
// The requirement is therefore never more than E > 2D, and the ramp is read at
// depth anchors of a quarter-turn each:
//
//   d = 600    ->  P = D/16      the floor
//   d = 1200   ->  P = D/4
//   d = 1800   ->  P = D*9/16
//   d = 2400   ->  P = D         the 2x rule
//   d > 2400   ->  P = D         saturated
//
// P/D = (clamp(d,600,2400)/2400)^2 is non-decreasing in d, so the ramp is
// monotone in the quantity the acceptance test constrains: no sawtooth, no
// mid-ramp dip. The floor is supplied by the clamp rather than by an additive
// constant, so the shallow end never reaches zero.
//
// At the 600-tick schedule D = (d / 600) * W for one block's work W, so the
// anchors reproduce the legacy amounts at depths 2 (D/4 = W/2) and 4 and
// beyond (D = 2x-since-fork), and strengthen depth 3 (9/16 of a three-block
// span = 1.6875 W against the legacy one W, which also clears that tier off the
// whole-block boundary that ASERT drift used to decide). The first depth at
// which a one-block lead no longer suffices (P >= W) is d = 702, the 12th
// 60-tick block. At the 60-tick schedule the shallowest parked divergence is
// two blocks (d = 120), which sits on the floor at P = D/16 = W/8.
//
// Integer procedure: multiply first, then divide, and floor once. The factor is
// at most 5,760,000 < 2^23, so D * d^2 stays below 2^256 while D < 2^233,
// which is unreachable in practice and asserted in debug builds only; an
// implementation that carries the multiply-and-divide as a quotient and
// remainder has no constraint on D at all. Reading only (D, d) is the point:
// the rule needs no notion of a block's work or of a block's interval, which
// are not well defined for a span straddling the activation boundary.
//
// The deep-reorg parking trigger (AcceptBlock's
// `pindexFork->nHeight + 1 < m_chain.Height()`) remains block-count-based and
// is unchanged by this proposal; only the unpark penalty is tick-scaled.
//
// Activation is branch-local, and the handover is the caller's business: the
// ramp applies once the defending branch's tip is at or past H_a
// (height(def) >= H_a) and the legacy count-keyed penalty applies below it.
// The legacy arm is deliberately not modeled here, because its tiers key on the
// work of the first block(s) after the fork point rather than on the span's
// total, so they need ancestry work that the ramp's (D, d) signature cannot
// express. A caller that must evaluate a pre-activation defending branch
// applies validation.cpp's switch verbatim; this header's trigger note above
// already names the shape it keeps.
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

#include <cassert>
#include <cstdint>
#include <vector>

namespace parking_ticks {

// ---------------------------------------------------------------------------
// Parking
// ---------------------------------------------------------------------------

// Ramp geometry, in ticks. Both edges are absolute tick amounts sized to the
// base 600-tick interval; because every schedule interval is at most 600 ticks
// the clamped argument advances by at most one anchor step per block and
// cannot skip the knee.
inline constexpr uint64_t PARKING_FLOOR_TICKS = 600;
inline constexpr uint64_t PARKING_LOCK_IN_TICKS = 2400;
inline constexpr uint32_t PARKING_RAMP_DENOMINATOR = 2400u * 2400u;

static_assert(PARKING_RAMP_DENOMINATOR ==
                  PARKING_LOCK_IN_TICKS * PARKING_LOCK_IN_TICKS,
              "44the ramp denominator must be the lock-in depth squared");

// The ramp's clamped tick argument, clamp(tickDepth, 600, 2400). Exposed so
// callers and vectors can pin the two knees independently of the chainwork
// arithmetic; the square of this value is the ramp's numerator factor.
inline uint32_t ParkingRampTicks(uint64_t tickDepth) {
    if (tickDepth < PARKING_FLOOR_TICKS) {
        return uint32_t(PARKING_FLOOR_TICKS);
    }
    if (tickDepth > PARKING_LOCK_IN_TICKS) {
        return uint32_t(PARKING_LOCK_IN_TICKS);
    }
    return uint32_t(tickDepth);
}

// The depth-dependent penalty P alone, in the units the acceptance test uses.
// Exposed separately so vectors can pin `penalty` and `requiredWork` as distinct
// values, and so callers can report the handicap without re-deriving it.
//
// Preconditions: tipChainWork >= forkChainWork (the fork point is an ancestor
// of the tip, so the subtraction cannot underflow), and, for the direct
// multiply below, D < 2^233 (asserted in debug builds; see the file header).
inline arith_uint256 ParkingPenalty(const arith_uint256 &tipChainWork,
                                    const arith_uint256 &forkChainWork,
                                    uint64_t tickDepth) {
    const arith_uint256 workSinceFork = tipChainWork - forkChainWork;
    const uint32_t rampTicks = ParkingRampTicks(tickDepth);
    const uint32_t rampTicksSquared = rampTicks * rampTicks;

    // D * d^2 < 2^256 requires D < 2^256 / 2^23, i.e. fewer than 234
    // significant bits. Unreachable in practice, so this guards the direct
    // multiply in debug builds rather than branching at runtime.
    assert(workSinceFork.bits() < 234);

    // Multiply first, then divide: floor(D * x^2 / 5,760,000), never
    // D * floor(x^2 / 5,760,000).
    return (workSinceFork * rampTicksSquared) /
           arith_uint256(PARKING_RAMP_DENOMINATOR);
}

// The automatic-unparking threshold, in the exact shape validation.cpp uses:
// the defending tip's full chainwork plus the depth-dependent penalty. Reads
// only the two chainwork totals and the divergence depth in ticks.
//
// Preconditions as for ParkingPenalty above.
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

// One block's chainwork contribution at the given compact nBits target,
// byte-for-byte equivalent to BCHN chain.cpp GetBlockProof. Returns 0 for an
// invalid compact encoding (negative, overflow, or zero target).
//
// The unpark ramp no longer needs this -- it reads chainwork totals and the
// tick depth only, which is what lets it span the activation boundary. It is
// kept for callers and vectors that derive per-block work from a header's
// nBits, and for the pre-activation legacy arm described in the file header.
inline arith_uint256 GetBlockProof(uint32_t nBits) {
    bool fNegative = false;
    bool fOverflow = false;
    arith_uint256 target;
    target.SetCompact(nBits, &fNegative, &fOverflow);
    if (fNegative || fOverflow || target == 0) {
        return arith_uint256{};
    }
    // 2**256 / (target + 1), computed as ~target / (target + 1) + 1.
    arith_uint256 den = target;
    den += uint64_t(1);
    return (~target / den) + arith_uint256(uint64_t(1));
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
