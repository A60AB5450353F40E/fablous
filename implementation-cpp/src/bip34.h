// implementation-cpp/src/bip34.h
//
// Coinbase duplicate prevention (CHIP-2025-03, BIP-34), reference
// implementation. Two mechanisms, both independent of the tick schedule:
//
//   1. Named transaction: at height 1,983,702 on mainnet, one txid is invalid.
//   2. Forbidden shape: from a per-network gate onward, a coinbase is invalid
//      if version == 1, locktime == 0, sum(vout) >= 25 BCH, and its single
//      input's nSequence == 0xffffffff.
//
// Mainnet: shape invalid from 3,708,179, exempt at or below 3,708,178.
// Other networks: shape invalid from H_a + 1, exempt at or below H_a.
//
// `version` is the coinbase *transaction* version, not the block version.
// Only invalid/valid is consensus; the result enums are diagnostics. Both
// rules are necessary conditions, not sufficient for avoiding a collision.

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>

namespace bip34 {

//! Satoshis per BCH. Duplicated so this header stays dependency-free.
inline constexpr uint64_t COIN = 100'000'000;

// ---------------------------------------------------------------------------
// Forbidden shape: arms and gate
// ---------------------------------------------------------------------------

inline constexpr uint64_t MIN_FORBIDDEN_VALUE = 25 * COIN;
inline constexpr int32_t FORBIDDEN_VERSION = 1;
inline constexpr uint32_t FORBIDDEN_LOCKTIME = 0;
//! Any other value is a free escape: a coinbase is always final regardless.
inline constexpr uint32_t FORBIDDEN_SEQUENCE = 0xffffffffu;

// -- The two mainnet heights are their own gates, NOT the upgrade predicate --
//
// Neither is H_a or derived from it. The block-time upgrade switches its whole
// rule set on at one predicate (H_a + 1 onward); the duplicate-prevention
// mechanisms below are separate, later, mainnet-only heights taken from the
// collision census:
//
//   H_txid     = 1,983,702  the named transaction is invalid here
//   H_shape    = 3,708,179  first collidable height the name ban does not
//                           cover, so the shape rule governs from here
//
// On every other network the shape rule instead governs from the first block
// under the new rules (H_a + 1), and no height is named.
//
// The fixed heights are lower bounds, independent of H_a but never applied
// below it: a block at or below H_a was accepted under the pre-upgrade rules
// and keeps its validity.
// A caller therefore passes max(H_a, MAINNET_SHAPE_LAST_EXEMPT) as
// lastExemptHeight, and skips the txid ban at heights <= H_a. In every
// realistic timeline H_a is far below both heights and the max is the fixed
// height; the guard matters only if activation is delayed past a gate, where
// the alternative would be retroactively invalidating the activation chain.

inline constexpr uint64_t MAINNET_NAMED_TXID_HEIGHT = 1'983'702;  // H_txid
inline constexpr uint64_t MAINNET_SHAPE_FIRST_GOVERNED = 3'708'179; // H_shape
inline constexpr uint64_t MAINNET_SHAPE_LAST_EXEMPT =
    MAINNET_SHAPE_FIRST_GOVERNED - 1;
// Pin the semantic constant; the -1 above is a tautology and pins nothing.
static_assert(MAINNET_SHAPE_FIRST_GOVERNED == 3'708'179);

// ---------------------------------------------------------------------------
// Named transaction: one (height, txid) pair on mainnet
// ---------------------------------------------------------------------------

//! Wire (little-endian) byte order; display order is the reverse.
using Txid = std::array<uint8_t, 32>;

//! Display order to wire order, at compile time. The tables below are written
//! in display order because that is what an RPC or explorer prints.
constexpr Txid InternalOrderFromDisplay(const Txid &display) {
    Txid out{};
    for (size_t i = 0; i < out.size(); ++i) {
        out[i] = display[out.size() - 1 - i];
    }
    return out;
}

//! 3aa03753...13ca1462, the coinbase of block 164,384, whose first push names
//! 1,983,702 -- the only reachable collidable height before the shape rule.
inline constexpr Txid MAINNET_NAMED_TXID = InternalOrderFromDisplay({
    0x3a, 0xa0, 0x37, 0x53, 0xfc, 0x23, 0x8b, 0x38,
    0xf4, 0xdb, 0x9e, 0x58, 0x89, 0x36, 0x2f, 0x3a,
    0x6f, 0x09, 0x00, 0xd6, 0x02, 0xba, 0xa8, 0xc9,
    0xa7, 0xe7, 0x89, 0xcb, 0x13, 0xca, 0x14, 0x62,
});

// Pin the reversal direction against the hex above.
static_assert(MAINNET_NAMED_TXID.front() == 0x62);
static_assert(MAINNET_NAMED_TXID.back() == 0x3a);

struct NamedTxidBan {
    uint64_t height;
    Txid txid;
};

//! Empty on every other network: their coinbases already commit their own
//! heights from activation, and the shape rule covers them from H_a + 1.
inline constexpr std::array<NamedTxidBan, 1> MAINNET_TXID_BANS = {{
    {MAINNET_NAMED_TXID_HEIGHT, MAINNET_NAMED_TXID},
}};

//! True iff `txid` is banned at `height` by `bans`. Takes a computed txid, so
//! this header includes no hashing code; takes the set as a parameter so a
//! test can iterate the shipped table, substitute one, or pass none.
inline bool IsCbTxidInvalid(const Txid &txid, uint64_t height,
                            std::span<const NamedTxidBan> bans) noexcept {
    for (const NamedTxidBan &ban : bans) {
        if (ban.height == height && ban.txid == txid) {
            return true;
        }
    }
    return false;
}

//! Mainnet convenience overload against the shipped table.
inline bool IsCbTxidInvalid(const Txid &txid, uint64_t height) noexcept {
    return IsCbTxidInvalid(txid, height, MAINNET_TXID_BANS);
}

// ---------------------------------------------------------------------------
// Forbidden shape: predicate
// ---------------------------------------------------------------------------

//! Diagnostic verdict. Only InvalidShape is consensus; the rest name which
//! condition took the coinbase out of scope, in this implementation's test
//! order, which is local and unspecified.
enum class CbShapeResult {
    ValidExempt,   //!< at or below the gate
    ValidVersion,  //!< nVersion != 1
    ValidLocktime, //!< nLockTime != 0
    ValidTooLow,   //!< sum of outputs < 25 BCH
    ValidSequence, //!< input nSequence != 0xffffffff
    InvalidShape,  //!< all four arms, in a governed block
};

//! Diagnostics only; not a wire format.
inline const char *CbShapeResultName(CbShapeResult r) {
    switch (r) {
        case CbShapeResult::ValidExempt:   return "valid_exempt";
        case CbShapeResult::ValidVersion:  return "valid_version";
        case CbShapeResult::ValidLocktime: return "valid_locktime";
        case CbShapeResult::ValidTooLow:   return "valid_too_low";
        case CbShapeResult::ValidSequence: return "valid_sequence";
        case CbShapeResult::InvalidShape:  return "invalid_shape";
    }
    return "?";
}

//! The four quantities the shape rule reads. Deliberately no default member
//! initialisers: a three-armed construction site would otherwise compile clean
//! and silently mean sequence 0 (always valid). Without defaults, -Wextra warns
//! at every under-specified site.
struct CbShape {
    int32_t version;   //!< coinbase transaction nVersion, not block version
    uint32_t locktime; //!< coinbase transaction nLockTime
    uint64_t valueOut; //!< sum of all output values, in satoshis
    uint32_t sequence; //!< nSequence of the coinbase's single input
};

//! Evaluate the shape rule at `height`, where `lastExemptHeight` is the last
//! block the rule does not govern: max(H_a, MAINNET_SHAPE_LAST_EXEMPT) on
//! mainnet, H_a elsewhere. `cb` must describe a coinbase (exactly one input).
inline CbShapeResult EvaluateCbShape(const CbShape &cb, uint64_t height,
                                     uint64_t lastExemptHeight) {
    if (height <= lastExemptHeight) {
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
    if (cb.sequence != FORBIDDEN_SEQUENCE) {
        return CbShapeResult::ValidSequence;
    }
    return CbShapeResult::InvalidShape;
}

//! The normative predicate: true iff this coinbase is invalid under the rule.
inline bool IsCbShapeInvalid(const CbShape &cb, uint64_t height,
                             uint64_t lastExemptHeight) {
    return EvaluateCbShape(cb, height, lastExemptHeight) ==
           CbShapeResult::InvalidShape;
}

} // namespace bip34
