#!/usr/bin/env python3
"""
Parking penalty curves: P vs tick depth and required-work multiple E/D vs
tick depth. Reproduces the numbers and plots behind the unparking rationale.

Two rules are in force somewhere, and they are what a run with no options
draws: today's count-keyed tiers on the 600-tick chain ("today") and the
CHIP's rule for the 60-tick chain (flatratio8). The other shapes are earlier
candidates that are no longer proposed; they are kept so parking.md's account
of what was tried stays reproducible.

  0. today       today's rule on today's chain: the count-keyed tiers at
                 600-tick blocks (half a block at depths 1-2, one block at
                 depth 3, the 2x rule from depth 4, i.e. from d = 2400). The
                 rule is only ever evaluated at whole blocks, d = 600, 1200,
                 1800, 2400, ...; the plots mark those depths and join them
                 with the rule read at fractional depth, which is a drawing
                 convention.

Eight shapes for the 60-tick chain follow, in narrative order. Number 6 is the
CHIP's rule; the rest are earlier candidates:

  1. CHIP-1      the unmodified height-keyed Amaury staircase: the count-keyed
                 switch run verbatim at 60-tick blocks, so depth 4 (the 2x rule)
                 lands at d = 240.
  2. wip1        the tick-keyed port: emulated depth = floor(d/600) with
                 window-halving, turning the staircase into linear segments
                 that collide at d = 1200.
  3. CHIP-2      the tick-scaled Amaury staircase: the shape stretched to ticks
                 (30rho below 600, then 300rho / 600rho bands).
  4. halfblock   the flat-then-jump candidate: a constant half-block of penalty
                 for every depth below the lock-in, then the 2x rule. Drift-proof
                 and P-monotone, but its E/D falls across the shallow range and
                 then steps. Not legacy-equivalent at 600 ticks (depth 3
                 differs).
  5. flatratio32 the ratio-keyed analogue of halfblock: P/D = 1/32 for every
                 depth below the lock-in, then the 2x rule. Monotone in E/D,
                 unlike halfblock, and indistinguishable from it at 600-tick
                 granularity. Not legacy-equivalent at 600 ticks (depth 3
                 differs). Maintenance floor 1/(2 + 1/32) = 32/65 = 49.23%.
  6. flatratio8  the same shape at P/D = 1/8, so the sub-cap lead is a bare +1
                 block up to m = 7 and +2 from m = 8. Maintenance floor
                 1/(2 + 1/8) = 8/17 = 47.06%. THIS IS THE CHIP'S RULE.
  7. CHIP-3      the saturated parabola: P = D * clamp(d,600,2400)^2 / 5760000,
                 monotone in E/D.
  8. CHIP-4      the linear ramp with a 1/32 floor:
                 P = D * max(32*(min(d,2400)-1500), 900) / 28800, monotone in
                 E/D. Overtake side is legacy-exact at every 600-tick depth.

All penalties are output in units of rho (the work per tick), so the tables
are schedule-independent; under uniform difficulty D = rho * d and
E/D = (P+D)/D = 1 + P/(rho*d).

Verification (hard failures; artifacts are refused on any mismatch):

  - every cell of the two hand-written tables is embedded here as a string
    (preserving its rounding) and re-derived from the functions,
  - structural self-tests pin the rationale's claims: CHIP-3 is monotone in
    E/D, is flat D/16 below 600, equals D at the lock-in and W/2 at d=1200;
    today's rule at 600 ticks is P = 0 below one block and reaches P = D at
    d = 2400; wip1 is non-monotone in P across the d=1200 seam; CHIP-2 is non-monotone
    in E/D at its seams; halfblock is P-monotone but E/D-decreasing then a
    step; both flat ratios hold P/D = 1/N below the lock-in and are monotone
    in E/D, with flatratio8 exactly four times the penalty of flatratio32
    there; chip4 is monotone in E/D, flat D/32 below the 1500-tick knee and
    equal to exactly one legacy block at d=1800,
  - flat-DAA whole-block equivalence (strict E > D + P) is re-derived per
    depth and matched between the legacy count-keyed rule and every
    tick-scaled curve, pinning the depth-3 difference of halfblock and both
    flat ratios.

Curve selection (--curves, a comma-separated list of keys or sets):
  default     today,flatratio8: today's rule against the CHIP's rule
  candidates  the eight 60-tick shapes
  all         today plus the eight 60-tick shapes
  or any of: today, chip1, wip1, chip2, halfblock, flatratio32, flatratio8,
  chip3, chip4
The verification always covers every curve, whatever is selected.

Artifacts (see --img-dir / --csv-dir / --suffix; defaults match the CHIP
layout):
  img/parking_penalty<suffix>.png
  img/parking_required_multiple<suffix>.png
  parking_penalty<suffix>.csv
  parking_required_multiple<suffix>.csv

  ./unparking.py                              today vs the CHIP's rule
  ./unparking.py --curves all --suffix _all   every candidate (parking.md)

Reproducibility: the exact command line is echoed at the top of the run.
The default --img-dir is the repository's img/ directory, located relative to
this file, so the working directory does not matter.
"""

