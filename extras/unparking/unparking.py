#!/usr/bin/env python3
"""
Parking penalty curves: P vs tick depth and required-work multiple E/D vs
tick depth. Reproduces the numbers and plots behind the unparking rationale.

Five penalty shapes are implemented, in narrative order:

  1. CHIP-1  the unmodified height-keyed Amaury staircase: the count-keyed
             switch run verbatim at 60-tick blocks, so depth 4 (the 2x rule)
             lands at d = 240.
  2. wip1    the tick-keyed port: emulated depth = floor(d/600) with
             window-halving, turning the staircase into linear segments that
             collide at d = 1200.
  3. CHIP-2  the tick-scaled Amaury staircase: the shape stretched to ticks
             (30rho below 600, then 300rho / 600rho bands).
  4. jump    the flat-then-jump candidate: a single half-block for every
             depth below the lock-in, then the 2x rule. Drift-proof and
             P-monotone, but its E/D falls across the shallow range and then
             steps. Not legacy-equivalent at 600 ticks (depth 3 differs).
  5. CHIP-3  the final rule: P = D * clamp(d,600,2400)^2 / 5760000, monotone
             in E/D.

All penalties are output in units of rho (the work per tick), so the tables
are schedule-independent; under uniform difficulty D = rho * d and
E/D = (P+D)/D = 1 + P/(rho*d).

Verification (hard failures; artifacts are refused on any mismatch):

  - every cell of the two hand-written tables is embedded here as a string
    (preserving its rounding) and re-derived from the functions,
  - structural self-tests pin the rationale's claims: CHIP-3 is monotone in
    E/D, is flat D/16 below 600, equals D at the lock-in and W/2 at d=1200;
    wip1 is non-monotone in P across the d=1200 seam; CHIP-2 is non-monotone
    in E/D at its seams; jump is P-monotone but E/D-decreasing then a step,
  - flat-DAA whole-block equivalence (strict E > D + P) is re-derived per
    depth and matched between the legacy count-keyed rule and CHIP-3.

Artifacts (see --img-dir / --csv-dir, defaults match the CHIP layout):
  img/parking_penalty.png
  img/parking_required_multiple.png
  parking_penalty.csv
  parking_required_multiple.csv

Reproducibility: the exact command line is echoed at the top of the run.
Run from the repository root so the default --img-dir matches the docs.
"""

import argparse
import os
import sys

import numpy as np
import matplotlib.pyplot as pyplot
import matplotlib.ticker as ticker

# ---- constants ----
BASE = 600            # base interval, ticks
LOCK = 2400           # 2x lock-in depth, ticks
DEN = 5_760_000       # LOCK ** 2
DEFAULT_IMG_DIR = "../../img"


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


def p_jump(d, tau=60.0):
    """Flat-then-jump: half a tau-tick block below the lock-in, then P = D."""
    if d < 2400:
        return tau / 2.0                # half a 60-tick block = 30 rho
    return float(d)                     # 2x rule, P = D


def p_square(d):
    """Final rule: P = D * clamp(d,600,2400)^2 / 5760000."""
    x = min(max(d, 600.0), 2400.0)
    return d * x * x / DEN


def e_over_d(fn, d):
    """Required-work multiple (P+D)/D = 1 + P/(rho*d)."""
    if d == 0:
        return float("nan")
    return 1.0 + fn(d) / d


# ---- curve metadata: (key, short, plot label, color, linestyle, width, fn) ----

CURVES = [
    ("chip1", "CHIP-1", "CHIP-1 (height-keyed Amaury staircase)", "#d62728", "--", 1.8, p_amaury_height),
    ("wip1",  "wip1",   "wip1 (tick-keyed Amaury)",                "#9467bd", "--", 1.8, p_amaury_tick),
    ("chip2", "CHIP-2", "CHIP-2 (tick-scaled Amaury staircase)",   "#1f77b4", "-",  2.0, p_chip_step),
    ("jump",  "jump",   "jump (flat 1/2, then 2x)",                "#ff7f0e", "-.", 1.8, p_jump),
    ("chip3", "CHIP-3", "CHIP-3 (saturated parabola)",             "#e377c2", "-",  2.4, p_square),
]

