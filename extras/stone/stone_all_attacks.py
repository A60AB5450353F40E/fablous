#!/usr/bin/env python3
"""
Fork-matching and double-spend attack probability comparison.

Ports Stone's fork-matching model from "Attacks Against Auto-finalization
and Fork Parking" with tick-based parking, and models the double-spend race
exactly, comparing BCH as it is today (10-min blocks, 10-block finalization)
against a 1-min block time with wall-clock-scaled parameters (100-block
finalization).

The double spend (doubleSpendRace) is not Stone's recursion. The attacker
mines in secret from the moment of payment and wins once the honest chain has
reached the recipient's wait AND he holds the blocks the parking rule asks at
the honest chain's depth, any time before the payment's block is finalized;
each next block is his with probability q. Stone's limited double spend, used
for the numbers published up to v1.1.0, tests the attacker's own chain length
against the wait instead, which under parking counts wins before anything has
been released. It is kept as --ds-model stone; see
limitedDoubleSpendAttack_iter() for the differences. --ds-tables prints the
success and break-even tables of security.md.

What a run with no options computes
-----------------------------------
The comparison the specification makes, and nothing else:

  today : the count-keyed tiers (mode chip1) on the 600-tick chain,
  CHIP  : the flat ratio P = D/8 below 2400 ticks, P = D from 2400 on
          (mode flatratio8) on the 60-tick chain,

under the `fork` abandonment convention (see below). That is
`--bch-parking chip1 --new-parking flatratio8 --fork-dies-convention fork`.

Choosing the rules
------------------
  --bch-parking MODE   the rule on the 10-min chain (default chip1)
  --new-parking MODE   the rule on the 1-min chain (default flatratio8)
  --parking LIST       a comma-separated list of modes or sets ('chip3',
                       'chip2,chip3', 'all', ...). On its own it pairs every
                       mode with ITSELF on both chains (the same-mode
                       comparison, as before these options existed). Combined
                       with --bch-parking it draws that one rule on the 10-min
                       chain and every listed mode on the 1-min chain, e.g.
                       `--bch-parking chip1 --parking all` is today against
                       every candidate. --parking and --new-parking are
                       mutually exclusive.

Eight parking penalty shapes coexist. Only two of them are in force anywhere:
chip1 is today's rule and flatratio8 is the CHIP's rule. The other six are
earlier candidates that are no longer proposed; they are kept so that
parking.md's account of what was tried stays reproducible.

  chip1      : TODAY'S RULE, the count-keyed tiers (Amaury's staircase): half
               a block at depths 1-2, one block at depth 3, the 2x rule from
               depth 4. Keyed on block count, so on the 600-tick chain the 2x
               rule lands at 2400 ticks. Run unmodified on a 60-tick chain it
               lands at 4 blocks (d = 240): that reading was the earlier
               candidate "CHIP-1" and is a CONTROL there, not a proposal.
  flatratio8 : THE CHIP'S RULE. P/D = 1/8 for every d < 2400, then the 2x
               rule (P = D). The required lead below the cap is
               1 + floor(m/8): a bare +1 block up to m = 7 and +2 from m = 8.
               Maintenance floor 1/(2 + 1/8) = 8/17 = 47.06%.
  wip1       : earlier candidate. The tick-keyed window-halving port: emulated
               depth floor(d/600), penalty D/2 at depth 1 and (D - 600rho)/2 at
               depths 2-3. Linear segments that collide at d = 1200.
  chip2      : earlier candidate (CHIP-2). The banded schedule stretched to
               ticks (matches Stone at 600 ticks): <600 -> 1/2 block,
               600-1799 -> 300/tpb, 1800-2399 -> 600/tpb, >=2400 -> m/2 (2x
               rule).
  halfblock  : earlier candidate. Flat-then-jump: a constant half block of
               penalty for every d < 2400, then the 2x rule. P/D decays as the
               span grows, so it is non-monotone in P/D. Deliberately NOT
               legacy-equivalent at 600 ticks: it replaces the depth-3
               one-block tier with a half block.
  flatratio32: earlier candidate. The same shape as flatratio8 at
               P/D = 1/32. Indistinguishable from halfblock at 600-tick
               granularity in both functions; the two diverge at 60 ticks from
               m = 32, where floor(m/32) first bites. Maintenance floor
               1/(2 + 1/32) = 32/65 = 49.23%.
  chip3      : earlier candidate (CHIP-3). The continuous ramp
               P = D*(clamp(d,600,2400)/2400)^2: r = 1/16 below 600 ticks,
               r = 1 from 2400.
  chip4      : earlier candidate (CHIP-4). The linear ramp with a 1/32 floor:
               P = D * max(32*(min(d,2400) - 1500), 900) / 28800.
               r = 1/32 up to d = 1528, linear to r = 1 at 2400. Overtake side
               legacy-exact at every 600-tick depth (1,1,2,5,6,7,... blocks).
  all        : every mode above.
  chip23     : chip2 + chip3            chip24: chip2 + chip4
  chip34     : chip3 + chip4            chip234: chip2 + chip3 + chip4
  flatratios : flatratio32 + flatratio8 (side-by-side ratio comparison)
  flatratio  : alias for flatratio32, kept so existing repro lines still run

Two conventions for the abandonment test are available via
--fork-dies-convention:

  fork  : the symmetric two-sided reading, and the DEFAULT. The fork's nodes
          evaluate the main chain as a candidate, so the defender is the fork
          and the criterion is m > f + P(f): the penalty is keyed on the
          fork's own span, which is what a node actually computes. This is
          the convention the specification's claims and charts are to be
          based on.
          Under it chip1/wip1/chip2/chip3/chip4 are legacy-equivalent at 600
          ticks in BOTH functions, with no excluded cell, and halfblock,
          flatratio32 and flatratio8 differ only at (m=4, f=3).
  main  : Stone's inherited reading. fork_dies() keys the penalty on the MAIN
          chain's depth even when asking whether the FORK's own nodes give
          up, so the defender's lag is evaluated on the attacker's span.
          This is what every published Stone pin was computed under. It is
          kept only to reproduce those pins.

penalty_blocks() is already defender-keyed (the main defends, the fork
attacks), so it takes no convention and the two readings agree there. The
double-spend series use penalty_blocks() only and are therefore the same
under either convention.

Note on the 2x tier: legacy's cap branch is `2*f < m` in the abandonment test
and `2*m + 1` in the overtake test. Both are ratios rather than additive lags,
and a ratio is self-dual, so the cap branch has the same form under either
convention: the fork abandons when m > 2f. Only the sub-cap tiers differ
between conventions (they are genuine additive lags, and the main-keyed
reading evaluates them on the wrong chain's depth).

Stone's parking figures are main-keyed. Under --fork-dies-convention fork the
model itself changes, so no mode reproduces them: the published PF q=0.50 of
0.48 reads 0.4013 and PF q=2/3 of 0.83 reads 0.8122, while every non-parking
pin and both analytic anchors still pass (they never call fork_dies). Those
rows are therefore printed as INFO under `fork`, with both numbers, and are
not counted as failures -- a convention difference is not a code failure.
So that the default run still proves the port against Stone's publication,
verify_stone() is ALSO run under `main` whenever the selected convention is
`fork`: the published parking pins are scored there, with today's rule (chip1)
always among the modes checked.

At 600-tick granularity, under the 'main' convention, chip1, wip1, chip2 and
chip3 are equivalent once the parking requirement is rounded to whole blocks.
chip4 differs in exactly one cell, (3, 2), and halfblock, flatratio32 and
flatratio8 differ in that same cell -- all three replace the depth-3 one-block
tier with something smaller: halfblock with a half block, flatratio32 with
3/32 of one, flatratio8 with 3/8 of one. At 600-tick granularity the three
sub-block modes are otherwise indistinguishable from each other in both
functions, because below the cap d = 600m < 2400 forces m <= 3 and floor(m/N)
is identically zero there for both N. In the overtake condition, chip4 matches
legacy at every depth while the three sub-block modes differ only at m=3. At
60 ticks the two ratios separate from halfblock at m = N, and hence from each
other at m = 8. All of it is pinned explicitly by verify_parking(), which
always checks every mode under both conventions whatever was selected.

Every attack is a "series" (name/title/tag/x/curves/pairs). Each curve carries
its label, sampled values, a callable and its plot style; `pairs` lists which
10-min curve is compared with which 1-min curve. Plots, CSV, intercept report,
comparison report and headline report all iterate the same list.

Reports (console):
  - Stone pins (verified: analytic anchors + published figures),
  - parking equivalence + exact-arithmetic self-test (hard failures),
  - intercepts per series: x = y, x in --x-targets, y in --y-targets
    (linear interpolation on the sampled grid),
  - 10-min vs 1-min comparison: hash ranges where the two curves are equal,
    where the 1-min chain is safer, and where the 10-min chain is safer, with
    both curves sampled at each range boundary (interpolated on the grid),
  - headline numbers per compared pair, evaluated on the model itself rather
    than interpolated: success at 33%, 50% and 67% hashpower, the hashpower
    needed for 10% and 50% success, the hashpower range over which the 1-min
    curve is strictly below the 10-min curve, and for each double-spend
    embargo pair the hashpower and success level at which the curves cross.
  - double-spend figures: the grey reference is the same race UNBOUNDED, with
    no parking and no finalization (doubleSpendUnbounded, exact), so it lies
    on or above every computed curve. With --ds-model stone it is the
    whitepaper formula instead; see doublespendAttack()'s docstring.
  - double-spend self-test (hard failures): the race against closed forms,
    the unbounded limit, a seeded Monte Carlo and a break-even solved by hand.
CSV is written per series only with --csv.

Note on reading the two attacks together: fork_dies() is two-sided, so a
weaker penalty (smaller r) kills a lagging fork sooner and lowers attacker
success; doubleSpendRace() is one-sided (it prices
penalty_blocks only, never fork_dies), so the same weaker penalty lowers the
overtake cost and RAISES success there. That is the model, not a contradiction
in the rule. For example flatratio8 is safer than flatratio32 in the
double-spend curve and less safe in the fork-matching curve, so the two series
must not be read as ranking the rules against each other.

Generates (unless --no-plots), in --out-dir (default: the current directory):
  fork_attack_plot<suffix>.png
  double_spend_plot_<old>_<new><suffix>.png   for each embargo pair
where <suffix> is --suffix (default: empty; e.g. `--suffix _all`).

Reproducibility: the exact command line is echoed at the top of the run. The
model is deterministic (the only random numbers are a seeded self-test), so a
repeated run writes identical files. A --sweep N... option re-reports the comparison edges at several grid
resolutions (slow at high N) to confirm edge stability.

--continue-on-fail reports verification failures and carries on, so the
series, plots and reports are still produced. The exit status stays nonzero.
The two failure classes differ in weight: a Stone-pin disagreement can be a
convention artifact, while a parking-validation failure means the integer
shortcuts disagree with the exact rationals, and nothing the model prints
afterwards can be trusted.
"""

import argparse
import bisect
import math
import os
import sys
from fractions import Fraction
from functools import lru_cache

import numpy as np
import matplotlib.pyplot as pyplot
import matplotlib.ticker as ticker

sys.setrecursionlimit(10000)

# ============================================================
# Parking penalty (all implementations), exact integer arithmetic
# ============================================================
# d = m * ticks_per_block is the divergence depth of the main chain.
# The penalty magnitude keys on whichever chain is defending; the fork's length
# f enters as the "how far behind" quantity.
#
#   chip1      : height-keyed staircase; bands key on block count (tpb unused
#                by design), so the 2x rule lands at depth 4.
#   wip1       : window-halving; emulated depth floor(d/600); P = m/2 at
#                emulated depth 1, (m - 600/tpb)/2 at depths 2-3.
#   chip2      : legacy banded lag: <600 -> 1/2 block, 600-1799 ->
#                300/tpb, 1800-2399 -> 600/tpb, >=2400 -> D (2x rule).
#   halfblock  : constant 1/2 block of penalty for every d < 2400, then D.
#   flatratioN : P = D/N for every d < 2400, then D. Proportional analogue of
#                halfblock: same flat-then-cap shape, but the penalty scales
#                with the span instead of being fixed. N = 32 and N = 8 are
#                both provided; the sub-cap lead is m//N, so they coincide
#                with halfblock while m < N.
#   chip3      : P = D * r(d),  r(d) = (clamp(d,600,2400)/2400)^2.
#   chip4      : P = D * r(d),  r(d) = max(32*(min(d,2400)-1500), 900)/28800,
#                i.e. r = 1/32 up to d = 1528.125, then linear to r = 1.
#
# All are evaluated in exact integers; the float forms floor(m*(1+r))
# and m - lag are NOT reliable when the argument is integral/near-integral.

_DEN = 5_760_000   # 2400^2
_DEN4 = 28_800     # 32 * 900: chip4's ramp denominator (floor 900/28800 = 1/32)

# The flat-ratio modes, keyed by the N in P/D = 1/N. One table so the two
# cannot drift apart; every arithmetic branch that handles a ratio mode looks
# the multiplier up here rather than restating it.
_FLATRATIO_N = {
    "flatratio32": 32,
    "flatratio8": 8,
}