import argparse
import os
import sys
from functools import partial

import numpy as np
import matplotlib.pyplot as pyplot
import matplotlib.ticker as ticker

# ---- constants ----
BASE = 600            # base interval, ticks
LOCK = 2400           # 2x lock-in depth, ticks
DEN = 5_760_000       # LOCK ** 2
DEN4 = 28_800         # 32 * 900: CHIP-4's ramp denominator
# The repository's img/ directory, wherever the script is run from.
DEFAULT_IMG_DIR = os.path.normpath(os.path.join(
    os.path.dirname(os.path.abspath(__file__)), "..", "..", "img"))


# ---- penalties, in units of rho (work per tick) ----

def p_chip_step(d):
    """Amaury's count-keyed bands stretched to ticks, +30rho sub-600 band."""
    if d < 600:
        return 30.0
    if d < 1800:
        return 300.0
    if d < 2400:
        return 600.0
    return float(d)                     # P = D


def p_amaury_height(d, tau=60.0):
    """Count-keyed switch run unmodified at tau-tick blocks."""
    depth = d / tau
    if depth < 1:
        return 0.0
    if depth < 3:
        return tau / 2.0                # half a tau-tick block, depths 1-2
    if depth < 4:
        return tau                      # one block, depth 3
    return float(d)                     # 2x rule, P = D


def p_amaury_tick(d):
    """Literal tick-rescale (wip1): emulated depth floor(d/600), window-halving."""
    if d < 600:
        return 0.0
    emulated = d // 600
    if emulated == 1:
        return d / 2.0
    if emulated in (2, 3):
        return (d - 600) / 2.0
    return float(d)


def p_halfblock(d, tau=60.0):
    """Flat-then-jump: a constant half-block below the lock-in, then P = D."""
    if d < 2400:
        return tau / 2.0                # half a 60-tick block = 30 rho
    return float(d)                     # 2x rule, P = D


def p_flatratio(d, n):
    """Fixed ratio: P/D = 1/n below the lock-in, then P = D (2x rule).

    One function for both ratios so the pair cannot drift apart. Below the
    lock-in P = d/n and E/D = 1 + 1/n exactly; at the lock-in the cap takes
    over and both collapse onto P = D.
    """
    if d < 2400:
        return d / n
    return float(d)                     # 2x rule, P = D


# Bound forms, with the data-carrying signature fn(d) the tables and plots use.
p_flatratio32 = partial(p_flatratio, n=32)
p_flatratio8 = partial(p_flatratio, n=8)      # the CHIP's rule

# Today's rule on today's chain: the count-keyed tiers at 600-tick blocks.
p_today = partial(p_amaury_height, tau=600.0)


def p_square(d):
    """CHIP-3, an earlier candidate: P = D * clamp(d,600,2400)^2 / 5760000.

    Not the final rule. The CHIP's rule is the flat ratio p_flatratio8.
    """
    x = min(max(d, 600.0), 2400.0)
    return d * x * x / DEN


def p_chip4(d):
    """CHIP-4 linear ramp from a D/32 floor.

    r = max(32*(min(d,2400) - 1500), 900) / 28800, so r is exactly 1/32 up to
    d = 1500 + 900/32 = 1528.125, rises linearly through r = 1/3 at d = 1800
    (one legacy block of penalty), and reaches r = 1 at the lock-in.
    """
    c = min(d, 2400.0)
    num = max(32.0 * (c - 1500.0), 900.0)
    return d * num / DEN4