# Drawing order, bottom to top. Decoupled from CURVES so the table and legend
# order (narrative) stays independent of which line covers which.
ZORDER = {"jump": 2, "chip2": 3, "wip1": 4, "chip3": 5, "chip1": 6}


# ---- hand-derived pins, verbatim from the rationale (rounding preserved) ----

DS = [60, 120, 180, 240, 600, 900, 1200, 1500, 1800, 2100, 2400]

P_PINS = {
    "chip1": ["30", "30", "60", "240", "600", "900", "1200", "1500",
              "1800", "2100", "2400"],
    "wip1":  ["0", "0", "0", "0", "300", "450", "300", "450",
              "600", "750", "2400"],
    "chip2": ["30", "30", "30", "30", "300", "300", "300", "300",
              "600", "600", "2400"],
    "jump":  ["30", "30", "30", "30", "30", "30", "30", "30",
              "30", "30", "2400"],
    "chip3": ["3.75", "7.5", "11.25", "15", "37.5", "126.6", "300",
              "585.9", "1012.5", "1607.8", "2400"],
}

E_PINS = {
    "chip1": ["1.500", "1.250", "1.333", "2.000", "2.000", "2.000",
              "2.000", "2.000", "2.000", "2.000", "2.000"],
    "wip1":  ["1.000", "1.000", "1.000", "1.000", "1.500", "1.500",
              "1.250", "1.300", "1.333", "1.357", "2.000"],
    "chip2": ["1.500", "1.250", "1.167", "1.125", "1.500", "1.333",
              "1.250", "1.200", "1.333", "1.286", "2.000"],
    "jump":  ["1.500", "1.250", "1.167", "1.125", "1.050", "1.033",
              "1.025", "1.020", "1.017", "1.014", "2.000"],
    "chip3": ["1.0625", "1.0625", "1.0625", "1.0625", "1.0625",
              "1.1406", "1.2500", "1.3906", "1.5625", "1.7656",
              "2.0000"],
}


# ---- verification ----

def _ndigits(s):
    return len(s.split(".")[1]) if "." in s else 0


def verify_pins(failures):
    print("Pin verification (hand-derived table cells):")
    total = 0
    bad = 0
    for key, short, label, _color, _ls, _lw, fn in CURVES:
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

    jump_p = [p_jump(d) for d in ticks]
    check("jump P monotone (no decrease anywhere)",
          all(b >= a - 1e-12 for a, b in zip(jump_p, jump_p[1:])))

    jump_emd = [e_over_d(p_jump, d) for d in ticks]
    check("jump E/D is not monotone",
          any(b < a - 1e-12 for a, b in zip(jump_emd, jump_emd[1:])))


def verify_flat_daa(failures):
    print("Flat-DAA whole-block equivalence (strict E > D + P, 600-tick blocks):")
    # depth 1-3 are the tiered rule; depth 4+ is the 2x rule, strict > gives 2*N+1.
    expected = {1: 2, 2: 3, 3: 5, 4: 9, 5: 11}
    rows = [("depth", "CHIP-1 flip", "CHIP-3 flip", "match")]
    bad = 0
    for depth in range(1, 6):
        D = depth * 600.0
        if depth <= 2:
            legacy_p = 300.0
        elif depth == 3:
            legacy_p = 600.0
        else:
            legacy_p = D
        square_p = p_square(depth * 600.0)

        m_leg = 1
        while m_leg * 600.0 <= D + legacy_p:
            m_leg += 1
        m_sq = 1
        while m_sq * 600.0 <= D + square_p:
            m_sq += 1

        match = m_leg == m_sq
        expected_match = match and m_sq == expected.get(depth)
        if not expected_match:
            failures.append(
                f"flat-DAA depth {depth}: expected {expected.get(depth)},"
                f" got legacy={m_leg} square={m_sq}")
            bad += 1
        rows.append((str(depth), str(m_leg), str(m_sq),
                     "yes" if expected_match else "NO"))

    for r in rows:
        print("  " + "  ".join(f"{c:>6}" for c in r))
    if bad == 0:
        print("  PASS (matches strict->; depth 4 = 9, not 8)")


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
            for _key, _short, _label, _color, _ls, _lw, fn in CURVES:
                v = fn(d) if kind == "p" else e_over_d(fn, d)
                cells.append(_g4(v))
            print("| " + " | ".join(cells) + " |")
    print("\n(Values use 4 significant figures; trailing-zero formatting is cosmetic.)")


