#!/usr/bin/env python3
"""
Fork-matching and double-spend attack probability comparison.

Ports Stone's models from "Attacks Against Auto-finalization and
Fork Parking" with tick-based parking, comparing BCH (10-min blocks)
against a 1-min block time with wall-clock-scaled parameters.

Generates:
  1. fork_attack_plot.png              — fork-matching (two-sided parking)
  2. double_spend_plot_<old>_<new>.png — limited double spend,
     one chart per (BCH_EMBARGO, NEW_EMBARGO) config

Also prints, to the console:
  - the sampled fork-matching curves (CSV), and
  - the attacker hash share required for a given success probability
    (default 10% and 50%), via monotone bisection on the curve.
"""

import math
import sys
import numpy as np
import matplotlib.pyplot as pyplot
import matplotlib.ticker as ticker

sys.setrecursionlimit(10000)

# ============================================================
# Shared Poisson helpers (recurrence: no factorial overflow)
# ============================================================
def poisson_probs(lam, n):
    """
    P(X = k) for k = 0..n, using the recurrence
    P(0) = exp(-lam), P(k+1) = P(k) * lam / (k+1).
    """
    if n < 0:
        return []
    probs = [0.0] * (n + 1)
    probs[0] = math.exp(-lam)
    for k in range(1, n + 1):
        probs[k] = probs[k - 1] * lam / k
    return probs


# ============================================================
# Tick-based parking penalty: continuous ramp, no bands
# ============================================================
# P = D * r(d),  d = m * ticks_per_block,  r(d) = (clamp(d,600,2400)/2400)^2
#   d <  600 : r = 1/16     (flat floor; 6.25% >> any 10-block ASERT drift)
#   d >= 2400: r = 1        (2x rule)
# Continuous at d = 600 and d = 2400, monotone non-decreasing in d.
def parking_ratio(tick_depth):
    d = min(max(float(tick_depth), 600.0), 2400.0)
    return (d / 2400.0) ** 2


def lag_allowed_ticks(m, ticks_per_block):
    """
    Max lag (in blocks) a fork may have behind the main chain before
    its own nodes flip away. Keyed on MAIN chain depth (Stone's model).
    Fork dies iff f < m - lag, i.e. f < m/(1+r); lag = m*r/(1+r),
    with r keyed on main depth m (fork and main depths coincide at the
    survival boundary, so keying on m is the standard approximation).
    """
    r = parking_ratio(m * ticks_per_block)
    return m * r / (1.0 + r)


def penalty_blocks(m, ticks_per_block):
    """
    Minimum fork length f to overtake a defending tip at main-chain depth m
    (strict: f > m + extra). Attacker wins iff f >= penalty_blocks.
    extra = m*r, with r keyed on main depth m.
    """
    r = parking_ratio(m * ticks_per_block)
    return math.floor(m * (1.0 + r)) + 1


# ============================================================
# Fork-matching attack (two-sided parking, Stone keying)
# ============================================================
def FinParkFork_TwoSided(attackerHash, finalizationDepth,
                         parking=True, ticks_per_block=60):
    """
    Success probability for the fork-matching attack.

    Monotone increasing in attackerHash, so the threshold search below
    can bisect.
    """
    p = 1.0 - attackerHash
    interval = attackerHash / p

    MAX_M = 3 * finalizationDepth + 5
    W = [[0.0] * (finalizationDepth + 1) for _ in range(MAX_M)]

    max_blocks = finalizationDepth + 5
    poiss = poisson_probs(interval, max_blocks)
    poiss_above = [0.0] * max_blocks
    for i in range(max_blocks):
        poiss_above[i] = 1.0 - sum(poiss[:i])

    for f in range(finalizationDepth, -1, -1):
        if f >= finalizationDepth:
            for m in range(MAX_M):
                W[m][f] = 1.0
            continue

        for m in range(MAX_M - 1, -1, -1):
            # Explicit bound: the recursion reads W[m + 1].
            if m + 1 >= MAX_M:
                W[m][f] = 0.0
                continue

            if m == 0:
                pass  # no main chain yet, fork is free to start
            else:
                if parking:
                    lag = lag_allowed_ticks(m, ticks_per_block)
                else:
                    lag = 0.0

                # Fork flips away if M exceeds F by more than allowed
                if f < m - lag:
                    W[m][f] = 0.0
                    continue

            acc = 0.0
            for i in range(0, finalizationDepth - f):
                acc += poiss[i] * W[m + 1][f + i]
            acc += poiss_above[finalizationDepth - f]
            W[m][f] = acc

    return W[0][0]