def e_over_d(fn, d):
    """Required-work multiple (P+D)/D = 1 + P/(rho*d)."""
    if d == 0:
        return float("nan")
    return 1.0 + fn(d) / d


# ---- curve metadata: (key, short, plot label, color, linestyle, width, fn) ----
# Colours match extras/stone/stone_all_attacks.py: today blue, the CHIP's rule
# red, one colour per earlier candidate.

ALL_CURVES = [
    ("today",       "today",       "Today (10-min blocks): count-keyed tiers",                 "#2a78d6", "-",  2.0, p_today),
    ("chip1",       "CHIP-1",      "count-keyed tiers, unscaled at 1-min blocks (earlier candidate, CHIP-1)", "#6250d6", "--", 1.8, p_amaury_height),
    ("wip1",        "wip1",        "window-halving port (earlier candidate, wip1)",           "#eda100", "--", 1.8, p_amaury_tick),
    ("chip2",       "CHIP-2",      "tick-scaled tiers (earlier candidate, CHIP-2)",           "#1baf7a", (0, (3, 2)), 1.8, p_chip_step),
    ("halfblock",   "halfblock",   "fixed 1/2 block, then 2x (earlier candidate)",            "#eb6834", "-.", 1.8, p_halfblock),
    ("flatratio32", "flatratio32", "flat ratio 1/32, then 2x (earlier candidate)",            "#e87ba4", ":",  2.0, p_flatratio32),
    ("flatratio8",  "flatratio8",  "CHIP (1-min blocks): flat ratio 1/8, then 2x",            "#e34948", "-",  2.4, p_flatratio8),
    ("chip3",       "CHIP-3",      "parabola (earlier candidate, CHIP-3)",                    "#008300", "-",  1.8, p_square),
    ("chip4",       "CHIP-4",      "linear ramp, 1/32 floor (earlier candidate, CHIP-4)",     "#8c564b", (0, (6, 2)), 1.8, p_chip4),
]
CURVE_KEYS = tuple(c[0] for c in ALL_CURVES)
CURVE_SETS = {
    "default": ("today", "flatratio8"),
    "candidates": tuple(k for k in CURVE_KEYS if k != "today"),
    "all": CURVE_KEYS,
}
DEFAULT_CURVES = "default"

# The curves a run tabulates and plots (set from --curves in main()). The
# verification never reads this: it always covers ALL_CURVES.
CURVES = [c for c in ALL_CURVES if c[0] in CURVE_SETS[DEFAULT_CURVES]]

# Depths at which a rule is actually evaluated, where that is coarser than the
# plot: today's rule only ever sees whole 600-tick blocks. Marked on the plots.
SAMPLE_DEPTHS = {"today": (600.0, 1200.0, 1800.0, 2400.0, 3000.0)}

# Drawing order, bottom to top. Decoupled from CURVES so the table and legend
# order (narrative) stays independent of which line covers which.
# chip2 coincides with today's rule from d = 600 on, so it is drawn dashed on
# top of today's solid line rather than hidden under it.
ZORDER = {
    "flatratio32": 2, "halfblock": 3, "today": 4, "chip2": 5,
    "wip1": 6, "chip4": 7, "chip3": 8, "chip1": 9,
    "flatratio8": 10,
}

# The two flat ratios, keyed by the N in P/D = 1/N, with their bound
# functions. One table so the property checks cannot diverge from CURVES.
FLATRATIOS = (
    ("flatratio32", 32, p_flatratio32),
    ("flatratio8", 8, p_flatratio8),
)


# ---- hand-derived pins, verbatim from the rationale (rounding preserved) ----

DS = [60, 120, 180, 240, 600, 900, 1200, 1500, 1800, 2100, 2400]