# The two rules that are in force somewhere: today's rule on the 600-tick
# chain, and the rule the CHIP specifies for the 60-tick chain. They are the
# default comparison; every other mode is an earlier candidate.
STATUS_QUO_MODE = "chip1"
CHIP_MODE = "flatratio8"

# Display metadata for the parking modes. MODE_LABELS names each rule for what
# it is: only flatratio8 is the CHIP's rule, only chip1 is today's.
MODE_LABELS = {
    "chip1": "count-keyed tiers (today's rule)",
    "wip1": "window-halving port (earlier candidate, wip1)",
    "chip2": "tick-scaled tiers (earlier candidate, CHIP-2)",
    "halfblock": "fixed 1/2 block, then 2x (earlier candidate)",
    "flatratio32": "flat ratio 1/32, then 2x (earlier candidate)",
    "flatratio8": "flat ratio 1/8, then 2x (the CHIP's rule)",
    "chip3": "parabola (earlier candidate, CHIP-3)",
    "chip4": "linear ramp, 1/32 floor (earlier candidate, CHIP-4)",
}
# Each mode gets its own linestyle and its own colour. Which of the two is
# used depends on the comparison (see _curve_styles): a same-mode pairing
# colours by chain and separates modes by linestyle; one baseline against
# several 1-min rules colours by rule.
MODE_STYLE = {
    "chip1": (":", 1.8),
    "wip1": ("--", 1.6),
    "chip2": ("-.", 1.6),
    "halfblock": ((0, (4, 1, 1, 1, 1, 1)), 1.6),
    "flatratio32": ((0, (2, 2)), 1.8),
    "flatratio8": ((0, (4, 2)), 1.8),
    "chip3": ("-", 2.0),
    "chip4": ((0, (8, 2)), 2.0),
}
BCH_COLOR = "#2a78d6"      # the 10-min chain
NEW_COLOR = "#e34948"      # the 1-min chain; also the CHIP's rule
NEUTRAL_COLOR = "#555555"  # reference curves (Satoshi, no parking at 1 min)
MODE_COLOR = {
    "chip1": "#6250d6",
    "wip1": "#eda100",
    "chip2": "#1baf7a",
    "halfblock": "#eb6834",
    "flatratio32": "#e87ba4",
    "flatratio8": NEW_COLOR,
    "chip3": "#008300",
    "chip4": "#8c564b",
}


def chain_label(ticks_per_block):
    """'10-min blocks' / '1-min blocks' for a block interval in ticks."""
    return f"{ticks_per_block / 60:g}-min blocks"


def curve_label(mode, ticks_per_block):
    """
    Legend label for a parking rule on a chain. The two rules that are in
    force are named for what they are; everything else carries its
    MODE_LABELS text, which says it is an earlier candidate.
    """
    chain = chain_label(ticks_per_block)
    if mode == STATUS_QUO_MODE and ticks_per_block == 600:
        return f"Today ({chain}): count-keyed tiers"
    if mode == CHIP_MODE and ticks_per_block == 60:
        return f"CHIP ({chain}): flat ratio 1/8, then 2x"
    if mode == STATUS_QUO_MODE and ticks_per_block == 60:
        return (f"{chain}: count-keyed tiers, unscaled "
                f"(earlier candidate, CHIP-1)")
    if mode == STATUS_QUO_MODE:
        return f"{chain}: count-keyed tiers"
    return f"{chain}: {MODE_LABELS.get(mode, mode)}"


# Every selectable mode, in narrative order (what 'all' expands to).
PARKING_MODES = ("chip1", "wip1", "chip2", "halfblock", "flatratio32",
                 "flatratio8", "chip3", "chip4")

# Aliases, so a published repro line stays short. 'all' is the sentinel; the
# pairwise sets are conveniences, and 'chip23' is kept because it appears in
# existing documentation. 'flatratio' dates from when only 1/32 existed and now
# resolves to flatratio32; it is deliberately absent from PARKING_MODES, so it
# never becomes a mode name of its own and 'all' does not list a duplicate.
PARKING_SETS = {
    "all": PARKING_MODES,
    "chip23": ("chip2", "chip3"),
    "chip24": ("chip2", "chip4"),
    "chip34": ("chip3", "chip4"),
    "chip234": ("chip2", "chip3", "chip4"),
    "flatratios": ("flatratio32", "flatratio8"),
    "flatratio": ("flatratio32",),
}


def _clamped_d2(d):
    """clamp(d, 600, 2400) squared (the parabola's d^2 term)."""
    cd = min(max(d, 600), 2400)
    return cd * cd


def _chip4_num(d):
    """
    chip4's ramp numerator over _DEN4: max(32*(min(d,2400) - 1500), 900).

    r = 900/28800 = 1/32 below the floor, and the floor engages at
    d = 1500 + 900/32 = 1528.125, so no lower clamp on d is needed -- the max
    absorbs the negative branch. Monotone, branch-free, all unsigned.
    """
    c = min(d, 2400)
    return max(32 * (c - 1500), 900)


def fork_dies(m, f, ticks_per_block, parking_mode=CHIP_MODE,
              convention="fork"):
    """
    True if a fork of length f lagging a main chain of depth m has fallen
    far enough behind that its own nodes abandon it (Stone two-sided model).

    convention="main" keys the penalty on the main chain's depth, matching the
    code Stone's published figures were computed under.
    convention="fork" keys it on the fork's own span, which is the symmetric
    reading: the fork's nodes are evaluating the main chain as a candidate, so
    the defending tip is the fork.

    Exact integers in both cases.
    """
    if convention == "fork":
        return _fork_dies_symmetric(m, f, ticks_per_block, parking_mode)

    d = m * ticks_per_block

    if parking_mode == "chip1":
        # Height-keyed Amaury staircase: bands key on block count, not ticks.
        # tpb is ignored by design; the 2x rule lands at depth 4 blocks.
        if m <= 2:
            return 2 * f < 2 * m - 1                       # f < m - 1/2
        if m == 3:
            return f < m - 1                               # f < m - 1
        return 2 * f < m                                   # f < m / 2

    if parking_mode == "wip1":
        # Tick-keyed window-halving, main-chain perspective (consistent with
        # the other modes): the main's own span m keys both the band and the
        # penalty P(m); the fork dies when it falls behind by more than P(m).
        # e=0: P=0; e=1: P=m/2; e=2..3: P=(m - 600/tpb)/2; e>=4: P=m (2x).
        if d < 600:
            return f < m                                    # P = 0
        if d < 1200:
            return 2 * f < m                                # f < m/2
        if d < 2400:
            return 2 * f * ticks_per_block < m * ticks_per_block + 600
        return 2 * f < m                                    # f < m / 2

    if parking_mode == "chip2":
        if d < 600:
            return 2 * f < 2 * m - 1                       # f < m - 1/2
        if d < 1800:
            return f * ticks_per_block + 300 < m * ticks_per_block
        if d < 2400:
            return f * ticks_per_block + 600 < m * ticks_per_block
        return 2 * f < m                                   # f < m / 2

    if parking_mode == "halfblock":
        # Constant half-block for every depth below the lock-in, then 2x.
        # No tier sits flush against a whole-block boundary, so drift cannot
        # round the requirement either way -- but P/D falls, so the rule is
        # non-monotone in the ratio that the criterion actually constrains.
        if d < 2400:
            return 2 * f < 2 * m - 1                       # f < m - 1/2
        return 2 * f < m                                   # f < m / 2

    if parking_mode in _FLATRATIO_N:
        # Fixed ratio: P/D = 1/N for every d below the lock-in, then the 2x
        # rule. The proportional analogue of halfblock -- halfblock fixes the
        # penalty at half a block so P/D decays, these fix P/D so the penalty
        # grows with the span. At 600 ticks d = 600m < 2400 forces m <= 3, so
        # they coincide with halfblock in every cell; at 60 ticks they diverge
        # from it from m = N, where the sub-cap lead m//N first bites.
        n = _FLATRATIO_N[parking_mode]
        if d < 2400:
            return (n + 1) * f < n * m                     # f < m * N/(N+1)
        return 2 * f < m                                   # f < m / 2

    if parking_mode == "chip3":
        # f < m / (1 + r), r = clamp(d,600,2400)^2 / 2400^2
        return f * (_DEN + _clamped_d2(d)) < m * _DEN

    if parking_mode == "chip4":
        # f < m / (1 + r), r = num(d) / 28800
        return f * (_DEN4 + _chip4_num(d)) < m * _DEN4

    raise ValueError(f"unknown parking mode: {parking_mode}")


def _fork_dies_symmetric(m, f, ticks_per_block, parking_mode):
    """
    fork_dies() with the penalty keyed on the FORK's own span.

    The fork's nodes see: my span f, the main's span m, my depth f*tpb, my
    tolerance P(f). They abandon when m > f + P(f). The sub-cap tiers are
    additive lags read at the fork's own depth; the cap tier is the 2x ratio,
    which is self-dual and so has the same form as the main-keyed branch.
    """
    df = f * ticks_per_block

    if parking_mode == "chip1":
        # Bands key on the fork's own block count, so tpb is unused.
        if f <= 2:
            return 2 * m > 2 * f + 1                       # m > f + 1/2
        if f == 3:
            return m > f + 1                               # m > f + 1
        return m > 2 * f                                   # m > f + f (2x)

    if parking_mode == "wip1":
        if df < 600:
            return m > f                                    # P = 0
        if df < 1200:
            return 2 * m > 3 * f                            # m > f + f/2
        if df < 2400:
            return 2 * m * ticks_per_block > 3 * f * ticks_per_block - 600
        return m > 2 * f                                    # m > f + f (2x)

    if parking_mode == "chip2":
        if df < 600:
            return 2 * m > 2 * f + 1                       # m > f + 1/2
        if df < 1800:
            return m * ticks_per_block > f * ticks_per_block + 300
        if df < 2400:
            return m * ticks_per_block > f * ticks_per_block + 600
        return m > 2 * f                                    # m > f + f (2x)

    if parking_mode == "halfblock":
        if df < 2400:
            return 2 * m > 2 * f + 1                       # m > f + 1/2
        return m > 2 * f                                    # m > f + f (2x)

    if parking_mode in _FLATRATIO_N:
        n = _FLATRATIO_N[parking_mode]
        if df < 2400:
            return n * m > (n + 1) * f                      # m > f * (N+1)/N
        return m > 2 * f                                    # m > f + f (2x)

    if parking_mode == "chip3":
        cd = min(max(df, 600), 2400)
        return m * _DEN > f * (_DEN + cd * cd)

    if parking_mode == "chip4":
        return m * _DEN4 > f * (_DEN4 + _chip4_num(df))

    raise ValueError(f"unknown parking mode: {parking_mode}")


def penalty_blocks(m, ticks_per_block, parking_mode=CHIP_MODE):
    """
    Minimum fork length f that overtakes a defending tip at main-chain depth
    m (the attacker wins iff f >= penalty_blocks). Exact integer arithmetic.

    The main chain is the defender here, so the penalty is keyed on m in both
    conventions and this function needs no convention argument.
    """
    d = m * ticks_per_block

    if parking_mode == "chip1":
        # Main-chain perspective of the height-keyed staircase (no tpb).
        if m <= 2:
            return m + 1                                   # floor(m + 1/2) + 1
        if m == 3:
            return m + 2                                   # floor(m + 1) + 1
        return 2 * m + 1                                   # floor(m + m) + 1

    if parking_mode == "wip1":
        # Main-chain perspective of the window-halving port, span m.
        if d < 600:
            return m + 1                                   # P = 0
        if d < 1200:
            return 3 * m // 2 + 1                          # P = m/2
        if d < 2400:
            return (3 * m * ticks_per_block - 600) // (2 * ticks_per_block) + 1
        return 2 * m + 1                                   # P = m

    if parking_mode == "chip2":
        if d < 600:
            return m + 1                                   # floor(m + 1/2) + 1
        if d < 1800:
            return m + 300 // ticks_per_block + 1
        if d < 2400:
            return m + 600 // ticks_per_block + 1
        return 2 * m + 1

    if parking_mode == "halfblock":
        # Constant half-block below the lock-in, then the 2x rule. This drops
        # the depth-3 one-block tier to a half block, so at m=3 it needs one
        # block fewer than chip2 -- the deliberate difference.
        if d < 2400:
            return m + 1                                   # floor(m + 1/2) + 1
        return 2 * m + 1

    if parking_mode in _FLATRATIO_N:
        # f > m * (1 + 1/N); integer f -> m + floor(m / N) + 1. Same sub-block
        # depth-3 tier as halfblock at 600 ticks (floor(m/N) == 0 for m <= 3),
        # diverging only once m reaches N.
        n = _FLATRATIO_N[parking_mode]
        if d < 2400:
            return m + m // n + 1
        return 2 * m + 1

    if parking_mode == "chip3":
        # f > m * (1 + r); f integer -> m + floor(m * r) + 1
        return m + (m * _clamped_d2(d)) // _DEN + 1

    if parking_mode == "chip4":
        # f > m * (1 + r); f integer -> m + floor(m * r) + 1
        return m + (m * _chip4_num(d)) // _DEN4 + 1

    raise ValueError(f"unknown parking mode: {parking_mode}")


