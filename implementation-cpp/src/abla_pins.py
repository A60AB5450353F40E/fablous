#!/usr/bin/env python3
"""
abla_pins.py -- independent pure-Python cross-implementation check for the
ABLA (ticks variant) reference.

Why this file exists
--------------------
This is a second, independent implementation of the ABLA tick arithmetic,
written from the CHIP specification rather than translated from the C++. Its
job in tests/ is to disagree, loudly and with a nonzero exit status, if the
C++ reference or the vectors it generates ever drift:

    # self-check against the embedded pins (fast; no artifacts needed)
    ./abla_ticks_test && python3 abla_pins.py

    # cross-check every vector in the generator's output
    ./abla_ticks_test --generate --out tests/abla_ticks/abla_ticks.json
    python3 abla_pins.py --json tests/abla_ticks/abla_ticks.json

    # exploratory: derived constants and the saturation trajectory
    python3 abla_pins.py --report --tau 600

Exit status is 0 iff every check passed.

Arithmetic
----------
muldiv(x, y, z) computes floor(x*y/z) with Python's exact integers, matching
the C++ uint128 muldiv (whose intermediate never exceeds 2^128 for these
inputs). TicksState.next() mirrors abla_ticks.cpp operation for operation,
including input normalization by the state's stored interval, the
pre-epsilonMax gear term, and the two final clamps. LegacyState mirrors
abla_legacy.cpp (the verbatim BCHN algorithm): same recurrence with no interval
normalization and plain integer division, so it is the tau=600 reference the
tick variant must equal at scaling factor 1.

lookahead() drives `count` full blocks at the state's own interval; the
download form (lookahead_download) is the tick-window entry point: it drives
ceil(tick_window / 600) whole base-interval blocks, driving the first out of
the tip at its own size and interval and the rest full at the 600-tick base
interval, and returns the limit in those base units, over-estimating the
in-force per-block limit on a shorter-interval chain.

"""

import argparse
import json
import sys

U64 = (1 << 64) - 1
B7 = 128
BASE = 600
MIN_TAU = 1
MAX_TAU = 600
MAX_BLOCK_SIZE = 2_000_000_000

# Fixed mainnet rate constants (mirrors Config::MakeDefault).
ZETA_XB7 = 192
GAMMA_RECIPROCAL = 37938
THETA_RECIPROCAL = 37938
DELTA = 10

# Config::IsValid sane ranges.
MIN_ZETA_XB7, MAX_ZETA_XB7 = 129, 256
MIN_GAMMA_RECIPROCAL, MAX_GAMMA_RECIPROCAL = 9484, 151744
MIN_THETA_RECIPROCAL, MAX_THETA_RECIPROCAL = 9484, 151744
MAX_DELTA = 32


def muldiv(x, y, z):
    """floor(x*y/z), matching abla_ticks.cpp's uint128 muldiv."""
    if z == 0:
        raise ZeroDivisionError("muldiv zero divisor")
    return (x * y) // z


def download_steps(tick_window):
    """ceil(tick_window / BASE), the base-interval step count. Integer math;
    equivalent to (tick_window + 599) // 600."""
    return (tick_window + BASE - 1) // BASE