P_PINS = {
    "today": ["0", "0", "0", "0", "300", "300", "300", "300",
              "600", "600", "2400"],
    "chip1": ["30", "30", "60", "240", "600", "900", "1200", "1500",
              "1800", "2100", "2400"],
    "wip1":  ["0", "0", "0", "0", "300", "450", "300", "450",
              "600", "750", "2400"],
    "chip2": ["30", "30", "30", "30", "300", "300", "300", "300",
              "600", "600", "2400"],
    "halfblock": ["30", "30", "30", "30", "30", "30", "30", "30",
                  "30", "30", "2400"],
    "flatratio32": ["1.875", "3.75", "5.625", "7.5", "18.75", "28.125",
                    "37.5", "46.875", "56.25", "65.625", "2400"],
    "flatratio8": ["7.5", "15", "22.5", "30", "75", "112.5",
                   "150", "187.5", "225", "262.5", "2400"],
    "chip3": ["3.75", "7.5", "11.25", "15", "37.5", "126.6", "300",
              "585.9", "1012.5", "1607.8", "2400"],
    "chip4": ["1.875", "3.75", "5.625", "7.5", "18.75", "28.125",
              "37.5", "46.875", "600", "1400", "2400"],
}

E_PINS = {
    "today": ["1.000", "1.000", "1.000", "1.000", "1.500", "1.333",
              "1.250", "1.200", "1.333", "1.286", "2.000"],
    "chip1": ["1.500", "1.250", "1.333", "2.000", "2.000", "2.000",
              "2.000", "2.000", "2.000", "2.000", "2.000"],
    "wip1":  ["1.000", "1.000", "1.000", "1.000", "1.500", "1.500",
              "1.250", "1.300", "1.333", "1.357", "2.000"],
    "chip2": ["1.500", "1.250", "1.167", "1.125", "1.500", "1.333",
              "1.250", "1.200", "1.333", "1.286", "2.000"],
    "halfblock": ["1.500", "1.250", "1.167", "1.125", "1.050", "1.033",
                  "1.025", "1.020", "1.017", "1.014", "2.000"],
    "flatratio32": ["1.03125", "1.03125", "1.03125", "1.03125", "1.03125",
                    "1.03125", "1.03125", "1.03125", "1.03125", "1.03125",
                    "2.0000"],
    "flatratio8": ["1.125", "1.125", "1.125", "1.125", "1.125",
                   "1.125", "1.125", "1.125", "1.125", "1.125",
                   "2.000"],
    "chip3": ["1.0625", "1.0625", "1.0625", "1.0625", "1.0625",
              "1.1406", "1.2500", "1.3906", "1.5625", "1.7656",
              "2.0000"],
    "chip4": ["1.03125", "1.03125", "1.03125", "1.03125", "1.03125",
              "1.03125", "1.03125", "1.03125", "1.3333", "1.6667",
              "2.0000"],
}


# ---- verification ----

def _ndigits(s):
    return len(s.split(".")[1]) if "." in s else 0


def verify_pins(failures):
    print("Pin verification (hand-derived table cells):")
    total = 0
    bad = 0
    for key, short, label, _color, _ls, _lw, fn in ALL_CURVES:
        fail = 0
        for d, pp, ep in zip(DS, P_PINS[key], E_PINS[key]):
            pv = fn(d)
            ev = e_over_d(fn, d)
            if round(pv, _ndigits(pp)) != float(pp):
                failures.append(f"{key} P({d}): expected {pp}, got {pv}")
                fail += 1
            if round(ev, _ndigits(ep)) != float(ep):
                failures.append(f"{key} E/D({d}): expected {ep}, got {ev}")
                fail += 1
            total += 2
        bad += fail
        status = "PASS" if fail == 0 else f"FAIL ({fail})"
        print(f"  {status} {label}")
    print(f"  {total - bad}/{total} cells reproduced")


