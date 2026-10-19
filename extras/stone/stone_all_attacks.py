#!/usr/bin/env python3
"""
Fork-matching and double-spend attack probability comparison.

Ports Stone's models from "Attacks Against Auto-finalization and
Fork Parking" with tick-based parking, comparing BCH (10-min blocks)
against a 1-min block time with wall-clock-scaled parameters.

Five parking penalty shapes coexist and are selected with --parking:
  chip1 : CHIP-1, the height-keyed Amaury staircase run verbatim: keyed on
          block count, so the 2x rule lands at 4 blocks (d = 240 at 60
          ticks). A CONTROL, not the proposal.
  wip1  : the tick-keyed window-halving port: emulated depth floor(d/600),
          penalty D/2 at depth 1 and (D - 600rho)/2 at depths 2-3. Linear
          segments that collide at d = 1200.
  chip2 : CHIP-2, the legacy banded schedule stretched to ticks (matches
          Stone at 600 ticks): <600 -> 1/2 block, 600-1799 -> 300/tpb,
          1800-2399 -> 600/tpb, >=2400 -> m/2 (2x rule).
  jump  : the flat-then-jump fix: a single 1/2 block for every d < 2400,
          then the 2x rule. Drift-proof (nothing sits flush on a whole-block
          boundary) but non-monotone in P/D, which is why it is not the
          proposal. Deliberately NOT legacy-equivalent at 600 ticks: it
          replaces the depth-3 one-block tier with a half block.
  chip3 : CHIP-3, the continuous ramp P = D*(clamp(d,600,2400)/2400)^2.
          Continuous; r = 1/16 below 600 ticks, r = 1 from 2400.
  all   : evaluate and plot all five (quintuples runtime).
  chip23: the two CHIP curves chip2 + chip3.

At **600-tick granularity chip1, wip1, chip2, and chip3 are equivalent once
the parking requirement is rounded to whole blocks** (they differ only as
real-valued lags). This is asserted, not merely claimed, by verify_parking();
it is why the BCH curve may be drawn with any of those four modes. jump is
the exception, and its single depth-3 difference is pinned explicitly. On a
60-tick chain chip1 and chip2 are CONTROLS (the legacy rule), not the
proposal.

Every attack is a "series" (name/title/tag/x/curves). Each curve carries
its label, sampled values, a callable, its plot style, and a (pair, role)
tag so the BCH / 1-min companions can be compared; plots, CSV, intercept
report, and comparison report all iterate the same list.

Reports (console):
  - Stone pins (verified: analytic anchors + published figures),
  - parking equivalence + exact-arithmetic self-test (hard failures),
  - intercepts per series: x = y, x in --x-targets, y in --y-targets,
  - BCH vs 1-min comparison: hash ranges where the two schemes are equal,
    where 1-min is safer, and where BCH is safer, with both curves sampled
    at each range boundary.
  - double-spend figures: the analytic "Satoshi" baseline is the UNBOUNDED
    gambler's-ruin form (no finalization cutoff), while the simulated curves
    are bounded by the simulation horizon. See doublespendAttack()'s docstring
    before comparing the two; part of the vertical gap is the model.
CSV is written per series only with --csv.

Generates (unless --no-plots):
  fork_attack_plot.png
  double_spend_plot_<old>_<new>.png

Reproducibility: the exact command line is echoed at the top of the run.
A --sweep N... option re-reports the comparison edges at several grid
resolutions (slow at high N) to confirm edge stability.
"""

import argparse
import math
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
# Both the band selection and the penalty magnitude key on the main chain's
# depth m; the fork's length f enters only as the "how far behind" quantity.
#
#   chip1     : height-keyed staircase; bands key on block count m (tpb
#               unused by design), so the 2x rule lands at depth 4.
#   wip1      : window-halving; emulated depth floor(d/600); P = m/2 at
#               emulated depth 1, (m - 600/tpb)/2 at depths 2-3.
#   chip2     : legacy banded lag: <600 -> 1/2 block, 600-1799 ->
#               300/tpb, 1800-2399 -> 600/tpb, >=2400 -> D (2x rule).
#   jump      : flat 1/2 block for every d < 2400, then D (2x rule).
#   chip3     : P = D * r(d),  r(d) = (clamp(d,600,2400)/2400)^2.
#
# All are evaluated in exact integers; the float forms floor(m*(1+r))
# and m - lag are NOT reliable when the argument is integral/near-integral.