def fork_matching_curves(x, BCH_FIN, BCH_TPB, NEW_FIN, NEW_TPB):
    """Evaluate the four fork-matching curves on the grid x."""
    return {
        "bch_park":   [FinParkFork_TwoSided(i, BCH_FIN, True,  BCH_TPB) for i in x],
        "bch_nopark": [FinParkFork_TwoSided(i, BCH_FIN, False, BCH_TPB) for i in x],
        "new_park":   [FinParkFork_TwoSided(i, NEW_FIN, True,  NEW_TPB) for i in x],
        "new_nopark": [FinParkFork_TwoSided(i, NEW_FIN, False, NEW_TPB) for i in x],
    }


# ============================================================
# Threshold search: attacker hash share for a target success prob
# ============================================================
def bracket_from_curve(xs, ys, target):
    """
    First grid interval [xs[i-1], xs[i]] with ys[i-1] < target <= ys[i].
    Returns None if the target is never reached on the sampled range.
    """
    for i in range(1, len(ys)):
        if ys[i - 1] < target <= ys[i]:
            return xs[i - 1], xs[i]
    if len(ys) and ys[0] >= target:
        return xs[0], xs[0]
    return None


def bisect_for_target(fn, lo, hi, target, tol=1e-7, max_iter=100):
    """Bisect for fn(q) == target, assuming fn is monotone increasing."""
    for _ in range(max_iter):
        if hi - lo <= tol:
            break
        mid = 0.5 * (lo + hi)
        if fn(mid) < target:
            lo = mid
        else:
            hi = mid
    return 0.5 * (lo + hi)


def report_fork_matching(x, curves, BCH_FIN, BCH_TPB, NEW_FIN, NEW_TPB,
                         targets=(0.10, 0.50), print_points=True):
    """Print the sampled curves and the hash thresholds for each target."""
    if print_points:
        print("\n" + "=" * 64)
        print("Chart 1: Fork-matching attack — sampled points")
        print("=" * 64)
        print("hash,bch_park,bch_nopark,new_park,new_nopark")
        for i in range(len(x)):
            print(f"{x[i]:.6f},{curves['bch_park'][i]:.6f},"
                  f"{curves['bch_nopark'][i]:.6f},{curves['new_park'][i]:.6f},"
                  f"{curves['new_nopark'][i]:.6f}")

    specs = [
        ("BCH 10-min parking   (fin=10)",  "bch_park",   BCH_FIN, True,  BCH_TPB),
        ("BCH 10-min no-parking",          "bch_nopark", BCH_FIN, False, BCH_TPB),
        ("1-min     parking   (fin=100)",  "new_park",   NEW_FIN, True,  NEW_TPB),
        ("1-min     no-parking",           "new_nopark", NEW_FIN, False, NEW_TPB),
    ]

    print("\n" + "=" * 64)
    print("Attacker hash share needed for a given success probability")
    print("=" * 64)
    for t in targets:
        print(f"\n  success = {t:.0%}")
        for label, key, fin, park, tpb in specs:
            def fn(q, fin=fin, park=park, tpb=tpb):
                return FinParkFork_TwoSided(q, fin, park, tpb)

            br = bracket_from_curve(x, curves[key], t)
            if br is None:
                print(f"    {label:34s}: not reached on [0, 1)")
                continue
            lo, hi = br
            q = lo if lo == hi else bisect_for_target(fn, lo, hi, t)
            print(f"    {label:34s}: {q:.4f}  ({q:.2%})")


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
    if q > 0.5:
        return 1.0
    return 1.0 - sum(dspart(z, q, k) for k in range(0, z + 2))


