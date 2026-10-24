// implementation-cpp/src/abla_ticks_test.cpp
//
// ABLA (ticks variant) self-test and JSON vector generator.
//
// Complements the abla_equiv-derived vectors (tests/abla/): those pin
// statistical equivalence against pinned 600s bases over long random
// sequences at finer intervals. These pin identities and integer edges with
// hand-derived golden values:
//
//   - output scaling: the floor-state limit across taus and networks;
//   - the control-function rate identities: r_min = -gamma at x=0,
//     r_max = gamma*(zeta-1) at a full block (independent of the buffer
//     state), and the 50% defense level x = epsilon*(2-zeta)/zeta, where the
//     downward rate equals r_max;
//   - the 600-vs-60 discretization epsilon of the per-unit-time invariance
//     claim, pinned as exact integers (beta +1 internal unit at 32 MB scale;
//     epsilon -3 / beta -24 at 2 MB scale);
//   - the activation boundary (internal state continuous, only the output
//     limit rescales);
//   - input clamping (a 2x-limit block == an at-limit block);
//   - the minimum detectable deviation in both directions (~101166 B grow,
//     ~25292 B shrink), tau-invariant in internal units;
//   - the network matrix per BCHN chainparams.cpp (mainnet/regtest 32 MB
//     dynamic, testnet3 32 MB fixed, testnet4 2 MB fixed, chipnet 2 MB
//     dynamic, scalenet 256 MB dynamic), including the fixed-size clip path;
//   - the 2 GB output cap boundary, and the maxima / overflow edge
//     (epsilonMax, betaMax, sum == maxSafe): both std::min clips fire and are
//     tau-invariant, and the shrink regime at the maxima (a real 2 GB block
//     drains epsilon and beta) contrasts with the pinned grow regime of a
//     full uncapped block;
//   - INTERNAL_SCALING_FACTOR=1000 arithmetic, documenting the deliberate
//     cross-factor non-agreement (out-of-contract per the CHIP);
//   - both lookahead entry points, which now return an INTEGER UPPER BOUND
//     computed in closed form (O(1)) rather than stepping the drive.
//
// Lookahead semantics (normative for consumers of the vectors):
//   - `expected` is the bound, and an implementation of the closed form must
//     reproduce it EXACTLY (equality pin);
//   - `legacyExact` is the value the pre-CHIP per-block drive returned, and an
//     implementation must not return less than it (>= check). A node that
//     keeps the exact drive can therefore verify the closed form against both
//     numbers; this repository keeps the exact drive as a non-normative oracle
//     and additionally asserts bound >= exact across a state/k grid.
//
// Differential: for every state vector flagged `differential` (all steps at
// tau=600, scaling factor 1), the reference runs abla_legacy -- the verbatim
// BCHN algorithm kept in this repo -- in lockstep and requires bit-for-bit
// equal (epsilon, beta) and block size limit at every step. Lookahead rows no
// longer carry the flag: a closed-form bound cannot equal the legacy drive, so
// they are checked against the in-repo exact drive instead.
//
// Semantics pinned here (normative for consumers): a state's (epsilon, beta)
// respond to the state's STORED blockSize and blockIntervalTime -- the block
// being responded to. The state returned by NextBlockState(cfg, x, tau)
// therefore reflects the PREVIOUS block's mined size; x and tau become the
// returned state's stored values and drive the following transition. This
// matches consensus semantics, where the limit for block N+1 reflects block
// N's size.
//
// Every `expected*` value below is a hand-derived pin; the reference is
// checked against the pins, never the other way around, and the generator
// refuses to emit on any mismatch. Fields not named `expected*` (per-step
// after-states, derived maxima) are reference-computed conveniences.
//
// Identities used in the derivations (37938 * 600 == 22762800):
//   step(tau=600)  = floor(num  / 37938)   decay(tau=600) = floor(beta / 37938)
//   step(tau=60)   = floor(num  / 379380)  decay(tau=60)  = floor(beta / 379380)
//
// Reference constants used by the maxima vectors (mainnet rates):
//   maxSafe    = 12297829382473034368
//   epsilonMax =  2837960626724546304
//   betaMax    =  9459868755748488064
//
// Lookahead bound constants (mainnet rates):
//   G = 600 * (192 - 128)                        = 38400
//   D = 600 * 128 * 37938                        = 2913638400
//   D / G                                        = 75876

#include "abla_ticks.h"
#include "abla_legacy.h"

#include <CLI/CLI.hpp>
#include <nlohmann/json.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>

using json = nlohmann::ordered_json;