def verify_properties(failures):
    print("Structural self-tests:")

    def check(name, cond):
        print(f"  {'PASS' if cond else 'FAIL'} {name}")
        if not cond:
            failures.append(name)

    ticks = list(np.linspace(1.0, LOCK, 2000))

    # ---- today's rule on the 600-tick chain ----
    check("today: no penalty below one 600-tick block",
          all(p_today(d) == 0.0 for d in (1.0, 60.0, 300.0, 599.0)))

    check("today: half a block at depths 1-2, one block at depth 3",
          p_today(600.0) == 300.0 and p_today(1200.0) == 300.0
          and p_today(1800.0) == 600.0)

    check("today: equals D from depth 4 (d = 2400) on",
          p_today(2400.0) == 2400.0 and p_today(3000.0) == 3000.0)

    check("today: E/D at whole blocks is 1.5, 1.25, 1.333, 2 (not monotone)",
          [round(e_over_d(p_today, d), 3)
           for d in (600.0, 1200.0, 1800.0, 2400.0)]
          == [1.5, 1.25, 1.333, 2.0])

    check("today and the CHIP's rule share the lock-in depth and the 2x cap",
          all(p_today(d) == p_flatratio8(d) for d in (2400.0, 3000.0))
          and p_today(2399.0) < 2399.0 and p_flatratio8(2399.0) < 2399.0)

    sq_emd = [e_over_d(p_square, d) for d in ticks]
    check("CHIP-3 E/D monotone on (0, 2400]",
          all(b >= a - 1e-12 for a, b in zip(sq_emd, sq_emd[1:])))

    check("CHIP-3 flat D/16 below 600",
          all(abs(p_square(d) - d / 16.0) < 1e-12
              for d in (1.0, 120.0, 300.0, 599.0, 600.0)))

    check("CHIP-3 equals D at (and past) the lock-in",
          abs(p_square(2400.0) - 2400.0) < 1e-9
          and abs(p_square(3000.0) - 3000.0) < 1e-9)

    check("CHIP-3 anchored at half a base block (d=1200)",
          abs(p_square(1200.0) - 300.0) < 1e-12)

    check("wip1 non-monotone in P across the d=1200 seam",
          p_amaury_tick(1199.0) > p_amaury_tick(1200.0)
          and abs(p_amaury_tick(1200.0) - 300.0) < 1e-12)

    check("CHIP-2 E/D dips at the seam",
          e_over_d(p_chip_step, 600.0) > e_over_d(p_chip_step, 1200.0))

    hb_p = [p_halfblock(d) for d in ticks]
    check("halfblock P monotone (no decrease anywhere)",
          all(b >= a - 1e-12 for a, b in zip(hb_p, hb_p[1:])))

    hb_emd = [e_over_d(p_halfblock, d) for d in ticks]
    check("halfblock E/D is not monotone (decays, then steps)",
          any(b < a - 1e-12 for a, b in zip(hb_emd, hb_emd[1:])))

    # ---- the two flat ratios ----
    for key, n, fn in FLATRATIOS:
        check(f"{key} P/D constant 1/{n} below the lock-in",
              all(abs(fn(d) - d / n) < 1e-12
                  for d in (1.0, 60.0, 900.0, 1200.0, 1500.0, 2399.0)))

        check(f"{key} E/D constant 1 + 1/{n} below the lock-in",
              all(abs(e_over_d(fn, d) - (1.0 + 1.0 / n)) < 1e-12
                  for d in (1.0, 60.0, 900.0, 1200.0, 1500.0, 2399.0)))

        check(f"{key} equals D at (and past) the lock-in",
              abs(fn(2400.0) - 2400.0) < 1e-9
              and abs(fn(3000.0) - 3000.0) < 1e-9)

        fr_emd = [e_over_d(fn, d) for d in ticks]
        check(f"{key} E/D monotone on (0, 2400]",
              all(b >= a - 1e-12 for a, b in zip(fr_emd, fr_emd[1:])))

    # flatratio8 is exactly four times the penalty of flatratio32 below the
    # lock-in (1/8 vs 1/32), and its E/D is strictly the higher of the two.
    check("flatratio8 P = 4 * flatratio32 below the lock-in",
          all(abs(p_flatratio8(d) - 4.0 * p_flatratio32(d)) < 1e-12
              for d in (1.0, 60.0, 900.0, 1200.0, 1500.0, 2399.0)))

    check("flatratio8 E/D > flatratio32 E/D below the lock-in",
          all(e_over_d(p_flatratio8, d) > e_over_d(p_flatratio32, d) + 1e-12
              for d in (1.0, 60.0, 900.0, 1200.0, 1500.0, 2399.0)))

    # ...and they coincide only at and past the cap.
    check("both flat ratios coincide at the lock-in and past it",
          abs(p_flatratio8(2400.0) - p_flatratio32(2400.0)) < 1e-9
          and abs(p_flatratio8(3000.0) - p_flatratio32(3000.0)) < 1e-9)

    c4_emd = [e_over_d(p_chip4, d) for d in ticks]
    check("CHIP-4 E/D monotone on (0, 2400]",
          all(b >= a - 1e-12 for a, b in zip(c4_emd, c4_emd[1:])))

    check("CHIP-4 flat D/32 below the 1500-tick knee",
          all(abs(p_chip4(d) - d / 32.0) < 1e-12
              for d in (1.0, 60.0, 900.0, 1200.0, 1500.0)))

    check("CHIP-4 equals D at (and past) the lock-in",
          abs(p_chip4(2400.0) - 2400.0) < 1e-9
          and abs(p_chip4(3000.0) - 3000.0) < 1e-9)

    check("CHIP-4 r = 1/3 at d=1800 (one legacy block of penalty)",
          abs(p_chip4(1800.0) - 600.0) < 1e-9)