# Exact-rational references (independent of the integer shortcuts above).
def _penalty_blocks_ref(m, tpb, mode):
    d = m * tpb
    if mode == "chip1":
        # tpb is unused: the height-keyed rule knows only block counts.
        if m <= 2:
            extra = Fraction(1, 2)
        elif m == 3:
            extra = Fraction(1)
        else:
            extra = Fraction(m)
        return math.floor(Fraction(m) + extra) + 1
    if mode == "wip1":
        if d < 600:
            extra = Fraction(0)
        elif d < 1200:
            extra = Fraction(m, 2)
        elif d < 2400:
            extra = Fraction(m, 2) - Fraction(300, tpb)
        else:
            extra = Fraction(m)
        return math.floor(Fraction(m) + extra) + 1
    if mode == "chip2":
        if d < 600:
            extra = Fraction(1, 2)
        elif d < 1800:
            extra = Fraction(300, tpb)
        elif d < 2400:
            extra = Fraction(600, tpb)
        else:
            extra = Fraction(m)
        return math.floor(Fraction(m) + extra) + 1
    if mode == "halfblock":
        extra = Fraction(1, 2) if d < 2400 else Fraction(m)
        return math.floor(Fraction(m) + extra) + 1
    if mode in _FLATRATIO_N:
        extra = Fraction(m, _FLATRATIO_N[mode]) if d < 2400 else Fraction(m)
        return math.floor(Fraction(m) + extra) + 1
    if mode == "chip3":
        r = Fraction(_clamped_d2(d), _DEN)
        return math.floor(Fraction(m) * (1 + r)) + 1
    if mode == "chip4":
        r = Fraction(_chip4_num(d), _DEN4)
        return math.floor(Fraction(m) * (1 + r)) + 1
    raise ValueError(mode)


def _fork_dies_ref(m, f, tpb, mode, convention="fork"):
    d = m * tpb

    if convention == "fork":
        # Independent re-derivation of _fork_dies_symmetric: defender is the
        # fork, so the lag or ratio is read at f's own depth. The cap tier is
        # the 2x ratio in every mode, so its lag is the fork's whole span.
        df = f * tpb
        if mode == "chip1":
            if f <= 2:
                lag = Fraction(1, 2)
            elif f == 3:
                lag = Fraction(1)
            else:
                lag = Fraction(f)
            return Fraction(m) > Fraction(f) + lag
        if mode == "wip1":
            if df < 600:
                lag = Fraction(0)
            elif df < 1200:
                lag = Fraction(f, 2)
            elif df < 2400:
                lag = Fraction(f, 2) - Fraction(300, tpb)
            else:
                lag = Fraction(f)
            return Fraction(m) > Fraction(f) + lag
        if mode == "chip2":
            if df < 600:
                lag = Fraction(1, 2)
            elif df < 1800:
                lag = Fraction(300, tpb)
            elif df < 2400:
                lag = Fraction(600, tpb)
            else:
                lag = Fraction(f)
            return Fraction(m) > Fraction(f) + lag
        if mode == "halfblock":
            lag = Fraction(1, 2) if df < 2400 else Fraction(f)
            return Fraction(m) > Fraction(f) + lag
        if mode in _FLATRATIO_N:
            n = _FLATRATIO_N[mode]
            if df < 2400:
                return Fraction(m) * n > Fraction(f) * (n + 1)
            return Fraction(m) > 2 * Fraction(f)
        if mode == "chip3":
            r = Fraction(_clamped_d2(df), _DEN)
            return Fraction(m) > Fraction(f) * (1 + r)
        if mode == "chip4":
            r = Fraction(_chip4_num(df), _DEN4)
            return Fraction(m) > Fraction(f) * (1 + r)
        raise ValueError(mode)

    if mode == "chip1":
        if m <= 2:
            lag = Fraction(1, 2)
        elif m == 3:
            lag = Fraction(1)
        else:
            lag = Fraction(m, 2)
        return Fraction(f) < Fraction(m) - lag
    if mode == "wip1":
        # Main-chain perspective, matching fork_dies: lag = P(m).
        if d < 600:
            return Fraction(f) < Fraction(m)
        if d < 1200:
            return Fraction(f) < Fraction(m, 2)
        if d < 2400:
            return Fraction(f) < (Fraction(m) + Fraction(600, tpb)) / 2
        return Fraction(f) < Fraction(m, 2)
    if mode == "chip2":
        if d < 600:
            lag = Fraction(1, 2)
        elif d < 1800:
            lag = Fraction(300, tpb)
        elif d < 2400:
            lag = Fraction(600, tpb)
        else:
            lag = Fraction(m, 2)
        return Fraction(f) < Fraction(m) - lag
    if mode == "halfblock":
        lag = Fraction(1, 2) if d < 2400 else Fraction(m, 2)
        return Fraction(f) < Fraction(m) - lag
    if mode in _FLATRATIO_N:
        n = _FLATRATIO_N[mode]
        if d < 2400:
            return Fraction(f) * (n + 1) < Fraction(m) * n
        return 2 * Fraction(f) < Fraction(m)
    if mode == "chip3":
        r = Fraction(_clamped_d2(d), _DEN)
        return Fraction(f) < Fraction(m) / (1 + r)
    if mode == "chip4":
        r = Fraction(_chip4_num(d), _DEN4)
        return Fraction(f) < Fraction(m) / (1 + r)
    raise ValueError(mode)


# ============================================================
# Poisson helper (returns numpy array; vectorized inner sums)
# ============================================================
def poisson_probs(lam, n):
    """P(X = k) for k = 0..n, via the recurrence (no factorial overflow)."""
    if n < 0:
        return np.zeros(0)
    probs = np.empty(n + 1)
    probs[0] = math.exp(-lam)
    for k in range(1, n + 1):
        probs[k] = probs[k - 1] * lam / k
    return probs


# ============================================================
# Fork-matching attack (two-sided parking, Stone keying)
# ============================================================
@lru_cache(maxsize=None)
def FinParkFork_TwoSided(attackerHash, finalizationDepth,
                         parking=True, ticks_per_block=60,
                         parking_mode=CHIP_MODE, convention="fork"):
    """Success probability for the fork-matching attack (memoized)."""
    p = 1.0 - attackerHash
    interval = attackerHash / p

    MAX_M = 3 * finalizationDepth + 5
    W = [np.zeros(finalizationDepth + 1) for _ in range(MAX_M)]

    max_blocks = finalizationDepth + 5
    poiss = poisson_probs(interval, max_blocks)          # length max_blocks + 1
    # poiss_above[i] = 1 - sum(poiss[:i]) = P(X >= i), for i = 0..max_blocks-1
    poiss_above = np.empty(max_blocks)
    poiss_above[0] = 1.0
    poiss_above[1:] = 1.0 - np.cumsum(poiss)[:max_blocks - 1]

    for f in range(finalizationDepth, -1, -1):
        if f >= finalizationDepth:
            for m in range(MAX_M):
                W[m][f] = 1.0
            continue

        for m in range(MAX_M - 1, -1, -1):
            if m + 1 >= MAX_M:          # the recursion reads W[m + 1]
                W[m][f] = 0.0
                continue

            if m > 0:
                dead = (fork_dies(m, f, ticks_per_block, parking_mode,
                                  convention)
                        if parking else (f < m))
                if dead:
                    W[m][f] = 0.0
                    continue

            n = finalizationDepth - f
            acc = float(poiss[:n] @ W[m + 1][f:f + n]) if n > 0 else 0.0
            acc += poiss_above[finalizationDepth - f]
            W[m][f] = acc

    return float(W[0][0])


# ============================================================
# Satoshi double spend (analytic)
# ============================================================
def dspart(z, q, k):
    p = 1.0 - q
    lam = (z + 1) * q / p
    a = (lam ** k) / (math.factorial(k) * (math.e ** lam))
    b = 1.0 - ((q / p) ** (z + 1 - k))
    return a * b


def doublespendAttack(z, q):
    """Classic Nakamoto gambler's-ruin double spend, UNBOUNDED in time.

    `z` is the confirmation embargo. Equal-work tips are resolved first-seen, so
    a private tip level with the honest one does not displace it: the attacker
    needs one block MORE. That strict lead is what the +1 in `z + 1` encodes, so
    doublespendAttack(1, q) equals the published AttackerSuccessProbability for
    z = 2 (0.0509779 at q = 0.1), not z = 1 (0.2045873). A reader checking the
    number against the whitepaper table will see "two confirmations"; that is
    the strict-lead shift, not a mismatched embargo.

    No finalization cutoff and no parking. This is the whitepaper's formula,
    which approximates the attacker's progress by a Poisson count; it is not
    an envelope of the exact race. Against doubleSpendUnbounded(), the exact
    count for the same strict lead, it is higher at short waits (z = 1,
    q = 0.33: 0.53 against 0.38) and lower at long ones (z = 10, q = 0.33:
    0.074 against 0.078). It is drawn only with --ds-model stone.
    """
    if q > 0.5:
        return 1.0
    return 1.0 - sum(dspart(z, q, k) for k in range(0, z + 2))


# ============================================================
# Limited double spend (iterative DP, tick-based parking)
# ============================================================
@lru_cache(maxsize=None)
def limitedDoubleSpendAttack_iter(q, embargo, maxDepth,
                                  parking=True, ticks_per_block=60,
                                  parking_mode=CHIP_MODE):
    """Stone's limited double spend as a bottom-up DP (memoized). LEGACY.

    Kept only so the numbers published up to v1.1.0 can be reproduced
    (--ds-model stone). It differs from the double-spend race, modelled by
    doubleSpendRace() below, in four ways:

      1. The win test is `f >= need and f > embargo`: the ATTACKER's chain
         must be longer than the wait, but the honest chain need not have
         reached it. Without parking that is harmless: a chain longer than
         the wait still leads when the honest chain reaches the wait. With
         parking it counts as wins the states where
         the attacker meets the requirement at a shallow honest depth, before
         the recipient has released anything; by the time the honest chain
         reaches the wait the requirement may be double work.
      2. The attacker finds Poisson(q/p) blocks per honest block. That is the
         count for an honest block interval of fixed length; with memoryless
         mining the count is geometric (each next block is the attacker's
         with probability q).
      3. The race stops when the honest chain reaches maxDepth blocks, one
         block before the payment's block has maxDepth blocks on top of it.
      4. A win is tested only when an honest block arrives, against the depth
         after that block, so the attacker in effect needs need(m + 1) where
         the race lets him publish at need(m). This is the largest of the
         four at short waits and it understates his chance: today's rule,
         1 confirmation, q = 0.5 gives 0.41 here and 0.63 in the race.

    One-sided: prices penalty_blocks() only and never calls fork_dies(), so it
    takes no --fork-dies-convention. The consequence is that a weaker penalty
    (smaller r) lowers the overtake cost here and raises success, the opposite
    of the two-sided fork-matching series below the cap.
    """
    p = 1.0 - q
    interval = q / p

    calcDepth = maxDepth * 2 if parking else maxDepth
    poiss = poisson_probs(interval, calcDepth)
    pref = np.concatenate(([0.0], np.cumsum(poiss)))  # pref[n] = sum poiss[:n]

    W = [np.zeros(calcDepth + 1) for _ in range(maxDepth + 1)]

    for m in range(maxDepth - 1, -1, -1):
        need = (penalty_blocks(m, ticks_per_block, parking_mode)
                if parking else m + 1)

        for f in range(calcDepth, -1, -1):
            if f >= need and f > embargo:
                W[m][f] = 1.0
                continue

            n = calcDepth - f
            if n <= 0:
                W[m][f] = 1.0
                continue

            acc = 1.0 - float(pref[n])
            acc += float(poiss[:n] @ W[m + 1][f:f + n])
            W[m][f] = acc

    return float(W[0][0])


# ============================================================
# Double-spend race (exact, block by block)
# ============================================================
def _need_table(finDepth, parking, ticks_per_block, parking_mode):
    """need[m], m = 0..finDepth: attacker blocks that reorganize an honest
    chain m blocks deep (penalty_blocks with parking, a one-block lead
    without)."""
    if parking:
        return [penalty_blocks(m, ticks_per_block, parking_mode)
                for m in range(finDepth + 1)]
    return [m + 1 for m in range(finDepth + 1)]