def doublespendAttackTie(z, q):
    if q > 0.5:
        return 1.0
    return 1.0 - sum(dspart(z, q, k) for k in range(0, z + 1))


# ============================================================
# Limited double spend (iterative DP, tick-based parking)
# ============================================================
def limitedDoubleSpendAttack_iter(q, embargo, maxDepth,
                                  parking=True, ticks_per_block=60):
    """
    Stone's limited double spend as a bottom-up DP.

    embargo  — victim's confirmation depth (wall-clock scaled)
    maxDepth — finalization depth; attack fails if the honest chain
               reaches this first
    """
    p = 1.0 - q
    interval = q / p

    calcDepth = maxDepth * 2 if parking else maxDepth
    poiss = poisson_probs(interval, calcDepth)

    W = [[0.0] * (calcDepth + 1) for _ in range(maxDepth + 1)]

    for m in range(maxDepth - 1, -1, -1):
        if parking:
            need = penalty_blocks(m, ticks_per_block)
        else:
            need = m + 1

        for f in range(calcDepth, -1, -1):
            if f >= need and f > embargo:
                W[m][f] = 1.0
                continue

            n = calcDepth - f
            if n <= 0:
                W[m][f] = 1.0
                continue

            acc = 1.0 - sum(poiss[:n])
            for i in range(n):
                acc += poiss[i] * W[m + 1][f + i]
            W[m][f] = acc

    return W[0][0]


def print_stone_validation():
    """Model validation: analytic anchors, then port-check against Stone.

    Analytic anchors (hand-derived, independent of Stone; q = 2/3 so lam = 2,
    no parking -- parking is irrelevant at these depths):
      fin=1: the only live path is the attacker finding >=1 block in the
        first honest interval, so W = 1 - e^-lam.
      fin=2: W(1,1) = 1 - e^-lam (one honest interval left, need >=1
        attacker block), and W(0,0) = P(>=2) + P(=1)*W(1,1)
        = (1 - 3*e^-2) + 2*e^-2 * (1 - e^-2).
    These pin the recursion itself, closing the loop that both our port and
    Stone's Appendix-1 code are one and the same computation.

    Stone port-check: at 600 ticks per block the tick schedule reduces
    exactly to Stone's parking rules at his parameters, so the model must
    reproduce his Test() figures there.
    """
    # Analytic anchors (hand-derived, independent of Stone):
    assert abs(FinParkFork_TwoSided(2 / 3, 1, False, 600)
               - (1 - math.exp(-2))) < 1e-12
    assert abs(FinParkFork_TwoSided(2 / 3, 2, False, 600)
               - (2 * math.exp(-2) * (1 - math.exp(-2))
                  + (1 - 3 * math.exp(-2)))) < 1e-12
    print("analytic anchors: PASS (fin=1, fin=2 at q=2/3)")

    print("Stone validation (600-tick, fin=10) vs his published figures:")
    for label, q, park, expected in [
        ("F ", 0.50, False, 0.25),
        ("F ", 2 / 3, False, 0.80),  # Stone's script matches; 0.82 prose is likely a transcription error
        ("F ", 0.75, False, 0.94),
        ("PF", 0.50, True, 0.48),
        ("PF", 2 / 3, True, 0.83),
        ("PF", 0.75, True, 0.94),
    ]:
        p = FinParkFork_TwoSided(q, 10, park, 600)
        print(f"  {label} {q:.2f} at 10: {p:.4f}  (Stone: ~{expected})")


def force_grid_010(ax):
    """Force gridlines every 0.1 on both axes."""
    ax.xaxis.set_major_locator(ticker.MultipleLocator(0.1))
    ax.yaxis.set_major_locator(ticker.MultipleLocator(0.1))