def verify_flat_daa(failures):
    print("Flat-DAA whole-block equivalence (strict E > D + P, 600-tick blocks):")
    # Legacy 600-tick count-keyed tiers: depth 1-2 -> +1/2 block, depth 3 ->
    # +1 block, depth 4+ -> 2x rule, strict > gives 2*N+1. Each tick-scaled
    # curve's expected whole-block flip count at those depths. "today" is the
    # legacy rule itself, so it must reproduce the hand-written row. chip1 is the
    # 60-tick height-keyed control and is not legacy at these depths, so it is
    # excluded. halfblock and both flat ratios drop the depth-3 tier to
    # something smaller (flip 4), because their sub-cap lead is floor(m/N),
    # which is identically zero for m <= 3 at either N; every other tick-scaled
    # curve reproduces the legacy flip.
    legacy = {1: 2, 2: 3, 3: 5, 4: 9, 5: 11}
    expected = {
        "today":       {1: 2, 2: 3, 3: 5, 4: 9, 5: 11},
        "wip1":        {1: 2, 2: 3, 3: 5, 4: 9, 5: 11},
        "chip2":       {1: 2, 2: 3, 3: 5, 4: 9, 5: 11},
        "halfblock":   {1: 2, 2: 3, 3: 4, 4: 9, 5: 11},
        "flatratio32": {1: 2, 2: 3, 3: 4, 4: 9, 5: 11},
        "flatratio8":  {1: 2, 2: 3, 3: 4, 4: 9, 5: 11},
        "chip3":       {1: 2, 2: 3, 3: 5, 4: 9, 5: 11},
        "chip4":       {1: 2, 2: 3, 3: 5, 4: 9, 5: 11},
    }
    curves = {key: fn for key, _s, _l, _c, _ls, _lw, fn in ALL_CURVES}
    bad = 0

    def flip(fn, depth):
        d = depth * 600.0
        p = fn(d)
        m = 1
        while m * 600.0 <= d + p:
            m += 1
        return m

    header = ["depth", "legacy"] + list(expected)
    rows = [[str(d), str(legacy[d])] for d in range(1, 6)]
    for i, depth in enumerate(range(1, 6)):
        for mode, exp in expected.items():
            got = flip(curves[mode], depth)
            if got != exp[depth]:
                failures.append(
                    f"flat-DAA {mode} depth {depth}: expected {exp[depth]}, "
                    f"got {got}")
                bad += 1
            rows[i].append(str(got))

    print("  " + "  ".join(f"{c:>10}" for c in header))
    for r in rows:
        print("  " + "  ".join(f"{c:>10}" for c in r))
    if bad == 0:
        print("  PASS (matches strict >; depth 4 = 9, not 8)")


# ---- reporting / artifacts ----

def _g4(v):
    return f"{v:.4g}"


def print_md_tables():
    for kind, title in (("p", "Penalty P vs tick depth (units of rho)"),
                        ("e", "Required-work multiple E/D = (P+D)/D")):
        header = ["d"] + [c[1] for c in CURVES]
        print(f"\n### {title}\n")
        print("| " + " | ".join(header) + " |")
        print("|" + "---|" * len(header))
        for d in DS:
            cells = [str(int(d))]
            for key, _short, _label, _color, _ls, _lw, fn in CURVES:
                marks = SAMPLE_DEPTHS.get(key)
                if marks and d not in marks:
                    cells.append("-")       # the rule is not evaluated here
                    continue
                v = fn(d) if kind == "p" else e_over_d(fn, d)
                cells.append(_g4(v))
            print("| " + " | ".join(cells) + " |")
    print("\n(Values use 4 significant figures; trailing-zero formatting is cosmetic."
          "\n\"-\": today's rule is only evaluated at whole 600-tick blocks.)")