namespace {

using u128 = __uint128_t;

std::string u64s(uint64_t v) { return std::to_string(v); }

// nullopt -> the literal "default"; engaged (even 0) -> the decimal string.
json optStr(const std::optional<uint64_t> &o) {
    return o ? json(u64s(*o)) : json("default");
}

uint64_t muldivExact(uint64_t x, uint64_t y, uint64_t z) {
    return static_cast<uint64_t>(u128(x) * u128(y) / u128(z));
}

// ============================================================
// Configs: the network matrix per BCHN chainparams.cpp
// ============================================================

struct ConfigSpec {
    const char *name;
    uint64_t defaultBlockSize;
    bool fixedSize;
    std::optional<uint64_t> scalingFactor; // nullopt -> 1
    const char *note;
};

std::vector<ConfigSpec> makeConfigSpecs() {
    return {
        {"mainnet",  32'000'000,  false, std::nullopt,
         "chainparams.cpp: MakeDefault(32M, dynamic)"},
        {"testnet3", 32'000'000,  true,  std::nullopt,
         "chainparams.cpp: MakeDefault(32M, fixed)"},
        {"testnet4", 2'000'000,   true,  std::nullopt,
         "chainparams.cpp: MakeDefault(2M, fixed)"},
        {"chipnet",  2'000'000,   false, std::nullopt,
         "chainparams.cpp: MakeDefault(2M, dynamic)"},
        {"scalenet", 256'000'000, false, std::nullopt,
         "chainparams.cpp: MakeDefault(256M, dynamic)"},
        {"regtest",  32'000'000,  false, std::nullopt,
         "chainparams.cpp: MakeDefault(32M, dynamic)"},
        {"mainnet_s1000", 32'000'000, false, 1'000,
         "mainnet rates with INTERNAL_SCALING_FACTOR=1000; epsilon0/beta0 "
         "re-derived as 16M * 1000 (internal scaled units, abla_cli "
         "convention). Normative for the scaling behaviour, not for this "
         "proposal's configuration (factor 1)"},
    };
}

const ConfigSpec &findSpec(const std::vector<ConfigSpec> &specs,
                           const char *name) {
    for (const auto &s : specs) {
        if (std::strcmp(s.name, name) == 0) return s;
    }
    std::fprintf(stderr, "unknown config: %s\n", name);
    std::abort();
}

struct Built {
    abla_ticks::Config ticks;
    abla_legacy::Config legacy;
};

Built buildConfig(const ConfigSpec &spec) {
    Built b;
    b.ticks = abla_ticks::Config::MakeDefault(spec.defaultBlockSize,
                                              spec.fixedSize);
    b.legacy = abla_legacy::Config::MakeDefault(spec.defaultBlockSize,
                                                spec.fixedSize);
    if (spec.scalingFactor && *spec.scalingFactor != 1) {
        b.ticks.scalingFactor = *spec.scalingFactor;
        // epsilon0/beta0 are internal scaled units; re-derive them (mirrors
        // abla_cli's handling).
        b.ticks.epsilon0 =
            (spec.defaultBlockSize / 2u) * b.ticks.scalingFactor;
        b.ticks.beta0 = (spec.defaultBlockSize / 2u) * b.ticks.scalingFactor;
    }
    return b;
}

// ============================================================
// Non-normative exact drives, kept only as the self-test oracle.
//
// These are the pre-CHIP implementations verbatim: they step every block.
// They are NOT part of the header, because a node implements only the closed
// form. This repository keeps them so the suite can assert
//     CalcXLookahead(...) >= CalcXLookaheadExact(...)
// over a state/k grid, rather than only at the pinned points.
// ============================================================

uint64_t lookaheadBlockSizeLimitExact(const abla_ticks::Config &config,
                                      const abla_ticks::State &start,
                                      size_t count, bool disable2GBCap) {
    abla_ticks::State s = start;
    for (size_t i = 0; i < count; ++i) {
        const uint64_t tau = s.GetBlockIntervalTime();
        const uint64_t maxSize =
            s.GetNextBlockSizeLimit(config, tau, disable2GBCap);
        s = s.NextBlockState(config, maxSize, tau);
    }
    return s.GetBlockSizeLimit(config, disable2GBCap);
}

uint64_t downloadLookaheadExact(const abla_ticks::Config &config,
                                const abla_ticks::State &start,
                                uint64_t tickWindow, bool disable2GBCap,
                                bool *saturated = nullptr) {
    if (saturated) {
        *saturated = false;
    }
    if (tickWindow == 0) {
        return start.GetBlockSizeLimit(config, disable2GBCap);
    }

    const uint64_t count = tickWindow / BASE_BLOCK_INTERVAL_TIME +
                           (tickWindow % BASE_BLOCK_INTERVAL_TIME != 0);
    const uint64_t firstFull =
        start.GetNextBlockSizeLimit(config, BASE_BLOCK_INTERVAL_TIME,
                                    disable2GBCap);
    abla_ticks::State s =
        start.NextBlockState(config, firstFull, BASE_BLOCK_INTERVAL_TIME);

    uint64_t result = s.GetBlockSizeLimit(config, disable2GBCap);
    for (uint64_t i = 0; i + 1 < count; ++i) {
        if (s.GetControlBlockSize() >= config.epsilonMax) {
            if (saturated) {
                *saturated = true;
            }
            break;
        }
        const uint64_t full = s.GetNextBlockSizeLimit(
            config, BASE_BLOCK_INTERVAL_TIME, disable2GBCap);
        s = s.NextBlockState(config, full, BASE_BLOCK_INTERVAL_TIME);
        result = s.GetBlockSizeLimit(config, disable2GBCap);
    }
    return result;
}

// ============================================================
// Config identity checks (mirror the chainparams.cpp asserts)
// ============================================================

struct ConfigCheck {
    const char *name;
    const char *configName;
    bool expectFixedSize;
    uint64_t expectBaseLimit;       // State(cfg, 0) at its stored tau=600
    uint64_t expectFloorLimitTau60; // floor state re-read at tau=60
    const char *note;
};

std::vector<ConfigCheck> makeConfigChecks() {
    return {
        {"mainnet_base", "mainnet", false, 32'000'000, 3'200'000,
         "base limit == nDefaultConsensusBlockSize; floor at tau=60 is "
         "epsilon0+beta0 scaled by 60/600"},
        {"testnet3_base", "testnet3", true, 32'000'000, 3'200'000,
         "fixed-size does not change the output scaling"},
        {"testnet4_base", "testnet4", true, 2'000'000, 200'000,
         "post-activation testnet4 limit: 200 KB"},
        {"chipnet_base", "chipnet", false, 2'000'000, 200'000,
         "post-activation chipnet floor: 200 KB (the floor-state limit, "
         "not a cap; it grows under sustained load)"},
        {"scalenet_base", "scalenet", false, 256'000'000, 25'600'000,
         "post-activation scalenet floor: 25.6 MB"},
        {"regtest_base", "regtest", false, 32'000'000, 3'200'000, ""},
        {"mainnet_s1000_base", "mainnet_s1000", false, 32'000'000,
         3'200'000,
         "the scaling factor does not change the base limit: "
         "floor(32e9/1000) == 32M and floor(32e9/10000) == 3.2M, both exact"},
    };
}

// ============================================================
// Limit scaling vectors (single exact muldiv truncations)
// ============================================================

struct LimitVec {
    const char *name;
    const char *configName;
    uint64_t eps, beta; // state whose limit is evaluated
    uint64_t tau;
    bool disableCap;
    uint64_t expected;
    const char *note;
};

std::vector<LimitVec> makeLimitVectors() {
    return {
        {"mainnet_tau_600", "mainnet", 16'000'000, 16'000'000, 600, false,
         32'000'000, "muldiv(sum, 600, 600) is the identity"},
        {"mainnet_tau_300", "mainnet", 16'000'000, 16'000'000, 300, false,
         16'000'000, ""},
        {"mainnet_tau_150", "mainnet", 16'000'000, 16'000'000, 150, false,
         8'000'000, ""},
        {"mainnet_tau_100", "mainnet", 16'000'000, 16'000'000, 100, false,
         5'333'333, "32M/6 = 5333333.33 -> 5333333"},
        {"mainnet_tau_75", "mainnet", 16'000'000, 16'000'000, 75, false,
         4'000'000, ""},
        {"mainnet_tau_60", "mainnet", 16'000'000, 16'000'000, 60, false,
         3'200'000, "the post-activation mainnet floor"},
        {"mainnet_tau_30", "mainnet", 16'000'000, 16'000'000, 30, false,
         1'600'000, ""},
        {"mainnet_tau_10", "mainnet", 16'000'000, 16'000'000, 10, false,
         533'333, ""},
        {"mainnet_tau_3", "mainnet", 16'000'000, 16'000'000, 3, false,
         160'000, ""},
        {"mainnet_tau_1", "mainnet", 16'000'000, 16'000'000, 1, false,
         53'333, ""},

        // 2 GB cap boundary (mainnet, tau=600).
        {"mainnet_cap_below", "mainnet", 16'000'000, 1'983'999'999, 600,
         false, 1'999'999'999,
         "sum = 1,999,999,999 one below the cap: not clamped"},
        {"mainnet_cap_at", "mainnet", 16'000'000, 1'984'000'000, 600,
         false, 2'000'000'000,
         "sum = 2,000,000,000 exactly = the cap: output equals the cap, "
         "still not clamped"},
        {"mainnet_cap_over", "mainnet", 16'000'000, 1'984'000'001, 600,
         false, 2'000'000'000,
         "sum = 2,000,000,001 one above: clamped to the cap"},
        {"mainnet_cap_far_off", "mainnet", 16'000'000, 2'100'000'000, 600,
         true, 2'116'000'000,
         "far above the cap with the cap disabled: the full internal limit "
         "is returned"},

        // Maxima / overflow edge (epsilonMax + betaMax == maxSafe).
        {"mainnet_maxima_cap_off", "mainnet",
         2'837'960'626'724'546'304u, 9'459'868'755'748'488'064u, 600, true,
         12'297'829'382'473'034'368u,
         "sum == maxSafe; muldiv(sum, 600, 600) == sum. Exercised cap-off "
         "so the value is the full internal limit, not the 2 GB cap, and a "
         "debug build runs the muldiv asserts at the exact overflow "
         "boundary"},
        {"mainnet_maxima_cap_on", "mainnet",
         2'837'960'626'724'546'304u, 9'459'868'755'748'488'064u, 600, false,
         2'000'000'000, "same state at the 2 GB cap"},
        {"mainnet_maxima_tau60_cap_off", "mainnet",
         2'837'960'626'724'546'304u, 9'459'868'755'748'488'064u, 60, true,
         1'229'782'938'247'303'436u, "floor(maxSafe / 10)"},

        {"chipnet_tau_600", "chipnet", 1'000'000, 1'000'000, 600, false,
         2'000'000, ""},
        {"chipnet_tau_60", "chipnet", 1'000'000, 1'000'000, 60, false,
         200'000, ""},
        {"testnet3_tau_600", "testnet3", 16'000'000, 16'000'000, 600, false,
         32'000'000, ""},
        {"testnet3_tau_60", "testnet3", 16'000'000, 16'000'000, 60, false,
         3'200'000, "testnet3 is 32 MB fixed: 3.2 MB at 60 ticks"},
        {"testnet4_tau_600", "testnet4", 1'000'000, 1'000'000, 600, false,
         2'000'000, ""},
        {"testnet4_tau_60", "testnet4", 1'000'000, 1'000'000, 60, false,
         200'000, "testnet4 is 2 MB fixed: 200 KB at 60 ticks"},
        {"scalenet_tau_600", "scalenet", 128'000'000, 128'000'000, 600,
         false, 256'000'000, ""},
        {"scalenet_tau_60", "scalenet", 128'000'000, 128'000'000, 60, false,
         25'600'000, "exact: 256M/10"},
    };
}

// ============================================================
// State transition vectors
// ============================================================

struct Step {
    uint64_t blockSize;
    uint64_t tau;
};

struct StateVec {
    const char *name;
    const char *configName;
    uint64_t initBlockSize, initEps, initBeta, initTau;
    std::vector<Step> steps;
    uint64_t expectEps, expectBeta;
    std::optional<uint64_t> expectLimit; // final state, stored tau, no cap
    bool differential; // run the abla_legacy lockstep check
    const char *note;
};

std::vector<StateVec> makeStateVectors() {
    return {
        {"one_full_600", "mainnet",
         32'000'000, 16'000'000, 16'000'000, 600,
         {{32'001'889, 600}},
         16'000'210, 16'001'679, 32'001'889, true,
         "Single full 600-tick block from the floor state. amplified "
         "48,000,000 (exact), bytesToAdd 32,000,000, offset 24,000,000 "
         "(exact), so step = floor(8M/37938) = 210 (210.93) and decay = "
         "floor(16M/37938) = 421 (421.86); beta add 210*10 = 2100. The only "
         "rounding is the two documented truncations. Limit at tau=60 would "
         "be floor(32,001,889/10) = 3,200,188."},

        {"ten_full_60", "mainnet",
         3'200'000, 16'000'000, 16'000'000, 60,
         {{3'200'000, 60}, {3'200'018, 60}, {3'200'037, 60},
          {3'200'056, 60}, {3'200'075, 60}, {3'200'094, 60},
          {3'200'113, 60}, {3'200'132, 60}, {3'200'151, 60},
          {3'200'170, 60}},
         16'000'210, 16'001'680, 3'200'189, false,
         "The same total work split into ten full 60-tick blocks (sizes "
         "are the enumerated successive limits, so a wrong intermediate "
         "limit fails loudly). Every step is 21 (num ~8M/379380), every "
         "decay 42, every beta add 210, so beta gains 168/block. epsilon "
         "lands identically to the single 600-tick block (10*21 vs 210); "
         "beta differs by exactly +1 internal unit (10*42 = 420 of decay vs "
         "one 421) -- the discretization epsilon of the CHIP's per-unit-time "
         "invariance claim, pinned as an integer."},

        {"activation_boundary", "mainnet",
         32'000'000, 16'000'000, 16'000'000, 600,
         {{3'200'188, 60}, {3'200'207, 60}},
         16'000'231, 16'001'847, 3'200'207, false,
         "Full 600-tick tip, then full 60-tick blocks. Transition 1 "
         "responds to the tip at its own tau=600 (one_full_600's "
         "arithmetic); transition 2 responds to the first full 60-tick "
         "block at tau=60 (offset floor(24,002,518*32,002,610/32,002,623) "
         "= 24,002,508, num 8,000,102 -> step 21, decay 42). Internal state "
         "is continuous across the boundary; only the output limit "
         "rescales (32,002,078 at tau=600, 3,200,207 at tau=60)."},

        {"input_clamp_2x", "mainnet",
         64'000'000, 16'000'000, 16'000'000, 600,
         {{32'001'889, 600}},
         16'000'210, 16'001'679, 32'001'889, true,
         "A 2x-limit mined block is clamped to the limit before "
         "amplification, so the transition is identical to one_full_600's: "
         "out-of-bounds input cannot trigger out-of-bounds state "
         "transitions."},

        {"min_step_grow_600_miss", "mainnet",
         10'767'832, 16'000'000, 16'000'000, 600,
         {{0, 600}},
         16'000'000, 16'000'000, 32'000'000, true,
         "One byte below the grow-side minimum: amplified 16,151,748 "
         "(exact), bytesToAdd 151,748, offset 113,811 (exact), num 37,937 "
         "< gammaReciprocal -> step truncates to 0."},

        {"min_step_grow_600_hit", "mainnet",
         10'767'833, 16'000'000, 16'000'000, 600,
         {{0, 600}},
         16'000'001, 16'000'000, 32'000'001, true,
         "The grow-side minimum: amplified 16,151,749, bytesToAdd 151,749, "
         "offset 113,811, num exactly 37,938 = gammaReciprocal -> step 1. "
         "Deviation from the neutral point (10,666,666.67) is 101,166 B, "
         "pinning the CHIP's ~101,168 B closed form ('within a byte or "
         "two'). Beta's decay (421) exceeds the gear add (10) and clamps "
         "at the floor."},

        {"min_step_grow_60_miss", "mainnet",
         1'167'834, 16'000'000, 16'000'000, 60,
         {{0, 60}},
         16'000'000, 16'000'000, 3'200'000, false,
         "tau=60 twin of the miss: normalized input 15*1,167,834 = "
         "17,517,510, bytesToAdd 1,517,510, offset 1,138,132, num 379,378 "
         "< 379,380 -> step 0."},

        {"min_step_grow_60_hit", "mainnet",
         1'167'835, 16'000'000, 16'000'000, 60,
         {{0, 60}},
         16'000'001, 16'000'000, 3'200'000, false,
         "Same minimum deviation at tau=60 (1,167,835 - 1,066,666.67 = "
         "101,168.33 B; the 600-tick twin is 101,166.33 B, the 2-byte "
         "spread being the input-quantization grid at x1.5 vs x15). Input "
         "normalization (x600/tau) and rate scaling (xtau/600) cancel, so "
         "the step is tau-invariant in internal units. Note the output "
         "limit at tau=60 does not move (floor(32,000,001/10) = 3,200,000) "
         "even though epsilon did."},

        {"min_step_shrink_600_miss", "mainnet",
         10'641'516, 16'000'210, 16'001'679, 600,
         {{0, 600}},
         16'000'210, 16'001'258, 32'001'468, true,
         "Shrink from an elevated state -- the state landed by one_full_600 "
         "-- because shrink-from-floor is untestable: the max(eps - step, "
         "epsilon0) floor clamps epsilon from below, so the shrink boundary "
         "is only observable above the floor. amplified 15,962,274 (exact), "
         "bytesToRemove 37,936 < gammaReciprocal -> step truncates to 0, "
         "epsilon unchanged; beta still decays (421) to 16,001,258."},

        {"min_step_shrink_600_hit", "mainnet",
         10'641'515, 16'000'210, 16'001'679, 600,
         {{0, 600}},
         16'000'209, 16'001'258, 32'001'467, true,
         "One byte smaller and the truncation boundary is crossed: "
         "amplified floor(15,962,272.5) = 15,962,272, bytesToRemove exactly "
         "37,938 = gammaReciprocal -> step 1. This is the LARGEST "
         "shrink-moving block size from this state (10,641,514 also moves, "
         "removal 37,939; 10,641,516 does not) -- the muldiv floor of "
         "1.5*odd is what pins the boundary at an odd x. Deviation below "
         "the elevated neutral point (16,000,210/1.5 = 10,666,806.67) is "
         "25,292 B, pinning the CHIP's shrink-direction closed form."},

        {"r_min_exact", "mainnet",
         0, 18'969'000, 18'969'000, 600,
         {{0, 600}},
         18'968'500, 18'968'500, 37'937'000, true,
         "r(x=0) = -gamma, exactly. epsilon = 37938*500, so the shrink step "
         "is floor(epsilon/gammaReciprocal) = 500 and the rate is exactly "
         "500/18,969,000 = 1/37,938. The state must sit above the floor to "
         "be observable: from the floor state the max(eps-step, epsilon0) "
         "clamp hides the step entirely."},

        {"r_max_exact_u1", "mainnet",
         32'019'672, 16'009'836, 16'009'836, 600,
         {{0, 600}},
         16'010'047, 16'011'524, 32'021'571, true,
         "r(x=eps+beta) = gamma*(zeta-1), exactly. epsilon = 75876*211, so "
         "num = (zeta-1)*epsilon = 8,004,918 and step = "
         "floor(8,004,918/37,938) = 211; rate = 211/16,009,836 = "
         "1/75,876. BytesToAdd == bytesMax (x is the limit), so the "
         "buffer-dependent offset cancels in integers."},

        {"r_max_invariance_u3", "mainnet",
         64'039'344, 16'009'836, 48'029'508, 600,
         {{0, 600}},
         16'010'047, 48'030'352, 64'040'399, true,
         "The figure's headline: r_max is independent of the buffer state. "
         "Same epsilon as r_max_exact_u1, beta = 3*epsilon (u=3): num is "
         "still exactly 8,004,918 and the epsilon step is still 211. Only "
         "beta moves (decay 1,266 vs 422), because the cancellation above "
         "holds for every u. A consumer MUST expect the same epsilon step "
         "as r_max_exact_u1."},

        {"defense_50pct_exact", "mainnet",
         5'336'612, 16'009'836, 16'009'836, 600,
         {{0, 600}},
         16'009'625, 16'009'414, 32'019'039, true,
         "The 50% defense level x = epsilon*(2-zeta)/zeta = epsilon/3 at "
         "zeta=1.5. bytesToRemove = epsilon - floor(zeta*x) = "
         "8,004,918 = epsilon/2, so step = 211 and rate = 211/16,009,836 = "
         "gamma/2 = -gamma*(zeta-1): the downward correction at the 50% "
         "size equals the maximum upward rate, exactly. Note the step (211) "
         "equals r_max_exact_u1's -- a zeta=1.5 coincidence, since "
         "(zeta-1) = 1-zeta/3 = 1/2."},

        {"mainnet_saturation_fixed", "mainnet",
         12'297'829'382'473'034'368u,
         2'837'960'626'724'546'304u, 9'459'868'755'748'488'064u, 600,
         {{12'297'829'382'473'034'368u, 600}},
         2'837'960'626'724'546'304u, 9'459'868'755'748'488'064u,
         12'297'829'382'473'034'368u, true,
         "The (epsilonMax, betaMax) fixed point under full uncapped blocks. "
         "This is the overflow-boundary test -- the only place the maxSafe "
         "apparatus is exercised -- and it pins that both std::min clips "
         "hold, keeping epsilon+beta == maxSafe == "
         "12,297,829,382,473,034,368 so muldiv(zeta_xB7, sum, B7) cannot "
         "exceed uint64. A block of size maxSafe clamps to its own "
         "scaledLimit, so bytesToAdd == bytesMax and the buffer offset "
         "cancels; the pre-clip step is positive on both epsilon and beta, "
         "so both clips fire. Reference note (not a pin): from the floor "
         "the dynamics reach this state in ~1,965,530 blocks at tau=600 "
         "(~19,671,284 at tau=60, i.e. exactly 10x -- the per-unit-time "
         "invariance), ratio settling to betaMax/epsilonMax = delta/3 = "
         "3.33."},

        {"mainnet_maxima_realblock", "mainnet",
         2'000'000'000,
         2'837'960'626'724'546'304u, 9'459'868'755'748'488'064u, 600,
         {{2'000'000'000, 600}},
         2'837'885'821'499'607'601u, 9'459'619'404'998'428'797u,
         12'297'505'226'498'036'398u, true,
         "The contrasting regime: the same maxima state, but a REAL "
         "(2 GB-capped) block. amplified = 1.5*2GB = 3,000,000,000 << "
         "epsilonMax, so the shrink branch runs: epsilon -= "
         "floor((epsilonMax - 3e9)/37938) = 74,805,224,938,703 and beta -= "
         "floor(betaMax/37938) = 249,350,750,059,267. NOTE beta loses only "
         "the decay -- the gear term (eps_n - eps_{n-1})*delta exists only "
         "in the grow branch -- which is precisely the CHIP's 'beyond "
         "saturation a full block only drains the elastic buffer'. With the "
         "cap removed (previous vector) the same state stays pinned "
         "instead, because 1.5*maxSafe > epsilonMax puts it back in the "
         "grow branch. These are genuinely different regimes; pinning both "
         "documents the difference."},

        {"mainnet_maxima_tau60_pinned", "mainnet",
         1'229'782'938'247'303'436u,
         2'837'960'626'724'546'304u, 9'459'868'755'748'488'064u, 60,
         {{1'229'782'938'247'303'436u, 60}},
         2'837'960'626'724'546'304u, 9'459'868'755'748'488'064u,
         1'229'782'938'247'303'436u, false,
         "tau-invariance of the fixed point: from (epsilonMax, betaMax) at "
         "tau=60 with a full block stored (blockSize = floor(maxSafe/10) = "
         "1,229,782,938,247,303,436), one full uncapped block leaves both "
         "clips holding. The full block grows because input normalization "
         "(x600/tau) maps it back to ~maxSafe, so amplified = 1.5*maxSafe > "
         "epsilonMax, and gear > decay keeps beta clipped at betaMax. Pins "
         "the tau-invariance of the clamp without the ~19.67M-step drive "
         "(which the reference note above records). No legacy differential: "
         "the contract requires every step at tau=600, and abla_legacy has "
         "no interval concept to compare against."},

        {"chipnet_full_600", "chipnet",
         2'000'000, 1'000'000, 1'000'000, 600,
         {{0, 600}},
         1'000'013, 1'000'104, 2'000'117, true,
         "One full 2 MB block at tau=600 from chipnet's floor "
         "(epsilon0=beta0=1M). amplified 3,000,000, bytesToAdd 2,000,000, "
         "bytesMax 2,000,000, offset 1,500,000 -- all exact; step = "
         "floor(500,000/37,938) = 13 (13.18), decay = floor(1,000,000/"
         "37,938) = 26 (26.35), beta add 130. Next limit 2,000,117 at "
         "tau=600, 200,011 at tau=60."},

        {"chipnet_full_60", "chipnet",
         200'000, 1'000'000, 1'000'000, 60,
         {{0, 60}},
         1'000'001, 1'000'008, 200'000, false,
         "One full 200 KB block at tau=60: input normalization (x600/tau) "
         "un-does the interval, so amplified/bytesToAdd/offset are "
         "identical to chipnet_full_600; only the rates scale (step "
         "floor(500,000/379,380) = 1, decay floor(1,000,000/379,380) = 2, "
         "beta add 10). Internal state grows by 9 units (eps+1, beta+8) "
         "yet the output limit does not move a single byte "
         "(floor(2,000,009/10) = 200,000) -- the sub-step invisibility the "
         "CHIP's INTERNAL_SCALING_FACTOR discussion warns about, pinned at "
         "the exact scale where it applies."},

        {"chipnet_ten_full_60", "chipnet",
         200'000, 1'000'000, 1'000'000, 60,
         {{200'000, 60}, {200'000, 60}, {200'001, 60}, {200'002, 60},
          {200'003, 60}, {200'004, 60}, {200'005, 60}, {200'006, 60},
          {200'007, 60}, {200'008, 60}},
         1'000'010, 1'000'080, 200'009, false,
         "Ten full 60-tick blocks; sizes are the enumerated successive "
         "limits (each is floor((eps+beta)/10) after the previous "
         "transition; the first two coincide at 200,000), so a wrong "
         "intermediate limit fails loudly. Every transition: step 1, decay "
         "2, beta add 10 -> +1 eps, +8 beta. After ten FULL blocks the "
         "limit has grown 200,000 -> 200,009: ~1 byte per full block, "
         "~1.4 KB/day at sustained 100% fullness. Post-activation chipnet "
         "is effectively frozen at its 200 KB floor -- intended behavior "
         "per the CHIP's Chain-Level Floors, and the reason the full-block "
         "propagation stress test requires an ABLA config bump rather than "
         "patience."},

        {"testnet4_full_noop", "testnet4",
         200'000, 1'000'000, 1'000'000, 60,
         {{0, 60}},
         1'000'000, 1'000'000, 200'000, false,
         "Same MakeDefault(2M) as chipnet, one bool apart: the pre-clip "
         "computation is identical to chipnet_full_60 -- (1,000,001, "
         "1,000,008) -- and the two configs diverge only at the final clip "
         "to the maxima (epsilonMax=epsilon0, betaMax=beta0). The minimal "
         "differential for what fixedSize does under ticks; pins the clip "
         "path specifically, which is the load-bearing part on fixed-size "
         "networks."},

        {"testnet3_full_noop", "testnet3",
         3'200'000, 16'000'000, 16'000'000, 60,
         {{0, 60}},
         16'000'000, 16'000'000, 3'200'000, false,
         "The 32 MB fixed network's twin: pre-clip (16,000,021, "
         "16,000,168) (step 21, decay 42, beta add 210 at tau=60), clipped "
         "to (16M, 16M); the limit is a constant 3.2 MB at 60 ticks."},

        {"scalenet_full_600", "scalenet",
         256'000'000, 128'000'000, 128'000'000, 600,
         {{0, 600}},
         128'001'686, 128'013'487, 256'015'173, true,
         "One full 256 MB block at tau=600: amplified 384M, bytesToAdd "
         "256M, bytesMax 256M, offset 192M (all exact); step = "
         "floor(64M/37,938) = 1,686 (1,687.06), decay = floor(128M/37,938) "
         "= 3,373 (3,373.13), beta add 16,860."},

        {"mainnet_s1000_full_600", "mainnet_s1000",
         32'000'000, 16'000'000'000, 16'000'000'000, 600,
         {{0, 60}},
         16'000'210'870, 16'001'686'960, 3'200'189, false,
         "The one_full_600 scenario at INTERNAL_SCALING_FACTOR=1000: step "
         "= floor(8e9/37,938) = 210,870, decay = floor(16e9/37,938) = "
         "421,740, beta add 2,108,700. The final state's limit at tau=60 "
         "is 3,200,189 versus factor 1's 3,200,188 for the same physical "
         "scenario: the +1 byte is the deliberate cross-factor "
         "non-agreement (the CHIP declares results are not required to "
         "agree across factors), pinned here so a future precision change "
         "has a regression guard already in place. Normative for the "
         "scaling behaviour, not for this proposal's configuration."},
    };
}

// ============================================================
// Lookahead vectors (both entry points)
//
// `expected`    -- the closed-form bound; an equality pin.
// `legacyExact` -- the pre-CHIP exact drive; a >= check.
// ============================================================

enum class LookKind { Constant, Download };

struct LookVec {
    const char *name;
    const char *configName;
    LookKind kind;
    uint64_t initBlockSize, initEps, initBeta, initTau;
    uint64_t count;      // Constant: number of full blocks
    uint64_t tickWindow; // Download: tick span
    bool disableCap;
    uint64_t expected;    // bound pin (==)
    uint64_t legacyExact; // exact-drive pin (>=)
    const char *note;
};

std::vector<LookVec> makeLookaheadVectors() {
    constexpr uint64_t EPSMAX = 2'837'960'626'724'546'304u;
    constexpr uint64_t BETAMAX = 9'459'868'755'748'488'064u;
    constexpr uint64_t MAXSAFE = 12'297'829'382'473'034'368u;
    // ceil(45,526,200 / 600) = 75,877 base blocks, so k = 75,876 = D / G:
    // the first window at which the closed form returns the saturation cap.
    constexpr uint64_t GUARD_WINDOW = 45'526'200u;

    return {
        // ---- constant-count form ----
        {"lookahead_const_1", "mainnet", LookKind::Constant,
         32'000'000, 16'000'000, 16'000'000, 600,
         1, 0, true, 32'001'889, 32'001'889,
         "count = 1 means k = 0, and the closed form's first step is exact: "
         "the transition responds to the tip's stored full block -- "
         "one_full_600's arithmetic -- so the bound and the pre-change drive "
         "coincide at 32,001,889. This row pins that k = 0 degenerates to "
         "the exact value: kG = 0, so no increment is added and the sum is "
         "returned unchanged."},

        {"lookahead_const_2", "mainnet", LookKind::Constant,
         32'000'000, 16'000'000, 16'000'000, 600,
         2, 0, true, 32'004'208, 32'003'778,
         "count = 2 means one geometric step (k = 1). The exact first step "
         "leaves s_1 = 16,000,210 + 16,001,679 = 32,001,889, and the sum bound "
         "adds floor(11 * 16,000,210 * 38,400 / (2,913,638,400 - 38,400)) = "
         "floor(6,758,488,704,000 / 2,913,600,000) = 2,319, giving 32,004,208 "
         "against the drive's 32,003,778. The drive's one step grows the sum by "
         "1,889 (epsilon +210, beta +1,679), so the 430 of slack is the dropped "
         "421 decay plus 9 of flooring -- bounding the sum rather than the "
         "components is what makes the dropped decay the whole error term."},

        {"lookahead_const_10_60", "mainnet", LookKind::Constant,
         3'200'000, 16'000'000, 16'000'000, 60,
         10, 0, true, 3'200'227, 3'200'189,
         "The same form at tau = 60, which is why G must scale with the driven "
         "interval: G = 60*(192-128) = 3,840, not 38,400, so D/G is 758,760 "
         "rather than 75,876. The exact first step leaves s_1 = 32,000,189 and "
         "k = 9, so the bound adds floor(11 * 16,000,021 * 34,560 / "
         "(2,913,638,400 - 34,560)) = 2,087, giving 32,002,276 and, read back at "
         "the stored tau = 60, floor(32,002,276 / 10) = 3,200,227 against the "
         "drive's 3,200,189. The 38 of slack is 9 dropped decays of 42 plus 8 "
         "of flooring, already divided by 10."},

        // ---- tick-window download form ----
        {"lookahead_download_600_full600", "mainnet", LookKind::Download,
         32'000'000, 16'000'000, 16'000'000, 600,
         0, 600, true, 32'001'889, 32'001'889,
         "ceil(600/600) = 1 base-interval step. At tau=600 the interval "
         "override is a no-op, so this equals lookahead_const_1 exactly, "
         "and the first step is again exact (k = 0)."},

        {"lookahead_download_1200_full600", "mainnet", LookKind::Download,
         32'000'000, 16'000'000, 16'000'000, 600,
         0, 1200, true, 32'004'208, 32'003'778,
         "ceil(1200/600) = 2 base-interval steps; equals lookahead_const_2. The "
         "count is in 600-tick units regardless of the chain's own cadence."},

        {"lookahead_download_7200_full600", "mainnet", LookKind::Download,
         32'000'000, 16'000'000, 16'000'000, 600,
         0, 7200, true, 32'027'408, 32'022'662,
         "ceil(7200/600) = 12 base-interval steps (a nominal 2-hour window), so "
         "k = 11 and kG = 422,400. The exact first step leaves s_1 = 32,001,889, "
         "and the sum bound adds floor(11 * 16,000,210 * 422,400 / 2,913,216,000) "
         "= 25,519, giving 32,027,408 against the 12-step drive's 32,022,662. "
         "The 4,746 of slack is eleven dropped decays (11 * 421 = 4,631) plus 115 "
         "of flooring: 0.015%."},

        {"lookahead_download_600_floor600", "mainnet", LookKind::Download,
         0, 16'000'000, 16'000'000, 600,
         0, 600, true, 32'000'000, 32'000'000,
         "One base-interval step from an empty 600-tick floor tip: the tip "
         "contributes no growth (amplified 0, shrink branch, clamped at the "
         "floor), so the first step is a no-op and k = 0 leaves "
         "(16M, 16M); the base-unit limit is 32,000,000."},

        {"lookahead_download_600_full60", "mainnet", LookKind::Download,
         3'200'000, 16'000'000, 16'000'000, 60,
         0, 600, true, 32'000'189, 32'000'189,
         "One base block of window from a full 60-tick tip: the window holds "
         "ceil(600/600) = 1 base block, so only the exact first transition "
         "runs. It uses the tip's real size (3.2 MB) and real interval (60), "
         "where the tip is a full 60-tick block, so the state grows (step "
         "21, decay 42, gear 210) to (16,000,021, 16,000,168). Read back at "
         "the 600-tick base interval that is 32,000,189, about 10x the "
         "in-force 60-tick limit: the bound fails open."},

        {"lookahead_download_1200_full60", "mainnet", LookKind::Download,
         3'200'000, 16'000'000, 16'000'000, 60,
         0, 1200, true, 32'002'508, 32'002'078,
         "Two base blocks of window from the same full 60-tick tip: the exact "
         "first transition lands (16,000,021, 16,000,168) at the base interval, "
         "so s_1 = 32,000,189, and the one remaining block is driven at the base "
         "interval, hence G = 38,400 for that step. The bound adds "
         "floor(11 * 16,000,021 * 38,400 / 2,913,600,000) = 2,319, giving "
         "32,002,508 against the drive's 32,002,078; the +430 is one dropped "
         "decay plus flooring."},

        // ---- saturation: both branches of the closed form ----
        {"lookahead_download_max_window_saturated", "mainnet",
         LookKind::Download, MAXSAFE, EPSMAX, BETAMAX, 600,
         0, abla_ticks::MAX_DOWNLOAD_TICK_WINDOW, true, MAXSAFE, MAXSAFE,
         "The largest recommended download window (one day of ticks) from the "
         "(epsilonMax, betaMax) fixed point. 144 base blocks are still far "
         "short of k = 75,876, so this row pins the OTHER saturation path: "
         "eps is clipped to epsilonMax by the min(), beta stays at betaMax, "
         "and the result is maxSafe with the cap off. Both the bound and the "
         "pre-change drive return 12,297,829,382,473,034,368, because the "
         "drive stops as soon as the control function is saturated."},

        {"lookahead_download_guard_saturated", "mainnet", LookKind::Download,
         MAXSAFE, EPSMAX, BETAMAX, 600,
         0, GUARD_WINDOW, true, MAXSAFE, MAXSAFE,
         "ceil(45,526,200 / 600) = 75,877 base blocks, so k = 75,876 = "
         "D / G exactly: the first window at which the geometric series "
         "leaves its radius and the bound must return the saturation cap "
         "rather than divide by D - k*G = 0. Both the bound and the drive "
         "return maxSafe. This is the only vector that exercises the k >= D/G "
         "guard; the property block additionally checks k = D/G - 1 and "
         "D/G + 1 against the in-repo exact drive."},
    };
}

// ============================================================
// Validation vectors (config and state accept/reject)
// ============================================================

struct CfgValVec {
    const char *name;
    // Mutations applied to Config::MakeDefault(32M, dynamic) before
    // IsValid. nullopt = leave as MakeDefault set it.
    std::optional<uint64_t> scalingFactor;
    std::optional<uint64_t> epsilon0;
    std::optional<uint64_t> beta0;
    std::optional<uint64_t> epsilonMax;
    std::optional<uint64_t> betaMax;
    bool fixedSize = false; // build fixed-size instead of dynamic
    bool accept;
    const char *note;
};

std::vector<CfgValVec> makeCfgValVectors() {
    return {
        {"cfg_default_accept", std::nullopt, std::nullopt, std::nullopt,
         std::nullopt, std::nullopt, false, true,
         "the shipped mainnet configuration"},
        {"cfg_fixed_accept", std::nullopt, std::nullopt, std::nullopt,
         std::nullopt, std::nullopt, true, true,
         "fixed-size configurations are valid (testnet3/4)"},
        {"cfg_scaling_zero", 0u, std::nullopt, std::nullopt, std::nullopt,
         std::nullopt, false, false,
         "INTERNAL_SCALING_FACTOR == 0 is rejected: the limit computation "
         "divides by 600 * s"},
        {"cfg_scaling_overflow",
         std::numeric_limits<uint64_t>::max() / BASE_BLOCK_INTERVAL_TIME + 1,
         std::nullopt, std::nullopt, std::nullopt, std::nullopt, false,
         false, "600 * scalingFactor would overflow uint64"},
        {"cfg_epsilon0_zero", std::nullopt, 0u, std::nullopt, std::nullopt,
         std::nullopt, false, false,
         "epsilon0 = 0 fails the gamma/zeta floor: 0 < muldiv(37938, 128, "
         "64) = 75,876, so the control size could never adjust by even 1"},
        {"cfg_epsilon0_absurd", std::nullopt,
         std::numeric_limits<uint64_t>::max(), std::nullopt, std::nullopt,
         std::nullopt, false, false, "epsilon0 above epsilonMax"},
        {"cfg_beta0_absurd", std::nullopt, std::nullopt,
         std::numeric_limits<uint64_t>::max(), std::nullopt, std::nullopt,
         false, false, "beta0 above betaMax"},
        {"cfg_maxima_sum_overflow", std::nullopt, std::nullopt, std::nullopt,
         uint64_t(1) << 63, uint64_t(1) << 63, false, false,
         "epsilonMax + betaMax == 2^64 triggers the IsValid sum-overflow "
         "guard. Unreachable via SetMax (which caps the sum at maxSafe), so "
         "it is set by hand; this is the only guard between a hand-built "
         "config and a muldiv overflow"},
    };
}

struct StateValVec {
    const char *name;
    uint64_t blockSize, eps, beta, tau;
    bool defaultCtor = false; // pin the default-constructed State instead
    bool accept;
    const char *note;
};

std::vector<StateValVec> makeStateValVectors() {
    return {
        {"state_floor_accept", 0, 16'000'000, 16'000'000, 600, false, true,
         "State(config, 0): the pre-activation state"},
        {"state_elevated_accept", 32'000'000, 16'000'210, 16'001'679, 600,
         false, true, "the state landed by one_full_600"},
        {"state_at_maxima_accept", 0, 2'837'960'626'724'546'304u,
         9'459'868'755'748'488'064u, 600, false, true,
         "epsilon == epsilonMax and beta == betaMax exactly is valid (both "
         "range checks are <=)"},
        {"state_eps_max_plus1_reject", 0, 2'837'960'626'724'546'305u,
         16'000'000, 600, false, false, "epsilon == epsilonMax + 1"},
        {"state_beta_max_plus1_reject", 0, 16'000'000,
         9'459'868'755'748'488'065u, 600, false, false,
         "beta == betaMax + 1"},
        {"state_default_ctor_reject", 0, 0, 0, 0, true, false,
         "the default-constructed State is NOT a valid consensus state "
         "(control 0 < epsilon0); use State(config, size) or FromTuple"},
        {"state_tau_zero", 0, 16'000'000, 16'000'000, 0, false, false,
         "interval below MIN_BLOCK_INTERVAL_TIME"},
        {"state_tau_over_max", 0, 16'000'000, 16'000'000, 601, false,
         false, "interval above MAX_BLOCK_INTERVAL_TIME"},
        {"state_eps_below_floor", 0, 15'999'999, 16'000'000, 600, false,
         false, "control below epsilon0"},
        {"state_eps_above_max", 0,
         std::numeric_limits<uint64_t>::max(), 16'000'000, 600, false,
         false, "control above epsilonMax"},
        {"state_beta_below_floor", 0, 16'000'000, 15'999'999, 600, false,
         false, "elastic below beta0"},
        {"state_beta_above_max", 0, 16'000'000,
         std::numeric_limits<uint64_t>::max(), 600, false, false,
         "elastic above betaMax"},
    };
}

// ============================================================
// Differential: lockstep vs the verbatim BCHN algorithm
// ============================================================

// Contract: every step's tau is 600 and the config's scaling factor is 1,
// where the tick variant is specified to be bit-for-bit identical to
// abla_legacy. Compares (epsilon, beta) and the cap-disabled limit after
// every step.
bool runDifferential(const Built &b, const StateVec &v, std::string *err) {
    abla_ticks::State ts = abla_ticks::State::FromTuple(
        {v.initBlockSize, v.initEps, v.initBeta, v.initTau});
    abla_legacy::State ls = abla_legacy::State::FromTuple(
        {v.initBlockSize, v.initEps, v.initBeta});
    for (size_t i = 0; i < v.steps.size(); ++i) {
        const Step &s = v.steps[i];
        if (s.tau != BASE_BLOCK_INTERVAL_TIME) {
            *err = "step " + std::to_string(i) +
                   ": non-600 tau in a differential vector";
            return false;
        }
        ts = ts.NextBlockState(b.ticks, s.blockSize, s.tau);
        ls = ls.NextBlockState(b.legacy, s.blockSize);
        if (ts.GetControlBlockSize() != ls.GetControlBlockSize()) {
            *err = "step " + std::to_string(i) + ": epsilon " +
                   u64s(ts.GetControlBlockSize()) + " vs legacy " +
                   u64s(ls.GetControlBlockSize());
            return false;
        }
        if (ts.GetElasticBufferSize() != ls.GetElasticBufferSize()) {
            *err = "step " + std::to_string(i) + ": beta " +
                   u64s(ts.GetElasticBufferSize()) + " vs legacy " +
                   u64s(ls.GetElasticBufferSize());
            return false;
        }
        if (ts.GetBlockSizeLimit(b.ticks, true) !=
            ls.GetBlockSizeLimit(true)) {
            *err = "step " + std::to_string(i) + ": limit " +
                   u64s(ts.GetBlockSizeLimit(b.ticks, true)) +
                   " vs legacy " + u64s(ls.GetBlockSizeLimit(true));
            return false;
        }
    }
    return true;
}

// ============================================================
// Verification
// ============================================================

struct VerifyResult {
    size_t failures = 0;
};

void reportMismatch(VerifyResult &r, const char *name, const char *what,
                    const std::string &expected, const std::string &got) {
    std::fprintf(stderr, "FAIL %s %s: expected=%s got=%s\n", name, what,
                 expected.c_str(), got.c_str());
    ++r.failures;
}

void expectTrue(VerifyResult &r, const char *name, const char *what,
                bool cond) {
    if (!cond) {
        std::fprintf(stderr, "FAIL %s %s\n", name, what);
        ++r.failures;
    }
}

void verifyConfigChecks(const std::vector<ConfigSpec> &specs,
                        VerifyResult &r, bool verbose) {
    if (verbose) std::cout << "config identity checks:\n";
    for (const ConfigCheck &c : makeConfigChecks()) {
        const Built b = buildConfig(findSpec(specs, c.configName));
        bool ok = true;
        if (b.ticks.IsFixedSize() != c.expectFixedSize) {
            reportMismatch(r, c.name, "isFixedSize",
                           c.expectFixedSize ? "true" : "false",
                           b.ticks.IsFixedSize() ? "true" : "false");
            ok = false;
        }
        const abla_ticks::State base(b.ticks, uint64_t{0});
        if (base.GetBlockSizeLimit(b.ticks, false) != c.expectBaseLimit) {
            reportMismatch(r, c.name, "baseLimit", u64s(c.expectBaseLimit),
                           u64s(base.GetBlockSizeLimit(b.ticks, false)));
            ok = false;
        }
        const abla_ticks::State floor60 = abla_ticks::State::FromTuple(
            {uint64_t{0}, b.ticks.epsilon0, b.ticks.beta0, uint64_t{60}});
        const uint64_t lim60 = floor60.GetBlockSizeLimit(b.ticks, false);
        if (lim60 != c.expectFloorLimitTau60) {
            reportMismatch(r, c.name, "floorLimitTau60",
                           u64s(c.expectFloorLimitTau60), u64s(lim60));
            ok = false;
        }
        if (verbose) std::cout << (ok ? "PASS " : "FAIL ") << c.name << "\n";
    }
}

void verifyLimits(const std::vector<ConfigSpec> &specs, VerifyResult &r,
                  bool verbose) {
    if (verbose) std::cout << "limit scaling vectors:\n";
    for (const LimitVec &v : makeLimitVectors()) {
        const Built b = buildConfig(findSpec(specs, v.configName));
        const abla_ticks::State st = abla_ticks::State::FromTuple(
            {uint64_t{0}, v.eps, v.beta, v.tau});
        const uint64_t got = st.GetBlockSizeLimit(b.ticks, v.disableCap);
        if (got != v.expected) {
            reportMismatch(r, v.name, "limit", u64s(v.expected), u64s(got));
        } else if (verbose) {
            std::cout << "PASS " << v.name << "\n";
        }
    }
}

void verifyStates(const std::vector<ConfigSpec> &specs, VerifyResult &r,
                  bool verbose) {
    if (verbose) std::cout << "state transition vectors:\n";
    for (const StateVec &v : makeStateVectors()) {
        const Built b = buildConfig(findSpec(specs, v.configName));
        abla_ticks::State st = abla_ticks::State::FromTuple(
            {v.initBlockSize, v.initEps, v.initBeta, v.initTau});
        bool ok = true;
        for (const Step &s : v.steps) {
            st = st.NextBlockState(b.ticks, s.blockSize, s.tau);
        }
        if (st.GetControlBlockSize() != v.expectEps) {
            reportMismatch(r, v.name, "epsilon", u64s(v.expectEps),
                           u64s(st.GetControlBlockSize()));
            ok = false;
        }
        if (st.GetElasticBufferSize() != v.expectBeta) {
            reportMismatch(r, v.name, "beta", u64s(v.expectBeta),
                           u64s(st.GetElasticBufferSize()));
            ok = false;
        }
        if (v.expectLimit) {
            const uint64_t got = st.GetBlockSizeLimit(b.ticks, true);
            if (got != *v.expectLimit) {
                reportMismatch(r, v.name, "limit", u64s(*v.expectLimit),
                               u64s(got));
                ok = false;
            }
        }
        if (v.differential) {
            std::string err;
            if (!runDifferential(b, v, &err)) {
                reportMismatch(r, v.name, "differential",
                               "lockstep equality", err);
                ok = false;
            }
        }
        if (verbose) std::cout << (ok ? "PASS " : "FAIL ") << v.name << "\n";
    }
}

// The base-interval step count for a tick window: ceil(tickWindow / 600).
uint64_t downloadSteps(uint64_t tickWindow) {
    return (tickWindow + BASE_BLOCK_INTERVAL_TIME - 1) /
           BASE_BLOCK_INTERVAL_TIME;
}

void verifyLookaheads(const std::vector<ConfigSpec> &specs,
                      VerifyResult &r, bool verbose) {
    if (verbose) std::cout << "lookahead bound vectors:\n";
    for (const LookVec &v : makeLookaheadVectors()) {
        const Built b = buildConfig(findSpec(specs, v.configName));
        const abla_ticks::State st = abla_ticks::State::FromTuple(
            {v.initBlockSize, v.initEps, v.initBeta, v.initTau});
        const uint64_t got = (v.kind == LookKind::Constant)
            ? st.CalcLookaheadBlockSizeLimit(b.ticks,
                                             static_cast<size_t>(v.count),
                                             v.disableCap)
            : st.CalcDownloadLookahead(b.ticks, v.tickWindow, v.disableCap);
        bool ok = true;

        // `expected` is the closed form, pinned exactly.
        if (got != v.expected) {
            reportMismatch(r, v.name, "bound", u64s(v.expected), u64s(got));
            ok = false;
        }
        // `legacyExact` is the pre-change drive: a bound may never be below it.
        if (got < v.legacyExact) {
            reportMismatch(r, v.name, "bound >= legacyExact",
                           ">= " + u64s(v.legacyExact), u64s(got));
            ok = false;
        }
        if (verbose) std::cout << (ok ? "PASS " : "FAIL ") << v.name << "\n";
    }
}

// The load-bearing self-test: the closed form must never return less than the
// exact per-block drive, on a grid far wider than the pinned rows. Also pins
// that it is not trivially loose (a constant `maxSafe` would satisfy >=).
void verifyBoundOracle(VerifyResult &r, bool verbose) {
    using abla_ticks::State;

    const std::vector<ConfigSpec> specs = makeConfigSpecs();
    const size_t before = r.failures;

    for (const char *cfgName : {"mainnet", "chipnet"}) {
        const Built b = buildConfig(findSpec(specs, cfgName));
        const abla_ticks::Config &cfg = b.ticks;

        const uint64_t eps0 = cfg.epsilon0;
        const uint64_t beta0 = cfg.beta0;
        const uint64_t epsMax = cfg.epsilonMax;
        const uint64_t betaMax = cfg.betaMax;

        // epsilon grid: floor, small multiples, and the clip boundary.
        std::vector<uint64_t> epss = {eps0, eps0 * 2u, epsMax / 4u,
                                      epsMax / 2u, epsMax - 1u, epsMax};
        // beta grid: floor, both sides of the delta/3 fixed point, the
        // floor-state ratio, and the maxima.
        std::vector<std::pair<uint64_t, uint64_t>> states;
        for (uint64_t e : epss) {
            const uint64_t slot = std::min(betaMax, e / 3u * cfg.delta);
            states.push_back({e, beta0});
            states.push_back({e, std::max(beta0, slot)});
            states.push_back({e, std::min(betaMax,
                                          std::max(beta0, slot + slot / 8u))});
            states.push_back({e, std::min(betaMax, std::max(beta0, e))});
            states.push_back({e, betaMax});
        }

        const uint64_t ks[] = {0, 1, 2, 3, 5, 8, 13, 21, 34, 55,
                               100, 200, 256, 1000, 2048, 4096};

        for (const auto &[eps, beta] : states) {
            for (uint64_t tau : {BASE_BLOCK_INTERVAL_TIME, uint64_t{60}}) {
                // "full tip": the stored size is this state's own limit.
                const uint64_t full = muldivExact(eps + beta, tau,
                                                  BASE_BLOCK_INTERVAL_TIME);
                const State st = State::FromTuple({full, eps, beta, tau});

                uint64_t prevBound = 0;
                for (uint64_t k : ks) {
                    const size_t count = static_cast<size_t>(k) + 1;
                    const uint64_t bound = st.CalcLookaheadBlockSizeLimit(
                        cfg, count, /*disable2GBCap=*/true);
                    const uint64_t exact = lookaheadBlockSizeLimitExact(
                        cfg, st, count, /*disable2GBCap=*/true);

                    if (bound < exact) {
                        std::fprintf(stderr,
                                     "FAIL oracle %s eps=%s beta=%s tau=%s "
                                     "k=%s: bound=%s < exact=%s\n",
                                     cfgName, u64s(eps).c_str(),
                                     u64s(beta).c_str(), u64s(tau).c_str(),
                                     u64s(k).c_str(), u64s(bound).c_str(),
                                     u64s(exact).c_str());
                        ++r.failures;
                    }
                    if (k > 0 && bound < prevBound) {
                        std::fprintf(stderr,
                                     "FAIL oracle %s k=%s: bound not monotone\n",
                                     cfgName, u64s(k).c_str());
                        ++r.failures;
                    }
                    prevBound = bound;

                    // Tightness: over short spans the dropped decay cannot
                    // account for more than 1%. Longer spans are only held to
                    // the >= above, because their slack grows as k * decay.
                    if (k <= 256 && bound > exact + exact / 100u) {
                        std::fprintf(stderr,
                                     "FAIL oracle %s k=%s: bound=%s too loose "
                                     "for exact=%s\n",
                                     cfgName, u64s(k).c_str(),
                                     u64s(bound).c_str(), u64s(exact).c_str());
                        ++r.failures;
                    }
                }

                // Download form: bound >= exact, and identical to the
                // constant form when the state itself is at the base
                // interval (the two entry points then take the same path).
                //
                // Named array, not a braced range: uint64_t is unsigned long
                // on LP64 while a u64 literal is unsigned long long, and a
                // range-for over { ... } must deduce one initializer_list<T>.
                const uint64_t windows[] = {1, 599, 600, 601, 1200, 7200,
                                            abla_ticks::MAX_DOWNLOAD_TICK_WINDOW};
                for (uint64_t window : windows) {
                    bool saturated = false;
                    const uint64_t dq =
                        st.CalcDownloadLookahead(cfg, window, true);
                    const uint64_t dx = downloadLookaheadExact(
                        cfg, st, window, true, &saturated);
                    if (dq < dx) {
                        std::fprintf(stderr,
                                     "FAIL oracle %s eps=%s beta=%s tau=%s "
                                     "window=%s: download %s < exact %s\n",
                                     cfgName, u64s(eps).c_str(),
                                     u64s(beta).c_str(), u64s(tau).c_str(),
                                     u64s(window).c_str(), u64s(dq).c_str(),
                                     u64s(dx).c_str());
                        ++r.failures;
                    }
                    // Tightness only where the drive ran the whole window:
                    // once control reaches epsilonMax the drive early-stops
                    // while the bound keeps compounding, so the gap there is
                    // the early stop rather than the dropped decay. Narrow
                    // today (k <= 11 passes at ~0.16%), but not by design.
                    if (!saturated && window <= 7200 &&
                        dq > dx + dx / 100u) {
                        std::fprintf(stderr,
                                     "FAIL oracle %s window=%s: download %s "
                                     "too loose for exact %s\n",
                                     cfgName, u64s(window).c_str(),
                                     u64s(dq).c_str(), u64s(dx).c_str());
                        ++r.failures;
                    }
                    if (tau == BASE_BLOCK_INTERVAL_TIME) {
                        const uint64_t cq = st.CalcLookaheadBlockSizeLimit(
                            cfg, static_cast<size_t>(downloadSteps(window)),
                            true);
                        if (cq != dq) {
                            std::fprintf(stderr,
                                         "FAIL oracle %s window=%s: const=%s "
                                         "!= download=%s\n",
                                         cfgName, u64s(window).c_str(),
                                         u64s(cq).c_str(), u64s(dq).c_str());
                            ++r.failures;
                        }

                        // The exact drive must still match verbatim BCHN at
                        // tau=600, factor 1 -- the guarantee the `differential`
                        // flag used to carry for the lookahead rows.
                        //
                        // Only comparable while neither drive saturates:
                        // abla_legacy::CalcLookaheadBlockSizeLimit has no early
                        // stop, so once epsilon reaches epsilonMax it keeps
                        // charging delta * step into beta from the UNCLIPPED
                        // control step, while the pre-CHIP download form stops.
                        // The original `differential` flag never saw this
                        // because it was only set on floor-state rows.
                        if (!saturated && cfg.scalingFactor == 1) {
                            const abla_legacy::State ls =
                                abla_legacy::State::FromTuple(
                                    {full, eps, beta});
                            const uint64_t lx = ls.CalcLookaheadBlockSizeLimit(
                                b.legacy,
                                static_cast<size_t>(downloadSteps(window)),
                                /*disable2GBCap=*/true);
                            if (lx != dx) {
                                std::fprintf(stderr,
                                    "FAIL oracle %s window=%s: exact drive=%s "
                                    "!= abla_legacy=%s\n",
                                    cfgName, u64s(window).c_str(),
                                    u64s(dx).c_str(), u64s(lx).c_str());
                                ++r.failures;
                            }
                        }
                    }
                }
            }
        }

        // The guard boundary must not divide by zero, and must return the
        // saturation cap from a saturated state.
        const uint64_t G =
            BASE_BLOCK_INTERVAL_TIME * (cfg.zeta_xB7 - abla_ticks::B7);
        const uint64_t D = BASE_BLOCK_INTERVAL_TIME * abla_ticks::B7 *
                           cfg.gammaReciprocal;
        const uint64_t radius = D / G;
        if (!std::strcmp(cfgName, "mainnet")) {
            expectTrue(r, cfgName, "bound radius == 75876", radius == 75'876);
        }
        for (uint64_t k : {radius - 1, radius, radius + 1}) {
            const State st = State::FromTuple(
                {epsMax + betaMax, epsMax, betaMax, BASE_BLOCK_INTERVAL_TIME});
            const uint64_t bound = st.CalcLookaheadBlockSizeLimit(
                cfg, static_cast<size_t>(k) + 1, /*disable2GBCap=*/true);
            const uint64_t exact = lookaheadBlockSizeLimitExact(
                cfg, st, static_cast<size_t>(k) + 1,
                /*disable2GBCap=*/true);
            expectTrue(r, cfgName, "guard returns >= exact at k near D/G",
                       bound >= exact);
            expectTrue(r, cfgName, "guard returns the saturation cap",
                       bound == epsMax + betaMax);
        }
    }

    if (verbose) {
        std::cout << (r.failures == before ? "PASS " : "FAIL ")
                  << "bound >= exact oracle sweep\n";
    }
}

void verifyValidation(VerifyResult &r, bool verbose) {
    if (verbose) std::cout << "config validation vectors:\n";
    for (const CfgValVec &v : makeCfgValVectors()) {
        abla_ticks::Config cfg =
            abla_ticks::Config::MakeDefault(32'000'000, v.fixedSize);
        if (v.scalingFactor) cfg.scalingFactor = *v.scalingFactor;
        if (v.epsilon0) cfg.epsilon0 = *v.epsilon0;
        if (v.beta0) cfg.beta0 = *v.beta0;
        if (v.epsilonMax) cfg.epsilonMax = *v.epsilonMax;
        if (v.betaMax) cfg.betaMax = *v.betaMax;
        const char *err = nullptr;
        const bool got = cfg.IsValid(&err);
        if (got != v.accept) {
            reportMismatch(r, v.name, "IsValid",
                           v.accept ? "true" : "false",
                           got ? "true" : "false");
        } else if (verbose) {
            std::cout << "PASS " << v.name << "\n";
        }
    }
    if (verbose) std::cout << "state validation vectors:\n";
    const abla_ticks::Config cfg =
        abla_ticks::Config::MakeDefault(32'000'000, false);
    for (const StateValVec &v : makeStateValVectors()) {
        const abla_ticks::State st = v.defaultCtor
            ? abla_ticks::State{}
            : abla_ticks::State::FromTuple(
                  {v.blockSize, v.eps, v.beta, v.tau});
        const char *err = nullptr;
        const bool got = st.IsValid(cfg, &err);
        if (got != v.accept) {
            reportMismatch(r, v.name, "IsValid",
                           v.accept ? "true" : "false",
                           got ? "true" : "false");
        } else if (verbose) {
            std::cout << "PASS " << v.name << "\n";
        }
    }
}

VerifyResult verifyAll(bool verbose) {
    VerifyResult r;
    const auto specs = makeConfigSpecs();
    verifyConfigChecks(specs, r, verbose);
    verifyLimits(specs, r, verbose);
    verifyStates(specs, r, verbose);
    verifyLookaheads(specs, r, verbose);
    verifyBoundOracle(r, verbose);
    verifyValidation(r, verbose);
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

// ============================================================
// JSON generation
// ============================================================

json configJson(const ConfigSpec &spec, const Built &b) {
    return json{
        {"name", spec.name},
        {"defaultBlockSize", u64s(spec.defaultBlockSize)},
        {"fixedSize", spec.fixedSize},
        {"scalingFactor", u64s(b.ticks.scalingFactor)},
        {"epsilon0", u64s(b.ticks.epsilon0)},
        {"beta0", u64s(b.ticks.beta0)},
        {"epsilonMax", u64s(b.ticks.epsilonMax)}, // reference-derived (SetMax)
        {"betaMax", u64s(b.ticks.betaMax)},       // reference-derived (SetMax)
        {"isFixedSize", b.ticks.IsFixedSize()},
        {"note", spec.note},
    };
}

json stateJson(const std::vector<ConfigSpec> &specs, const StateVec &v) {
    const Built b = buildConfig(findSpec(specs, v.configName));
    abla_ticks::State st = abla_ticks::State::FromTuple(
        {v.initBlockSize, v.initEps, v.initBeta, v.initTau});
    json steps = json::array();
    for (const Step &s : v.steps) {
        st = st.NextBlockState(b.ticks, s.blockSize, s.tau);
        steps.push_back(json{
            {"blockSize", u64s(s.blockSize)},
            {"tau", u64s(s.tau)},
            // after-state: reference-computed convenience, not a pin
            {"after", {
                {"epsilon", u64s(st.GetControlBlockSize())},
                {"beta", u64s(st.GetElasticBufferSize())},
                {"blocksizeLimit", u64s(st.GetBlockSizeLimit(b.ticks, true))},
            }},
        });
    }
    json expected = {
        {"epsilon", u64s(v.expectEps)},
        {"beta", u64s(v.expectBeta)},
    };
    if (v.expectLimit) expected["blocksizeLimit"] = u64s(*v.expectLimit);
    return json{
        {"name", v.name},
        {"config", v.configName},
        {"initial", {{"blockSize", u64s(v.initBlockSize)},
                     {"epsilon", u64s(v.initEps)},
                     {"beta", u64s(v.initBeta)},
                     {"tau", u64s(v.initTau)}}},
        {"steps", steps},
        {"expected", expected},
        {"differential", v.differential},
        {"note", v.note},
    };
}

json lookJson(const LookVec &v) {
    json args;
    if (v.kind == LookKind::Constant) {
        args = json{{"count", u64s(v.count)}};
    } else {
        args = json{{"tickWindow", u64s(v.tickWindow)}};
    }
    return json{
        {"name", v.name},
        {"config", v.configName},
        {"kind", v.kind == LookKind::Constant ? "constant" : "download"},
        {"initial", {{"blockSize", u64s(v.initBlockSize)},
                     {"epsilon", u64s(v.initEps)},
                     {"beta", u64s(v.initBeta)},
                     {"tau", u64s(v.initTau)}}},
        {"args", args},
        {"disableCap", v.disableCap},
        {"expected", u64s(v.expected)},
        {"legacyExact", u64s(v.legacyExact)},
        {"note", v.note},
    };
}

int runGenerator(const std::string &outPath) {
    const VerifyResult r = verifyAll(/*verbose=*/false);
    if (r.failures != 0) {
        std::cerr << "refusing to emit: " << r.failures
                  << " golden/identity vectors failed\n";
        return 1;
    }

    const auto specs = makeConfigSpecs();
    const Built mainnetB = buildConfig(findSpec(specs, "mainnet"));

    // Lookahead closed-form constants: D is fixed, G scales with the interval.
    const uint64_t lookaheadD = BASE_BLOCK_INTERVAL_TIME * abla_ticks::B7 *
                                mainnetB.ticks.gammaReciprocal;
    const uint64_t lookaheadG600 = BASE_BLOCK_INTERVAL_TIME *
                                   (mainnetB.ticks.zeta_xB7 - abla_ticks::B7);
    const uint64_t lookaheadG60 = 60ull *
                                  (mainnetB.ticks.zeta_xB7 - abla_ticks::B7);

    json out;
    out["description"] =
        "ABLA (ticks variant) identity and edge-case vectors. These "
        "complement the abla_equiv-derived vectors in tests/abla/ (which "
        "pin statistical equivalence against 600s bases over long random "
        "sequences): every expected value here is a hand-derived golden "
        "pin, and the generator refuses to emit unless the reference "
        "reproduces every pin. Semantics: a state's (epsilon, beta) "
        "respond to the state's STORED blockSize and blockIntervalTime "
        "-- the block being responded to; NextBlockState(cfg, x, tau) "
        "stores (x, tau) in the returned state and drives the following "
        "transition, matching consensus where the limit for block N+1 "
        "reflects block N. The block size limit is (epsilon+beta) * tau / "
        "(600 * scalingFactor), a single muldiv truncation. Configs mirror "
        "BCHN chainparams.cpp: mainnet/regtest 32 MB dynamic, testnet3 "
        "32 MB fixed, testnet4 2 MB fixed, chipnet 2 MB dynamic, scalenet "
        "256 MB dynamic, plus mainnet rates at INTERNAL_SCALING_FACTOR = "
        "1000 (normative for the scaling behaviour only; results are NOT "
        "expected to agree across factors -- the s1000 vector documents a "
        "+1 byte output difference vs factor 1). Vectors flagged "
        "differential run the verbatim BCHN algorithm (abla_legacy) in "
        "lockstep at tau=600, factor 1, requiring bit-for-bit equal "
        "(epsilon, beta) and limit at every step -- the in-repo "
        "enforcement of the CHIP's requirement that the 600-tick, "
        "factor-1 case match the existing BCHN implementation; consumers "
        "MAY additionally cross-check those vectors against BCHN's "
        "published abla_test_vectors. The one_full_600/ten_full_60 pair "
        "pins the per-unit-time invariance claim as exact integers: "
        "identical epsilon, beta differing by exactly +1 internal unit "
        "(per-block decay truncation 10x42 vs one 421). The r_min / r_max "
        "/ r_max_invariance / defense_50pct vectors pin the control "
        "function's rate identities (r_min = -gamma, r_max = "
        "gamma*(zeta-1) independent of the buffer state, and the 50% "
        "defense level where the downward rate equals r_max). The "
        "mainnet_cap_* and mainnet_maxima_* vectors pin the 2 GB cap "
        "boundary and the maxima / overflow edge (epsilonMax, betaMax, "
        "sum == maxSafe), where both std::min clips fire; the saturation "
        "vectors pin the tau-invariance of that fixed point and contrast "
        "the grow regime of a full uncapped block with the shrink regime "
        "of a real 2 GB block at the maxima. The min_step vectors pin the "
        "minimum detectable deviations (~101166 B grow, ~25292 B shrink), "
        "tau-invariant in internal units. The chipnet vectors document "
        "that the post-activation 200 KB floor is effectively frozen under "
        "sustained full blocks (~1 byte per full block of growth), which "
        "is intended behavior per the CHIP's Chain-Level Floors. ";

    out["description"] = out["description"].get<std::string>() +
        "The lookahead arrays pin the CLOSED-FORM upper bound, not the "
        "exact drive. Both entry points are O(1): `download` counts "
        "ceil(tickWindow / 600) whole base-interval blocks, drives the "
        "first out of the tip at its own size and interval (the exact "
        "state of the upcoming block), and bounds the rest in closed "
        "form; `constant` bounds the same way at the state's own interval. "
        "With G = tau*(zeta - B7), D = 600*B7*gammaReciprocal and k the "
        "blocks beyond the first, a full block leaves a residual of "
        "(zeta-1)*eps, so eps_0*(1+G/D)^k, and AM-GM over k copies of "
        "(1+G/D) and one of (1-kG/D) gives eps_k <= eps_0 * D/(D - k*G); "
        "each block also adds at most delta times that increment to beta, so "
        "s = epsilon + beta satisfies s_k <= s_1 + (1 + delta) * epsilon_1 * "
        "k * G / (D - k * G); bounding the SUM rather than the two components "
        "is what keeps the form valid once epsilon is pinned at epsilonMax, "
        "where the gear term keeps charging beta from the unclipped control "
        "step. Past k = D/G (75,876 base blocks at the mainnet rates, 758,760 "
        "at 60 ticks because G scales with the interval) the bound returns "
        "epsilonMax + betaMax. The result "
        "is therefore a bound, not the peak: it is >= the exact drive, and "
        "loose only by the dropped per-block decay (a few hundred bytes "
        "over a 2-hour window). Each row carries `expected` -- the bound, "
        "to be reproduced EXACTLY -- and `legacyExact` -- the pre-change "
        "exact drive, which no implementation may return less than "
        "(compare with >=). An implementation that keeps the exact drive "
        "can therefore verify the closed form against both numbers. "
        "lookahead_download_max_window_saturated (86,400 ticks) pins the "
        "epsilonMax clip path; lookahead_download_guard_saturated pins the "
        "k = D/G guard at exactly 75,877 base blocks. On a shorter-interval "
        "chain the base-unit readback over-estimates the in-force limit by "
        "at least the base/next ratio (about 10x at a 60-tick target), so "
        "the bound fails open -- it can only size a download buffer too "
        "large. ";
    out["description"] = out["description"].get<std::string>() +
        "epsilonMax/betaMax per config and per-step after-states are "
        "reference-computed conveniences, not pins. All integer values are "
        "decimal strings.";
    out["constants"] = {
        {"BASE_BLOCK_INTERVAL_TIME", u64s(BASE_BLOCK_INTERVAL_TIME)},
        {"MIN_BLOCK_INTERVAL_TIME", u64s(MIN_BLOCK_INTERVAL_TIME)},
        {"MAX_BLOCK_INTERVAL_TIME", u64s(MAX_BLOCK_INTERVAL_TIME)},
        {"MAX_BLOCK_SIZE", u64s(abla_ticks::MAX_BLOCK_SIZE)},
        {"B7", u64s(abla_ticks::B7)},
        {"gammaReciprocal", u64s(mainnetB.ticks.gammaReciprocal)},
        {"zeta_xB7", u64s(mainnetB.ticks.zeta_xB7)},
        {"thetaReciprocal", u64s(mainnetB.ticks.thetaReciprocal)},
        {"delta", u64s(mainnetB.ticks.delta)},
        {"mainnet_maxSafe", u64s(mainnetB.ticks.epsilonMax +
                                 mainnetB.ticks.betaMax)},
        {"mainnet_epsilonMax", u64s(mainnetB.ticks.epsilonMax)},
        {"mainnet_betaMax", u64s(mainnetB.ticks.betaMax)},
        {"lookahead_G", u64s(lookaheadG600)},
        {"lookahead_D", u64s(lookaheadD)},
        {"lookahead_radius_600", u64s(lookaheadD / lookaheadG600)},
        {"lookahead_radius_60", u64s(lookaheadD / lookaheadG60)},
    };

    json cfgArr = json::array();
    for (const auto &s : specs) {
        cfgArr.push_back(configJson(s, buildConfig(s)));
    }
    out["configs"] = cfgArr;

    json chkArr = json::array();
    for (const ConfigCheck &c : makeConfigChecks()) {
        chkArr.push_back(json{
            {"name", c.name},
            {"config", c.configName},
            {"expectFixedSize", c.expectFixedSize},
            {"expectBaseLimit", u64s(c.expectBaseLimit)},
            {"expectFloorLimitTau60", u64s(c.expectFloorLimitTau60)},
            {"note", c.note},
        });
    }
    out["configChecks"] = chkArr;

    json limArr = json::array();
    for (const LimitVec &v : makeLimitVectors()) {
        limArr.push_back(json{
            {"name", v.name},
            {"config", v.configName},
            {"epsilon", u64s(v.eps)},
            {"beta", u64s(v.beta)},
            {"tau", u64s(v.tau)},
            {"disableCap", v.disableCap},
            {"expected", u64s(v.expected)},
            {"note", v.note},
        });
    }
    out["limits"] = limArr;

    json stArr = json::array();
    for (const StateVec &v : makeStateVectors()) {
        stArr.push_back(stateJson(specs, v));
    }
    out["states"] = stArr;

    json lookArr = json::array();
    for (const LookVec &v : makeLookaheadVectors()) {
        lookArr.push_back(lookJson(v));
    }
    out["lookaheads"] = lookArr;

    json cfgVal = json::array();
    for (const CfgValVec &v : makeCfgValVectors()) {
        cfgVal.push_back(json{
            {"name", v.name},
            {"scalingFactor", optStr(v.scalingFactor)},
            {"epsilon0", optStr(v.epsilon0)},
            {"beta0", optStr(v.beta0)},
            {"epsilonMax", optStr(v.epsilonMax)},
            {"betaMax", optStr(v.betaMax)},
            {"fixedSize", v.fixedSize},
            {"accept", v.accept},
            {"note", v.note},
        });
    }
    json stVal = json::array();
    for (const StateValVec &v : makeStateValVectors()) {
        stVal.push_back(json{
            {"name", v.name},
            {"defaultCtor", v.defaultCtor},
            {"blockSize", u64s(v.blockSize)},
            {"epsilon", u64s(v.eps)},
            {"beta", u64s(v.beta)},
            {"tau", u64s(v.tau)},
            {"accept", v.accept},
            {"note", v.note},
        });
    }
    out["validation"] = {{"config", cfgVal}, {"state", stVal}};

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

int main(int argc, char **argv) {
    CLI::App app{"ABLA (ticks variant) self-test / vector generator"};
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