# ============================================================
# Chart 1: fork-matching
# ============================================================
def chart_fork_matching(BCH_FIN, BCH_TPB, NEW_FIN, NEW_TPB, n_points):
    bch_block_min = BCH_TPB // 60
    new_block_min = NEW_TPB // 60

    print("\n" + "=" * 64)
    print("Chart 1: Fork-matching attack (two-sided parking)")
    print("=" * 64)

    x = np.linspace(0.01, 0.99, n_points)
    curves = fork_matching_curves(x, BCH_FIN, BCH_TPB, NEW_FIN, NEW_TPB)

    y_bch_park = curves["bch_park"]
    y_bch_nopark = curves["bch_nopark"]
    y_new_park = curves["new_park"]
    y_new_nopark = curves["new_nopark"]

    fig = pyplot.figure(figsize=(10, 7))
    ax = fig.add_subplot()
    ax.grid(color=(0.8, 0.8, 0.8))
    force_grid_010(ax)
    ax.set_xlabel('Attacker hash proportion', fontsize=14)
    ax.set_ylabel('Success probability', fontsize=14)

    ax.plot(x, y_bch_park, 'b-', linewidth=2,
            label=f'BCH {bch_block_min}-min, parking '
                  f'(fin={BCH_FIN})')
    ax.plot(x, y_bch_nopark, 'b--', linewidth=1.5,
            label=f'BCH {bch_block_min}-min, no parking')
    ax.plot(x, y_new_park, 'r-', linewidth=2,
            label=f'{new_block_min}-min, parking (fin={NEW_FIN})')
    ax.plot(x, y_new_nopark, 'r--', linewidth=1.5,
            label=f'{new_block_min}-min, no parking')

    ax.legend(fontsize=11)
    ax.set_title(
        f'Fork-Matching Attack: BCH {bch_block_min}-min {BCH_FIN}-block finalization vs '
        f'{new_block_min}-min {NEW_FIN}-block finalization',
        fontsize=13)
    pyplot.tight_layout()
    pyplot.savefig('fork_attack_plot.png', dpi=150)
    print(f"Plot saved to fork_attack_plot.png ({n_points} points)")
    return x, curves


