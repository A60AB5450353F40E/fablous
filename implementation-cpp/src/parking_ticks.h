// implementation-cpp/src/parking_ticks.h
//
// Tick-scaled block-parking penalty (automatic unparking threshold),
// reference implementation.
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
// All arithmetic uses arith_uint256 from asert_common.h.
//
// The deep-reorg parking trigger (AcceptBlock's
// `pindexFork->nHeight + 1 < m_chain.Height()`) remains block-count-based
// and is unchanged by this proposal; only the unpark penalty is tick-scaled.

#pragma once

#include "asert_common.h"
#include "block_ticks.h"

#include <cstdint>

namespace parking_ticks {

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

} // namespace parking_ticks
