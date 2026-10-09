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
//       GetBlockProof(*pindexTip),
//       blockTicks.GetBlockIntervalTime(pindexTip->nHeight),
//       blockTicks.HeightToTick(pindexTip->nHeight)
//           - blockTicks.HeightToTick(pindexFork->nHeight));
//   if (pindexNew->nChainWork > requiredWork) { UnparkBlock(...); }
//
// The divergence depth d is measured in ticks (defending tip's tick minus the
// fork point's tick), not blocks. The penalty P added on top of the defending
// tip's chainwork is:
//
//   P = W / 2               for d < 600
//   P = (W * 300) / tau     for 600 <= d < 1800
//   P = (W * 600) / tau     for 1800 <= d < 2400
//   P = D                   for d >= 2400
//
// where W = GetBlockProof(tip), tau = GetBlockIntervalTime(tip), and
// D = tipChainWork - forkChainWork (defending tip's work since the fork).
// The competing chain is accepted iff its chainwork strictly exceeds
// tipChainWork + P (the same strict > as validation.cpp).
//
// At a uniform 600-tick schedule the bands reproduce the legacy amounts
// (half-block / half-block / one-block / 2x-since-fork) exactly, because
// W * 300 / 600 = W/2 and W * 600 / 600 = W. The fixed tiers key their
// penalty to the defending tip's own block work, so under ASERT difficulty
// drift the depth-2 and depth-3 amounts differ from the legacy code, which
// keyed those tiers to the first block(s) after the fork point.
//
// The deep-reorg parking trigger (AcceptBlock's
// `pindexFork->nHeight + 1 < m_chain.Height()`) remains block-count-based
// and is unchanged by this proposal; only the unpark penalty is tick-scaled.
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

// One block's chainwork contribution at the given compact nBits target,
// byte-for-byte equivalent to BCHN chain.cpp GetBlockProof. Returns 0 for an
// invalid compact encoding (negative, overflow, or zero target).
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

// Which parking band a tick divergence depth falls into (1..4).
// The band edges are absolute tick amounts sized to the 600-tick interval, and
// because every schedule interval is at most 600 ticks, a divergence cannot
// skip a band: each additional block advances the depth by at most 600.
inline int ParkingBand(uint64_t tickDepth) {
    if (tickDepth < 600) {
        return 1;
    }
    if (tickDepth < 1800) {
        return 2;
    }
    if (tickDepth < 2400) {
        return 3;
    }
    return 4;
}

// The automatic-unparking threshold, in the exact shape validation.cpp uses:
// the defending tip's full chainwork plus a depth-dependent penalty.
//
// Preconditions: tipIntervalTime > 0 (every schedule interval is at least 1
// tick, and bands 2 and 3 divide by it), and tipChainWork >= forkChainWork
// (the fork point is an ancestor of the tip, so the default band's subtraction
// cannot underflow).
inline arith_uint256 RequiredWorkToUnpark(const arith_uint256 &tipChainWork,
                                          const arith_uint256 &forkChainWork,
                                          const arith_uint256 &tipBlockWork,
                                          uint64_t tipIntervalTime,
                                          uint64_t tickDepth) {
    arith_uint256 requiredWork = tipChainWork;
    switch (ParkingBand(tickDepth)) {
        case 1:
            requiredWork += tipBlockWork / arith_uint256(uint64_t(2));
            break;
        case 2:
            requiredWork += (tipBlockWork * uint32_t(300)) /
                            arith_uint256(tipIntervalTime);
            break;
        case 3:
            requiredWork += (tipBlockWork * uint32_t(600)) /
                            arith_uint256(tipIntervalTime);
            break;
        default:
            requiredWork += tipChainWork - forkChainWork;
            break;
    }
    return requiredWork;
}

// Accept iff the competing tip's chainwork strictly exceeds the threshold
// (the strict > from validation.cpp).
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

// Sentinel for "no block finalized yet" in FindBlockToFinalize.
inline constexpr uint64_t NO_BLOCK = UINT64_MAX;

// Shallowest block whose tick-depth below `tip` is at least `depthTicks`:
// the largest height b with T(tip) - T(b) >= depthTicks. Equivalent to the
// legacy GetAncestor(tip - maxreorgdepth) at a uniform 600-tick schedule.
//
// Why the subtraction lands exactly on a block boundary: T(tip) is a multiple
// of 600 by the schedule's grid rule, and depthTicks is a multiple of 600, so
// their difference is a multiple of 600 as well; and because every schedule
// interval divides 600, every multiple of 600 is a block end tick. The result
// is therefore always a whole number of blocks below the tip, and TickToHeight
// returns that block's height without rounding.
//
// Preconditions: `tip` is at most the chain tip, its cumulative tick is
// representable, and `depthTicks` is a multiple of 600 (the reference constant
// FINALIZATION_DEPTH_TICKS is 6,000).
//
// When the whole chain is shallower than `depthTicks` (T(tip) < depthTicks)
// this returns 0, i.e. genesis. The legacy GetAncestor returns nullptr in that
// case, so the legacy loop finalizes nothing for a chain shorter than
// maxreorgdepth; see FindBlockToFinalize for the behaviour of the caller here.
inline uint64_t FinalizationCandidate(const BlockTicks &bt, uint64_t tip,
                                      uint64_t depthTicks) {
    const uint64_t tipTick = bt.HeightToTick(tip);
    if (tipTick < depthTicks) {
        return 0;
    }
    return bt.TickToHeight(tipTick - depthTicks);
}

// The finalization decision for the block that just connected at `tip`.
//
// Mirrors validation.cpp's FindBlockToFinalize() exactly, with the depth gate
// re-expressed in ticks:
//
//   - start at the candidate (shallowest block at >= depthTicks burial);
//   - if the candidate is the already-finalized block, stop and finalize
//     nothing;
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
    while (true) {
        if (pindex == alreadyFinalized) {
            return false;   // legacy: the walk stops at the finalized block
        }
        if (now >= headerReceivedTime[pindex] + finalizationDelay) {
            out = pindex;
            return true;
        }
        if (pindex == 0) {
            return false;
        }
        --pindex;
    }
    return false;
}

} // namespace parking_ticks