_DEN = 5_760_000   # 2400^2

# Display/plot metadata for the parking modes. Each mode gets a distinct
# linestyle; the role colour (BCH blue / 1-min red) is applied by the series
# builders, so all five shapes stay distinguishable within each role.
MODE_LABELS = {
    "chip1": "CHIP-1 (height-keyed)",
    "wip1": "wip1 (tick-keyed)",
    "chip2": "CHIP-2 (tick-scaled)",
    "jump": "jump (flat 1/2, then 2x)",
    "chip3": "CHIP-3 (parabola)",
}
MODE_STYLE = {
    "chip1": (":", 1.5),
    "wip1": ("--", 1.5),
    "chip2": ("-.", 1.6),
    "jump": ((0, (4, 1, 1, 1, 1, 1)), 1.5),
    "chip3": ("-", 2.0),
}


def _clamped_d2(d):
    """clamp(d, 600, 2400) squared (the parabola's d^2 term)."""
    cd = min(max(d, 600), 2400)
    return cd * cd


def fork_dies(m, f, ticks_per_block, parking_mode="chip3"):
    """
    True if a fork of length f lagging a main chain of depth m has fallen
    far enough behind that its own nodes abandon it (Stone two-sided model,
    keyed on main depth m).  Equivalent to f < m - lag, in exact integers.
    """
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

    if parking_mode == "jump":
        # Flat half-block for every depth below the lock-in, then the 2x rule.
        # No tier sits flush against a whole-block boundary, so drift cannot
        # round the requirement either way -- but P/D falls, so the rule is
        # non-monotone in the ratio that the criterion actually constrains.
        if d < 2400:
            return 2 * f < 2 * m - 1                       # f < m - 1/2
        return 2 * f < m                                   # f < m / 2

    if parking_mode == "chip3":
        # f < m / (1 + r), r = clamp(d,600,2400)^2 / 2400^2
        return f * (_DEN + _clamped_d2(d)) < m * _DEN

    raise ValueError(f"unknown parking mode: {parking_mode}")


def penalty_blocks(m, ticks_per_block, parking_mode="chip3"):
    """
    Minimum fork length f that overtakes a defending tip at main-chain depth
    m (the attacker wins iff f >= penalty_blocks). Exact integer arithmetic.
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

    if parking_mode == "jump":
        # Flat half-block below the lock-in, then the 2x rule.
        if d < 2400:
            return m + 1                                   # floor(m + 1/2) + 1
        return 2 * m + 1

    if parking_mode == "chip3":
        # f > m * (1 + r); f integer -> m + floor(m * r) + 1
        return m + (m * _clamped_d2(d)) // _DEN + 1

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
    if mode == "jump":
        extra = Fraction(1, 2) if d < 2400 else Fraction(m)
        return math.floor(Fraction(m) + extra) + 1
    if mode == "chip3":
        r = Fraction(_clamped_d2(d), _DEN)
        return math.floor(Fraction(m) * (1 + r)) + 1
    raise ValueError(mode)


def _fork_dies_ref(m, f, tpb, mode):
    d = m * tpb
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
    if mode == "jump":
        lag = Fraction(1, 2) if d < 2400 else Fraction(m, 2)
        return Fraction(f) < Fraction(m) - lag
    if mode == "chip3":
        r = Fraction(_clamped_d2(d), _DEN)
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
                         parking_mode="chip3"):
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
                dead = (fork_dies(m, f, ticks_per_block, parking_mode)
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

    No finalization cutoff, so an attacker who falls behind may keep racing and
    collect the tail past the recipient's release depth. This is therefore an
    upper envelope over horizons, not the model the double-spend tables in
    security.md tabulate (bounded I_q(m, m)) nor the DP curves below (bounded at
    the simulation horizon). Do not compare across these without naming which
    game each curve plays.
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
                                  parking_mode="chip3"):
    """Stone's limited double spend as a bottom-up DP (memoized)."""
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
# Series builders
# ============================================================
def make_curve(label, x, fn, color, ls, lw, pair=None, role=None):
    return {"label": label, "ys": [fn(q) for q in x], "fn": fn,
            "color": color, "ls": ls, "lw": lw, "pair": pair, "role": role}