def _plot(ds, kind, path):
    fig = pyplot.figure(figsize=(10, 7))
    ax = fig.add_subplot()
    ax.grid(color=(0.8, 0.8, 0.8))
    ax.xaxis.set_major_locator(ticker.MultipleLocator(300))
    ax.set_xlim(0, 3000)

    for key, _short, label, color, ls, lw, fn in CURVES:
        if kind == "p":
            ys = np.array([fn(d) for d in ds])
        else:
            ys = np.array([e_over_d(fn, d) for d in ds])
        ax.plot(ds, ys, color=color, linestyle=ls, linewidth=lw, label=label,
                zorder=ZORDER.get(key, 2))

    if kind == "p":
        ax.yaxis.set_major_locator(ticker.MultipleLocator(300))
        ax.set_ylim(0, 3000)
        ax.set_ylabel("penalty P (units of rho)", fontsize=14)
        ax.set_title("Parking penalty P vs tick depth", fontsize=13)
    else:
        ax.yaxis.set_major_locator(ticker.MultipleLocator(0.1))
        ax.set_ylim(1.0, 2.05)
        ax.set_ylabel("(P+D)/D", fontsize=14)
        ax.set_title("Required-work multiple (P+D)/D vs tick depth", fontsize=13)

    ax.set_xlabel("divergence depth d (ticks)", fontsize=14)
    ax.legend(fontsize=10)
    pyplot.tight_layout()
    pyplot.savefig(path, dpi=150)
    print(f"Plot saved to {path}")
    pyplot.close(fig)


def write_csv(ds, kind, path):
    with open(path, "w") as f:
        f.write("d," + ",".join(c[2] for c in CURVES) + "\n")
        for d in ds:
            vals = []
            for _key, _short, _label, _color, _ls, _lw, fn in CURVES:
                v = fn(d) if kind == "p" else e_over_d(fn, d)
                vals.append(f"{v:.6f}")
            f.write(f"{d:.4f}," + ",".join(vals) + "\n")
    print(f"Points written to {path}")


# ---- CLI ----

def parse_args():
    ap = argparse.ArgumentParser(
        description="Parking penalty curve generator (tables + plots).")
    ap.add_argument("--n-points", type=int, default=2401,
                    help="grid resolution for plots/CSV (default: 2401)")
    ap.add_argument("--csv", action="store_true",
                    help="write one points CSV per plot")
    ap.add_argument("--no-plots", action="store_true",
                    help="skip PNG generation (verify + tables/CSV only)")
    ap.add_argument("--tables", action="store_true",
                    help="print the two Markdown tables to stdout")
    ap.add_argument("--img-dir", default=DEFAULT_IMG_DIR,
                    help=f"PNG output directory (default: {DEFAULT_IMG_DIR})")
    ap.add_argument("--csv-dir", default=".",
                    help="CSV output directory (default: .)")
    return ap.parse_args()


def repro_command(args):
    parts = ["python3", "unparking.py",
             "--n-points", str(args.n_points)]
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
    args = parse_args()

    print("=" * 72)
    print("Parking penalty curves (P, E/D)")
    print(f"reproduce: {repro_command(args)}")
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

    ds = list(np.linspace(0.0, LOCK, args.n_points))
    ds.append(3000.0)   # one sample past the lock-in to show the clamped tail

    if not args.no_plots:
        print()
        os.makedirs(args.img_dir, exist_ok=True)
        _plot(ds, "p", os.path.join(args.img_dir, "parking_penalty.png"))
        _plot(ds, "e", os.path.join(args.img_dir, "parking_required_multiple.png"))

    if args.csv:
        print()
        os.makedirs(args.csv_dir, exist_ok=True)
        write_csv(ds, "p", os.path.join(args.csv_dir, "parking_penalty.csv"))
        write_csv(ds, "e", os.path.join(args.csv_dir, "parking_required_multiple.csv"))

    if args.tables:
        print_md_tables()

    print("\nDONE")


if __name__ == "__main__":
    main()