class Config:
    def __init__(self, default_block_size=None, fixed_size=False,
                 scaling_factor=1, epsilon0=None, beta0=None,
                 epsilonMax=None, betaMax=None):
        self.zeta_xB7 = ZETA_XB7
        self.gammaReciprocal = GAMMA_RECIPROCAL
        self.thetaReciprocal = THETA_RECIPROCAL
        self.delta = DELTA
        self.scalingFactor = scaling_factor
        if epsilon0 is None:
            epsilon0 = (default_block_size // 2) * scaling_factor
        if beta0 is None:
            beta0 = (default_block_size // 2) * scaling_factor
        self.epsilon0 = epsilon0
        self.beta0 = beta0
        if epsilonMax is not None or betaMax is not None:
            self.epsilonMax = epsilonMax if epsilonMax is not None else U64 - betaMax
            self.betaMax = betaMax if betaMax is not None else U64 - epsilonMax
        elif fixed_size:
            self.epsilonMax = self.epsilon0
            self.betaMax = self.beta0
        else:
            self.set_max()

    def set_max(self):
        # Config::SetMax: derive epsilonMax/betaMax from the rates.
        max_safe = U64 // self.zeta_xB7 * B7
        r = (self.zeta_xB7 - B7) * self.thetaReciprocal // self.gammaReciprocal
        num = self.delta * r
        den = r + B7
        self.epsilonMax = max_safe // (num + den) * den
        self.betaMax = max_safe - self.epsilonMax

    def is_fixed_size(self):
        return self.epsilon0 == self.epsilonMax and self.beta0 == self.betaMax

    def is_valid(self):
        # Config::IsValid, in the same order.
        if self.scalingFactor == 0:
            return False
        if self.scalingFactor > U64 // BASE:
            return False
        if self.epsilonMax > U64 - self.betaMax:
            return False
        if self.epsilon0 > self.epsilonMax:
            return False
        if self.beta0 > self.betaMax:
            return False
        if not (MIN_ZETA_XB7 <= self.zeta_xB7 <= MAX_ZETA_XB7):
            return False
        if not (MIN_GAMMA_RECIPROCAL <= self.gammaReciprocal <= MAX_GAMMA_RECIPROCAL):
            return False
        if self.delta > MAX_DELTA:
            return False
        if not (MIN_THETA_RECIPROCAL <= self.thetaReciprocal <= MAX_THETA_RECIPROCAL):
            return False
        if self.epsilon0 < muldiv(self.gammaReciprocal, B7, self.zeta_xB7 - B7):
            return False
        return True


class TicksState:
    """State for abla_ticks. Stored (blockSize, tau) are the block this state
    responds to; NextBlockState stores the new block and advances."""
    def __init__(self, cfg, block_size, control, beta, tau=BASE):
        self.cfg = cfg
        self.blockSize = block_size
        self.control = control
        self.beta = beta
        self.tau = tau

    def limit(self, disable_cap=False):
        v = muldiv(self.control + self.beta, self.tau,
                   BASE * self.cfg.scalingFactor)
        return v if disable_cap else min(v, MAX_BLOCK_SIZE)

    def next(self, next_block_size, next_tau):
        cfg = self.cfg
        scaled = self.blockSize * cfg.scalingFactor
        scaled_limit = muldiv(self.control + self.beta, self.tau, BASE)
        clamped = min(scaled, scaled_limit)
        amp = muldiv(cfg.zeta_xB7, muldiv(clamped, BASE, self.tau), B7)

        if amp > self.control:
            add = amp - self.control
            a_lim = muldiv(cfg.zeta_xB7, self.control + self.beta, B7)
            b_max = a_lim - self.control
            off = muldiv(muldiv(cfg.zeta_xB7, self.beta, B7), add, b_max)
            nc = self.control + muldiv(add - off, self.tau,
                                       cfg.gammaReciprocal * BASE)
        else:
            rem = self.control - amp
            nc = self.control - muldiv(rem, self.tau,
                                       cfg.gammaReciprocal * BASE)
            nc = max(nc, cfg.epsilon0)

        dec = muldiv(self.beta, self.tau, cfg.thetaReciprocal * BASE)
        if amp > self.control:
            # Pre-clamp gear term: uses nc before the epsilonMax clip, as in C++.
            nb = self.beta - dec + (nc - self.control) * cfg.delta
        else:
            nb = self.beta - dec
        nb = max(nb, cfg.beta0)

        return TicksState(cfg, next_block_size,
                          min(nc, cfg.epsilonMax), min(nb, cfg.betaMax),
                          next_tau)

    def is_valid(self):
        if not (MIN_TAU <= self.tau <= MAX_TAU):
            return False
        if not (self.cfg.epsilon0 <= self.control <= self.cfg.epsilonMax):
            return False
        if not (self.cfg.beta0 <= self.beta <= self.cfg.betaMax):
            return False
        return True

    def lookahead(self, count, disable_cap=False):
        s = TicksState(self.cfg, self.blockSize, self.control, self.beta,
                       self.tau)
        for _ in range(count):
            tau = s.tau
            mx = s.next(0, tau).limit(disable_cap)
            s = s.next(mx, tau)
        return s.limit(disable_cap)

    def lookahead_download(self, tick_window, disable_cap=False):
        """Tick-window download lookahead: counts ceil(tick_window / 600)
        whole base-interval blocks. The first transition is exact -- next()
        reads this state's real mined size and real interval (self.tau,
        independent of the interval stored in the result), giving the true
        internal state of the upcoming block -- and the result's interval is
        set to BASE so the rest of the drive and the readback are in base
        units. The remaining blocks are driven full at the 600-tick base
        interval."""
        count = download_steps(tick_window)
        first_full = self.next(0, BASE).limit(disable_cap)
        s = self.next(first_full, BASE)
        return s.lookahead(max(count - 1, 0), disable_cap)


class LegacyState:
    """State for abla_legacy (verbatim BCHN). No interval concept; plain
    integer division. Equals TicksState at tau=600 and scaling factor 1."""
    def __init__(self, cfg, block_size, control, beta):
        self.cfg = cfg
        self.blockSize = block_size
        self.control = control
        self.beta = beta

    def limit(self, disable_cap=False):
        v = self.control + self.beta
        return v if disable_cap else min(v, MAX_BLOCK_SIZE)

    def next(self, next_block_size):
        cfg = self.cfg
        clamped = min(self.blockSize, self.control + self.beta)
        amp = muldiv(cfg.zeta_xB7, clamped, B7)
        if amp > self.control:
            add = amp - self.control
            a_lim = muldiv(cfg.zeta_xB7, self.control + self.beta, B7)
            b_max = a_lim - self.control
            off = muldiv(muldiv(cfg.zeta_xB7, self.beta, B7), add, b_max)
            nc = self.control + (add - off) // cfg.gammaReciprocal
        else:
            rem = self.control - amp
            nc = self.control - rem // cfg.gammaReciprocal
            nc = max(nc, cfg.epsilon0)
        dec = self.beta // cfg.thetaReciprocal
        if amp > self.control:
            nb = self.beta - dec + (nc - self.control) * cfg.delta
        else:
            nb = self.beta - dec
        nb = max(nb, cfg.beta0)
        return LegacyState(cfg, next_block_size,
                           min(nc, cfg.epsilonMax), min(nb, cfg.betaMax))

    def lookahead(self, count, disable_cap=False):
        s = LegacyState(self.cfg, self.blockSize, self.control, self.beta)
        for _ in range(count):
            mx = s.next(0).limit(disable_cap)
            s = s.next(mx)
        return s.limit(disable_cap)


# ---------------------------------------------------------------- checker

class Checker:
    def __init__(self):
        self.passed = 0
        self.failed = []

    def eq(self, name, got, exp):
        if got == exp:
            self.passed += 1
        else:
            self.failed.append(name)
            print("FAIL %s: expected=%s got=%s" % (name, exp, got))
        return got == exp

    def ok(self, name, cond):
        return self.eq(name, bool(cond), True)

    def summary(self):
        total = self.passed + len(self.failed)
        if self.failed:
            print("\nFAILURES: %d/%d" % (len(self.failed), total))
            return 1
        print("ALL PASS (%d checks)" % total)
        return 0


# ------------------------------------------------------------- embedded pins
# A curated subset covering every category (mirrors abla_ticks_test.cpp). The
# C++ generator's JSON is verified exhaustively by --json; these exist so the
# script stands alone.

CONFIGS = {
    "mainnet":       dict(default_block_size=32_000_000, fixed_size=False),
    "testnet3":      dict(default_block_size=32_000_000, fixed_size=True),
    "testnet4":      dict(default_block_size=2_000_000, fixed_size=True),
    "chipnet":       dict(default_block_size=2_000_000, fixed_size=False),
    "scalenet":      dict(default_block_size=256_000_000, fixed_size=False),
    "regtest":       dict(default_block_size=32_000_000, fixed_size=False),
    "mainnet_s1000": dict(default_block_size=32_000_000, fixed_size=False,
                          scaling_factor=1000),
}

MAXSAFE = 12_297_829_382_473_034_368
EPSMAX = 2_837_960_626_724_546_304
BETAMAX = 9_459_868_755_748_488_064

# name, config, eps, beta, tau, disable_cap, expected
LIMIT_PINS = [
    ("mainnet_tau_60", "mainnet", 16_000_000, 16_000_000, 60, False,
     3_200_000),
    ("mainnet_tau_100", "mainnet", 16_000_000, 16_000_000, 100, False,
     5_333_333),
    ("mainnet_cap_below", "mainnet", 16_000_000, 1_983_999_999, 600, False,
     1_999_999_999),
    ("mainnet_cap_at", "mainnet", 16_000_000, 1_984_000_000, 600, False,
     2_000_000_000),
    ("mainnet_cap_over", "mainnet", 16_000_000, 1_984_000_001, 600, False,
     2_000_000_000),
    ("mainnet_maxima_cap_off", "mainnet", EPSMAX, BETAMAX, 600, True,
     MAXSAFE),
    ("mainnet_maxima_cap_on", "mainnet", EPSMAX, BETAMAX, 600, False,
     2_000_000_000),
    ("mainnet_maxima_tau60_cap_off", "mainnet", EPSMAX, BETAMAX, 60, True,
     1_229_782_938_247_303_436),
    ("chipnet_tau_60", "chipnet", 1_000_000, 1_000_000, 60, False, 200_000),
    ("testnet4_tau_60", "testnet4", 1_000_000, 1_000_000, 60, False,
     200_000),
    ("scalenet_tau_60", "scalenet", 128_000_000, 128_000_000, 60, False,
     25_600_000),
]

# name, config, init(bs,eps,beta,tau), steps[(bs,tau)], expEps, expBeta,
# expLimit(uncapped, or None), differential
STATE_PINS = [
    ("one_full_600", "mainnet",
     (32_000_000, 16_000_000, 16_000_000, 600), [(32_001_889, 600)],
     16_000_210, 16_001_679, 32_001_889, True),
    ("ten_full_60", "mainnet",
     (3_200_000, 16_000_000, 16_000_000, 60),
     [(3_200_000, 60), (3_200_018, 60), (3_200_037, 60), (3_200_056, 60),
      (3_200_075, 60), (3_200_094, 60), (3_200_113, 60), (3_200_132, 60),
      (3_200_151, 60), (3_200_170, 60)],
     16_000_210, 16_001_680, 3_200_189, False),
    ("activation_boundary", "mainnet",
     (32_000_000, 16_000_000, 16_000_000, 600),
     [(3_200_188, 60), (3_200_207, 60)],
     16_000_231, 16_001_847, 3_200_207, False),
    ("input_clamp_2x", "mainnet",
     (64_000_000, 16_000_000, 16_000_000, 600), [(32_001_889, 600)],
     16_000_210, 16_001_679, 32_001_889, True),
    ("min_step_grow_600_miss", "mainnet",
     (10_767_832, 16_000_000, 16_000_000, 600), [(0, 600)],
     16_000_000, 16_000_000, 32_000_000, True),
    ("min_step_grow_600_hit", "mainnet",
     (10_767_833, 16_000_000, 16_000_000, 600), [(0, 600)],
     16_000_001, 16_000_000, 32_000_001, True),
    ("min_step_grow_60_miss", "mainnet",
     (1_167_834, 16_000_000, 16_000_000, 60), [(0, 60)],
     16_000_000, 16_000_000, 3_200_000, False),
    ("min_step_grow_60_hit", "mainnet",
     (1_167_835, 16_000_000, 16_000_000, 60), [(0, 60)],
     16_000_001, 16_000_000, 3_200_000, False),
    ("min_step_shrink_600_miss", "mainnet",
     (10_641_516, 16_000_210, 16_001_679, 600), [(0, 600)],
     16_000_210, 16_001_258, 32_001_468, True),
    ("min_step_shrink_600_hit", "mainnet",
     (10_641_515, 16_000_210, 16_001_679, 600), [(0, 600)],
     16_000_209, 16_001_258, 32_001_467, True),
    ("r_min_exact", "mainnet",
     (0, 18_969_000, 18_969_000, 600), [(0, 600)],
     18_968_500, 18_968_500, 37_937_000, True),
    ("r_max_exact_u1", "mainnet",
     (32_019_672, 16_009_836, 16_009_836, 600), [(0, 600)],
     16_010_047, 16_011_524, 32_021_571, True),
    ("r_max_invariance_u3", "mainnet",
     (64_039_344, 16_009_836, 48_029_508, 600), [(0, 600)],
     16_010_047, 48_030_352, 64_040_399, True),
    ("defense_50pct_exact", "mainnet",
     (5_336_612, 16_009_836, 16_009_836, 600), [(0, 600)],
     16_009_625, 16_009_414, 32_019_039, True),
    ("chipnet_full_600", "chipnet",
     (2_000_000, 1_000_000, 1_000_000, 600), [(0, 600)],
     1_000_013, 1_000_104, 2_000_117, True),
    ("chipnet_full_60", "chipnet",
     (200_000, 1_000_000, 1_000_000, 60), [(0, 60)],
     1_000_001, 1_000_008, 200_000, False),
    ("testnet4_full_noop", "testnet4",
     (200_000, 1_000_000, 1_000_000, 60), [(0, 60)],
     1_000_000, 1_000_000, 200_000, False),
    ("testnet3_full_noop", "testnet3",
     (3_200_000, 16_000_000, 16_000_000, 60), [(0, 60)],
     16_000_000, 16_000_000, 3_200_000, False),
    ("scalenet_full_600", "scalenet",
     (256_000_000, 128_000_000, 128_000_000, 600), [(0, 600)],
     128_001_686, 128_013_487, 256_015_173, True),
    ("mainnet_s1000_full_600", "mainnet_s1000",
     (32_000_000, 16_000_000_000, 16_000_000_000, 600), [(0, 60)],
     16_000_210_870, 16_001_686_960, 3_200_189, False),
    ("mainnet_saturation_fixed", "mainnet",
     (MAXSAFE, EPSMAX, BETAMAX, 600), [(MAXSAFE, 600)],
     EPSMAX, BETAMAX, MAXSAFE, True),
    ("mainnet_maxima_realblock", "mainnet",
     (2_000_000_000, EPSMAX, BETAMAX, 600), [(2_000_000_000, 600)],
     2_837_885_821_499_607_601, 9_459_619_404_998_428_797,
     12_297_505_226_498_036_398, True),
    ("mainnet_maxima_tau60_pinned", "mainnet",
     (1_229_782_938_247_303_436, EPSMAX, BETAMAX, 60),
     [(1_229_782_938_247_303_436, 60)],
     EPSMAX, BETAMAX, 1_229_782_938_247_303_436, False),
]

# name, config, init, kind, args, disable_cap, expected, differential.
# Constant: args = (count,). Download: args = (tickWindow,).
LOOK_PINS = [
    ("lookahead_const_1", "mainnet", (32_000_000, 16_000_000, 16_000_000, 600),
     "constant", (1,), True, 32_001_889, True),
    ("lookahead_const_2", "mainnet", (32_000_000, 16_000_000, 16_000_000, 600),
     "constant", (2,), True, 32_003_778, True),
    ("lookahead_const_10_60", "mainnet", (3_200_000, 16_000_000, 16_000_000, 60),
     "constant", (10,), True, 3_200_189, False),
    ("lookahead_download_600_full600", "mainnet",
     (32_000_000, 16_000_000, 16_000_000, 600),
     "download", (600,), True, 32_001_889, True),
    ("lookahead_download_1200_full600", "mainnet",
     (32_000_000, 16_000_000, 16_000_000, 600),
     "download", (1200,), True, 32_003_778, True),
    ("lookahead_download_7200_full600", "mainnet",
     (32_000_000, 16_000_000, 16_000_000, 600),
     "download", (7200,), True, 32_022_662, True),
    ("lookahead_download_600_floor600", "mainnet",
     (0, 16_000_000, 16_000_000, 600),
     "download", (600,), True, 32_000_000, True),
    ("lookahead_download_600_full60", "mainnet",
     (3_200_000, 16_000_000, 16_000_000, 60),
     "download", (600,), True, 32_000_189, False),
    ("lookahead_download_1200_full60", "mainnet",
     (3_200_000, 16_000_000, 16_000_000, 60),
     "download", (1200,), True, 32_002_078, False),
]


def verify_embedded(ck):
    configs = {name: Config(**kw) for name, kw in CONFIGS.items()}

    for name, cfg_name, eps, beta, tau, cap_off, exp in LIMIT_PINS:
        st = TicksState(configs[cfg_name], 0, eps, beta, tau)
        ck.eq(name, st.limit(cap_off), exp)

    for (name, cfg_name, init, steps, ee, eb, el, diff) in STATE_PINS:
        cfg = configs[cfg_name]
        st = TicksState(cfg, *init)
        for (bs, tau) in steps:
            st = st.next(bs, tau)
        ck.eq(name + ".eps", st.control, ee)
        ck.eq(name + ".beta", st.beta, eb)
        if el is not None:
            ck.eq(name + ".limit", st.limit(True), el)
        if diff:
            ck.ok(name + ".all_tau_600", all(t == BASE for (_, t) in steps))
            ls = LegacyState(cfg, init[0], init[1], init[2])
            for (bs, _) in steps:
                ls = ls.next(bs)
            ck.eq(name + ".legacy.eps", ls.control, ee)
            ck.eq(name + ".legacy.beta", ls.beta, eb)

    for (name, cfg_name, init, kind, args, cap_off, exp, diff) in LOOK_PINS:
        cfg = configs[cfg_name]
        st = TicksState(cfg, *init)
        if kind == "constant":
            got = st.lookahead(args[0], cap_off)
            legacy_count = args[0]
        else:
            got = st.lookahead_download(args[0], cap_off)
            legacy_count = download_steps(args[0])
        ck.eq(name, got, exp)
        if diff:
            # Lockstep vs the verbatim algorithm (tau=600, factor 1 only).
            # The download form is compared at its equivalent base-interval
            # step count.
            ls = LegacyState(cfg, init[0], init[1], init[2])
            ck.eq(name + ".legacy", ls.lookahead(legacy_count, cap_off), exp)

    # Config identity checks (mirror the chainparams.cpp asserts).
    for name, kw in CONFIGS.items():
        cfg = configs[name]
        ck.ok("config.%s.fixed" % name,
              cfg.is_fixed_size() == kw.get("fixed_size", False))
        base = TicksState(cfg, 0, cfg.epsilon0, cfg.beta0, BASE)
        ck.eq("config.%s.baseLimit" % name, base.limit(False),
              (kw.get("default_block_size") or 0))


def verify_json(path, ck):
    with open(path) as f:
        data = json.load(f)

    c = data["constants"]
    ck.eq("json.gammaReciprocal", int(c["gammaReciprocal"]), GAMMA_RECIPROCAL)
    ck.eq("json.zeta_xB7", int(c["zeta_xB7"]), ZETA_XB7)
    ck.eq("json.thetaReciprocal", int(c["thetaReciprocal"]), THETA_RECIPROCAL)
    ck.eq("json.delta", int(c["delta"]), DELTA)

    def cfg_of(rec):
        return Config(default_block_size=int(rec["defaultBlockSize"]),
                      fixed_size=bool(rec["fixedSize"]),
                      scaling_factor=int(rec["scalingFactor"]),
                      epsilon0=int(rec["epsilon0"]), beta0=int(rec["beta0"]),
                      epsilonMax=int(rec["epsilonMax"]),
                      betaMax=int(rec["betaMax"]))

    configs = {}
    for rec in data["configs"]:
        cfg = cfg_of(rec)
        configs[rec["name"]] = cfg
        ck.ok("json.config.%s.isFixedSize" % rec["name"],
              cfg.is_fixed_size() == bool(rec["isFixedSize"]))

    for rec in data["configChecks"]:
        cfg = configs[rec["config"]]
        ck.ok("json.configCheck.%s.fixed" % rec["name"],
              cfg.is_fixed_size() == bool(rec["expectFixedSize"]))
        ck.eq("json.configCheck.%s.baseLimit" % rec["name"],
              TicksState(cfg, 0, cfg.epsilon0, cfg.beta0, BASE).limit(False),
              int(rec["expectBaseLimit"]))
        ck.eq("json.configCheck.%s.floorTau60" % rec["name"],
              TicksState(cfg, 0, cfg.epsilon0, cfg.beta0, 60).limit(False),
              int(rec["expectFloorLimitTau60"]))

    for rec in data["limits"]:
        cfg = configs[rec["config"]]
        st = TicksState(cfg, 0, int(rec["epsilon"]), int(rec["beta"]),
                        int(rec["tau"]))
        ck.eq("json.limit.%s" % rec["name"],
              st.limit(bool(rec["disableCap"])), int(rec["expected"]))

    for rec in data["states"]:
        cfg = configs[rec["config"]]
        init = rec["initial"]
        iblk, ieps, ibeta, itau = (int(init["blockSize"]),
                                   int(init["epsilon"]),
                                   int(init["beta"]), int(init["tau"]))
        st = TicksState(cfg, iblk, ieps, ibeta, itau)
        for step in rec["steps"]:
            st = st.next(int(step["blockSize"]), int(step["tau"]))
        exp = rec["expected"]
        ck.eq("json.state.%s.epsilon" % rec["name"], st.control,
              int(exp["epsilon"]))
        ck.eq("json.state.%s.beta" % rec["name"], st.beta, int(exp["beta"]))
        if "blocksizeLimit" in exp:
            ck.eq("json.state.%s.limit" % rec["name"], st.limit(True),
                  int(exp["blocksizeLimit"]))
        if rec.get("differential"):
            ls = LegacyState(cfg, iblk, ieps, ibeta)
            differ = True
            for step in rec["steps"]:
                if int(step["tau"]) != BASE:
                    differ = False
                    break
                ls = ls.next(int(step["blockSize"]))
            if differ:
                ck.eq("json.state.%s.differential.eps" % rec["name"],
                      ls.control, int(exp["epsilon"]))
                ck.eq("json.state.%s.differential.beta" % rec["name"],
                      ls.beta, int(exp["beta"]))

    for rec in data["lookaheads"]:
        cfg = configs[rec["config"]]
        init = rec["initial"]
        iblk, ieps, ibeta, itau = (int(init["blockSize"]),
                                   int(init["epsilon"]),
                                   int(init["beta"]), int(init["tau"]))
        st = TicksState(cfg, iblk, ieps, ibeta, itau)
        cap_off = bool(rec["disableCap"])
        if rec["kind"] == "constant":
            count = int(rec["args"]["count"])
            got = st.lookahead(count, cap_off)
            legacy_count = count
        else:
            window = int(rec["args"]["tickWindow"])
            got = st.lookahead_download(window, cap_off)
            legacy_count = download_steps(window)
        ck.eq("json.lookahead.%s" % rec["name"], got, int(rec["expected"]))
        if rec.get("differential"):
            # Lockstep at the equivalent base-interval count (tau=600,
            # factor 1 only).
            ls = LegacyState(cfg, iblk, ieps, ibeta)
            ck.eq("json.lookahead.%s.differential" % rec["name"],
                  ls.lookahead(legacy_count, cap_off), int(rec["expected"]))

    for rec in data["validation"]["config"]:
        cfg = Config(default_block_size=32_000_000,
                     fixed_size=bool(rec["fixedSize"]))
        for key in ("scalingFactor", "epsilon0", "beta0", "epsilonMax",
                    "betaMax"):
            if rec[key] != "default":
                setattr(cfg, key, int(rec[key]))
        ck.ok("json.validation.config.%s" % rec["name"],
              cfg.is_valid() == bool(rec["accept"]))

    scfg = Config(default_block_size=32_000_000, fixed_size=False)
    for rec in data["validation"]["state"]:
        if rec["defaultCtor"]:
            st = TicksState(scfg, 0, 0, 0, BASE)
        else:
            st = TicksState(scfg, int(rec["blockSize"]), int(rec["epsilon"]),
                            int(rec["beta"]), int(rec["tau"]))
        ck.ok("json.validation.state.%s" % rec["name"],
              st.is_valid() == bool(rec["accept"]))


# ------------------------------------------------------------- exploration

def drive(cfg, tau, max_iters=25_000_000, tail_n=6):
    """Mine full uncapped-limit blocks from the floor state until BOTH clips
    engage (control >= epsilonMax and beta >= betaMax) or max_iters."""
    s = TicksState(cfg, 0, cfg.epsilon0, cfg.beta0, tau)
    i = 0
    eps_hit = beta_hit = None
    tail = []
    while i < max_iters and (s.control < cfg.epsilonMax
                             or s.beta < cfg.betaMax):
        x = s.limit(True)
        s = s.next(x, tau)
        i += 1
        if eps_hit is None and s.control >= cfg.epsilonMax:
            eps_hit = i
        if beta_hit is None and s.beta >= cfg.betaMax:
            beta_hit = i
        tail.append((i, s.control, s.beta, s.limit(True)))
        if len(tail) > tail_n:
            tail.pop(0)
    return i, s, eps_hit, beta_hit, tail


def report(taus):
    mn = Config(default_block_size=32_000_000, fixed_size=False)
    max_safe = U64 // ZETA_XB7 * B7

    print("=" * 72)
    print("derived constants (mainnet rates)")
    print("=" * 72)
    print("  maxSafe          = %d" % max_safe)
    print("  epsilonMax       = %d" % mn.epsilonMax)
    print("  betaMax          = %d" % mn.betaMax)
    print("  betaMax/epsMax   = %.10f  (delta/3 = %.10f)"
          % (mn.betaMax / mn.epsilonMax, mn.delta / 3))
    print("  r_max = gamma*(zeta-1) = 1/%d per base interval"
          % (mn.gammaReciprocal * 2))
    print("  max grow step    = ~%d B  (1/(s*gamma*zeta))"
          % round(1 / (1 / mn.gammaReciprocal) / 1.5))
    print("  max shrink step  = ~%d B  (1/(s*gamma))"
          % round(mn.gammaReciprocal))

    print()
    print("=" * 72)
    print("saturation fixed point (cap REMOVED -- full uncapped blocks)")
    print("=" * 72)
    for tau in taus:
        iters, s, eh, bh, tail = drive(mn, tau)
        print("  tau = %d" % tau)
        print("    blocks to epsilonMax : %s" % eh)
        print("    blocks to betaMax    : %s" % bh)
        print("    reached (eps, beta)  : (%d, %d)" % (s.control, s.beta))
        print("    == (epsilonMax,betaMax): %s"
              % (s.control == mn.epsilonMax and s.beta == mn.betaMax))
        print("    last step (eps, beta, limit): %s" % (tail[-1],))

    print()
    print("=" * 72)
    print("contrast: maxima state, but a REAL (2 GB) block -- shrink regime")
    print("=" * 72)
    sm = TicksState(mn, MAX_BLOCK_SIZE, mn.epsilonMax, mn.betaMax, BASE)
    nm = sm.next(0, BASE)
    print("  amplified 1.5*2GB = %d < epsilonMax -> shrink branch"
          % muldiv(ZETA_XB7, MAX_BLOCK_SIZE, B7))
    print("    eps : %d -> %d (delta %d)"
          % (sm.control, nm.control, nm.control - sm.control))
    print("    beta: %d -> %d (delta %d)"
          % (sm.beta, nm.beta, nm.beta - sm.beta))

    print()
    print("=" * 72)
    print("tau-invariance of the fixed point (one full uncapped block)")
    print("=" * 72)
    for tau in (600, 60):
        full = muldiv(mn.epsilonMax + mn.betaMax, tau, BASE)
        # Seed the STORED size: NextBlockState amplifies the stored block, not
        # the argument, so block_size must be the full block (0 -> shrink).
        s = TicksState(mn, full, mn.epsilonMax, mn.betaMax, tau)
        s2 = s.next(full, tau)
        print("  tau=%-3d full=%-21d -> eps=%d beta=%d pinned=%s limit=%d"
              % (tau, full, s2.control, s2.beta,
                 s2.control == mn.epsilonMax and s2.beta == mn.betaMax,
                 s2.limit(True)))


def main():
    ap = argparse.ArgumentParser(
        description="Independent Python cross-check of the ABLA tick maths.")
    ap.add_argument("--json", metavar="PATH",
                    help="also verify every vector in a generated "
                         "abla_ticks.json")
    ap.add_argument("--report", action="store_true",
                    help="print derived constants and exploratory output")
    ap.add_argument("--tau", type=int, action="append",
                    help="tau(s) for the --report saturation drive "
                         "(default 600)")
    args = ap.parse_args()

    ck = Checker()
    verify_embedded(ck)
    if args.json:
        print("verifying %s" % args.json)
        verify_json(args.json, ck)
    rc = ck.summary()

    if args.report:
        print()
        report(args.tau or [600])

    return rc


if __name__ == "__main__":
    sys.exit(main())