def _plot(ds, kind, path):
    many = len(CURVES) > 4          # legend goes under the axes
    rows = (len(CURVES) + 1) // 2
    fig = pyplot.figure(figsize=(10, 7 + (0.21 * rows if many else 0)))
    ax = fig.add_subplot()
    ax.grid(color=(0.85, 0.85, 0.85), linewidth=0.6)
    ax.set_axisbelow(True)
    ax.xaxis.set_major_locator(ticker.MultipleLocator(300))
    ax.set_xlim(0, 3000)
    ax.axvline(LOCK, color="#999999", linestyle=":", linewidth=1.0, zorder=1)

    for key, _short, label, color, ls, lw, fn in CURVES:
        marks = SAMPLE_DEPTHS.get(key)
        # A rule with sample depths is not defined below its first one (today
        # there is no reorg shallower than one 600-tick block).
        xs = [d for d in ds if not marks or d >= marks[0]]
        if kind == "p":
            ys = np.array([fn(d) for d in xs])
        else:
            ys = np.array([e_over_d(fn, d) for d in xs])
        ax.plot(xs, ys, color=color, linestyle=ls, linewidth=lw,
                label=label if not marks else None, zorder=ZORDER.get(key, 2))
        if marks:
            # Mark the depths at which the rule is actually evaluated; the
            # legend entry carries line and marker together.
            my = [fn(d) if kind == "p" else e_over_d(fn, d) for d in marks]
            ax.plot(marks, my, color=color, linestyle="none", marker="o",
                    markersize=7, markeredgecolor="white",
                    markeredgewidth=1.2, zorder=11, clip_on=False)
            ax.plot([], [], color=color, linestyle=ls, linewidth=lw,
                    marker="o", markersize=7, markeredgecolor="white",
                    markeredgewidth=1.2,
                    label=label + " (evaluated at the dots)")

    if kind == "p":
        ax.yaxis.set_major_locator(ticker.MultipleLocator(300))
        ax.set_ylim(0, 3000)
        ax.set_ylabel("penalty P (units of rho, one tick's work)", fontsize=14)
        ax.set_title("Parking penalty P vs tick depth", fontsize=13)
    else:
        ax.yaxis.set_major_locator(ticker.MultipleLocator(0.1))
        ax.set_ylim(1.0, 2.05)
        ax.set_ylabel("required work multiple (P+D)/D", fontsize=14)
        ax.set_title("Required-work multiple (P+D)/D vs tick depth", fontsize=13)

    ax.set_xlabel("divergence depth d (ticks; 60 ticks = 1 minute)",
                  fontsize=14)
    if many:
        fig.legend(*ax.get_legend_handles_labels(), loc="lower center",
                   ncol=2, fontsize=9, frameon=False, handlelength=3.2)
        foot = (0.21 * rows + 0.1) / fig.get_figheight()
        pyplot.tight_layout(rect=(0, foot, 1, 1))
    else:
        ax.legend(fontsize=10, loc="upper left")
        pyplot.tight_layout()
    pyplot.savefig(path, dpi=150)
    print(f"Plot saved to {path}")
    pyplot.close(fig)


def write_csv(ds, kind, path):
    with open(path, "w") as f:
        f.write("d," + ",".join('"' + c[2] + '"' for c in CURVES) + "\n")
        for d in ds:
            vals = []
            for _key, _short, _label, _color, _ls, _lw, fn in CURVES:
                v = fn(d) if kind == "p" else e_over_d(fn, d)
                vals.append(f"{v:.6f}")
            f.write(f"{d:.4f}," + ",".join(vals) + "\n")
    print(f"Points written to {path}")


# ---- CLI ----