@lru_cache(maxsize=None)
def doubleSpendRace(q, wait, finDepth,
                    parking=True, ticks_per_block=60,
                    parking_mode=CHIP_MODE):
    """Success probability of a double spend against `wait` confirmations.

    The game. The attacker starts a secret chain from the tip while the
    payment is in the mempool. The honest chain confirms the payment in its
    first block; m is the number of honest blocks since the fork, which is
    also the payment's confirmation count, and f the number of attacker
    blocks. The recipient releases the goods when m reaches `wait`. The
    attacker succeeds if at any moment

        m >= wait  and  f >= need(m),

    where need(m) is the number of blocks the parking rule asks of a chain
    that reorganizes m blocks (penalty_blocks; m + 1 without parking): he
    publishes and honest nodes switch. An attacker who meets need(m) before
    the release cannot cash in yet. He keeps mining in secret, and the
    requirement at the release depth is the one that counts.

    The race ends when the payment's block is finalized, that is when it has
    finDepth blocks on top of it (m = finDepth + 1), so the attacker can win at
    any m <= finDepth. The second finalization gate, two hours of header age,
    is not modelled.

    Each next block is the attacker's with probability q and the honest
    network's with probability 1 - q: the exact embedded chain of two
    memoryless miners with constant shares and equal work per block. Nothing
    else is approximated; the recursion is evaluated exactly over all
    (m, f).

    One-sided, like the legacy model: it prices penalty_blocks() only. The
    attacker's chain is secret, so honest nodes never have a reason to abandon
    their own.
    """
    if wait > finDepth or q >= 1.0:
        return 0.0          # final before the release / no honest block ever
    p = 1.0 - q
    need = _need_table(finDepth, parking, ticks_per_block, parking_mode)
    cap = max(need)         # with cap blocks he has the requirement at any depth
    nxt = [0.0] * (cap + 1)                      # m = finDepth + 1: finalized
    for m in range(finDepth, -1, -1):
        cur = [0.0] * (cap + 1)
        cur[cap] = 1.0                           # m will reach `wait` for sure
        win_from = need[m] if m >= wait else cap
        for f in range(cap - 1, -1, -1):
            cur[f] = 1.0 if f >= win_from else q * cur[f + 1] + p * nxt[f]
        nxt = cur
    return nxt[0]


def _ds_value(q, wait, finDepth, need, cap, X):
    """Attacker's expected gain, in block rewards, from a double spend worth X
    under the best stopping strategy; never negative (he need not start)."""
    p = 1.0 - q
    nxt = [-float(f) for f in range(cap + 1)]    # finalized: f blocks orphaned
    for m in range(finDepth, -1, -1):
        cur = [0.0] * (cap + 1)
        cur[cap] = X
        for f in range(cap - 1, -1, -1):
            if f >= need[m]:
                if m >= wait:
                    cur[f] = X                   # publish and take the payment
                    continue
                stop = 0.0                       # publish early: blocks kept
            else:
                stop = -float(f)                 # abandon: f blocks orphaned
            cur[f] = max(stop, q * cur[f + 1] + p * nxt[f])
        nxt = cur
    return nxt[0]


@lru_cache(maxsize=None)
def doubleSpendBreakEven(q, wait, finDepth,
                         parking=True, ticks_per_block=60,
                         parking_mode=CHIP_MODE, ceiling=1e7):
    """Break-even X / C of the double-spend race: the smallest payment X, in
    block rewards C, for which the attack has a positive expected gain.

    Accounting, against mining honestly with the same hashpower: a block the
    attacker mines on his secret chain earns its reward if that chain is
    published and adopted, and nothing if it is orphaned. He therefore loses
    f * C when he abandons a chain of f blocks, loses nothing when he
    publishes a chain that meets the parking requirement before the release
    (he keeps the block rewards but not the payment), and gains X when he
    wins. At every state he continues or stops, whichever is worth more; the
    threshold is where the value of starting turns positive. Below it no
    strategy pays.

    Returns math.inf above `ceiling`.
    """
    if wait > finDepth or q <= 0.0:
        return math.inf
    need = _need_table(finDepth, parking, ticks_per_block, parking_mode)
    cap = max(need)

    def pays(X):
        return _ds_value(q, wait, finDepth, need, cap, X) > 0.0

    hi = 1.0
    while not pays(hi):
        hi *= 2.0
        if hi > ceiling:
            return math.inf
    lo = 0.0
    for _ in range(60):
        mid = 0.5 * (lo + hi)
        if pays(mid):
            hi = mid
        else:
            lo = mid
    return hi


def binom_tail(n, q, a):
    """P(Bin(n, q) >= a), exact summation."""
    if a <= 0:
        return 1.0
    if a > n:
        return 0.0
    p = 1.0 - q
    return sum(math.comb(n, k) * q ** k * p ** (n - k)
               for k in range(a, n + 1))


def I_q(a, b, q):
    """Probability that the attacker finds a blocks before the rest of the
    network finds b: P(Bin(a + b - 1, q) >= a), the regularized incomplete
    beta function I_q(a, b) of security.md."""
    return binom_tail(a + b - 1, q, a)


def doubleSpendUnbounded(wait, q):
    """Exact unbounded double spend without parking (Rosenfeld's form with a
    strict lead): the attacker has k blocks when the honest chain reaches
    `wait` with probability C(wait + k - 1, k) p^wait q^k, and from k he ever
    gets one block ahead with probability min(1, (q/p)^(wait + 1 - k))."""
    if q >= 0.5:
        return 1.0
    p = 1.0 - q
    lose = 0.0
    for k in range(wait + 1):
        at = math.comb(wait + k - 1, k) * p ** wait * q ** k
        lose += at * (1.0 - (q / p) ** (wait + 1 - k))
    return 1.0 - lose


def ds_success(model, q, wait, fin, parking, tpb, mode=CHIP_MODE):
    """Double-spend success under the selected model ('race' or 'stone')."""
    if model == "stone":
        return limitedDoubleSpendAttack_iter(q, wait, fin, parking, tpb, mode)
    return doubleSpendRace(q, wait, fin, parking, tpb, mode)


# ============================================================
# Series builders
# ============================================================
def make_curve(label, x, fn, color, ls, lw, pair=None, role=None):
    return {"label": label, "ys": [fn(q) for q in x], "fn": fn,
            "color": color, "ls": ls, "lw": lw, "pair": pair, "role": role}


def make_series(name, title, tag, x, curves, pairs=()):
    """
    `pairs` is the list of comparisons, each (pair id, 10-min curve, 1-min
    curve). A curve may sit in several pairs (one baseline against several
    1-min rules).
    """
    return {"name": name, "title": title, "tag": tag, "x": x,
            "curves": curves, "pairs": list(pairs)}


def as_pairs(modes):
    """
    Normalise a rule selection to a list of (10-min mode, 1-min mode) pairs.
    A plain list of mode names means every mode paired with itself.
    """
    return [(m, m) if isinstance(m, str) else tuple(m) for m in modes]


def pair_id(bch_mode, new_mode):
    if bch_mode == new_mode:
        return f"park:{bch_mode}"
    return f"park:{bch_mode}@10min|{new_mode}@1min"


def _curve_styles(pairs):
    """
    (colour, linestyle, width) for each parking curve, keyed by (role, mode).

    One rule on the 10-min chain: that curve is the solid blue baseline. With
    a single 1-min rule too, the 1-min curve is solid red, so the figure
    is two solid lines. With several 1-min rules each takes its own colour and
    linestyle. Several rules on the 10-min chain (the same-mode pairing): the
    chain picks the colour and the rule picks the linestyle.
    """
    bch_modes = list(dict.fromkeys(b for b, _n in pairs))
    new_modes = list(dict.fromkeys(n for _b, n in pairs))
    styles = {}
    if len(bch_modes) == 1:
        styles[("bch", bch_modes[0])] = (BCH_COLOR, "-", 2.0)
        if len(new_modes) == 1:
            styles[("new", new_modes[0])] = (NEW_COLOR, "-", 2.0)
        else:
            for mode in new_modes:
                ls, lw = MODE_STYLE.get(mode, ("-", 2.0))
                if mode == CHIP_MODE:
                    ls, lw = "-", 2.4      # the CHIP's rule stands out
                styles[("new", mode)] = (MODE_COLOR.get(mode, NEW_COLOR),
                                         ls, lw)
    else:
        for mode in bch_modes:
            ls, lw = MODE_STYLE.get(mode, ("-", 2.0))
            styles[("bch", mode)] = (BCH_COLOR, ls, lw)
        for mode in new_modes:
            ls, lw = MODE_STYLE.get(mode, ("-", 2.0))
            styles[("new", mode)] = (NEW_COLOR, ls, lw)
    # With several coloured 1-min rules, red is taken by the CHIP's rule, so
    # the 1-min no-parking reference goes neutral.
    multi = len(bch_modes) == 1 and len(new_modes) > 1
    styles["nopark_new"] = (NEUTRAL_COLOR if multi else NEW_COLOR, "--", 1.2)
    styles["nopark_bch"] = (BCH_COLOR, "--", 1.2)
    return styles


def _parking_curves(x, pairs, styles, bch_fn, new_fn, BCH_TPB, NEW_TPB):
    """
    Build each distinct parking curve once and return (curves, pairs), where
    pairs is the (pair id, 10-min curve, 1-min curve) list for make_series.
    bch_fn(mode) / new_fn(mode) return the callable q -> success.
    """
    built = {}
    curves = []
    out_pairs = []
    for bch_mode, new_mode in pairs:
        for role, mode, tpb, mk in (
                ("bch", bch_mode, BCH_TPB, bch_fn),
                ("new", new_mode, NEW_TPB, new_fn)):
            if (role, mode) in built:
                continue
            color, ls, lw = styles[(role, mode)]
            c = make_curve(curve_label(mode, tpb), x, mk(mode),
                           color, ls, lw, pair=f"park:{mode}", role=role)
            built[(role, mode)] = c
            curves.append(c)
        out_pairs.append((pair_id(bch_mode, new_mode),
                          built[("bch", bch_mode)], built[("new", new_mode)]))
    return curves, out_pairs


def build_fork_matching(x, BCH_FIN, BCH_TPB, NEW_FIN, NEW_TPB, modes,
                        convention="fork"):
    """
    `modes` is a list of (10-min mode, 1-min mode) pairs; a plain list of mode
    names pairs each mode with itself.
    """
    pairs = as_pairs(modes)
    styles = _curve_styles(pairs)
    np_bch = make_curve(
        f'{chain_label(BCH_TPB)}, no parking', x,
        lambda q: FinParkFork_TwoSided(q, BCH_FIN, False, BCH_TPB),
        *styles["nopark_bch"], pair="nopark", role="bch")
    np_new = make_curve(
        f'{chain_label(NEW_TPB)}, no parking', x,
        lambda q: FinParkFork_TwoSided(q, NEW_FIN, False, NEW_TPB),
        *styles["nopark_new"], pair="nopark", role="new")

    park_curves, park_pairs = _parking_curves(
        x, pairs, styles,
        lambda mode: (lambda q: FinParkFork_TwoSided(
            q, BCH_FIN, True, BCH_TPB, mode, convention)),
        lambda mode: (lambda q: FinParkFork_TwoSided(
            q, NEW_FIN, True, NEW_TPB, mode, convention)),
        BCH_TPB, NEW_TPB)

    title = (f'Fork-matching attack: {chain_label(BCH_TPB)}, {BCH_FIN}-block '
             f'finalization vs {chain_label(NEW_TPB)}, {NEW_FIN}-block '
             f'finalization')
    return make_series("Fork-matching attack", title, "fork_attack_plot",
                       x, [np_bch, np_new] + park_curves,
                       [("nopark", np_bch, np_new)] + park_pairs)


def build_double_spend(BCH_FIN, BCH_TPB, BCH_EMBARGO,
                       NEW_FIN, NEW_TPB, NEW_EMBARGO, n_points, modes,
                       model="race"):
    """
    `modes` as in build_fork_matching. No convention argument: the double
    spend prices penalty_blocks() only. `model` is 'race' (doubleSpendRace)
    or 'stone' (the legacy limitedDoubleSpendAttack_iter).
    """
    pairs = as_pairs(modes)
    styles = _curve_styles(pairs)
    x = list(np.linspace(0.01, 0.9, n_points))

    # Reference: the same double spend with no parking and no finalization.
    # With the race model it is the exact unbounded race; with the legacy
    # model it stays the whitepaper formula the v1.1.0 figures drew.
    if model == "stone":
        ref_name, ref_fn = "Satoshi, unbounded", doublespendAttack
    else:
        ref_name, ref_fn = "Unbounded, no parking", doubleSpendUnbounded
    curves = []
    if BCH_EMBARGO == NEW_EMBARGO:
        curves.append(make_curve(
            f'{ref_name} ({BCH_EMBARGO}-block embargo, any block time)', x,
            lambda q: ref_fn(BCH_EMBARGO, q),
            NEUTRAL_COLOR, '-', 1.2))
    else:
        curves.append(make_curve(
            f'{ref_name} ({BCH_EMBARGO}-block embargo, '
            f'{chain_label(BCH_TPB)})', x,
            lambda q: ref_fn(BCH_EMBARGO, q),
            NEUTRAL_COLOR, '-', 1.2))
        curves.append(make_curve(
            f'{ref_name} ({NEW_EMBARGO}-block embargo, '
            f'{chain_label(NEW_TPB)})', x,
            lambda q: ref_fn(NEW_EMBARGO, q),
            NEUTRAL_COLOR, ':', 1.4))

    # Bounded games: these stop at finalization and apply the parking
    # requirement at each depth. The unbounded reference above does
    # neither, so part of the vertical gap to it is the model rather than the
    # schedule.
    np_bch = make_curve(
        f'{chain_label(BCH_TPB)}, no parking', x,
        lambda q: ds_success(model, q, BCH_EMBARGO, BCH_FIN, False, BCH_TPB),
        *styles["nopark_bch"], pair="nopark", role="bch")
    np_new = make_curve(
        f'{chain_label(NEW_TPB)}, no parking', x,
        lambda q: ds_success(model, q, NEW_EMBARGO, NEW_FIN, False, NEW_TPB),
        *styles["nopark_new"], pair="nopark", role="new")
    curves += [np_bch, np_new]

    park_curves, park_pairs = _parking_curves(
        x, pairs, styles,
        lambda mode: (lambda q: ds_success(
            model, q, BCH_EMBARGO, BCH_FIN, True, BCH_TPB, mode)),
        lambda mode: (lambda q: ds_success(
            model, q, NEW_EMBARGO, NEW_FIN, True, NEW_TPB, mode)),
        BCH_TPB, NEW_TPB)

    title = (f'Double-spend attack: {BCH_EMBARGO}-block embargo on '
             f'{chain_label(BCH_TPB)} vs {NEW_EMBARGO}-block embargo on '
             f'{chain_label(NEW_TPB)}')
    name = f"Double-spend attack ({BCH_EMBARGO} vs {NEW_EMBARGO})"
    tag = f"double_spend_plot_{BCH_EMBARGO}_{NEW_EMBARGO}"
    return make_series(name, title, tag, x, curves + park_curves,
                       [("nopark", np_bch, np_new)] + park_pairs)