def make_series(name, title, tag, x, curves):
    return {"name": name, "title": title, "tag": tag, "x": x, "curves": curves}


def build_fork_matching(x, BCH_FIN, BCH_TPB, NEW_FIN, NEW_TPB, modes):
    bch_block_min = BCH_TPB // 60
    new_block_min = NEW_TPB // 60
    curves = [
        make_curve(f'BCH {bch_block_min}-min, no parking', x,
                   lambda q: FinParkFork_TwoSided(q, BCH_FIN, False, BCH_TPB),
                   'b', '--', 1.2, pair="nopark", role="bch"),
        make_curve(f'{new_block_min}-min, no parking', x,
                   lambda q: FinParkFork_TwoSided(q, NEW_FIN, False, NEW_TPB),
                   'r', '--', 1.2, pair="nopark", role="new"),
    ]
    for mode in modes:
        ls, lw = MODE_STYLE.get(mode, ("-", 2.0))
        tag = MODE_LABELS.get(mode, mode)
        curves.append(make_curve(
            f'BCH {bch_block_min}-min, parking [{tag}] (fin={BCH_FIN})', x,
            lambda q, mode=mode: FinParkFork_TwoSided(
                q, BCH_FIN, True, BCH_TPB, mode), 'b', ls, lw,
            pair=f"park:{mode}", role="bch"))
        curves.append(make_curve(
            f'{new_block_min}-min, parking [{tag}] (fin={NEW_FIN})', x,
            lambda q, mode=mode: FinParkFork_TwoSided(
                q, NEW_FIN, True, NEW_TPB, mode), 'r', ls, lw,
            pair=f"park:{mode}", role="new"))

    title = (f'Fork-Matching Attack: BCH {bch_block_min}-min {BCH_FIN}-block '
             f'vs {new_block_min}-min {NEW_FIN}-block finalization')
    return make_series("Fork-matching attack", title, "fork_attack_plot",
                       x, curves)


def build_double_spend(BCH_FIN, BCH_TPB, BCH_EMBARGO,
                       NEW_FIN, NEW_TPB, NEW_EMBARGO, n_points, modes):
    bch_block_min = BCH_TPB // 60
    new_block_min = NEW_TPB // 60
    x = list(np.linspace(0.01, 0.9, n_points))

    curves = []
    if BCH_EMBARGO == NEW_EMBARGO:
        curves.append(make_curve(
            f'Satoshi, unbounded ({BCH_EMBARGO}-block embargo, any block time)', x,
            lambda q: doublespendAttack(BCH_EMBARGO, q), 'g', '-', 2.0))
    else:
        curves.append(make_curve(
            f'Satoshi, unbounded ({BCH_EMBARGO}-block embargo, {bch_block_min}-min)', x,
            lambda q: doublespendAttack(BCH_EMBARGO, q), 'g', '-', 2.0))
        curves.append(make_curve(
            f'Satoshi, unbounded ({NEW_EMBARGO}-block embargo, {new_block_min}-min)', x,
            lambda q: doublespendAttack(NEW_EMBARGO, q), 'g', '--', 2.0))

    # Bounded games: these stop at the simulation horizon (maxDepth, doubled
    # when parking is on) and apply the parking penalty at each depth. The
    # unbounded Satoshi baseline above does neither, so part of the vertical
    # gap to it is the model rather than the schedule.
    curves.append(make_curve(
        f'BCH {bch_block_min}-min, no parking', x,
        lambda q: limitedDoubleSpendAttack_iter(
            q, BCH_EMBARGO, BCH_FIN, False, BCH_TPB), 'b', '--', 1.2,
        pair="nopark", role="bch"))
    curves.append(make_curve(
        f'{new_block_min}-min, no parking', x,
        lambda q: limitedDoubleSpendAttack_iter(
            q, NEW_EMBARGO, NEW_FIN, False, NEW_TPB), 'r', '--', 1.2,
        pair="nopark", role="new"))

    for mode in modes:
        ls, lw = MODE_STYLE.get(mode, ("-", 2.0))
        tag = MODE_LABELS.get(mode, mode)
        curves.append(make_curve(
            f'BCH {bch_block_min}-min, parking [{tag}]', x,
            lambda q, mode=mode: limitedDoubleSpendAttack_iter(
                q, BCH_EMBARGO, BCH_FIN, True, BCH_TPB, mode), 'b', ls, lw,
            pair=f"park:{mode}", role="bch"))
        curves.append(make_curve(
            f'{new_block_min}-min, parking [{tag}]', x,
            lambda q, mode=mode: limitedDoubleSpendAttack_iter(
                q, NEW_EMBARGO, NEW_FIN, True, NEW_TPB, mode), 'r', ls, lw,
            pair=f"park:{mode}", role="new"))

    title = (f'Double-spend attack: BCH {bch_block_min}-min x '
             f'{BCH_EMBARGO}-block embargo vs {new_block_min}-min x '
             f'{NEW_EMBARGO}-block embargo')
    name = f"Double-spend attack ({BCH_EMBARGO} vs {NEW_EMBARGO})"
    tag = f"double_spend_plot_{BCH_EMBARGO}_{NEW_EMBARGO}"
    return make_series(name, title, tag, x, curves)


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


