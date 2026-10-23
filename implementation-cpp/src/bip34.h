// implementation-cpp/src/bip34.h
//
// Coinbase shape rule (CHIP-2025-03, "Coinbase Transaction Block Height
// Commitment (BIP-34)"), reference implementation.
//
// BIP-34 commits the block's height in the coinbase from block 227,836, but
// many earlier coinbases already encode a height at or above that, so a miner
// reaching such a height could reproduce one byte-for-byte. BIP-30's
// no-duplicate rule does not help: those outputs are long spent.
//
// Rather than enumerate the collidable transaction IDs, the rule forbids the
// shape they all share:
//
//   From the block built on the activation block H_a, a coinbase transaction
//   is invalid if its version is 1 AND its locktime is 0 AND the sum of its
//   outputs is at least 25 BCH.
//
// The rule reads exactly four quantities: nVersion, nLockTime, the summed
// output value, and whether the block is past H_a. It does not read the
// coinbase script, the inputs, the output count, the block's tick, or the
// block's timestamp. That is deliberate -- the audit in extras/bip-34/
// establishes that the shared shape is the whole of the collidable set, so
// banning the shape needs no consensus table and a miner avoiding the shape can
// never collide.
//
// Note that `version` throughout this module is the coinbase *transaction*
// version, not the block version. BIP-34 itself is about block version 2; this
// rule has nothing to do with it.
//
// Because the gate is a height comparison against H_a, this rule is
// independent of the tick schedule. It is also independent of locktime
// finality: a coinbase that leaves the shape via nLockTime != 0 must still be
// final, but that is a separate predicate, specified in Transaction Locktime
// and Input Sequence and evaluated by timelock_ticks. Nothing here consults
// either, and no tick machinery is needed or included.
//
// H_a itself is exempt: it is still constructed under pre-activation rules.
// The rule is a necessary condition for avoiding a collision, not sufficient:
// a byte-identical TXID additionally requires the historical first push to be
// the minimal script-number encoding of the future height.
//
// ON ERROR CODES: only invalid/valid is consensus. `CbShapeResult` exists so a
// caller can name which condition took a coinbase out of scope, for
// diagnostics and readable test output, and the order in which those
// conditions are tested is a property of this implementation, not of the
// specification. Another conforming implementation may test them in a different
// order, or test the gate last as a short circuit, and reach the same verdict
// with a different reason. Consumers must not depend on the reason, and the
// test vectors pin only the boolean.

#pragma once

#include <cstdint>

namespace bip34 {

//! Satoshis per BCH. Duplicated rather than included so this header stays
//! dependency-free: the rule is a pure function of four integers and should not
//! pull in the subsidy or tick machinery to be usable.
inline constexpr uint64_t COIN = 100'000'000;
//! Minimum output sum that puts a coinbase in the forbidden shape.
inline constexpr uint64_t MIN_FORBIDDEN_VALUE = 25 * COIN;
//! Coinbase transaction nVersion value that puts it in the forbidden shape.
inline constexpr int32_t FORBIDDEN_VERSION = 1;
//! Coinbase transaction nLockTime value that puts it in the forbidden shape.
inline constexpr uint32_t FORBIDDEN_LOCKTIME = 0;

//! Diagnostic verdict. Only `InvalidShape` is consensus-relevant; the others
//! name which condition took the coinbase out of scope, for output and
//! debugging. See the file header: the reason is not part of the contract, and
//! two conforming implementations may report different reasons for the same
//! valid coinbase.
enum class CbShapeResult {
    InvalidShape,  //!< matches the forbidden shape, in a governed block
    ValidExempt,   //!< block is H_a or earlier
    ValidTooLow,   //!< sum of outputs < 25 BCH
    ValidVersion,  //!< nVersion != 1
    ValidLocktime, //!< nLockTime != 0
};

//! String form, for diagnostics and test output only. Not a wire format.
inline const char *CbShapeResultName(CbShapeResult r) {
    switch (r) {
        case CbShapeResult::InvalidShape:  return "invalid_shape";
        case CbShapeResult::ValidExempt:   return "valid_exempt";
        case CbShapeResult::ValidTooLow:   return "valid_too_low";
        case CbShapeResult::ValidVersion:  return "valid_version";
        case CbShapeResult::ValidLocktime: return "valid_locktime";
    }
    return "?";
}

//! The only quantities this rule reads. Everything else about a coinbase is
//! irrelevant to it.
struct CbShape {
    int32_t version{};   //!< coinbase transaction nVersion (not block version)
    uint32_t locktime{}; //!< coinbase transaction nLockTime
    uint64_t valueOut{}; //!< sum of all output values, in satoshis
};

//! Evaluate the shape rule for a coinbase in the block at `height`, where
//! `activationHeight` is H_a, the last block built under pre-activation rules.
//!
//! The rule governs blocks at height >= activationHeight + 1.
//!
//! Precondition: `height` is the real height of the block containing the
//! coinbase. The gate is a comparison against H_a, so a sentinel height is not
//! meaningful and the caller either has a real block or does not.
//!
//! This implementation tests the gate first (nothing is forbidden at or before
//! H_a, whatever the shape), then version, locktime and value, so the returned
//! reason names the first condition that took the coinbase out of scope. That
//! ordering is local and unspecified; only the invalid/valid distinction is
//! consensus. Use IsCbShapeInvalid() when only the verdict is wanted.
inline CbShapeResult EvaluateCbShape(const CbShape &cb, uint64_t height,
                                     uint64_t activationHeight) {
    // Gate first: at or before H_a nothing is forbidden, whatever the shape.
    if (height <= activationHeight) {
        return CbShapeResult::ValidExempt;
    }
    if (cb.version != FORBIDDEN_VERSION) {
        return CbShapeResult::ValidVersion;
    }
    if (cb.locktime != FORBIDDEN_LOCKTIME) {
        return CbShapeResult::ValidLocktime;
    }
    if (cb.valueOut < MIN_FORBIDDEN_VALUE) {
        return CbShapeResult::ValidTooLow;
    }
    return CbShapeResult::InvalidShape;
}

//! The normative predicate: true iff this coinbase is invalid under the rule.
//! This is the only function whose result is consensus.
inline bool IsCbShapeInvalid(const CbShape &cb, uint64_t height,
                             uint64_t activationHeight) {
    return EvaluateCbShape(cb, height, activationHeight) ==
           CbShapeResult::InvalidShape;
}

} // namespace bip34
