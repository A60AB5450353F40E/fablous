// implementation-cpp/src/timelock_ticks.h
//
// Timelock evaluators shared by the CLI comparator and the test runner.
//
// This is the single reference implementation for the three height/time-
// sensitive transaction checks affected by the tick change. The test runner
// verifies these functions against hand-derived golden pins and emits JSON;
// the CLI uses the exact same functions for interactive comparison. Keeping
// one copy means the vectors pin the code the tools actually run.
//
// Ports (faithfully) the BCHN functions in consensus/tx_verify.cpp:
//   IsFinalTx
//   CalculateSequenceLocks / EvaluateSequenceLocks  (BIP 68)
//   the coinbase-maturity branch of Consensus::CheckTxInputs
//
// Tick normalization applies ONLY to the height-mode predicates:
//   nLockTime (strict, absolute):   T(b) > 600 * lockTime
//   nSequence (weak, relative):     T(b)-T(funding) >= 600 * nSequence
//   coinbase maturity (weak, abs):  T(b)-T(creation) >= 60,000
// Time-mode nLockTime and time-mode BIP 68 are unchanged.
// Every function here answers for block `b` only.
// A mempool caller passes `b = tip + 1`, the block being assembled, so mempool
// acceptance is exactly validity in the next block; passing the tip instead is
// off by one block.
//
// The BCHN escape clauses are preserved verbatim:
//   - a tx is final if nLockTime == 0, regardless of inputs;
//   - a tx is final regardless of nLockTime if every input has
//     nSequence == SEQUENCE_FINAL (the absolute locktime is only enforced
//     when at least one input opts into it).
//
// A coinbase transaction is exempt from BOTH predicates: it is always final,
// whatever its nLockTime and whatever the nSequence of its single input (CHIP:
// Coinbase Exemption). The exemption is a scope restriction on the predicates
// rather than a condition inside either of them, so it is deliberately NOT
// expressed here: these functions evaluate the transaction they are handed, and
// a caller validating a coinbase must return "final" without calling them.
// TxSpec carries no coinbase flag for that reason -- adding one would invite an
// evaluator to read it and reintroduce the predicate inside the predicate.

#pragma once

#include "block_ticks.h"

#include <algorithm>
#include <cstdint>
#include <vector>