# ============================================================
# Interpolation helpers (no model re-evaluation)
# ============================================================
def crossing(xs, ys, level):
    """
    First interior crossing of ys == level, by linear interpolation on the
    sampled grid. `level` is a scalar or an array as long as xs (pass xs
    itself for the x = y fixed point).
    """
    for i in range(1, len(xs)):
        lv0 = level if np.isscalar(level) else level[i - 1]
        lv1 = level if np.isscalar(level) else level[i]
        d0, d1 = ys[i - 1] - lv0, ys[i] - lv1
        if d0 == 0.0:
            return xs[i - 1]
        if (d0 < 0.0) != (d1 < 0.0):
            t = d0 / (d0 - d1)
            return xs[i - 1] + t * (xs[i] - xs[i - 1])
    return None


def eval_at(xs, ys, v):
    """Linear interpolation of the sampled curve at v."""
    if v <= xs[0]:
        return ys[0]
    if v >= xs[-1]:
        return ys[-1]
    for i in range(1, len(xs)):
        if xs[i] >= v:
            t = (v - xs[i - 1]) / (xs[i] - xs[i - 1])
            return ys[i - 1] + t * (ys[i] - ys[i - 1])
    return ys[-1]


# ============================================================
# Validation
# ============================================================
STONE_PINS = [
    ("F ", 0.50, False, 0.25),
    ("F ", 2 / 3, False, 0.80),  # script matches; 0.82 prose likely a typo
    ("F ", 0.75, False, 0.94),
    ("PF", 0.50, True, 0.48),
    ("PF", 2 / 3, True, 0.83),
    ("PF", 0.75, True, 0.94),
]

# Modes that reproduce Stone's published figures at 600-tick blocks, per
# convention, and why the rest do not. Stone's numbers were produced for the
# legacy count-keyed rule, so under 'main' only the modes identical to it in
# both functions qualify. Under 'fork' every fixed-ratio mode is legacy-exact,
# but the *model* changes, so the parking pins no longer reproduce at all (see
# verify_stone); the non-parking pins never call fork_dies and still do.
_STONE_EQUIV = {
    "main": {"chip1", "wip1", "chip2", "chip3"},
    "fork": {"chip1", "wip1", "chip2", "chip3", "chip4"},
}
_STONE_NOTES = {
    "main": {
        "halfblock": "replaces the depth-3 one-block tier with a half block",
        "flatratio32": "replaces the depth-3 one-block tier with 3/32 of one",
        "flatratio8": "replaces the depth-3 one-block tier with 3/8 of one",
        "chip4": "kills the depth-3 fork at f=2, which the additive one-block "
                 "lag leaves parked-but-alive",
    },
    "fork": {
        "halfblock": "replaces the depth-3 one-block tier with a half block",
        "flatratio32": "replaces the depth-3 one-block tier with 3/32 of one",
        "flatratio8": "replaces the depth-3 one-block tier with 3/8 of one",
    },
}

# The three modes whose sub-cap tier is a constant or a ratio rather than the
# legacy additive lag. All three differ from chip2 in exactly one abandonment
# cell per convention and in the overtake condition at m = 3.
SUB_BLOCK_MODES = ("halfblock", "flatratio32", "flatratio8")


def verify_stone(parking_modes, convention="fork", keep_going=False):
    """
    Verify the Stone pins. Returns the failure count (0 on success).

    Two pin groups. The non-parking rows never call fork_dies(), so they are
    convention-independent and are always scored. The parking rows were
    computed under the main-keyed reading: under `fork` the model itself
    changes, so those rows are reported as INFO with both numbers but are not
    counted -- a convention difference is not a code failure.
    """
    failures = 0
    informational = 0
    print(f"Stone validation (fork-dies convention: {convention})")
    stone_equiv_modes = _STONE_EQUIV[convention]
    notes = _STONE_NOTES[convention]

    anchors = [
        ("analytic fin=1, q=2/3",
         FinParkFork_TwoSided(2 / 3, 1, False, 600, "chip3", convention),
         1 - math.exp(-2)),
        ("analytic fin=2, q=2/3",
         FinParkFork_TwoSided(2 / 3, 2, False, 600, "chip3", convention),
         2 * math.exp(-2) * (1 - math.exp(-2)) + (1 - 3 * math.exp(-2))),
    ]
    for name, got, exp in anchors:
        ok = abs(got - exp) < 1e-9
        failures += (not ok)
        print(f"  {'PASS' if ok else 'FAIL'} {name}: {got:.6f}")

    for mode in parking_modes:
        if mode not in stone_equiv_modes:
            print(f"  SKIP Stone pins [{mode}] "
                  f"({notes.get(mode, 'not legacy-equivalent at 600 ticks')})")
            continue
        for label, q, park, exp in STONE_PINS:
            got = FinParkFork_TwoSided(q, 10, park, 600, mode, convention)
            ok = round(got, 2) == exp
            if park and convention != "main":
                # Stone's parking figures are main-keyed; report, never score.
                informational += 1
                print(f"  INFO {label} q={q:.2f} park=True  [{mode}]: "
                      f"{got:.4f} (Stone ~{exp:.2f}, main-keyed)")
                continue
            failures += (not ok)
            print(f"  {'PASS' if ok else 'FAIL'} {label} q={q:.2f} "
                  f"park={str(park):5s} [{mode}]: {got:.4f} (Stone ~{exp:.2f})")

    if informational:
        print(f"  {informational} parking pin(s) reported INFO: Stone's "
              f"published figures are main-keyed, so the symmetric reading "
              f"cannot reproduce them")

    if failures:
        msg = f"Stone validation: {failures} failure(s)"
        if not keep_going:
            raise SystemExit(msg)
        print(f"  {msg} -- continuing (--continue-on-fail)")
        return failures
    print("Stone validation: PASS")
    return 0