def verify_stone(parking_modes):
    failures = 0
    print("Stone validation")
    # Stone's published figures were computed for the legacy count-keyed rule
    # at 600-tick blocks. chip1/wip1/chip2/chip3 reproduce it there; jump does
    # not, because it replaces the depth-3 one-block tier with a half block.
    stone_equiv_modes = {"chip1", "wip1", "chip2", "chip3"}

    anchors = [
        ("analytic fin=1, q=2/3",
         FinParkFork_TwoSided(2 / 3, 1, False, 600), 1 - math.exp(-2)),
        ("analytic fin=2, q=2/3",
         FinParkFork_TwoSided(2 / 3, 2, False, 600),
         2 * math.exp(-2) * (1 - math.exp(-2)) + (1 - 3 * math.exp(-2))),
    ]
    for name, got, exp in anchors:
        ok = abs(got - exp) < 1e-9
        failures += (not ok)
        print(f"  {'PASS' if ok else 'FAIL'} {name}: {got:.6f}")

    for mode in parking_modes:
        if mode not in stone_equiv_modes:
            print(f"  SKIP Stone pins [{mode}] "
                  "(not legacy-equivalent at 600 ticks)")
            continue
        for label, q, park, exp in STONE_PINS:
            got = FinParkFork_TwoSided(q, 10, park, 600, mode)
            ok = round(got, 2) == exp
            failures += (not ok)
            print(f"  {'PASS' if ok else 'FAIL'} {label} q={q:.2f} "
                  f"park={str(park):5s} [{mode}]: {got:.4f} (Stone ~{exp:.2f})")

    if failures:
        raise SystemExit(f"Stone validation: {failures} failure(s)")
    print("Stone validation: PASS")