namespace timelock_ticks {

// ---- consensus constants (BCHN) ----
inline constexpr uint32_t LOCKTIME_THRESHOLD = 500000000u;      // 0x1DCD6500
inline constexpr uint32_t SEQUENCE_FINAL = 0xffffffffu;
inline constexpr uint32_t SEQUENCE_LOCKTIME_DISABLE_FLAG = 1u << 31;
inline constexpr uint32_t SEQUENCE_LOCKTIME_TYPE_FLAG = 1u << 22;
inline constexpr uint32_t SEQUENCE_LOCKTIME_GRANULARITY = 9;
inline constexpr uint32_t SEQUENCE_LOCKTIME_MASK = 0x0000ffffu;

// Legacy vs tick thresholds.
inline constexpr uint64_t COINBASE_MATURITY_LEGACY = 100;   // blocks
inline constexpr uint64_t COINBASE_MATURITY_TICKS = 60'000; // ticks
inline constexpr uint64_t LOCK_UNIT_TICKS = 600;            // one normalized unit

struct InputSpec {
    uint64_t fundingHeight = 0;         // coin height (height-mode seq/maturity)
    uint32_t sequence = SEQUENCE_FINAL; // input nSequence
    // The FUNDED coin was a coinbase output: spendable only after maturity.
    // Unrelated to the coinbase exemption, which is about the transaction being
    // validated and lives at the call site (see the header note).
    bool isCoinbase = false;
    // Time-mode sequence locks are measured from the median-time-past of the
    // funding block's parent; the caller supplies it (a full chain model is
    // out of scope for these functions).
    int64_t fundingMTP = 0;
};

struct TxSpec {
    int32_t nVersion = 1;
    uint32_t nLockTime = 0;
    std::vector<InputSpec> inputs;
    // Time-mode context for the block being validated.
    int64_t blockTime = 0; // nBlockTime (time-mode locktime)
    int64_t prevMTP = 0;   // MTP of the block's parent (time-mode sequence)
};

// ============================================================
// Legacy implementations (faithful ports of BCHN)
// ============================================================

// Mirrors BCHN tx_verify.cpp IsFinalTx.
inline bool IsFinalTxLegacy(const TxSpec& tx, int64_t nBlockHeight,
                            int64_t nBlockTime) {
    if (tx.nLockTime == 0) {
        return true;
    }
    const int64_t lockTime = tx.nLockTime;
    const int64_t lockTimeLimit =
        (lockTime < LOCKTIME_THRESHOLD) ? nBlockHeight : nBlockTime;
    if (lockTime < lockTimeLimit) {
        return true;
    }
    for (const auto& in : tx.inputs) {
        if (in.sequence != SEQUENCE_FINAL) {
            return false;
        }
    }
    return true;
}

struct SeqLocks {
    int64_t nMinHeight = -1;
    int64_t nMinTime = -1;
};

// Mirrors BCHN CalculateSequenceLocks (BIP 68), with the chain MTP lookup for
// time-mode inputs replaced by InputSpec::fundingMTP.
inline SeqLocks CalculateSequenceLocksLegacy(const TxSpec& tx) {
    SeqLocks ret;
    const bool fEnforceBIP68 = static_cast<uint32_t>(tx.nVersion) >= 2;

    if (!fEnforceBIP68) {
        return ret;
    }

    for (const auto& in : tx.inputs) {
        if (in.sequence & SEQUENCE_LOCKTIME_DISABLE_FLAG) {
            continue;
        }
        const int64_t nCoinHeight = static_cast<int64_t>(in.fundingHeight);

        if (in.sequence & SEQUENCE_LOCKTIME_TYPE_FLAG) {
            const int64_t nCoinTime = in.fundingMTP;
            ret.nMinTime = std::max(
                ret.nMinTime,
                nCoinTime +
                    int64_t((in.sequence & SEQUENCE_LOCKTIME_MASK)
                            << SEQUENCE_LOCKTIME_GRANULARITY) -
                    1);
        } else {
            ret.nMinHeight = std::max(
                ret.nMinHeight,
                nCoinHeight + int64_t(in.sequence & SEQUENCE_LOCKTIME_MASK) -
                    1);
        }
    }
    return ret;
}

// Mirrors BCHN EvaluateSequenceLocks. nBlockTime is the MTP of the block's
// parent, exactly as the original passes block.pprev->GetMedianTimePast().
inline bool EvaluateSequenceLocksLegacy(const SeqLocks& locks,
                                        int64_t nBlockHeight,
                                        int64_t nBlockTime) {
    if (locks.nMinHeight >= nBlockHeight || locks.nMinTime >= nBlockTime) {
        return false;
    }
    return true;
}

// Mirrors the coinbase-maturity branch of Consensus::CheckTxInputs.
inline bool CoinbaseMatureLegacy(const TxSpec& tx, int64_t nSpendHeight) {
    for (const auto& in : tx.inputs) {
        if (in.isCoinbase &&
            nSpendHeight - static_cast<int64_t>(in.fundingHeight) <
                int64_t(COINBASE_MATURITY_LEGACY)) {
            return false;
        }
    }
    return true;
}

// ============================================================
// Tick-normalized implementations
// ============================================================

inline bool IsFinalTxTicks(const BlockTicks& bt, const TxSpec& tx, uint64_t b,
                           int64_t nBlockTime) {
    if (tx.nLockTime == 0) {
        return true;
    }
    const uint64_t lockTime = tx.nLockTime;
    if (lockTime < LOCKTIME_THRESHOLD) {
        // height mode: strict, tick-exact
        if (bt.HeightToTick(b) > LOCK_UNIT_TICKS * lockTime) {
            return true;
        }
    } else {
        // time mode: unchanged
        if (int64_t(lockTime) < nBlockTime) {
            return true;
        }
    }
    for (const auto& in : tx.inputs) {
        if (in.sequence != SEQUENCE_FINAL) {
            return false;
        }
    }
    return true;
}

inline bool SequenceMatureTicks(const BlockTicks& bt, const TxSpec& tx,
                                uint64_t b, int64_t prevMTP) {
    const bool fEnforceBIP68 = static_cast<uint32_t>(tx.nVersion) >= 2;
    if (!fEnforceBIP68) {
        return true;
    }

    for (const auto& in : tx.inputs) {
        if (in.sequence & SEQUENCE_LOCKTIME_DISABLE_FLAG) {
            continue;
        }
        if (in.sequence & SEQUENCE_LOCKTIME_TYPE_FLAG) {
            // time mode: unchanged (MTP in seconds)
            const int64_t lock =
                in.fundingMTP +
                int64_t((in.sequence & SEQUENCE_LOCKTIME_MASK)
                        << SEQUENCE_LOCKTIME_GRANULARITY) -
                1;
            if (prevMTP <= lock) {
                return false;
            }
        } else {
            // height mode: weak, tick-exact
            const uint64_t n = in.sequence & SEQUENCE_LOCKTIME_MASK;
            const uint64_t Tb = bt.HeightToTick(b);
            const uint64_t Tf = bt.HeightToTick(in.fundingHeight);
            if (Tb < Tf) {
                // Spend block precedes the funding block: not mature, and the
                // guarded comparison avoids uint64 underflow.
                return false;
            }
            if (Tb - Tf < LOCK_UNIT_TICKS * n) {
                return false;
            }
        }
    }
    return true;
}

inline bool CoinbaseMatureTicks(const BlockTicks& bt, const TxSpec& tx,
                                uint64_t b) {
    for (const auto& in : tx.inputs) {
        if (in.isCoinbase) {
            const uint64_t Tb = bt.HeightToTick(b);
            const uint64_t Tc = bt.HeightToTick(in.fundingHeight);
            if (Tb < Tc) {
                return false;
            }
            if (Tb - Tc < COINBASE_MATURITY_TICKS) {
                return false;
            }
        }
    }
    return true;
}

} // namespace timelock_ticks
