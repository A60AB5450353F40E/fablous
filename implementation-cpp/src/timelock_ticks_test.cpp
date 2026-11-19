// implementation-cpp/src/timelock_ticks_test.cpp
//
// Tick-normalized height-mode time-lock vectors: nLockTime, nSequence, and
// coinbase maturity, self-test and JSON vector generator.
//
// The reference evaluators live in timelock_ticks.h, so these vectors pin the exact code a validator runs.
//
// Height-mode predicates (time-mode and the LOCKTIME_THRESHOLD split are
// unchanged; the separate timeModeVectors list carries an explicit `blockTime`
// to pin the time-mode arm where it meets the Coinbase Exemption and at the
// split, see makeTimeModeVectors()):
//
//   nLockTime (strict, absolute):
//     final in block b          iff T(b) > 600 * lockTime
//     mempool-accepted at tip h iff T(h+1) > 600 * lockTime
//
//   nSequence (weak, relative):
//     input mature in block b          iff T(b) - T(fundingBlock) >= 600 * n
//     mempool-mature at tip h          iff T(h+1) - T(fundingBlock) >= 600 * n
//
//   coinbase maturity (weak, absolute):
//     spendable in block b            iff T(b) - T(creationBlock) >= 60,000
//     mempool-spendable at tip h      iff T(h+1) - T(creationBlock) >= 60,000
//
// T(x) is the cumulative tick of block x, inclusive of its own interval, from
// the schedule. The mempool forms use T(tip+1) from the schedule, never
// T(tip) + tau(tip).
//
// BCHN escape clauses are preserved and pinned by dedicated vectors:
//   - nLockTime == 0  -> final everywhere (lock_escape_zero);
//   - every input nSequence == SEQUENCE_FINAL -> final regardless of
//     nLockTime (lock_escape_all_seqfinal). The height-mode locktime only
//     binds when at least one input opts in with a non-final sequence, which
//     is why the binding locktime vectors carry inputSeq = 0xfffffffe.
//   - a coinbase transaction -> final regardless of BOTH fields, but only
//     from H_a + 1 (the upgrade predicate). At or before H_a both fields bind
//     and these vectors evaluate the coinbase like any other transaction. The
//     exemption is a scope restriction on the predicates, so the vectors carry
//     it as a caller short circuit (`subjectIsCoinbase`) gated on the upgrade
//     boundary, exactly as a validator must, rather than as a branch inside
//     the evaluators.
//
// All expected values are hand-derived golden pins; the shared evaluators are
// verified against them, and the generator refuses to emit on any mismatch.
// All integer values are emitted as decimal strings to preserve full 64-bit
// precision.

#include "block_ticks.h"
#include "timelock_ticks.h"

#include <CLI/CLI.hpp>
#include <nlohmann/json.hpp>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

using json = nlohmann::ordered_json;