def verify_parking():
    """
    Exact-arithmetic self-test plus the equivalence claims:
    chip1, wip1, chip2, and chip3 must agree at 600-tick granularity once the
    parking requirement is rounded to whole blocks; jump must agree everywhere
    except at depth 3 (its deliberate difference); and the 60-tick rescalings
    must each differ from chip2 somewhere (else the controls are vacuous).
    """
    print("Parking validation")
    fails = 0
    ms = list(range(1, 65)) + [100, 128, 256, 512, 1000]
    all_modes = ("chip1", "wip1", "chip2", "jump", "chip3")

    for mode in all_modes:
        for tpb in (1, 2, 3, 5, 10, 60, 120, 300, 600):
            for m in ms:
                if penalty_blocks(m, tpb, mode) != _penalty_blocks_ref(m, tpb, mode):
                    fails += 1
                    print(f"  FAIL penalty_blocks {mode} m={m} tpb={tpb}")
                for f in (0, 1, m // 2, m, m + 1, 2 * m, 2 * m + 1):
                    if (fork_dies(m, f, tpb, mode)
                            != _fork_dies_ref(m, f, tpb, mode)):
                        fails += 1
                        print(f"  FAIL fork_dies {mode} m={m} f={f} tpb={tpb}")

    # 600-tick whole-block equivalence for the legacy-equivalent modes.
    for m in ms:
        for f in range(0, 2 * m + 2):
            for mode in ("chip1", "wip1", "chip3"):
                if fork_dies(m, f, 600, mode) != fork_dies(m, f, 600, "chip2"):
                    fails += 1
                    print(f"  FAIL 600-tick fork_dies {mode} vs chip2 "
                          f"m={m} f={f}")
        for mode in ("chip1", "wip1", "chip3"):
            if penalty_blocks(m, 600, mode) != penalty_blocks(m, 600, "chip2"):
                fails += 1
                print(f"  FAIL 600-tick penalty_blocks {mode} vs chip2 m={m}")

    # jump is deliberately NOT legacy-equivalent at 600 ticks: it drops the
    # depth-3 one-block tier to a half block. Pin that it differs exactly
    # there and nowhere else.
    for m in ms:
        same = (all(fork_dies(m, f, 600, "jump") == fork_dies(m, f, 600, "chip2")
                    for f in range(0, 2 * m + 2))
                and penalty_blocks(m, 600, "jump")
                == penalty_blocks(m, 600, "chip2"))
        if m == 3:
            if same:
                fails += 1
                print("  FAIL jump == chip2 at 600 ticks m=3 "
                      "(depth-3 tier must differ)")
        elif not same:
            fails += 1
            print(f"  FAIL jump != chip2 at 600 ticks m={m} "
                  "(only depth 3 may differ)")

    # 60-tick divergence: each rescaling must differ from the tick-scaled
    # staircase somewhere (else the comparison is vacuous).
    for mode in ("chip1", "wip1", "jump", "chip3"):
        if not any(penalty_blocks(m, 60, mode) != penalty_blocks(m, 60, "chip2")
                   for m in ms):
            fails += 1
            print(f"  FAIL {mode} == chip2 at 60 ticks (control vacuous)")

    if fails:
        raise SystemExit(f"parking validation: {fails} failure(s)")
    print("Parking validation: PASS "
          "(exact forms confirmed; chip1/wip1/chip2/chip3 agree at 600-tick; "
          "jump differs only at depth 3; all rescalings differ at 60 ticks)")


# ============================================================
# CSV output (one file per series, mirroring the plot filenames)
# ============================================================
def write_csv(series):
    path = f"{series['tag']}.csv"
    x, curves = series["x"], series["curves"]
    with open(path, "w") as f:
        f.write("hash," + ",".join(c["label"] for c in curves) + "\n")
        for i in range(len(x)):
            row = [f"{x[i]:.6f}"] + [f"{c['ys'][i]:.6f}" for c in curves]
            f.write(",".join(row) + "\n")
    print(f"Points written to {path}")


# ============================================================
# Intercept report (all attacks; interpolation only)
# ============================================================
def report_intercepts(series_list, x_targets, y_targets):
    print("\n" + "=" * 64)
    print("Intercepts")
    print("=" * 64)

    xt = ", ".join(f"{v:g}" for v in x_targets)
    yt = ", ".join(f"{v:g}" for v in y_targets)

    for s in series_list:
        x = s["x"]
        print(f"\n  [{s['name']}]")

        print("\n    x = y  (success == attacker hash; fixed point)")
        for c in s["curves"]:
            r = crossing(x, c["ys"], x)
            val = f"q={r:.4f} ({r:.2%})" if r is not None else "none on (0, 1)"
            print(f"      {c['label']:44s}: {val}")

        print(f"\n    x in {{{xt}}}  (success at given attacker hash)")
        for c in s["curves"]:
            vals = "  ".join(f"{v:g}->{eval_at(x, c['ys'], v):.4f}"
                             for v in x_targets)
            print(f"      {c['label']:44s}: {vals}")

        print(f"\n    y in {{{yt}}}  (attacker hash for given success)")
        for c in s["curves"]:
            parts = []
            for y in y_targets:
                r = crossing(x, c["ys"], y)
                parts.append(f"{y:g}->" +
                             (f"{r:.4f}" if r is not None else "n/r"))
            print(f"      {c['label']:44s}: " + "  ".join(parts))


# ============================================================
# BCH vs 1-min comparison (per pair, tiled sign segments)
# ============================================================
_REL_TXT = {1: "1-min safer", 0: "equal", -1: "BCH safer"}
_REL_SHORT = {1: "1min", 0: "eq", -1: "BCH"}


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


def _pair_groups(series):
    groups = {}
    for c in series["curves"]:
        if c["pair"] is None:
            continue
        groups.setdefault(c["pair"], {})[c["role"]] = c
    return groups


def _print_series_compare(series, tol, indent="  "):
    groups = _pair_groups(series)
    if not groups:
        return
    print(f"\n{indent}[{series['name']}]")
    for pid in sorted(groups):
        g = groups[pid]
        if "bch" not in g or "new" not in g:
            continue
        xs = series["x"]
        ya, yb = g["bch"]["ys"], g["new"]["ys"]
        segs = signed_segments(xs, ya, yb, tol)

        print(f"\n{indent}  {pid}:")
        print(f"{indent}    {'x range':>17}  {'relation':<11}  "
              f"{'y_bch @ lo -> hi':>22}  {'y_1min @ lo -> hi':>22}")
        for sign, xlo, xhi in segs:
            a_lo, a_hi = eval_at(xs, ya, xlo), eval_at(xs, ya, xhi)
            b_lo, b_hi = eval_at(xs, yb, xlo), eval_at(xs, yb, xhi)
            print(f"{indent}    [{xlo:6.2%}, {xhi:6.2%}]  "
                  f"{_REL_TXT[sign]:<11}  "
                  f"{a_lo:9.4f} -> {a_hi:8.4f}  "
                  f"{b_lo:9.4f} -> {b_hi:8.4f}")

        bounds = [segs[0][1]] + [seg[2] for seg in segs]
        print(f"\n{indent}    boundaries:")
        print(f"{indent}      {'x':>9}  {'y_bch':>9}  {'y_1min':>9}  "
              f"{'d = bch - 1min':>15}")
        for xe in bounds:
            a = eval_at(xs, ya, xe)
            b = eval_at(xs, yb, xe)
            print(f"{indent}      {xe:9.2%}  {a:9.4f}  {b:9.4f}  {a - b:15.2e}")


def _compact_compare(series, tol):
    out = []
    groups = _pair_groups(series)
    xs = series["x"]
    for pid in sorted(groups):
        g = groups[pid]
        if "bch" not in g or "new" not in g:
            continue
        segs = signed_segments(xs, g["bch"]["ys"], g["new"]["ys"], tol)
        body = " ".join(f"{_REL_SHORT[s]}[{lo:.2%},{hi:.2%}]"
                        for s, lo, hi in segs)
        out.append(f"{pid}: {body}")
    return out


def report_compare(series_list, tol=1e-6):
    print("\n" + "=" * 72)
    print("BCH vs 1-min success comparison (d = y_bch - y_1min)")
    print("=" * 72)
    for s in series_list:
        _print_series_compare(s, tol)

    print("\n" + "-" * 72)
    print("Compact summary:")
    for s in series_list:
        for line in _compact_compare(s, tol):
            print(f"  [{s['name']}] {line}")


def report_sweep(args, BCH_FIN, BCH_TPB, NEW_FIN, NEW_TPB, modes):
    print("\n" + "=" * 72)
    print("Edge-stability sweep (fork-matching attack)")
    print("=" * 72)
    for npts in args.sweep:
        x = list(np.linspace(0.01, 0.99, npts))
        s = build_fork_matching(x, BCH_FIN, BCH_TPB, NEW_FIN, NEW_TPB, modes)
        print(f"\n  n-points = {npts}")
        for line in _compact_compare(s, args.tol):
            print(f"    {line}")


# ============================================================
# Plots
# ============================================================
def force_grid_010(ax):
    ax.xaxis.set_major_locator(ticker.MultipleLocator(0.1))
    ax.yaxis.set_major_locator(ticker.MultipleLocator(0.1))


def plot_series(series):
    fig = pyplot.figure(figsize=(10, 7))
    ax = fig.add_subplot()
    ax.grid(color=(0.8, 0.8, 0.8))
    force_grid_010(ax)
    ax.set_xlabel('Attacker hash proportion', fontsize=14)
    ax.set_ylabel('Success probability', fontsize=14)

    for c in series["curves"]:
        ax.plot(series["x"], c["ys"], color=c["color"],
                linestyle=c["ls"], linewidth=c["lw"], label=c["label"])

    ax.legend(fontsize=10)
    ax.set_title(series["title"], fontsize=13)
    pyplot.tight_layout()
    fname = f"{series['tag']}.png"
    pyplot.savefig(fname, dpi=150)
    print(f"Plot saved to {fname}")


# ============================================================
# CLI
# ============================================================
def resolve_modes(parking_arg):
    if parking_arg == "all":
        return ["chip1", "wip1", "chip2", "jump", "chip3"]
    if parking_arg == "chip23":
        return ["chip2", "chip3"]
    return [parking_arg]


def parse_args():
    ap = argparse.ArgumentParser(
        description="Stone fork-matching / double-spend comparison.")
    ap.add_argument("--parking",
                    choices=("chip1", "wip1", "chip2", "jump", "chip3",
                             "all", "chip23"),
                    default="chip3",
                    help="parking penalty shape (default: chip3). "
                         "chip1 = CHIP-1 height-keyed staircase (control); "
                         "wip1 = window-halving port; chip2 = CHIP-2 "
                         "tick-scaled staircase; jump = flat half-block then "
                         "2x; chip3 = CHIP-3 proposal. 'all' runs all five; "
                         "'chip23' runs chip2+chip3. chip1/wip1/chip2/chip3 "
                         "coincide at 600 ticks; jump differs at depth 3 "
                         "(asserted by the parking validation).")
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
                    help="equality tolerance for the BCH vs 1-min comparison")
    ap.add_argument("--sweep", type=int, nargs="+", default=None,
                    help="re-report fork-matching comparison edges at these "
                         "--n-points resolutions (slow at high values)")
    ap.add_argument("--csv", action="store_true",
                    help="write one points CSV per series")
    ap.add_argument("--no-plots", action="store_true",
                    help="skip PNG generation (numbers only)")
    return ap.parse_args()