def curves_spec(s):
    """Parse --curves: comma-separated curve keys and/or sets, de-duplicated,
    returned in ALL_CURVES (narrative) order."""
    toks = [t.strip().lower() for t in s.split(",") if t.strip()]
    if not toks:
        raise argparse.ArgumentTypeError("empty --curves list")
    want = set()
    for t in toks:
        if t in CURVE_SETS:
            want.update(CURVE_SETS[t])
        elif t in CURVE_KEYS:
            want.add(t)
        else:
            raise argparse.ArgumentTypeError(
                f"unknown curve or set: {t!r} (curves: {', '.join(CURVE_KEYS)}; "
                f"sets: {', '.join(CURVE_SETS)})")
    return [k for k in CURVE_KEYS if k in want]


def parse_args():
    ap = argparse.ArgumentParser(
        description="Parking penalty curve generator (tables + plots). With "
                    "no options: today's rule on 600-tick blocks against the "
                    "CHIP's rule.")
    ap.add_argument("--curves", type=curves_spec,
                    default=curves_spec(DEFAULT_CURVES),
                    metavar="KEY[,KEY...]",
                    help="curves to tabulate and plot (default: "
                         f"{DEFAULT_CURVES} = today,flatratio8). Keys: "
                         f"{', '.join(CURVE_KEYS)}. Sets: default; candidates "
                         "(the eight 60-tick shapes); all (today plus those "
                         "eight). The verification always covers every curve.")
    ap.add_argument("--suffix", default="",
                    help="appended to every output file name before the "
                         "extension, e.g. `--suffix _all` writes "
                         "parking_penalty_all.png (default: none)")
    ap.add_argument("--n-points", type=int, default=2401,
                    help="grid resolution for plots/CSV (default: 2401)")
    ap.add_argument("--csv", action="store_true",
                    help="write one points CSV per plot")
    ap.add_argument("--no-plots", action="store_true",
                    help="skip PNG generation (verify + tables/CSV only)")
    ap.add_argument("--tables", action="store_true",
                    help="print the two Markdown tables to stdout")
    ap.add_argument("--img-dir", default=DEFAULT_IMG_DIR,
                    help="PNG output directory (default: the repository's "
                         "img/ directory, found relative to this file)")
    ap.add_argument("--csv-dir", default=".",
                    help="CSV output directory (default: .)")
    return ap.parse_args()


def repro_command(args):
    parts = ["python3", "unparking.py",
             "--curves", ",".join(args.curves),
             "--n-points", str(args.n_points)]
    if args.suffix:
        parts += ["--suffix", args.suffix]
    if args.csv:
        parts.append("--csv")
    if args.no_plots:
        parts.append("--no-plots")
    if args.tables:
        parts.append("--tables")
    if args.img_dir != DEFAULT_IMG_DIR:
        parts += ["--img-dir", args.img_dir]
    if args.csv_dir != ".":
        parts += ["--csv-dir", args.csv_dir]
    return " ".join(parts)


def main():
    global CURVES
    args = parse_args()
    CURVES = [c for c in ALL_CURVES if c[0] in args.curves]

    print("=" * 72)
    print("Parking penalty curves (P, E/D)")
    print(f"reproduce: {repro_command(args)}")
    print(f"curves: {', '.join(c[0] for c in CURVES)}")
    print("=" * 72)

    failures = []
    verify_pins(failures)
    verify_properties(failures)
    verify_flat_daa(failures)

    if failures:
        print(f"\n{len(failures)} failure(s); refusing to emit artifacts:")
        for f in failures:
            print("  FAIL " + f)
        raise SystemExit(1)

    sfx = args.suffix
    ds = list(np.linspace(0.0, LOCK, args.n_points))
    ds.append(3000.0)   # one sample past the lock-in to show the clamped tail

    if not args.no_plots:
        print()
        os.makedirs(args.img_dir, exist_ok=True)
        _plot(ds, "p", os.path.join(args.img_dir, f"parking_penalty{sfx}.png"))
        _plot(ds, "e", os.path.join(args.img_dir, f"parking_required_multiple{sfx}.png"))

    if args.csv:
        print()
        os.makedirs(args.csv_dir, exist_ok=True)
        write_csv(ds, "p", os.path.join(args.csv_dir, f"parking_penalty{sfx}.csv"))
        write_csv(ds, "e", os.path.join(args.csv_dir, f"parking_required_multiple{sfx}.csv"))

    if args.tables:
        print_md_tables()

    print("\nDONE")


if __name__ == "__main__":
    main()