def verify_parking(keep_going=False):
    """
    Exact-arithmetic self-test plus the equivalence claims, for both
    fork-dies conventions.

    Under 'main', chip1/wip1/chip2/chip3 agree at 600-tick granularity once the
    parking requirement is rounded to whole blocks; chip4 differs in one cell,
    (m=3, f=2), and halfblock, flatratio32 and flatratio8 differ in that same
    cell because all three replace the depth-3 one-block tier with something
    smaller. Under 'fork' every fixed-ratio mode is legacy-exact in both
    functions, and the three sub-block modes differ at (m=4, f=3).

    The three sub-block modes are otherwise indistinguishable from each other
    at 600-tick granularity, in both functions; they separate at 60 ticks from
    m = N, where the sub-cap lead floor(m/N) first bites. Both facts are pinned
    below, and in all cases the 60-tick rescalings must differ from chip2
    somewhere, else the controls are vacuous.

    Returns the failure count (0 on success).
    """
    print("Parking validation")
    fails = 0
    ms = list(range(1, 65)) + [100, 128, 256, 512, 1000]
    all_modes = PARKING_MODES

    for conv in ("main", "fork"):
        for mode in all_modes:
            for tpb in (1, 2, 3, 5, 10, 60, 120, 300, 600):
                for m in ms:
                    if (penalty_blocks(m, tpb, mode)
                            != _penalty_blocks_ref(m, tpb, mode)):
                        fails += 1
                        print(f"  FAIL [{conv}] penalty_blocks {mode} "
                              f"m={m} tpb={tpb}")
                    for f in (0, 1, m // 2, m, m + 1, 2 * m, 2 * m + 1):
                        if (fork_dies(m, f, tpb, mode, conv)
                                != _fork_dies_ref(m, f, tpb, mode, conv)):
                            fails += 1
                            print(f"  FAIL [{conv}] fork_dies {mode} "
                                  f"m={m} f={f} tpb={tpb}")

    # 600-tick whole-block equivalence. chip1/wip1/chip2/chip3 must match at
    # every cell in both functions and both conventions; chip4 must match in
    # penalty_blocks always and in fork_dies except at its one pinned cell.
    # Cells where the two conventions' expected exceptions live:
    #   main : chip4, halfblock and both flat ratios differ from chip2 at
    #          (m=3, f=2)
    #   fork : halfblock and both flat ratios differ at (m=4, f=3); every
    #          fixed-ratio chip mode matches
    sub_block_cell = {"main": (3, 2), "fork": (4, 3)}

    for conv in ("main", "fork"):
        for mode in ("chip1", "wip1", "chip2", "chip3"):
            for m in ms:
                for f in range(0, 2 * m + 2):
                    if (fork_dies(m, f, 600, mode, conv)
                            != fork_dies(m, f, 600, "chip2", conv)):
                        fails += 1
                        print(f"  FAIL [{conv}] 600-tick fork_dies {mode} "
                              f"vs chip2 m={m} f={f}")
                if (penalty_blocks(m, 600, mode)
                        != penalty_blocks(m, 600, "chip2")):
                    fails += 1
                    print(f"  FAIL [{conv}] 600-tick penalty_blocks {mode} "
                          f"vs chip2 m={m}")

        # chip4: legacy-exact in the overtake condition at every depth.
        for m in ms:
            if (penalty_blocks(m, 600, "chip4")
                    != penalty_blocks(m, 600, "chip2")):
                fails += 1
                print(f"  FAIL [{conv}] 600-tick penalty_blocks chip4 "
                      f"vs chip2 m={m}")

        # chip4: abandonment matches legacy except at (3, 2) under 'main', and
        # at no cell under 'fork'.
        for m in ms:
            for f in range(0, 2 * m + 2):
                a = fork_dies(m, f, 600, "chip4", conv)
                b = fork_dies(m, f, 600, "chip2", conv)
                expect_differ = (conv == "main" and (m, f) == (3, 2))
                if (a != b) != expect_differ:
                    fails += 1
                    print(f"  FAIL [{conv}] chip4 vs chip2 fork_dies "
                          f"m={m} f={f} (differ only at m=3 f=2 under main)")
                if expect_differ and not a:
                    fails += 1
                    print("  FAIL chip4 must kill the depth-3 f=2 cell")

        # halfblock and both flat ratios replace the depth-3 one-block tier
        # with something smaller, so all three differ from chip2 in the same
        # cells: the overtake condition at m = 3, and one abandonment cell per
        # convention. They are otherwise indistinguishable from each other at
        # 600-tick granularity, which the cross-check below pins.
        for mode in SUB_BLOCK_MODES:
            for m in ms:
                for f in range(0, 2 * m + 2):
                    differ = (fork_dies(m, f, 600, mode, conv)
                              != fork_dies(m, f, 600, "chip2", conv))
                    if differ != ((m, f) == sub_block_cell[conv]):
                        fails += 1
                        print(f"  FAIL [{conv}] {mode} vs chip2 600-tick "
                              f"fork_dies m={m} f={f} "
                              f"(differ only at {sub_block_cell[conv]})")
                differ = (penalty_blocks(m, 600, mode)
                          != penalty_blocks(m, 600, "chip2"))
                if differ != (m == 3):
                    fails += 1
                    print(f"  FAIL [{conv}] 600-tick penalty_blocks {mode} "
                          f"vs chip2 m={m} (differ only at m=3)")
            if penalty_blocks(3, 600, mode) != 4:
                fails += 1
                print(f"  FAIL {mode} penalty_blocks(3) must be 4 "
                      f"(sub-block depth-3 tier)")

        # All three agree with halfblock at every 600-tick cell in both
        # functions, because below the cap d = 600m < 2400 forces m <= 3 and
        # both floor(m/N) terms are identically zero there.
        for mode in ("flatratio32", "flatratio8"):
            for m in ms:
                for f in range(0, 2 * m + 2):
                    if (fork_dies(m, f, 600, mode, conv)
                            != fork_dies(m, f, 600, "halfblock", conv)):
                        fails += 1
                        print(f"  FAIL [{conv}] {mode} != halfblock "
                              f"fork_dies m={m} f={f} "
                              f"(must agree at 600 ticks)")
                if (penalty_blocks(m, 600, mode)
                        != penalty_blocks(m, 600, "halfblock")):
                    fails += 1
                    print(f"  FAIL [{conv}] {mode} != halfblock "
                          f"penalty_blocks m={m} (must agree at 600 ticks)")

            # ...and must separate from halfblock at 60 ticks, at exactly the
            # depth where floor(m/N) first becomes non-zero: m = N.
            n = _FLATRATIO_N[mode]
            first = next((m for m in ms
                          if penalty_blocks(m, 60, mode)
                          != penalty_blocks(m, 60, "halfblock")), None)
            if first != n:
                fails += 1
                print(f"  FAIL [{conv}] {mode} first separates from halfblock "
                      f"at m={first}, expected m={n}")

        # ...and from each other, at m = 8 (the smaller N).
        first = next((m for m in ms
                      if penalty_blocks(m, 60, "flatratio8")
                      != penalty_blocks(m, 60, "flatratio32")), None)
        if first != 8:
            fails += 1
            print(f"  FAIL [{conv}] flatratio8 first separates from "
                  f"flatratio32 at m={first}, expected m=8")

        # 60-tick divergence: each rescaling must differ from the tick-scaled
        # staircase somewhere (else the comparison is vacuous).
        for mode in ("chip1", "wip1", "halfblock", "flatratio32",
                     "flatratio8", "chip3", "chip4"):
            if not any(penalty_blocks(m, 60, mode)
                       != penalty_blocks(m, 60, "chip2") for m in ms):
                fails += 1
                print(f"  FAIL [{conv}] {mode} == chip2 at 60 ticks "
                      "(control vacuous)")

    if fails:
        msg = f"parking validation: {fails} failure(s)"
        if not keep_going:
            raise SystemExit(msg)
        print(f"  {msg}", file=sys.stderr)
        print("  WARNING: integer shortcuts disagree with the exact rationals; "
              "model output below is not trustworthy", file=sys.stderr)
        return fails
    print("Parking validation: PASS "
          "(exact forms confirmed under both conventions; "
          "chip1/wip1/chip2/chip3 agree at 600-tick; "
          "chip4 differs only at (3,2); halfblock, flatratio32 and "
          "flatratio8 only at their sub-block cells, all three equal to "
          "halfblock at 600 ticks and separating at m = N; all rescalings "
          "differ at 60 ticks)")
    return 0


DS_TABLE_Q = (0.10, 0.25, 0.33, 0.40, 0.50, 0.60, 0.67, 0.75, 0.90)


def verify_double_spend(keep_going=False):
    """
    Self-test of doubleSpendRace() and doubleSpendBreakEven() against results
    obtained another way. Returns the number of failures.

      1. Closed form. If finalization comes one block after the release
         (finDepth == wait) the attacker wins iff he has need(wait) blocks
         before the honest network has wait + 1: I_q(need(wait), wait + 1).
      2. Unbounded limit. Without parking and with finalization far away the
         race tends to the exact unbounded double spend.
      3. Monte Carlo of the game as stated, fixed seed, 4.5 sigma.
      4. Break-even: a case solved by hand, and the threshold property (no
         gain just below, a gain just above).
    """
    import random
    fails = 0
    checks = 0

    def check(ok, msg):
        nonlocal fails, checks
        checks += 1
        if not ok:
            fails += 1
            print(f"  FAIL double-spend race: {msg}")
            if not keep_going:
                sys.exit(1)

    for q in (0.1, 0.33, 0.5, 0.67, 0.9):
        for tpb, modes in ((600, (STATUS_QUO_MODE,)), (60, PARKING_MODES)):
            for mode in modes:
                for z in (1, 2, 3, 4, 5, 8, 10, 39, 40, 41, 100):
                    got = doubleSpendRace(q, z, z, True, tpb, mode)
                    want = I_q(penalty_blocks(z, tpb, mode), z + 1, q)
                    check(abs(got - want) < 1e-9,
                          f"closed form q={q} wait={z} {mode}@{tpb}: "
                          f"{got!r} vs {want!r}")
        for z in (1, 3, 10):
            got = doubleSpendRace(q, z, z, False, 60)
            check(abs(got - I_q(z + 1, z + 1, q)) < 1e-9,
                  f"closed form, no parking, q={q} wait={z}")

    for q in (0.1, 0.25, 0.4):
        for z in (1, 2, 6):
            got = doubleSpendRace(q, z, 600, False, 60)
            want = doubleSpendUnbounded(z, q)
            check(abs(got - want) < 1e-9,
                  f"unbounded limit q={q} wait={z}: {got!r} vs {want!r}")

    rnd = random.Random(20270515)

    def simulate(q, wait, fin, tpb, mode, trials):
        wins = 0
        for _ in range(trials):
            m = f = 0
            while m <= fin:
                if m >= wait and f >= penalty_blocks(m, tpb, mode):
                    wins += 1
                    break
                if rnd.random() < q:
                    f += 1
                else:
                    m += 1
        return wins / trials

    for q, wait, fin, tpb, mode, trials in (
            (0.33, 1, 10, 600, STATUS_QUO_MODE, 40000),
            (0.50, 3, 10, 600, STATUS_QUO_MODE, 40000),
            (0.67, 5, 10, 600, STATUS_QUO_MODE, 40000),
            (0.50, 10, 100, 60, CHIP_MODE, 8000),
            (0.67, 40, 100, 60, CHIP_MODE, 8000)):
        want = doubleSpendRace(q, wait, fin, True, tpb, mode)
        got = simulate(q, wait, fin, tpb, mode, trials)
        sigma = math.sqrt(max(want * (1 - want), 1e-12) / trials)
        check(abs(got - want) < 4.5 * sigma + 1e-9,
              f"Monte Carlo q={q} wait={wait} {mode}@{tpb}: "
              f"{got:.4f} vs {want:.4f} (sigma {sigma:.4f})")

    # By hand, wait = finDepth = 1 without parking: starting pays as soon as
    # holding one secret block and trying for a second does, at
    # X / C = p^2 / (q (1 + p)).
    for q in (0.25, 0.5, 0.75):
        pq = 1.0 - q
        got = doubleSpendBreakEven(q, 1, 1, False, 60)
        want = pq * pq / (q * (1.0 + pq))
        check(abs(got - want) < 1e-9, f"break-even by hand q={q}: "
                                      f"{got!r} vs {want!r}")
    for q, wait, fin, tpb, mode in ((0.4, 2, 10, 600, STATUS_QUO_MODE),
                                    (0.5, 10, 100, 60, CHIP_MODE)):
        x = doubleSpendBreakEven(q, wait, fin, True, tpb, mode)
        need = _need_table(fin, True, tpb, mode)
        lo = _ds_value(q, wait, fin, need, max(need), x * 0.999)
        hi = _ds_value(q, wait, fin, need, max(need), x * 1.001)
        check(lo == 0.0 and hi > 0.0,
              f"break-even threshold q={q} wait={wait} {mode}@{tpb}: "
              f"value {lo!r} below, {hi!r} above")

    if fails == 0:
        print(f"double-spend race: {checks} checks passed (closed forms, "
              f"unbounded limit, Monte Carlo, break-even)")
    return fails


def _md_table(header, rows):
    print(" | ".join(header))
    print(" | ".join("--" for _ in header))
    for r in rows:
        print(" | ".join(r))
    print()


def _fmt_pct(v):
    if v >= 0.99995:
        return "100%"
    if v >= 0.9995:
        return "99.9%"
    if v >= 0.995:
        return f"{100 * v:.1f}%"
    if v < 0.00005:
        return "0%"
    if v < 0.0995:
        return f"{100 * v:.2f}%" if v < 0.00995 else f"{100 * v:.1f}%"
    return f"{100 * v:.0f}%"


def _fmt_ratio(v):
    if v > 10000:
        return "*"
    if v < 0.995:
        return f"{v:.2f}"
    if v < 9.95:
        return f"{v:.1f}"
    return f"{v:,.0f}"


DS_ROWS_BCH = (1, 2, 3, 4, 5, 6, 8, 10)
DS_ROWS_NEW = (1, 2, 3, 5, 7, 8, 10, 20, 30, 39, 40, 50, 60, 80, 100)


def report_ds_tables(BCH_FIN, BCH_TPB, NEW_FIN, NEW_TPB, bch_mode, new_mode,
                     configs):
    """The double-spend tables of security.md, as Markdown."""
    print("\n" + "=" * 96)
    print("Double-spend race: tables for security.md (Markdown)")
    print("=" * 96)
    qhead = [f"q = {DS_TABLE_Q[0]:.2f}"] + [f"{q:.2f}" for q in DS_TABLE_Q[1:]]
    sides = (("today's rule", BCH_FIN, BCH_TPB, bch_mode, DS_ROWS_BCH),
             ("the CHIP's rule", NEW_FIN, NEW_TPB, new_mode, DS_ROWS_NEW))

    for name, fin, tpb, mode, waits in sides:
        waits = [z for z in waits if z <= fin]
        print(f"\nSuccess probability, {name} on {chain_label(tpb)}; "
              f"z = confirmations waited, a = blocks needed at release\n")
        _md_table(["z", "a"] + qhead, [
            [str(z), str(penalty_blocks(z, tpb, mode))] +
            [_fmt_pct(doubleSpendRace(q, z, fin, True, tpb, mode))
             for q in DS_TABLE_Q] for z in waits])
    for name, fin, tpb, mode, waits in sides:
        waits = [z for z in waits if z <= fin]
        print(f"\nBreak-even X / C, {name} on {chain_label(tpb)} "
              f"(* above 10,000)\n")
        _md_table(["z"] + qhead, [
            [str(z)] +
            [_fmt_ratio(doubleSpendBreakEven(q, z, fin, True, tpb, mode))
             for q in DS_TABLE_Q] for z in waits])

    print("\nToday's rule against the CHIP's rule\n")
    xs = list(np.linspace(0.01, 0.99, 197))
    rows = []
    for a, b in configs:
        ft = lambda q, a=a: doubleSpendRace(q, a, BCH_FIN, True, BCH_TPB,
                                            bch_mode)
        fc = lambda q, b=b: doubleSpendRace(q, b, NEW_FIN, True, NEW_TPB,
                                            new_mode)
        row = [f"{a} vs {b}"]
        for q in HEADLINE_Q:
            row += [f"{ft(q):.4f}", f"{fc(q):.4f}"]
        ca = {"fn": ft, "ys": [ft(q) for q in xs]}
        cb = {"fn": fc, "ys": [fc(q) for q in xs]}
        cr = true_crossings(xs, ca, cb, eps=1e-6)
        if cr:
            row += [", ".join(f"{q:.2%}" for q, _y in cr),
                    ", ".join(f"{y:.4f}" for _q, y in cr)]
        else:
            row += ["never", ""]
        rows.append(row)
    head = ["Wait"]
    for q in HEADLINE_Q:
        head += [f"Today at {q:.0%}", f"CHIP at {q:.0%}"]
    _md_table(head + ["Curves cross at", "Success at the crossing"], rows)



# ============================================================
# CSV output (one file per series, mirroring the plot filenames)
# ============================================================
def out_path(series, ext, out_dir=".", suffix=""):
    return os.path.join(out_dir, f"{series['tag']}{suffix}.{ext}")


def write_csv(series, out_dir=".", suffix=""):
    path = out_path(series, "csv", out_dir, suffix)
    x, curves = series["x"], series["curves"]
    with open(path, "w") as f:
        # Labels contain commas, so the header fields are quoted.
        f.write("hash," + ",".join('"' + c["label"].replace('"', '""') + '"'
                                   for c in curves) + "\n")
        for i in range(len(x)):
            row = [f"{x[i]:.6f}"] + [f"{c['ys'][i]:.6f}" for c in curves]
            f.write(",".join(row) + "\n")
    print(f"Points written to {path}")


# ============================================================
# Intercept report (all attacks; interpolation only)
# ============================================================
_LABEL_W = 66


def report_intercepts(series_list, x_targets, y_targets):
    print("\n" + "=" * 96)
    print("Intercepts (linear interpolation on the sampled grid)")
    print("=" * 96)

    xt = ", ".join(f"{v:g}" for v in x_targets)
    yt = ", ".join(f"{v:g}" for v in y_targets)

    for s in series_list:
        x = s["x"]
        print(f"\n  [{s['name']}]")

        print("\n    x = y  (success == attacker hash; fixed point)")
        for c in s["curves"]:
            r = crossing(x, c["ys"], x)
            val = f"q={r:.4f} ({r:.2%})" if r is not None else "none on (0, 1)"
            print(f"      {c['label']:{_LABEL_W}s}: {val}")

        print(f"\n    x in {{{xt}}}  (success at given attacker hash)")
        for c in s["curves"]:
            vals = "  ".join(f"{v:g}->{eval_at(x, c['ys'], v):.4f}"
                             for v in x_targets)
            print(f"      {c['label']:{_LABEL_W}s}: {vals}")

        print(f"\n    y in {{{yt}}}  (attacker hash for given success)")
        for c in s["curves"]:
            parts = []
            for y in y_targets:
                r = crossing(x, c["ys"], y)
                parts.append(f"{y:g}->" +
                             (f"{r:.4f}" if r is not None else "n/r"))
            print(f"      {c['label']:{_LABEL_W}s}: " + "  ".join(parts))


# ============================================================
# 10-min vs 1-min comparison (per pair, tiled sign segments)
# ============================================================
# d = y_10min - y_1min, so d > 0 means the attack succeeds less often on the
# 1-min chain.
_REL_TXT = {1: "1-min safer", 0: "equal", -1: "10-min safer"}
_REL_SHORT = {1: "1min", 0: "eq", -1: "10min"}


def _classify(d, tol):
    if d > tol:
        return 1
    if d < -tol:
        return -1
    return 0


def signed_segments(xs, ya, yb, tol=1e-6):
    """
    Partition [xs[0], xs[-1]] by the sign of d = ya - yb. Each crossing is
    interpolated once and reused as the shared boundary of adjacent
    segments, so the ranges tile exactly (no gaps, no overlaps).
    """
    n = len(xs)
    d = [ya[i] - yb[i] for i in range(n)]
    bounds = [xs[0]]
    signs = []
    cur = _classify(d[0], tol)
    for i in range(1, n):
        c = _classify(d[i], tol)
        if c != cur:
            d0, d1 = d[i - 1], d[i]
            if d0 == 0.0:
                xb = xs[i - 1]
            elif d1 == 0.0:
                xb = xs[i]
            elif d0 * d1 < 0.0:                 # genuine sign change
                xb = xs[i - 1] + (xs[i] - xs[i - 1]) * (d0 / (d0 - d1))
            else:                               # tol-band edge, no root in span
                xb = 0.5 * (xs[i - 1] + xs[i])
            xb = min(max(xb, xs[i - 1]), xs[i]) # keep bounds monotone
            bounds.append(xb)
            signs.append(cur)
            cur = c
    signs.append(cur)
    bounds.append(xs[-1])
    assert all(bounds[k] <= bounds[k + 1] for k in range(len(bounds) - 1)), bounds
    return [(signs[k], bounds[k], bounds[k + 1]) for k in range(len(signs))]


def _print_series_compare(series, tol, indent="  "):
    if not series["pairs"]:
        return
    print(f"\n{indent}[{series['name']}]")
    xs = series["x"]
    for pid, ca, cb in series["pairs"]:
        ya, yb = ca["ys"], cb["ys"]
        segs = signed_segments(xs, ya, yb, tol)

        print(f"\n{indent}  {pid}:")
        print(f"{indent}    10-min: {ca['label']}")
        print(f"{indent}    1-min : {cb['label']}")
        print(f"{indent}    {'x range':>17}  {'relation':<12}  "
              f"{'y_10min @ lo -> hi':>22}  {'y_1min @ lo -> hi':>22}")
        for sign, xlo, xhi in segs:
            a_lo, a_hi = eval_at(xs, ya, xlo), eval_at(xs, ya, xhi)
            b_lo, b_hi = eval_at(xs, yb, xlo), eval_at(xs, yb, xhi)
            print(f"{indent}    [{xlo:6.2%}, {xhi:6.2%}]  "
                  f"{_REL_TXT[sign]:<12}  "
                  f"{a_lo:9.4f} -> {a_hi:8.4f}  "
                  f"{b_lo:9.4f} -> {b_hi:8.4f}")

        bounds = [segs[0][1]] + [seg[2] for seg in segs]
        print(f"\n{indent}    boundaries:")
        print(f"{indent}      {'x':>9}  {'y_10min':>9}  {'y_1min':>9}  "
              f"{'d = 10min - 1min':>17}")
        for xe in bounds:
            a = eval_at(xs, ya, xe)
            b = eval_at(xs, yb, xe)
            print(f"{indent}      {xe:9.2%}  {a:9.4f}  {b:9.4f}  {a - b:17.2e}")


def _compact_compare(series, tol):
    out = []
    xs = series["x"]
    for pid, ca, cb in series["pairs"]:
        segs = signed_segments(xs, ca["ys"], cb["ys"], tol)
        body = " ".join(f"{_REL_SHORT[s]}[{lo:.2%},{hi:.2%}]"
                        for s, lo, hi in segs)
        out.append(f"{pid}: {body}")
    return out


def report_compare(series_list, tol=1e-6):
    print("\n" + "=" * 96)
    print("10-min vs 1-min success comparison (d = y_10min - y_1min; "
          "interpolated on the grid)")
    print("=" * 96)
    for s in series_list:
        _print_series_compare(s, tol)

    print("\n" + "-" * 96)
    print("Compact summary:")
    for s in series_list:
        for line in _compact_compare(s, tol):
            print(f"  [{s['name']}] {line}")


# ============================================================
# Headline report (model evaluated directly, not interpolated)
# ============================================================
HEADLINE_Q = (0.33, 0.50, 0.67)
HEADLINE_Y = (0.10, 0.50)
# "Strictly below" needs a tolerance, because both curves tend to 0 and to 1
# together. 1e-6 is the numerical statement; 1e-3 is what is visible at a
# tenth of a percentage point.
HEADLINE_TOLS = (1e-6, 1e-3)


def _bisect(g, lo, hi, iters=48):
    """Root of g on [lo, hi] by bisection; None unless g changes sign."""
    glo, ghi = g(lo), g(hi)
    if glo == 0.0:
        return lo
    if ghi == 0.0:
        return hi
    if (glo < 0.0) == (ghi < 0.0):
        return None
    for _ in range(iters):
        mid = 0.5 * (lo + hi)
        gm = g(mid)
        if (gm < 0.0) == (glo < 0.0):
            lo, glo = mid, gm
        else:
            hi = mid
    return 0.5 * (lo + hi)


def hash_for_success(curve, xs, level):
    """
    Attacker hash at which the curve reaches `level`, on the model. Returns
    None if the level is not reached by xs[-1], and xs[0] if the curve is
    already at or above it there.
    """
    if curve["fn"](xs[0]) >= level:
        return xs[0]
    return _bisect(lambda q: curve["fn"](q) - level, xs[0], xs[-1])


def refined_segments(xs, ca, cb, tol):
    """
    signed_segments() with each boundary re-solved on the model itself. A
    boundary between a 'safer' range and an 'equal' range is where |d| = tol;
    a boundary between two opposite 'safer' ranges is a true crossing, d = 0.
    Returns [(sign, lo, hi)].
    """
    segs = signed_segments(xs, ca["ys"], cb["ys"], tol)

    def d(q):
        return ca["fn"](q) - cb["fn"](q)

    bounds = [segs[0][1]]
    for k in range(len(segs) - 1):
        s0, s1 = segs[k][0], segs[k + 1][0]
        xb = segs[k][2]
        # signed_segments() puts each boundary inside the grid cell where the
        # classification changes, so that cell is the bracket. Bracketing
        # wider could pick up the root of a neighbouring transition.
        i = min(max(bisect.bisect_left(xs, xb), 1), len(xs) - 1)
        lo, hi = xs[i - 1], xs[i]
        if s0 != 0 and s1 != 0:
            r = _bisect(d, lo, hi)
        else:
            side = s0 if s0 != 0 else s1         # the non-equal neighbour
            r = _bisect(lambda q: side * d(q) - tol, lo, hi)
        r = xb if r is None else r
        bounds.append(max(r, bounds[-1]))        # keep the ranges tiling
    bounds.append(max(segs[-1][2], bounds[-1]))
    return [(segs[k][0], bounds[k], bounds[k + 1]) for k in range(len(segs))]


def true_crossings(xs, ca, cb, eps=1e-9):
    """
    Points where the two curves genuinely cross (d changes sign), solved on
    the model: [(q, success at q)]. Grid points with |d| <= eps are skipped,
    so the saturated ends, where both curves are 0 or 1, yield nothing.
    """
    def d(q):
        return ca["fn"](q) - cb["fn"](q)

    out = []
    last = None                                   # (x, sign) of last |d| > eps
    for x, ya, yb in zip(xs, ca["ys"], cb["ys"]):
        sg = _classify(ya - yb, eps)
        if sg == 0:
            continue
        if last is not None and last[1] != sg:
            r = _bisect(d, last[0], x)
            if r is not None:
                out.append((r, ca["fn"](r)))
        last = (x, sg)
    return out


def _headline_curve_row(curve, xs, tag):
    at = "  ".join(f"q={q:.2f}: {curve['fn'](q):.4f}" for q in HEADLINE_Q)
    need = []
    for y in HEADLINE_Y:
        r = hash_for_success(curve, xs, y)
        if r is None:
            txt = "not reached"
        elif r == xs[0]:
            txt = f"at or below q={r:.4f}"
        else:
            txt = f"q={r:.4f}"
        need.append(f"{y:.0%} success: {txt}")
    print(f"      {tag:<7} {curve['label']}")
    print(f"              success at   {at}")
    print(f"              hash needed  " + "  ".join(need))


def report_headline(series_list):
    print("\n" + "=" * 96)
    print("Headline numbers (the model evaluated at the stated point; "
          "not interpolated)")
    print("=" * 96)
    for s in series_list:
        xs = s["x"]
        print(f"\n  [{s['name']}]   hash range examined: "
              f"[{xs[0]:.2%}, {xs[-1]:.2%}]")
        for pid, ca, cb in s["pairs"]:
            print(f"\n    {pid}:")
            _headline_curve_row(ca, xs, "10-min")
            _headline_curve_row(cb, xs, "1-min")
            for tol in HEADLINE_TOLS:
                segs = refined_segments(xs, ca, cb, tol)
                body = "; ".join(f"[{lo:.2%}, {hi:.2%}] {_REL_TXT[sg]}"
                                 for sg, lo, hi in segs)
                print(f"      ranges, |d| > {tol:g}: {body}")
            below = [(lo, hi) for sg, lo, hi in segs if sg == 1]
            above = [(lo, hi) for sg, lo, hi in segs if sg == -1]
            fmt = lambda rs: (", ".join(f"{lo:.2%} to {hi:.2%}"
                                        for lo, hi in rs) if rs else "nowhere")
            print(f"      1-min curve below the 10-min curve by more than "
                  f"{HEADLINE_TOLS[-1]:g}: {fmt(below)}")
            print(f"      1-min curve above the 10-min curve by more than "
                  f"{HEADLINE_TOLS[-1]:g}: {fmt(above)}")
            crossings = true_crossings(xs, ca, cb)
            if crossings:
                for q, y in crossings:
                    print(f"      curves cross at q={q:.4f} ({q:.2%}), "
                          f"success {y:.4f}")
            else:
                print("      curves do not cross inside the examined range")


def report_sweep(args, BCH_FIN, BCH_TPB, NEW_FIN, NEW_TPB, modes,
                 convention="fork"):
    print("\n" + "=" * 96)
    print("Edge-stability sweep (fork-matching attack)")
    print("=" * 96)
    for npts in args.sweep:
        x = list(np.linspace(0.01, 0.99, npts))
        s = build_fork_matching(x, BCH_FIN, BCH_TPB, NEW_FIN, NEW_TPB, modes,
                                convention)
        print(f"\n  n-points = {npts}")
        for line in _compact_compare(s, args.tol):
            print(f"    {line}")


# ============================================================
# Plots
# ============================================================
def force_grid_010(ax):
    ax.xaxis.set_major_locator(ticker.MultipleLocator(0.1))
    ax.yaxis.set_major_locator(ticker.MultipleLocator(0.1))


def plot_series(series, out_dir=".", suffix=""):
    curves = series["curves"]
    # Four curves (the default fork-matching figure) leave the upper left
    # empty. Anything busier has no corner that is free at every embargo, so
    # its legend goes under the axes.
    many = len(curves) > 4
    rows = (len(curves) + 1) // 2
    fig = pyplot.figure(figsize=(10, 7 + (0.21 * rows if many else 0)))
    ax = fig.add_subplot()
    ax.grid(color=(0.85, 0.85, 0.85), linewidth=0.6)
    ax.set_axisbelow(True)
    force_grid_010(ax)
    ax.set_xlim(0.0, 1.0)
    ax.set_ylim(-0.02, 1.02)
    ax.set_xlabel('Attacker hash proportion', fontsize=14)
    ax.set_ylabel('Success probability', fontsize=14)

    for c in series["curves"]:
        ax.plot(series["x"], c["ys"], color=c["color"],
                linestyle=c["ls"], linewidth=c["lw"], label=c["label"])

    ax.set_title(series["title"], fontsize=13)
    if many:
        fig.legend(*ax.get_legend_handles_labels(), loc="lower center",
                   ncol=2, fontsize=9 if len(curves) > 8 else 10,
                   frameon=False, handlelength=3.2)
        foot = (0.21 * rows + 0.1) / fig.get_figheight()
        pyplot.tight_layout(rect=(0, foot, 1, 1))
    else:
        ax.legend(fontsize=10, loc="upper left")
        pyplot.tight_layout()
    fname = out_path(series, "png", out_dir, suffix)
    pyplot.savefig(fname, dpi=150)
    pyplot.close(fig)
    print(f"Plot saved to {fname}")


# ============================================================
# CLI
# ============================================================
def parking_spec(s):
    """
    Parse --parking: a comma-separated list of mode names and/or set aliases
    ('chip4', 'chip2,chip3', 'all', 'chip34'). Returns modes in the order
    given, expanded, de-duplicated.
    """
    toks = [t.strip().lower() for t in s.split(",") if t.strip()]
    if not toks:
        raise argparse.ArgumentTypeError("empty --parking list")
    out = []
    for t in toks:
        if t in PARKING_SETS:
            members = PARKING_SETS[t]
        elif t in PARKING_MODES:
            members = (t,)
        else:
            raise argparse.ArgumentTypeError(
                f"unknown parking mode or set: {t!r} "
                f"(modes: {', '.join(PARKING_MODES)}; "
                f"sets: {', '.join(PARKING_SETS)})")
        for m in members:
            if m not in out:
                out.append(m)
    return out


def single_mode(s):
    """Parse --bch-parking / --new-parking: exactly one mode name."""
    t = s.strip().lower()
    if t == "flatratio":
        t = "flatratio32"
    if t not in PARKING_MODES:
        raise argparse.ArgumentTypeError(
            f"unknown parking mode: {s!r} (one of: {', '.join(PARKING_MODES)})")
    return t


def resolve_modes(spec):
    """Programmatic form of --parking parsing (used by callers/tests)."""
    return spec if isinstance(spec, list) else parking_spec(spec)


def resolve_pairs(parking=None, bch_parking=None, new_parking=None):
    """
    The (10-min mode, 1-min mode) pairs a run compares.

      nothing given                 today vs the CHIP: [(chip1, flatratio8)]
      --bch-parking / --new-parking that single pair, the missing side
                                    taking its default
      --parking LIST                each mode against itself
      --parking LIST --bch-parking B   B on the 10-min chain against every
                                    mode of LIST on the 1-min chain
    """
    if parking is not None and new_parking is not None:
        raise ValueError("--parking and --new-parking are mutually exclusive: "
                         "--parking already names the 1-min rule(s)")
    if parking is not None:
        if bch_parking is None:
            return [(m, m) for m in parking]
        return [(bch_parking, m) for m in parking]
    return [(bch_parking or STATUS_QUO_MODE, new_parking or CHIP_MODE)]


def parse_args(argv=None):
    ap = argparse.ArgumentParser(
        description="Stone fork-matching / double-spend comparison. With no "
                    "options: today's rule on 10-min blocks against the "
                    "CHIP's rule on 1-min blocks, `fork` convention.")
    ap.add_argument("--bch-parking", type=single_mode, default=None,
                    metavar="MODE",
                    help="parking rule on the 10-min chain (default: "
                         f"{STATUS_QUO_MODE}, today's count-keyed tiers; with "
                         "--parking alone, each listed mode instead)")
    ap.add_argument("--new-parking", type=single_mode, default=None,
                    metavar="MODE",
                    help="parking rule on the 1-min chain (default: "
                         f"{CHIP_MODE}, the CHIP's rule: P = D/8 below 2400 "
                         "ticks, P = D from 2400). Not with --parking.")
    ap.add_argument("--parking", type=parking_spec, default=None,
                    metavar="MODE[,MODE...]",
                    help="several rules at once, comma-separated. Alone: "
                         "each mode is paired with itself on both chains. "
                         "With --bch-parking: that rule on the 10-min chain "
                         "against every listed mode on the 1-min chain "
                         "(`--bch-parking chip1 --parking all` = today "
                         "against every candidate). "
                         "chip1 = count-keyed tiers (today's rule; on 1-min "
                         "blocks the unscaled control); flatratio8 = fixed "
                         "1/8 P/D then 2x (the CHIP's rule). Earlier "
                         "candidates, no longer proposed: wip1 = "
                         "window-halving port; chip2 = tick-scaled tiers; "
                         "halfblock = fixed 1/2 block then 2x; flatratio32 = "
                         "fixed 1/32 P/D then 2x; chip3 = parabola; chip4 = "
                         "linear with a 1/32 floor. "
                         f"Sets: {', '.join(PARKING_SETS)} "
                         "('all' = every mode; 'flatratio' aliases "
                         "flatratio32).")
    ap.add_argument("--fork-dies-convention", choices=("main", "fork"),
                    default="fork",
                    help="which chain's depth keys the abandonment test "
                         "(default: fork). 'fork' is the symmetric two-sided "
                         "reading: the defender is the fork and the penalty "
                         "is keyed on its own span, which is what a node "
                         "computes; the specification's numbers use it. "
                         "'main' is Stone's inherited reading, where the "
                         "penalty is evaluated on the MAIN chain's depth even "
                         "when asking whether the fork's own nodes give up; "
                         "it is kept because every published Stone pin was "
                         "computed under it. Under 'fork' Stone's parking "
                         "pins are reported as INFO and then scored in a "
                         "second validation pass under 'main'. "
                         "penalty_blocks (and so the double-spend series) is "
                         "defender-keyed and unaffected either way.")
    ap.add_argument("--continue-on-fail", "--keep-going",
                    action="store_true", dest="continue_on_fail",
                    help="report verification failures and continue anyway, "
                         "so the series, plots and reports are still produced. "
                         "Exit status stays nonzero. The two failure classes "
                         "differ: a Stone-pin disagreement can be a "
                         "convention artifact, while a parking-validation "
                         "failure means the integer shortcuts disagree with "
                         "the exact rationals and the model output cannot be "
                         "trusted.")
    ap.add_argument("--ds-model", choices=("race", "stone"), default="race",
                    help="double-spend model (default: race). 'race' is the "
                         "exact block-by-block race, in which the attacker "
                         "wins only once the honest chain has reached the "
                         "wait and he holds the blocks parking asks at that "
                         "depth (doubleSpendRace). 'stone' is the port of "
                         "Stone's limited double spend used up to v1.1.0, "
                         "kept to reproduce those numbers; see its docstring "
                         "for how it differs.")
    ap.add_argument("--ds-tables", action="store_true",
                    help="print the double-spend success and break-even "
                         "tables of security.md as Markdown (first pair of "
                         "rules; always the race model)")
    ap.add_argument("--bch-fin", type=int, default=10)
    ap.add_argument("--bch-tpb", type=int, default=600)
    ap.add_argument("--new-fin", type=int, default=100)
    ap.add_argument("--new-tpb", type=int, default=60)
    ap.add_argument("--n-points", type=int, default=160)
    ap.add_argument("--x-targets", type=float, nargs="+",
                    default=[0.1, 0.33, 0.5, 0.67, 0.9],
                    help="attacker-hash values for the x-intercept report")
    ap.add_argument("--y-targets", type=float, nargs="+",
                    default=[0.1, 0.33, 0.5, 0.67, 0.9],
                    help="success values for the y-intercept report")
    ap.add_argument("--tol", type=float, default=1e-6,
                    help="equality tolerance for the 10-min vs 1-min "
                         "comparison")
    ap.add_argument("--sweep", type=int, nargs="+", default=None,
                    help="re-report fork-matching comparison edges at these "
                         "--n-points resolutions (slow at high values)")
    ap.add_argument("--csv", action="store_true",
                    help="write one points CSV per series")
    ap.add_argument("--no-plots", action="store_true",
                    help="skip PNG generation (numbers only)")
    ap.add_argument("--out-dir", default=".",
                    help="directory for the PNG and CSV files (default: the "
                         "current directory)")
    ap.add_argument("--suffix", default="",
                    help="appended to every output file name before the "
                         "extension, e.g. `--suffix _all` writes "
                         "fork_attack_plot_all.png (default: none)")
    args = ap.parse_args(argv)
    try:
        args.pairs = resolve_pairs(args.parking, args.bch_parking,
                                   args.new_parking)
    except ValueError as e:
        ap.error(str(e))
    return args


def repro_command(args):
    parts = ["python3", "stone_all_attacks.py"]
    if args.parking is not None:
        if args.bch_parking is not None:
            parts += ["--bch-parking", args.bch_parking]
        parts += ["--parking", ",".join(args.parking)]
    else:
        parts += ["--bch-parking", args.pairs[0][0],
                  "--new-parking", args.pairs[0][1]]
    parts += ["--fork-dies-convention", args.fork_dies_convention,
              "--bch-fin", str(args.bch_fin), "--bch-tpb", str(args.bch_tpb),
              "--new-fin", str(args.new_fin), "--new-tpb", str(args.new_tpb),
              "--n-points", str(args.n_points),
              "--x-targets", *[f"{v:g}" for v in args.x_targets],
              "--y-targets", *[f"{v:g}" for v in args.y_targets],
              "--tol", f"{args.tol:g}"]
    if args.ds_model != "race":
        parts += ["--ds-model", args.ds_model]
    if args.ds_tables:
        parts.append("--ds-tables")
    if args.continue_on_fail:
        parts.append("--continue-on-fail")
    if args.sweep:
        parts += ["--sweep", *[str(v) for v in args.sweep]]
    if args.csv:
        parts.append("--csv")
    if args.no_plots:
        parts.append("--no-plots")
    if args.out_dir != ".":
        parts += ["--out-dir", args.out_dir]
    if args.suffix:
        parts += ["--suffix", args.suffix]
    return " ".join(parts)


# ============================================================
# Main
# ============================================================
def main():
    args = parse_args()
    pairs = args.pairs
    convention = args.fork_dies_convention
    # Every distinct mode in play, 10-min side first, for the validation.
    modes = list(dict.fromkeys([b for b, _n in pairs] + [n for _b, n in pairs]))

    BCH_FIN, BCH_TPB = args.bch_fin, args.bch_tpb
    NEW_FIN, NEW_TPB = args.new_fin, args.new_tpb

    EMBARGO_CONFIGS = [(1, 1), (1, 10), (2, 20), (3, 30), (4, 40), (5, 50),
                       (6, 60), (10, 100)]

    print("=" * 96)
    print("Stone fork-matching / double-spend comparison")
    print(f"reproduce: {repro_command(args)}")
    print("compared (10-min chain vs 1-min chain):")
    for bch_mode, new_mode in pairs:
        print(f"  {curve_label(bch_mode, BCH_TPB)}   vs   "
              f"{curve_label(new_mode, NEW_TPB)}")
    print(f"fork-dies convention: {convention}")
    print(f"double-spend model: {args.ds_model}")
    if args.continue_on_fail:
        print("continue-on-fail: enabled (verification failures are non-fatal)")
    print("=" * 96)

    verify_failures = verify_stone(modes, convention, args.continue_on_fail)
    if convention != "main":
        # Stone's published parking pins only hold under the main-keyed
        # reading. Score them there on every run, so a run under `fork` still
        # proves the port against the publication. Today's rule is always
        # included: it is the rule Stone modelled.
        print("Stone's published parking pins, scored under the convention "
              "they were computed with:")
        pin_modes = list(dict.fromkeys(
            [STATUS_QUO_MODE] + [m for m in modes
                                 if m in _STONE_EQUIV["main"]]))
        verify_failures += verify_stone(pin_modes, "main",
                                        args.continue_on_fail)
    verify_failures += verify_parking(args.continue_on_fail)
    verify_failures += verify_double_spend(args.continue_on_fail)
    if verify_failures:
        print("=" * 96)

    x_fork = list(np.linspace(0.01, 0.99, args.n_points))
    series_list = [
        build_fork_matching(x_fork, BCH_FIN, BCH_TPB, NEW_FIN, NEW_TPB, pairs,
                            convention)
    ]
    print(f"  built: {series_list[-1]['name']}")

    for bch_embargo, new_embargo in EMBARGO_CONFIGS:
        series_list.append(build_double_spend(
            BCH_FIN, BCH_TPB, bch_embargo,
            NEW_FIN, NEW_TPB, new_embargo, args.n_points, pairs,
            args.ds_model))
        print(f"  built: {series_list[-1]['name']}")

    if not args.no_plots or args.csv:
        os.makedirs(args.out_dir, exist_ok=True)

    if not args.no_plots:
        print()
        for s in series_list:
            plot_series(s, args.out_dir, args.suffix)

    if args.csv:
        print()
        for s in series_list:
            write_csv(s, args.out_dir, args.suffix)

    report_intercepts(series_list, args.x_targets, args.y_targets)
    report_compare(series_list, tol=args.tol)
    report_headline(series_list)

    if args.ds_tables:
        report_ds_tables(BCH_FIN, BCH_TPB, NEW_FIN, NEW_TPB,
                         pairs[0][0], pairs[0][1], EMBARGO_CONFIGS)

    if args.sweep:
        report_sweep(args, BCH_FIN, BCH_TPB, NEW_FIN, NEW_TPB, pairs,
                     convention)

    if verify_failures:
        print("\n" + "=" * 96)
        print(f"{verify_failures} verification failure(s). Artifacts written "
              f"above are exploratory, not pinned.")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