def repro_command(args):
    parts = ["python3", "stone_all_attacks.py",
             "--parking", args.parking,
             "--n-points", str(args.n_points),
             "--x-targets", *[f"{v:g}" for v in args.x_targets],
             "--y-targets", *[f"{v:g}" for v in args.y_targets],
             "--tol", f"{args.tol:g}"]
    if args.sweep:
        parts += ["--sweep", *[str(v) for v in args.sweep]]
    return " ".join(parts)


# ============================================================
# Main
# ============================================================
def main():
    args = parse_args()
    modes = resolve_modes(args.parking)

    BCH_FIN, BCH_TPB = args.bch_fin, args.bch_tpb
    NEW_FIN, NEW_TPB = args.new_fin, args.new_tpb

    EMBARGO_CONFIGS = [(1, 1), (1, 10), (10, 100)]

    print("=" * 72)
    print("Stone fork-matching / double-spend comparison")
    print(f"reproduce: {repro_command(args)}")
    print(f"parking mode(s): {', '.join(modes)}")
    print("=" * 72)

    verify_stone(modes)
    verify_parking()

    x_fork = list(np.linspace(0.01, 0.99, args.n_points))
    series_list = [
        build_fork_matching(x_fork, BCH_FIN, BCH_TPB, NEW_FIN, NEW_TPB, modes)
    ]
    print(f"  built: {series_list[-1]['name']}")

    for bch_embargo, new_embargo in EMBARGO_CONFIGS:
        series_list.append(build_double_spend(
            BCH_FIN, BCH_TPB, bch_embargo,
            NEW_FIN, NEW_TPB, new_embargo, args.n_points, modes))
        print(f"  built: {series_list[-1]['name']}")

    if not args.no_plots:
        print()
        for s in series_list:
            plot_series(s)

    if args.csv:
        print()
        for s in series_list:
            write_csv(s)

    report_intercepts(series_list, args.x_targets, args.y_targets)
    report_compare(series_list, tol=args.tol)

    if args.sweep:
        report_sweep(args, BCH_FIN, BCH_TPB, NEW_FIN, NEW_TPB, modes)


if __name__ == "__main__":
    main()