# ============================================================
# Chart 2: double spend
# ============================================================
def chart_double_spend(BCH_FIN, BCH_TPB, BCH_EMBARGO,
                       NEW_FIN, NEW_TPB, NEW_EMBARGO, n_points):
    bch_block_min = BCH_TPB // 60
    new_block_min = NEW_TPB // 60
    wall_min_bch = BCH_EMBARGO * bch_block_min
    wall_min_new = NEW_EMBARGO * new_block_min

    print("\n" + "=" * 64)
    print("Chart 2: Double-spend attack")
    print(f"  BCH embargo: {BCH_EMBARGO} blocks x "
          f"{bch_block_min} min = {wall_min_bch} min")
    print(f"  New embargo: {NEW_EMBARGO} blocks x "
          f"{new_block_min} min = {wall_min_new} min")
    print("=" * 64)

    x = np.linspace(0.01, 0.9, n_points)

    y_bch_park = [limitedDoubleSpendAttack_iter(
                    i, BCH_EMBARGO, BCH_FIN, True, BCH_TPB) for i in x]
    y_bch_nopark = [limitedDoubleSpendAttack_iter(
                    i, BCH_EMBARGO, BCH_FIN, False, BCH_TPB) for i in x]
    y_new_park = [limitedDoubleSpendAttack_iter(
                    i, NEW_EMBARGO, NEW_FIN, True, NEW_TPB) for i in x]
    y_new_nopark = [limitedDoubleSpendAttack_iter(
                    i, NEW_EMBARGO, NEW_FIN, False, NEW_TPB) for i in x]

    fig = pyplot.figure(figsize=(10, 7))
    ax = fig.add_subplot()
    ax.grid(color=(0.8, 0.8, 0.8))
    force_grid_010(ax)
    ax.set_xlabel('Attacker hash proportion', fontsize=14)
    ax.set_ylabel('Success probability', fontsize=14)

    # Nakamoto baseline(s) — the analytic Satoshi curve depends only
    # on the number of confirmations, not on block time.
    if BCH_EMBARGO == NEW_EMBARGO:
        y_classic = [doublespendAttack(BCH_EMBARGO, i) for i in x]
        ax.plot(x, y_classic, 'g-', linewidth=2,
                label=(f'Satoshi ({BCH_EMBARGO}-block embargo, '
                       f'any block time)'))
    else:
        y_classic_bch = [doublespendAttack(BCH_EMBARGO, i) for i in x]
        y_classic_new = [doublespendAttack(NEW_EMBARGO, i) for i in x]
        ax.plot(x, y_classic_bch, 'g-', linewidth=2,
                label=f'Satoshi ({BCH_EMBARGO}-block embargo, '
                      f'{bch_block_min}-min)')
        ax.plot(x, y_classic_new, 'g--', linewidth=2,
                label=f'Satoshi ({NEW_EMBARGO}-block embargo, '
                      f'{new_block_min}-min)')

    # BCH curves
    ax.plot(x, y_bch_park, 'b-', linewidth=2,
            label=(f'BCH {bch_block_min}-min, parking '
                   f'(fin={BCH_FIN}, embargo {BCH_EMBARGO})'))
    ax.plot(x, y_bch_nopark, 'b--', linewidth=1.5,
            label=(f'BCH {bch_block_min}-min, no parking '
                   f'(fin={BCH_FIN}, embargo {BCH_EMBARGO})'))

    # New scheme curves
    ax.plot(x, y_new_park, 'r-', linewidth=2,
            label=(f'{new_block_min}-min, parking '
                   f'(fin={NEW_FIN}, embargo {NEW_EMBARGO})'))
    ax.plot(x, y_new_nopark, 'r--', linewidth=1.5,
            label=(f'{new_block_min}-min, no parking '
                   f'(fin={NEW_FIN}, embargo {NEW_EMBARGO})'))

    ax.legend(fontsize=11)
    ax.set_title(
        f'Double-spend attack: BCH {bch_block_min}-min x '
        f'{BCH_EMBARGO}-block embargo vs {new_block_min}-min x '
        f'{NEW_EMBARGO}-block embargo',
        fontsize=13)
    pyplot.tight_layout()
    fname = f"double_spend_plot_{BCH_EMBARGO}_{NEW_EMBARGO}.png"
    pyplot.savefig(fname, dpi=150)
    print(f"Plot saved to {fname} ({n_points} points)")


# ============================================================
# Main
# ============================================================
if __name__ == "__main__":
    # BCH baseline: 10-min blocks (600 ticks), 10-block finalization.
    BCH_FIN = 10
    BCH_TPB = 600

    # 1-min proposal: 60 ticks per block, 100-block finalization.
    NEW_FIN = 100
    NEW_TPB = 60

    # Embargo pairs: (BCH blocks, 1-min blocks).
    # (1, 1)     1-conf (1-min vs 10-min blocks and parking/finalization thresholds)
    # (1, 10)    ~10 min wall clock
    # (10, 100)  ~100 min wall clock
    EMBARGO_CONFIGS = [
        (1, 1),
        (1, 10),
        (10, 100),
    ]

    N_POINTS = 160

    # Success probabilities at which to report the required attacker hash.
    THRESHOLD_TARGETS = (0.10, 0.50)
    PRINT_FORK_POINTS = True

    print_stone_validation()

    x, curves = chart_fork_matching(BCH_FIN, BCH_TPB, NEW_FIN, NEW_TPB,
                                    N_POINTS)
    report_fork_matching(x, curves, BCH_FIN, BCH_TPB, NEW_FIN, NEW_TPB,
                         targets=THRESHOLD_TARGETS,
                         print_points=PRINT_FORK_POINTS)

    for bch_embargo, new_embargo in EMBARGO_CONFIGS:
        chart_double_spend(BCH_FIN, BCH_TPB, bch_embargo,
                           NEW_FIN, NEW_TPB, new_embargo, N_POINTS)