namespace {

using timelock_ticks::SEQUENCE_FINAL;
using timelock_ticks::TxSpec;

constexpr uint64_t HA = 1'000'000; // activation height for the illustration schedule

// The CHIP's single upgrade predicate (BCHN: IsUpgradeActive).
// False at H_a and everything below it -- H_a is the last block validated
// under the old rules. True from H_a + 1 onward, which is where the mempool
// and every upgraded rule (including the Coinbase Exemption) switch on.
constexpr bool isUpgradeActive(uint64_t height) { return height > HA; }

// expectedReleaseBlock value for a vector whose predicate holds at no block
// (emitted as JSON null). Only a time-mode vector can be like this: every
// height-mode lock releases at some block.
constexpr uint64_t NO_RELEASE = UINT64_MAX;

// The lock-time cutoff used by the timeModeVectors (2027-01-15 08:00 UTC). It
// is before activation for an activation time of 15 May 2027 (1,810,382,400,
// mainnet). A consumer that derives its activation gate from the same time
// must use parameters whose activation time is later than this cutoff (so not
// chipnet's earlier activation time, 1,794,744,000), or set the gate by height
// as these vectors do. It is NOT
// what a real chain has at H_a + 1: there the cutoff is the same
// median-time-past that switched the upgrade on, so it is at least the
// activation time. The harness gates the exemption by height and holds this
// value constant, which is why the exemption rows use an nLockTime far past
// any such cutoff (FAR_LOCKTIME) rather than one just above this constant.
constexpr int64_t CUTOFF = 1'800'000'000;
constexpr uint64_t FAR_LOCKTIME = 2'000'000'001; // 2033-05-18

std::string u64s(uint64_t v) { return std::to_string(v); }

enum class VecKind { Locktime, Sequence, Maturity };

struct SpotCheck {
    uint64_t at; // block (for blockChecks) or tip (for mempoolChecks)
    bool expected;
};

struct TimelockVec {
    const char* name;
    const char* schedule;
    VecKind kind;
    uint64_t a; // lockTime | fundingBlock | creationBlock
    uint64_t n = 0; // relativeLock (Sequence only)
    uint32_t inputSeq = SEQUENCE_FINAL; // input sequence (Locktime escape control)
    uint64_t expectedReleaseBlock; // smallest block where the predicate holds
    std::vector<SpotCheck> blockChecks;   // (block, predicate) spot checks
    std::vector<SpotCheck> mempoolChecks; // (tip, mempool predicate) spot checks
    const char* note;
    // The transaction being validated is a coinbase, so the caller bypasses both
    // predicates (CHIP: Coinbase Exemption). Placed last so the positional
    // initializers above keep compiling unchanged; the evaluators never see it.
    bool subjectIsCoinbase = false;
    // Locktime only: the time the time-mode arm of IsFinalTx compares against
    // (its nBlockTime argument), supplied unchanged at every block and mempool
    // check of the vector. Under BIP 113, which is always on here, a node
    // passes the median-time-past of the evaluated block's parent (the
    // lock-time cutoff), not the block's own timestamp. Absent = 0, the
    // original behaviour of this harness, under which every time-mode
    // locktime is "not yet reached". Set on every row of makeTimeModeVectors()
    // and on no row of makeVectors(); emitted as args.blockTime.
    std::optional<int64_t> blockTime = std::nullopt;
};

struct NamedSchedule {
    const char* name;
    std::vector<IntervalChange> entries;
};

std::vector<NamedSchedule> makeSchedules() {
    return {
        {"empty", {}},
        {"activation_1M", {{HA, 60}}},
        {"multi",
         {
             {50'000, 300},
             {100'000, 600},
             {150'000, 60},
             {200'000, 600},
         }},
    };
}

// Hand-derived golden table. The `expected*` values below are the normative
// pins; the shared evaluators are what get checked against them.
std::vector<TimelockVec> makeVectors() {
    return {
        // ---- nLockTime escape clauses (pinned first) ----
        {"lock_escape_zero", "activation_1M", VecKind::Locktime, 0, 0,
         /*inputSeq=*/0xfffffffe, 0,
         {{0, true}, {1, true}}, {},
         "nLockTime==0 is final at every block via the BCHN escape, even with a "
         "non-final input sequence"},
        {"lock_escape_all_seqfinal", "activation_1M", VecKind::Locktime,
         1'000'011, 0, /*inputSeq=*/SEQUENCE_FINAL, 0,
         {{0, true}, {1'000'000, true}, {1'000'111, true}}, {},
         "absolute nLockTime is a no-op when every input is SEQUENCE_FINAL; the "
         "CHIP example release at 1,000,111 only holds with a non-final sequence"},

        // ---- nLockTime, default 600-tick schedule (legacy equivalence) ----
        {"lock_pre_L1", "empty", VecKind::Locktime, 1, 0,
         /*inputSeq=*/0xfffffffe, 2,
         {{1, false}, {2, true}}, {},
         "strict: T(b) > 600 means T(1)=600 is still non-final"},
        {"lock_pre_L100", "empty", VecKind::Locktime, 100, 0,
         /*inputSeq=*/0xfffffffe, 101,
         {{100, false}, {101, true}}, {},
         "legacy release block = L+1"},

        // ---- nSequence, default 600-tick schedule ----
        {"seq_pre_n1_c100", "empty", VecKind::Sequence, 100, 1, 0, 101,
         {{100, false}, {101, true}}, {},
         "weak: equality at c+n satisfies"},
        {"seq_pre_n6_c100", "empty", VecKind::Sequence, 100, 6, 0, 106,
         {{105, false}, {106, true}}, {},
         "legacy release block = c+n"},

        // ---- coinbase maturity, default 600-tick schedule ----
        {"mat_pre_c0", "empty", VecKind::Maturity, 0, 0, 0, 100,
         {{99, false}, {100, true}}, {},
         "genesis coinbase: 60,000 ticks = 100 blocks"},
        {"mat_pre_c500000", "empty", VecKind::Maturity, 500'000, 0, 0, 500'100,
         {{500'099, false}, {500'100, true}}, {},
         "legacy release block = c+100"},

        // ---- nLockTime, activation schedule ----
        {"lock_post_doc", "activation_1M", VecKind::Locktime, 1'000'011, 0,
         /*inputSeq=*/0xfffffffe, 1'000'111,
         {{1'000'110, false}, {1'000'111, true}},
         {{1'000'109, false}, {1'000'110, true}},
         "CHIP example: nLocktime=1,000,011 releases at block 1,000,111, the first "
         "block whose tick exceeds 600*1,000,011 = 600,006,600"},
        {"lock_post_600grid", "activation_1M", VecKind::Locktime, 1'000'010, 0,
         /*inputSeq=*/0xfffffffe, 1'000'101,
         {{1'000'100, false}, {1'000'101, true}}, {},
         "strictness where 600*L (600,006,000) is exactly a block tick (block 1,000,100)"},
        {"lock_post_Ha", "activation_1M", VecKind::Locktime, 1'000'000, 0,
         /*inputSeq=*/0xfffffffe, 1'000'001,
         {{1'000'000, false}, {1'000'001, true}}, {},
         "lock naming the activation height releases at the first 1-minute block; "
         "L <= H_a keeps release = L+1"},
        {"lock_post_pre_Ha", "activation_1M", VecKind::Locktime, 999'999, 0,
         /*inputSeq=*/0xfffffffe, 1'000'000,
         {{999'999, false}, {1'000'000, true}}, {},
         "pre-activation lock: release = L+1 exactly as legacy, because blocks <= H_a "
         "are 600-tick"},

        // ---- nSequence, activation schedule ----
        {"seq_post_fund_Ha_n1", "activation_1M", VecKind::Sequence, 1'000'000, 1, 0,
         1'000'010,
         {{1'000'009, false}, {1'000'010, true}},
         {{1'000'000, false}, {1'000'009, true}},
         "one normalized unit (600 ticks) = ten 1-minute blocks; mempool MUST use "
         "T(tip+1) from the schedule, not T(tip)+tau(tip)"},
        {"seq_post_n1_c1000010", "activation_1M", VecKind::Sequence, 1'000'010, 1, 0,
         1'000'020,
         {{1'000'019, false}, {1'000'020, true}}, {},
         "post-activation funding: +10 blocks per normalized unit"},
        {"seq_post_straddle", "activation_1M", VecKind::Sequence, 999'990, 10, 0,
         1'000'000,
         {{999'999, false}, {1'000'000, true}}, {},
         "funded 10 blocks before activation with n=10 releases exactly at activation"},

        // ---- nSequence, multi-entry schedule (off-grid ticks) ----
        {"seq_multi_300tick", "multi", VecKind::Sequence, 50'000, 1, 0, 50'002,
         {{50'001, false}, {50'002, true}}, {},
         "in a 300-tick segment one normalized unit = 2 blocks"},

        // ---- coinbase maturity, activation schedule ----
        {"mat_post_fund_Ha", "activation_1M", VecKind::Maturity, 1'000'000, 0, 0,
         1'001'000,
         {{1'000'999, false}, {1'001'000, true}}, {},
         "coinbase created in the last 600-tick block matures after exactly 1,000 "
         "one-minute blocks"},
        {"mat_post_c1001000", "activation_1M", VecKind::Maturity, 1'001'000, 0, 0,
         1'002'000,
         {{1'001'999, false}, {1'002'000, true}}, {},
         "post-activation coinbase: 60,000 ticks = 1,000 blocks"},
        {"mat_post_straddle", "activation_1M", VecKind::Maturity, 999'900, 0, 0,
         1'000'000,
         {{999'999, false}, {1'000'000, true}}, {},
         "coinbase 100 blocks before activation (60,000 ticks) matures exactly at "
         "activation"},

        // ---- coinbase maturity, multi-entry schedule ----
        {"mat_multi_300tick", "multi", VecKind::Maturity, 60'000, 0, 0, 60'200,
         {{60'199, false}, {60'200, true}}, {},
         "60,000 ticks = 200 blocks in a 300-tick segment"},

        // ---- nLockTime, multi-entry schedule (strictness off-grid) ----
        {"lock_multi_300tick", "multi", VecKind::Locktime, 50'100, 0,
         /*inputSeq=*/0xfffffffe, 50'201,
         {{50'200, false}, {50'201, true}}, {},
         "strictness where 600*L (30,060,000) is exactly a block tick inside a "
         "300-tick segment"},

        // ---- coinbase exemption: the CALLER bypasses both predicates ----
        // Each of these is final from genesis, because a coinbase is always
        // final whatever its nLockTime and whatever the nSequence of its single
        // input. The notes record what the raw predicate would have said
        // without the bypass, which is what the bypass is covering.
        {"lock_coinbase_bip54_h_plus_2", "activation_1M", VecKind::Locktime,
         /* a = */ 1'000'001, 0, /* inputSeq = */ 0xfffffffe,
         /* release = */ 1'000'001,
         {{0, false}, {1'000'000, false}, {1'000'001, true}, {1'000'002, true},
          {1'000'010, true}, {1'000'011, true}, {2'000'000, true}}, {},
         "BIP-54 template stamping nLockTime = height - 1 with a non-final "
         "input sequence, as it lands in block H_a + 2 (1,000,002) where the "
         "value is 1,000,001. Below H_a + 1 the pre-activation rule governs and "
         "block H_a rejects the stamp; from H_a + 1 the exemption makes it "
         "final in every block, which is what keeps that template valid. "
         "The check at 1,000,010 is the endpoint of that range and the sharp "
         "one: T(1,000,010) = 600,000,600 equals the boundary 600 * 1,000,001 "
         "exactly, so the strict > is what would reject it, while "
         "lock_noncoinbase_bip54_twin pins the identical fields as false there. "
         "Without the exemption the raw predicate would call 1,000,002..1,000,010 "
         "non-final -- T(1,000,002) = 600,000,120 is far short -- recovering "
         "only at 1,000,011.",
         /* subjectIsCoinbase = */ true},

        {"lock_coinbase_bip54_h_plus_1", "activation_1M", VecKind::Locktime,
         /* a = */ 1'000'000, 0, /* inputSeq = */ 0xfffffffe,
         /* release = */ 1'000'001,
         {{0, false}, {999'999, false}, {1'000'000, false}, {1'000'001, true}},
         {},
         "The other half of the BIP-54 pair: block H_a + 1 carries "
         "nLockTime = 1,000,000. Below the gate the field binds -- at block H_a "
         "itself 1,000,000 is not below 1,000,000 and the input sequence is "
         "non-final, so the pre-activation rule rejects it -- while the "
         "exemption makes it final at H_a + 1, where the raw tick predicate "
         "600,000,060 > 600,000,000 would also have cleared it. Pinned so the "
         "handover is visible: the same fields are non-final exactly one block "
         "earlier.",
         /* subjectIsCoinbase = */ true},

        {"lock_coinbase_time_mode", "activation_1M", VecKind::Locktime,
         /* a = */ 600'000'000, 0, /* inputSeq = */ 0xfffffffe,
         /* release = */ 1'000'001,
         {{0, false}, {1'000'000, false}, {1'000'001, true}, {2'000'000, true}},
         {},
         "Time-mode nLockTime (>= LOCKTIME_THRESHOLD), evaluated with the "
         "harness default nBlockTime = 0, so the pre-activation time-mode arm "
         "reports non-final everywhere at or below H_a. The value is only a "
         "time-mode marker: as a timestamp it is in 1989, so a real lock-time "
         "cutoff would make it final by the ordinary rule; timeModeVectors "
         "holds the rows with a realistic cutoff. The exemption covers the "
         "time-mode arm too, but only from H_a + 1.",
         /* subjectIsCoinbase = */ true},

        {"lock_coinbase_zero_sequence", "activation_1M", VecKind::Locktime,
         /* a = */ 1'000'011, 0, /* inputSeq = */ 0x00000000,
         /* release = */ 1'000'001,
         {{0, false}, {1'000'000, false}, {1'000'001, true}, {1'000'011, true},
          {1'000'111, true}}, {},
         "nSequence 0x00000000 with a height-mode locktime naming 1,000,011: "
         "the raw tick predicate, without the exemption, would only clear it at 1,000,111. "
         "'Whatever the nSequence' is the arm pinned here -- the exemption does not read it, "
         "and it starts at H_a + 1 like every other upgraded rule.",
         /* subjectIsCoinbase = */ true},

        {"lock_noncoinbase_bip54_twin", "activation_1M", VecKind::Locktime,
         /* a = */ 1'000'001, 0, /* inputSeq = */ 0xfffffffe,
         /* release = */ 1'000'011,
         {{1'000'002, false}, {1'000'010, false}, {1'000'011, true}}, {},
         "Non-coinbase twin of lock_coinbase_bip54_h_plus_2: identical fields, "
         "only the subject differs, and the raw predicate binds unchanged. This "
         "is what makes the exemption a restriction on scope rather than a "
         "relaxation of the two predicates for everyone."},

        {"lock_coinbase_pre_activation_binds", "activation_1M",
         VecKind::Locktime,
         /* a = */ 1, 0, /* inputSeq = */ 0xfffffffe, /* release = */ 2,
         {{0, false}, {1, false}, {2, true}}, {},
         "The exemption is a post-upgrade rule, not an unconditional property "
         "of coinbases: with nLockTime = 1 and a non-final sequence this "
         "coinbase is non-final at blocks 0 and 1 and final from block 2, all "
         "well below H_a. A harness that bypassed every coinbase would report "
         "release 0 here -- which is exactly the defect this family shipped "
         "with.",
         /* subjectIsCoinbase = */ true},

        // ---- the largest height-mode nLockTime ----
        {"lock_height_mode_max", "empty", VecKind::Locktime,
         /* a = */ 499'999'999, 0, /* inputSeq = */ 0xfffffffe,
         /* release = */ 500'000'000,
         {{1'000'000, false}, {499'999'999, false}, {500'000'000, true}}, {},
         "The largest height-mode nLockTime (LOCKTIME_THRESHOLD - 1). It is "
         "compared in ticks, T(b) > 600 * 499,999,999 = 299,999,999,400 (a "
         "product that needs more than 32 bits), and releases at block "
         "500,000,000 on the 600-tick schedule. An implementation that "
         "treated this value as time-mode would never release it here, where "
         "no block time is supplied; lock_time_mode_min in timeModeVectors "
         "is the value one higher."},

        // ---- nSequence: zero relative lock ----
        {"seq_post_n0_fund_Ha", "activation_1M", VecKind::Sequence, 1'000'000,
         0, 0, 1'000'000,
         {{999'999, false}, {1'000'000, true}, {1'000'001, true}},
         {{999'999, true}, {1'000'000, true}},
         "relativeLock 0 with BIP 68 enforced (version 2, disable flag "
         "clear): mature in the funding block itself, T(b) - T(fundingBlock) "
         ">= 0, and false only below it (the underflow guard). The mempool "
         "check at tip 999,999 is the next block being the funding block."},

        // ---- nSequence: lock crossing H_a ----
        {"seq_post_cross_Ha_n2", "activation_1M", VecKind::Sequence, 999'999,
         2, 0, 1'000'010,
         {{1'000'000, false}, {1'000'001, false}, {1'000'009, false},
          {1'000'010, true}},
         {{1'000'000, false}, {1'000'008, false}, {1'000'009, true}},
         "funded one block before H_a with n=2: T(999,999) = 599,999,400, so "
         "the lock needs tick 600,000,600 = block 1,000,010. The 1,200 ticks "
         "are block H_a (600) plus ten 1-minute blocks; seq_post_straddle "
         "stops at H_a and never mixes the two intervals. Both wrong forms "
         "accept it early: the block count at block 1,000,001 (1,000,001 - "
         "999,999 = 2), and T(tip) + tau(tip) = 600,000,600 in the mempool "
         "at tip = H_a. seq_post_fund_Ha_n1 catches those two as well. Only "
         "this row catches converting n into a block count with a single "
         "interval: that of the block after funding releases it at "
         "1,000,001, that of the spend block at 1,000,019."},

        // ---- coinbase maturity: mempool at tip = H_a ----
        {"mat_post_mempool_tip_Ha", "activation_1M", VecKind::Maturity, 999'901,
         0, 0, 1'000'010,
         {{1'000'000, false}, {1'000'001, false}, {1'000'009, false},
          {1'000'010, true}},
         {{1'000'000, false}, {1'000'008, false}, {1'000'009, true}},
         "coinbase created 99 blocks before H_a: T(999,901) = 599,940,600, so "
         "it matures at tick 600,000,600 = block 1,000,010. The mempool check "
         "at tip = H_a evaluates block H_a + 1 with T(H_a + 1) = 600,000,060 "
         "from the schedule, 59,460 ticks after creation: not spendable. Both "
         "wrong forms accept it there: the block count (1,000,001 - 999,901 = "
         "100) and T(tip) + tau(tip) = 600,000,600."},
    };
}

// Time-mode locktime vectors, emitted as the separate top-level array
// `timeModeVectors`. Every row carries a blockTime, and this is the only list
// in which expectedReleaseBlock may be NO_RELEASE; `vectors` keeps its original
// shape (no blockTime, releaseBlock always a number), so a consumer written
// against it is unaffected.
//
// lock_coinbase_time_mode in makeVectors() reaches the pre-activation
// time-mode arm with nBlockTime = 0. These rows supply a nonzero cutoff.
//
// What they can and cannot model: the cutoff is one constant per vector, and
// the exemption is gated by height (b > H_a), independently of it. In a node
// the two are the same quantity -- the parent's median-time-past is both the
// lock-time cutoff and what switches the upgrade on -- so at H_a + 1 a real
// cutoff is at least the activation time. A consumer must therefore set its
// activation gate separately from the cutoff it passes for these rows.
std::vector<TimelockVec> makeTimeModeVectors() {
    return {
        {"lock_coinbase_time_mode_above", "activation_1M", VecKind::Locktime,
         /* a = */ FAR_LOCKTIME, 0, /* inputSeq = */ 0xfffffffe,
         /* release = */ 1'000'001,
         {{999'999, false}, {1'000'000, false}, {1'000'001, true},
          {1'000'002, true}}, {},
         "Time-mode nLockTime 2,000,000,001 (2033), far above the supplied "
         "cutoff of 1,800,000,000 and above any cutoff a chain can have "
         "around the upgrade, with a non-final input sequence. At H_a the "
         "upgrade is not active, the time-mode arm runs and the lock is not "
         "below the cutoff: the coinbase is non-final and block H_a is "
         "invalid. At H_a + 1 the same coinbase is final, and only the "
         "exemption can be what frees it: the ordinary rule still rejects "
         "it, as lock_noncoinbase_time_mode_twin shows. The value is far "
         "past activation on purpose. In a node the cutoff at H_a + 1 is the "
         "median-time-past that activated the upgrade, so a lock just above "
         "1,800,000,000 would be final there by the ordinary rule and would "
         "not test the exemption.",
         /* subjectIsCoinbase = */ true, /* blockTime = */ CUTOFF},

        {"lock_coinbase_time_mode_equal", "activation_1M", VecKind::Locktime,
         /* a = */ 1'800'000'000, 0, /* inputSeq = */ 0xfffffffe,
         /* release = */ 1'000'001,
         {{1'000'000, false}, {1'000'001, true}}, {},
         "Pins the strict comparison at H_a, not the exemption: nLockTime "
         "equal to the supplied cutoff is still non-final there (final iff "
         "lockTime < cutoff), which is what tells < from <=. The result at "
         "H_a + 1 is by exemption in this harness, which holds the cutoff "
         "constant; under a real post-activation cutoff, which is above "
         "1,800,000,000, the ordinary rule would make it final as well.",
         /* subjectIsCoinbase = */ true, /* blockTime = */ CUTOFF},

        {"lock_coinbase_time_mode_below", "activation_1M", VecKind::Locktime,
         /* a = */ 1'799'999'999, 0, /* inputSeq = */ 0xfffffffe,
         /* release = */ 0,
         {{0, true}, {999'999, true}, {1'000'000, true}, {1'000'001, true}},
         {},
         "The other side of the strict comparison at H_a: nLockTime one "
         "second below the supplied cutoff is final at H_a by the ordinary "
         "time-mode rule, with no exemption involved, and still final after "
         "it. Because the vector supplies the same cutoff at every block, "
         "the release block is 0; the check that matters is the one at H_a.",
         /* subjectIsCoinbase = */ true, /* blockTime = */ CUTOFF},

        {"lock_noncoinbase_time_mode_twin", "activation_1M", VecKind::Locktime,
         /* a = */ FAR_LOCKTIME, 0, /* inputSeq = */ 0xfffffffe,
         /* release = */ NO_RELEASE,
         {{1'000'000, false}, {1'000'001, false}, {1'000'002, false},
          {2'000'000, false}},
         {{1'000'000, false}},
         "Non-coinbase twin of lock_coinbase_time_mode_above: identical "
         "fields and cutoff, only the subject differs. It stays non-final "
         "above H_a, in blocks and in the mempool, so the exemption does not "
         "relax the time-mode arm for anyone else; with nLockTime "
         "2,000,000,001 that holds for any cutoff a chain can have around "
         "the upgrade, not only the one supplied. Under a constant cutoff "
         "below nLockTime no block releases it, so releaseBlock is null.",
         /* subjectIsCoinbase = */ false, /* blockTime = */ CUTOFF},

        {"lock_time_mode_min", "empty", VecKind::Locktime,
         /* a = */ 500'000'000, 0, /* inputSeq = */ 0xfffffffe,
         /* release = */ 0,
         {{0, true}, {1'000'000, true}, {500'000'000, true}}, {},
         "The smallest time-mode nLockTime (LOCKTIME_THRESHOLD): compared "
         "against the supplied cutoff of 1,800,000,000 and so final at every "
         "block, where lock_height_mode_max in `vectors`, one lower, is "
         "height-mode and not final below block 500,000,000.",
         /* subjectIsCoinbase = */ false, /* blockTime = */ CUTOFF},
    };
}

// Build the TxSpec the shared evaluator consumes.
TxSpec makeTx(VecKind k, uint64_t a, uint64_t n, uint32_t inputSeq) {
    TxSpec tx;
    tx.inputs.resize(1);
    switch (k) {
        case VecKind::Locktime:
            tx.nLockTime = static_cast<uint32_t>(a);
            tx.inputs[0].sequence = inputSeq;
            break;
        case VecKind::Sequence:
            tx.nVersion = 2; // BIP 68 enforcement on
            tx.inputs[0].fundingHeight = a;
            tx.inputs[0].sequence = static_cast<uint32_t>(n);
            break;
        case VecKind::Maturity:
            tx.inputs[0].fundingHeight = a;
            tx.inputs[0].isCoinbase = true;
            break;
    }
    return tx;
}

// Dispatch to the shared evaluators (the thing being pinned).
// `subjectIsCoinbase` models the caller obligation of the Coinbase Exemption: a
// coinbase is final whatever its fields, so a validator returns "final" without
// consulting the evaluators -- but only from H_a + 1 onward, which is why the
// short circuit is gated on isUpgradeActive(b). At or below H_a the fields bind
// and the evaluators run. Keeping the short circuit here rather than in
// timelock_ticks.h is the point -- the predicates stay coinbase-agnostic.
bool evalTicks(const BlockTicks& bt, VecKind k, const TxSpec& tx, uint64_t b,
               bool subjectIsCoinbase, int64_t blockTime) {
    if (subjectIsCoinbase && isUpgradeActive(b)) {
        return true;    // exemption in force: final regardless of both fields
    }
    switch (k) {
        case VecKind::Locktime: return timelock_ticks::IsFinalTxTicks(bt, tx, b, blockTime);
        case VecKind::Sequence: return timelock_ticks::SequenceMatureTicks(bt, tx, b, 0);
        case VecKind::Maturity: return timelock_ticks::CoinbaseMatureTicks(bt, tx, b);
    }
    std::fprintf(stderr, "bad VecKind\n");
    std::abort();
}

// A coinbase never enters the mempool, so exempt vectors carry no mempool
// checks; the flag stays false here rather than being plumbed.
bool evalMempool(const BlockTicks& bt, VecKind k, const TxSpec& tx, uint64_t tip,
                 int64_t blockTime) {
    return evalTicks(bt, k, tx, tip + 1, /*subjectIsCoinbase=*/false, blockTime);
}

// Fixed-width, 0x-prefixed hex for 32-bit sequence values. These are hex
// quantities in the vectors ("0xffffffff", "0xfffffffe"), not decimal, so the
// old `"0x" + u64s(v)` form emitted "0x4294967294" -- a hex prefix on decimal
// digits, which is not the value it names and does not read as one.
// Local to this TU rather than hoisted into timelock_ticks.h: four lines does
// not justify coupling the header to a formatter.
std::string hex32(uint32_t v) {
    char buf[11]; // "0x" + 8 digits + NUL
    std::snprintf(buf, sizeof(buf), "0x%08x", static_cast<unsigned>(v));
    return buf;
}

struct VerifyResult {
    size_t failures = 0;
};

void reportMismatch(VerifyResult& r, const char* name, const char* what,
                    const std::string& expected, const std::string& got) {
    std::fprintf(stderr, "FAIL %s %s: expected=%s got=%s\n", name, what,
                 expected.c_str(), got.c_str());
    ++r.failures;
}

VerifyResult verifyAll(bool verbose) {
    VerifyResult r;
    const auto scheds = makeSchedules();
    auto vecs = makeVectors();

    // Shape guards for the two lists: `vectors` never carries a blockTime or a
    // NO_RELEASE, every timeModeVectors row is a locktime vector with a
    // blockTime, and NO_RELEASE is used only where the argument for it holds.
    for (const auto& v : vecs) {
        if (v.blockTime || v.expectedReleaseBlock == NO_RELEASE) {
            reportMismatch(r, v.name, "shape", "no blockTime, numeric release",
                           "time-mode fields in `vectors`");
        }
    }
    for (const auto& v : makeTimeModeVectors()) {
        if (v.kind != VecKind::Locktime || !v.blockTime) {
            reportMismatch(r, v.name, "shape", "locktime with blockTime",
                           "missing");
        }
        if (v.expectedReleaseBlock == NO_RELEASE &&
            !(v.kind == VecKind::Locktime && v.blockTime &&
              !v.subjectIsCoinbase && v.inputSeq != SEQUENCE_FINAL &&
              v.a >= timelock_ticks::LOCKTIME_THRESHOLD &&
              static_cast<int64_t>(v.a) >= *v.blockTime)) {
            reportMismatch(r, v.name, "shape", "NO_RELEASE preconditions",
                           "not met");
        }
        vecs.push_back(v);
    }

    auto findSched = [&](const char* name) -> const NamedSchedule& {
        for (const auto& s : scheds) {
            if (std::strcmp(s.name, name) == 0) return s;
        }
        std::fprintf(stderr, "unknown schedule: %s\n", name);
        std::abort();
    };

    if (verbose) {
        std::cout << "timelock vectors:\n";
    }

    for (const auto& v : vecs) {
        const auto& s = findSched(v.schedule);
        BlockTicks bt(s.entries);
        const TxSpec tx = makeTx(v.kind, v.a, v.n, v.inputSeq);
        const int64_t blockTime = v.blockTime.value_or(0);
        bool ok = true;

        // First-release scan with the shared evaluator: the first block where
        // the predicate holds must equal the hand-derived release block.
        // A NO_RELEASE vector instead scans every block up to the highest one
        // it spot-checks and requires the predicate to hold at none of them.
        // That is not an exhaustive check of "holds at no block"; the rest is
        // argued, and the argument is sound for the rows allowed to use it:
        // the vector is a non-coinbase time-mode lock with a non-final
        // sequence, its cutoff is constant and not above nLockTime (both
        // asserted below), and the time-mode predicate does not read the
        // block, so its value is the same at every height.
        uint64_t scanEnd = v.expectedReleaseBlock;
        if (v.expectedReleaseBlock == NO_RELEASE) {
            scanEnd = 0;
            for (const auto& sc : v.blockChecks) scanEnd = std::max(scanEnd, sc.at);
            for (const auto& sc : v.mempoolChecks) scanEnd = std::max(scanEnd, sc.at + 1);
        }
        // A release block beyond SCAN_LIMIT (lock_height_mode_max, at
        // 500,000,000) is not scanned block by block: the first SCAN_LIMIT
        // blocks are, and then the block just below the release block and the
        // release block itself. T(b) is strictly increasing, so a predicate
        // that is false at release - 1 is false at everything below it.
        constexpr uint64_t SCAN_LIMIT = 4'000'000;
        const bool longScan =
            v.expectedReleaseBlock != NO_RELEASE && scanEnd > SCAN_LIMIT;
        uint64_t rb = UINT64_MAX;
        for (uint64_t b = 0; b <= (longScan ? SCAN_LIMIT : scanEnd); ++b) {
            if (evalTicks(bt, v.kind, tx, b, v.subjectIsCoinbase, blockTime)) {
                rb = b;
                break;
            }
        }
        if (longScan && rb == UINT64_MAX) {
            for (uint64_t b : {scanEnd - 1, scanEnd}) {
                if (evalTicks(bt, v.kind, tx, b, v.subjectIsCoinbase, blockTime)) {
                    rb = b;
                    break;
                }
            }
        }
        if (rb != v.expectedReleaseBlock) {
            reportMismatch(r, v.name, "releaseBlock",
                           v.expectedReleaseBlock == NO_RELEASE
                               ? std::string("none")
                               : u64s(v.expectedReleaseBlock),
                           rb == UINT64_MAX ? std::string("none") : u64s(rb));
            ok = false;
        }

        // Lower-bound guard: for the relative predicates (sequence, maturity),
        // the predicate must be false at every block strictly before the
        // funding/creation block. This catches uint64-underflow regressions in
        // T(b) - T(funding) — the bug that previously read as "mature at
        // block 0". HeightToTick is monotone, so correct code never returns
        // true here; the old underflowing code returned true at b=0 for every
        // a > 0.
        // Not applicable to a coinbase: the bypass returns true everywhere, and
        // a relative predicate cannot underflow when it is never evaluated.
        if (!v.subjectIsCoinbase &&
            (v.kind == VecKind::Sequence || v.kind == VecKind::Maturity)) {
            for (uint64_t b = 0; b < v.a; ++b) {
                if (evalTicks(bt, v.kind, tx, b, /*subjectIsCoinbase=*/false,
                              blockTime)) {
                    reportMismatch(r, v.name, "preFundingGuard", "false",
                                   "true at block " + u64s(b));
                    ok = false;
                    break; // one true below the funding block is enough to signal
                }
            }
        }

        for (const auto& sc : v.blockChecks) {
            const bool got = evalTicks(bt, v.kind, tx, sc.at, v.subjectIsCoinbase,
                                       blockTime);
            if (got != sc.expected) {
                reportMismatch(r, v.name, "block",
                               sc.expected ? "true" : "false",
                               got ? "true" : "false");
                ok = false;
            }
        }
        for (const auto& sc : v.mempoolChecks) {
            const bool got = evalMempool(bt, v.kind, tx, sc.at, blockTime);
            if (got != sc.expected) {
                reportMismatch(r, v.name, "mempool",
                               sc.expected ? "true" : "false",
                               got ? "true" : "false");
                ok = false;
            }
        }

        if (verbose) {
            std::cout << (ok ? "PASS " : "FAIL ") << v.name << "\n";
        }
    }

    return r;
}

int runSelfTest() {
    const VerifyResult r = verifyAll(/*verbose=*/true);
    if (r.failures == 0) {
        std::cout << "ALL PASS\n";
        return 0;
    }
    std::cout << "FAILURES: " << r.failures << "\n";
    return 1;
}

json schedJson(const std::vector<IntervalChange>& s) {
    json arr = json::array();
    for (const auto& e : s) {
        arr.push_back({{"height", u64s(e.height)}, {"tau", u64s(e.tau)}});
    }
    return arr;
}

json vecJson(const TimelockVec& v) {
    json j;
    j["name"] = v.name;
    j["schedule"] = v.schedule;

    json args;
    switch (v.kind) {
        case VecKind::Locktime:
            j["kind"] = "locktime";
            args = {{"lockTime", u64s(v.a)},
                    {"inputSequence", hex32(v.inputSeq)}};
            // Only the timeModeVectors rows carry it; `vectors` never does.
            if (v.blockTime) {
                args["blockTime"] = std::to_string(*v.blockTime);
            }
            break;
        case VecKind::Sequence:
            j["kind"] = "sequence";
            args = {{"fundingBlock", u64s(v.a)}, {"relativeLock", u64s(v.n)}};
            break;
        case VecKind::Maturity:
            j["kind"] = "maturity";
            args = {{"creationBlock", u64s(v.a)}};
            break;
    }
    j["args"] = args;
    // Present on every vector so a consumer can see which subjects took the
    // caller bypass. The evaluators themselves never read it.
    j["subjectIsCoinbase"] = v.subjectIsCoinbase;

    json expected;
    if (v.expectedReleaseBlock == NO_RELEASE) {
        expected["releaseBlock"] = nullptr; // the predicate holds at no block
    } else {
        expected["releaseBlock"] = u64s(v.expectedReleaseBlock);
    }

    json bcs = json::array();
    for (const auto& sc : v.blockChecks) {
        bcs.push_back({{"block", u64s(sc.at)}, {"result", sc.expected}});
    }
    expected["blocks"] = bcs;

    json mcs = json::array();
    for (const auto& sc : v.mempoolChecks) {
        mcs.push_back({{"tip", u64s(sc.at)}, {"result", sc.expected}});
    }
    expected["mempool"] = mcs;

    j["expected"] = expected;
    j["note"] = v.note;
    return j;
}

int runGenerator(const std::string& outPath) {
    const VerifyResult r = verifyAll(/*verbose=*/false);
    if (r.failures != 0) {
        std::cerr << "refusing to emit: " << r.failures
                  << " golden/identity vectors failed\n";
        return 1;
    }

    const auto scheds = makeSchedules();
    const auto vecs = makeVectors();

    json out;
    out["description"] =
        "Tick-normalized height-mode time-lock vectors: nLockTime, nSequence, "
        "and coinbase maturity. T(x) is the cumulative tick of block x, "
        "inclusive of its own interval, from the schedule. Height-mode "
        "predicates: nLockTime is strict and absolute — final in block b iff "
        "T(b) > 600*lockTime; nSequence is weak and relative — mature in block "
        "b iff T(b) - T(fundingBlock) >= 600*relativeLock; coinbase maturity is "
        "weak and absolute — spendable in block b iff T(b) - T(creationBlock) "
        ">= 60,000. Mempool forms use T(tip+1) from the schedule, never "
        "T(tip)+tau(tip). BCHN escape clauses: nLockTime==0 is final "
        "everywhere; every-input-SEQUENCE_FINAL is final regardless of "
        "nLockTime. A coinbase transaction is exempt from both predicates, but only "
        "from H_a + 1 onward: at or before H_a both fields bind and the "
        "coinbase is evaluated like any other transaction. The exemption is a "
        "scope restriction on the predicates, so it lives in the caller behind "
        "the same upgrade predicate the rest of the rule set uses; the "
        "coinbase vectors model that short circuit via `subjectIsCoinbase`, "
        "gated on the upgrade boundary at H_a + 1, and "
        "lock_noncoinbase_bip54_twin pins that an identical non-coinbase is "
        "still bound. Coinbase maturity is unaffected, because it reads the "
        "spent output's height and a coinbase spends none. The time-mode "
        "comparison and the LOCKTIME_THRESHOLD split are unchanged. `vectors` "
        "holds the height-mode vectors: no row there carries a blockTime, "
        "the time-mode arm is evaluated with block time 0 (so every "
        "time-mode locktime is treated as not yet reached), and releaseBlock "
        "is always a decimal string. `timeModeVectors` is a separate list "
        "with the same row layout plus `args.blockTime`, which applies only "
        "there: the value the time-mode arm compares against (final iff "
        "lockTime < blockTime), supplied unchanged at every block and "
        "mempool check of that vector. Under BIP 113 a node passes the "
        "median-time-past of the evaluated block's parent (for the mempool, "
        "of the tip) there, not the block's own timestamp. In these vectors "
        "the exemption gate is by height (b > H_a) and independent of "
        "blockTime, whereas a node derives both from the same "
        "median-time-past; a consumer must set its activation gate "
        "separately from the cutoff. The supplied 1,800,000,000 is before "
        "activation for an activation time of 15 May 2027 (1,810,382,400, "
        "mainnet); a consumer that derives its activation gate from the same "
        "time must use parameters whose activation time is later than the "
        "cutoff (so not chipnet's earlier activation time, 1,794,744,000), or "
        "set the gate by height as these vectors do. It is not the cutoff a "
        "chain has at H_a + 1, which is why the rows that pin the exemption use an nLockTime "
        "far past activation. In `timeModeVectors` releaseBlock is the "
        "smallest block at which the predicate holds given that constant "
        "blockTime, or null if it holds at no block. Every expected value is a hand-derived "
        "golden pin; the generator verifies the shared reference evaluators "
        "(timelock_ticks.h) against the pins and refuses to emit on any "
        "mismatch. All integer values are decimal strings to preserve full "
        "64-bit precision.";
    out["constants"] = {
        {"BASE_BLOCK_INTERVAL_TIME", u64s(BASE_BLOCK_INTERVAL_TIME)},
        {"LOCK_UNIT_TICKS", u64s(timelock_ticks::LOCK_UNIT_TICKS)},
        {"COINBASE_MATURITY_TICKS", u64s(timelock_ticks::COINBASE_MATURITY_TICKS)},
        {"ACTIVATION_HEIGHT_ILLUSTRATION", u64s(HA)},
        {"UPGRADE_ACTIVE_FROM", u64s(HA + 1)},
    };

    json schedArr = json::array();
    for (const auto& s : scheds) {
        schedArr.push_back({{"name", s.name}, {"schedule", schedJson(s.entries)}});
    }
    out["schedules"] = schedArr;

    json vecArr = json::array();
    for (const auto& v : vecs) {
        vecArr.push_back(vecJson(v));
    }
    out["vectors"] = vecArr;

    json tmArr = json::array();
    for (const auto& v : makeTimeModeVectors()) {
        tmArr.push_back(vecJson(v));
    }
    out["timeModeVectors"] = tmArr;

    const std::string text = out.dump(2) + "\n";
    if (outPath.empty()) {
        std::cout << text;
    } else {
        std::ofstream of(outPath);
        if (!of) {
            std::cerr << "cannot write " << outPath << "\n";
            return 1;
        }
        of << text;
        std::cout << "wrote: " << outPath << "\n";
    }
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    CLI::App app{"Timelock (nLockTime / nSequence / coinbase maturity) "
                 "self-test / vector generator"};
    bool generate = false;
    std::string outPath;
    app.add_flag("--generate", generate,
                 "Emit vectors as JSON (self-test is the default mode)");
    app.add_option("--out", outPath, "Output JSON path (default: stdout)");
    CLI11_PARSE(app, argc, argv);

    if (generate) {
        return runGenerator(outPath);
    }
    return runSelfTest();
}
