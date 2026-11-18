#!/usr/bin/env python3
"""Plot per-chunk metrics from joined.csv (chunks.csv joined with pulsehawk).

Six stacked panels share the chunk_n x-axis:

  difficulty   mean_difficulty                    (log y by default)
  block_time   mean_block_time_s                  (log y, 6*10^k grid)
  blocksize    sum_blocksize / blocks             (human byte units)
  tps          sum_txcount / (blocks * block time)
  tps_norm     (mean blocksize / --tx-size) / block time
  stale        stale_events / blocks, shaded above --shade-stale

Missing values are plotted as NaN, so a gap in the data is a visible break
in the line rather than a straight segment across it.

The stale panel's y grid is drawn on OCTAVES by default -- one gridline per
doubling, anchored at 1% -- so 0.125%, 0.25%, 0.5%, 1%, 2%, 4%, 8% each get
their own line and a rate sitting between 1% and 2% is read directly rather
than estimated inside a decade. --stale-ticks decade restores the old
powers-of-ten grid.

tps_norm is size-derived and calibrated so a full 1 MB block at 600 s
block time reads exactly 4 tx/s:  1e6 / 417 / 600 = 4.00.

  ./plot_chunks.py joined.csv --out chunks.png
  ./plot_chunks.py joined.csv --time-ticks 6        # 0.6, 6, 60, 600
  ./plot_chunks.py joined.csv --time-ticks auto --panels block_time
  ./plot_chunks.py joined.csv --stale-scale log2 --panels stale,tps
  ./plot_chunks.py joined.csv --stale-scale log --stale-ticks octave
  ./plot_chunks.py joined.csv --stale-octave-anchor 0.008333
  ./plot_chunks.py joined.csv --difficulty-scale linear --panels difficulty
  cat joined.csv | ./plot_chunks.py - --out chunks.png
"""
import argparse
import csv
import math
import sys

CHUNK_SIZE = 120
NAN = float("nan")
EPS = 1e-12

# key, y label, field in the derived record, log-y
PANELS = [
    ("difficulty", "mean difficulty", "difficulty", True),
    ("block_time", "mean block time (s)", "block_time", True),
    ("blocksize", "mean block size", "blocksize", False),
    ("tps", "throughput (tx/s)", "tps", False),
    ("tps_norm", "norm. tx/s (4TPS@1MB)", "tps_norm", False),
    ("stale", "stale rate (% of blocks)", "stale_rate", False),
]
COLORS = {"difficulty": "C0", "block_time": "C1", "blocksize": "C2",
          "tps": "C3", "tps_norm": "C5", "stale": "C4"}
STALE_COLOR = "C4"

# scales where the y axis is logarithmic, so zeros cannot be placed
LOG_SCALES = ("log", "log2")


def read_joined(path):
    src = sys.stdin if path == "-" else open(path, newline="")
    try:
        r = csv.DictReader(src)
        if not r.fieldnames:
            sys.exit(f"{path}: no header row")
        if "chunk_n" not in r.fieldnames:
            sys.exit(f"{path}: missing chunk_n; header is {r.fieldnames}")
        rows = list(r)
    finally:
        if src is not sys.stdin:
            src.close()
    return rows


def num(rec, key):
    """Float from rec[key], or None for blank/absent/unparseable."""
    v = rec.get(key)
    if v is None:
        return None
    v = v.strip()
    if not v or v.lower() in ("nan", "null"):
        return None
    try:
        f = float(v)
    except ValueError:
        return None
    return f if f == f else None  # drop NaN


def derive(rows, tx_size):
    """Turn CSV strings into per-chunk metrics.

    Returns (records, skipped, bad_time) where bad_time lists chunk_n values
    that carried a non-positive mean_block_time_s.
    """
    out, skipped, bad_time = [], 0, []
    for r in rows:
        try:
            chunk_n = int(float(r["chunk_n"]))
        except (TypeError, ValueError):
            skipped += 1
            continue

        # partial trailing chunk: trust first/last_height over CHUNK_SIZE
        fh, lh = num(r, "first_height"), num(r, "last_height")
        if fh is not None and lh is not None and lh >= fh:
            n_blocks = int(lh - fh) + 1
        else:
            n_blocks = CHUNK_SIZE

        size = num(r, "sum_blocksize")
        txcount = num(r, "sum_txcount")
        btime = num(r, "mean_block_time_s")
        stale = num(r, "stale_events")

        blocksize = size / n_blocks if size is not None else None
        if btime is not None and btime <= 0:
            bad_time.append(chunk_n)
        ok_time = btime is not None and btime > 0

        rec = {
            "chunk_n": chunk_n,
            "n_blocks": n_blocks,
            "difficulty": num(r, "mean_difficulty"),
            "block_time": btime,
            "blocksize": blocksize,
            "tps": ((txcount / n_blocks) / btime
                    if txcount is not None and ok_time else None),
            # size-derived throughput: mean bytes per block, one "tx" per
            # --tx-size bytes, per second. Ignores real tx counts entirely.
            "tps_norm": ((blocksize / tx_size) / btime
                         if blocksize is not None and ok_time else None),
            "stale_rate": stale / n_blocks if stale is not None else None,
            "coverage": num(r, "listener_coverage_pct"),
            "full_coverage": (r.get("full_coverage") or "").strip().lower(),
        }
        out.append(rec)
    out.sort(key=lambda d: d["chunk_n"])
    return out, skipped, bad_time


def stale_runs(recs, thr):
    """Contiguous runs of (first_n, last_n) whose stale_rate > thr.

    A missing value is not evidence either way, so it ends the current run.
    """
    runs, cur = [], None
    for d in recs:
        v = d["stale_rate"]
        if v is not None and v == v and v > thr:
            if cur is None:
                cur = [d["chunk_n"], d["chunk_n"]]
            else:
                cur[1] = d["chunk_n"]
        elif cur is not None:
            runs.append(tuple(cur))
            cur = None
    if cur is not None:
        runs.append(tuple(cur))
    return runs


def compact(nums):
    """'1..3,7,9..10' from a sorted list of ints."""
    out, i = [], 0
    while i < len(nums):
        j = i
        while j + 1 < len(nums) and nums[j + 1] == nums[j] + 1:
            j += 1
        out.append(f"{nums[i]}" if i == j else f"{nums[i]}..{nums[j]}")
        i = j + 1
    return ",".join(out)


def count_gridlines(lo, hi, step):
    first = -(-lo // step) * step
    last = (hi // step) * step
    return 0 if last < first else (last - first) // step + 1


def mantissa_ticks(lo, hi, m):
    """m*10^k values inside [lo, hi], e.g. 0.6, 6, 60, 600 for m=6."""
    if lo <= 0 or hi <= 0 or hi < lo:
        return []
    ticks, k = [], int(math.floor(math.log10(lo / m))) - 1
    while True:
        v = m * 10.0 ** k
        if v > hi * (1 + EPS):
            break
        if v >= lo * (1 - EPS):
            ticks.append(float(f"{v:.12g}"))
        k += 1
        if k > 40:
            break
    return ticks


def snap_to_mantissa(lo, hi, m):
    """Widen [lo, hi] outward to the enclosing m*10^k boundaries."""
    if lo <= 0 or hi <= 0 or hi < lo:
        return lo, hi

    def below(v):
        k = int(math.floor(math.log10(v / m)))
        b = m * 10.0 ** k
        while b > v * (1 + EPS):
            k -= 1
            b = m * 10.0 ** k
        return float(f"{b:.12g}")

    def above(v):
        k = int(math.ceil(math.log10(v / m)))
        b = m * 10.0 ** k
        while b < v * (1 - EPS):
            k += 1
            b = m * 10.0 ** k
        return float(f"{b:.12g}")

    return below(lo), above(hi)


def octave_series(lo, hi, anchor, per_octave):
    """anchor*2**(e/per_octave) values inside [lo, hi], ascending."""
    if not (lo > 0 and hi >= lo and anchor > 0 and per_octave >= 1):
        return []
    e0 = math.floor(math.log2(lo / anchor) * per_octave) - 1
    e1 = math.ceil(math.log2(hi / anchor) * per_octave) + 1
    e0, e1 = max(int(e0), -4000), min(int(e1), 4000)
    out, seen = [], set()
    for e in range(e0, e1 + 1):
        v = float(f"{anchor * 2.0 ** (e / per_octave):.12g}")
        if v < lo * (1 - 1e-9) or v > hi * (1 + 1e-9) or v in seen:
            continue
        seen.add(v)
        out.append(v)
    return out


def octave_grid(lo, hi, anchor):
    """(major, minor) stale-rate tick values on a doubling ladder.

    Whole octaves first, so an axis spanning 0.1%..8% gets
    0.125 / 0.25 / 0.5 / 1 / 2 / 4 / 8. A narrow window (0.8%..2.5%) would
    hold only 1 and 2, which is still the answer to "is this 1% or 2%", so
    refinement to half- and quarter-octaves only kicks in when whole octaves
    leave fewer than two lines in view.
    """
    majors = octave_series(lo, hi, anchor, 1)
    for per in (2, 4):
        if len(majors) >= 2:
            break
        finer = octave_series(lo, hi, anchor, per)
        if len(finer) > len(majors):
            majors = finer
    keep = set(majors)
    minors = [v for v in octave_series(lo, hi, anchor, 4) if v not in keep]
    return majors, minors


def pct_fmt(v, _):
    """Percent label trimmed to 3 significant figures: 1%, 1.41%, 0.833%."""
    p = v * 100.0
    if p == 0:
        return "0%"
    return f"{p:.3g}%"


def octave_label(v):
    return f"{v * 100:.3g}%"


def size_fmt(v, _):
    for unit, div in (("GB", 1e9), ("MB", 1e6), ("kB", 1e3)):
        if abs(v) >= div:
            return f"{v / div:,.1f} {unit}"
    return f"{v:,.0f} B"


def time_fmt(v, _):
    return f"{v:g}"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("csv", nargs="?", default="joined.csv",
                    help="joined.csv path, or - for stdin (default joined.csv)")
    ap.add_argument("--out", help="write PNG here instead of opening a window")
    ap.add_argument("--title", help="plot title (default: the input filename)")
    ap.add_argument("--panels", default=",".join(p[0] for p in PANELS),
                    help="comma list: " + ",".join(p[0] for p in PANELS))
    ap.add_argument("--tx-size", type=float, default=417.0,
                    help="bytes per tx for the tps_norm calibration "
                         "(default 417 = 1e6/2400, i.e. 4 tx/s over 600 s)")
    ap.add_argument("--difficulty-scale", choices=("log", "linear"),
                    default="log",
                    help="y scale for the difficulty panel (default log; "
                         "linear shows the 1.000 vs 1.001 wobble)")
    ap.add_argument("--time-scale", choices=("log", "linear"), default="log",
                    help="y scale for the block time panel (default log)")
    ap.add_argument("--time-ticks", default="6", metavar="M|auto",
                    help="grid mantissa for the block time panel: M puts "
                         "ticks at M*10^k, so 6 gives 0.6, 6, 60, 600 "
                         "(default 6); 'auto' lets matplotlib choose")
    ap.add_argument("--stale-scale", choices=("symlog", "log", "log2", "linear"),
                    default="symlog",
                    help="y scale for the stale panel (default symlog: keeps "
                         "zero-rate chunks visible while expanding the low "
                         "end; log/log2 drop zero chunks entirely; log2 is log "
                         "with the octave grid)")
    ap.add_argument("--stale-ticks", choices=("octave", "decade"),
                    default="octave",
                    help="major y gridline spacing for the stale panel's log "
                         "axis: octave puts a line at every doubling (0.5%%, "
                         "1%%, 2%%, 4%%), decade at every power of ten "
                         "(default octave)")
    ap.add_argument("--stale-octave-anchor", type=float, default=0.01,
                    metavar="RATE",
                    help="rate, as a fraction, that the octave grid is "
                         "anchored on (default 0.01 = 1%%, giving 1%%, 2%%, "
                         "4%%, 8%% upward and 0.5%%, 0.25%% downward)")
    ap.add_argument("--stale-linthresh", type=float, default=0.001,
                    help="linear region below this rate for --stale-scale "
                         "symlog (default 0.001 = 0.1%% per block)")
    ap.add_argument("--shade-stale", type=float, default=2.0, metavar="PCT",
                    help="shade chunks with stale rate above PCT percent "
                         "(default 2; 0 disables)")
    ap.add_argument("--shade-stale-scope", choices=("all", "stale"),
                    default="all",
                    help="where to draw the threshold bands: every panel or "
                         "only the stale panel (default all)")
    ap.add_argument("--grid-step", type=int, default=10,
                    help="chunk interval between x ticks/gridlines "
                         "(0 = automatic; default 10)")
    ap.add_argument("--label-rotation", type=float, default=0.0,
                    help="x tick label rotation in degrees (default 0)")
    ap.add_argument("--shade-incomplete", action="store_true",
                    help="shade chunks whose listener coverage is below 100%%")
    ap.add_argument("--dpi", type=int, default=150)
    ap.add_argument("--width", type=float, default=13.0)
    ap.add_argument("--height", type=float,
                    help="figure height in inches (default: per panel count)")
    a = ap.parse_args()

    if a.tx_size <= 0:
        sys.exit(f"--tx-size must be > 0 (got {a.tx_size:g})")
    if a.shade_stale < 0:
        sys.exit(f"--shade-stale must be >= 0 (got {a.shade_stale:g})")
    if a.stale_linthresh <= 0:
        sys.exit(f"--stale-linthresh must be > 0 (got {a.stale_linthresh:g})")
    if a.stale_octave_anchor <= 0:
        sys.exit(f"--stale-octave-anchor must be > 0 "
                 f"(got {a.stale_octave_anchor:g})")

    if a.time_ticks.strip().lower() == "auto":
        time_mantissa = None
    else:
        try:
            time_mantissa = float(a.time_ticks)
        except ValueError:
            sys.exit(f"--time-ticks: expected a number or 'auto', "
                     f"got {a.time_ticks!r}")
        if not 1.0 < time_mantissa < 10.0:
            sys.exit(f"--time-ticks mantissa must be in (1, 10) so that the "
                     f"decades stay one order of magnitude apart "
                     f"(got {time_mantissa:g})")

    wanted = [s.strip() for s in a.panels.split(",") if s.strip()]
    known = {p[0] for p in PANELS}
    bad = [w for w in wanted if w not in known]
    if bad or not wanted:
        sys.exit(f"--panels: unknown {bad}; choose from {sorted(known)}")
    panels = [p for p in PANELS if p[0] in wanted]

    rows = read_joined(a.csv)
    recs, skipped, bad_time = derive(rows, a.tx_size)
    if not recs:
        sys.exit(f"{a.csv}: no usable chunk_n rows")

    # stale rate is a fraction per block, so 2% is 0.02
    thr = a.shade_stale / 100.0
    runs = stale_runs(recs, thr) if thr > 0 else []
    over = [d for d in recs
            if d["stale_rate"] is not None and d["stale_rate"] > thr]
    gaps = [d["chunk_n"] for d in recs if d["stale_rate"] is None]

    n = len(panels)
    height = a.height if a.height else 2.1 * n + 1.0

    import matplotlib
    if a.out:
        matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.ticker import (AutoLocator, FixedLocator, FuncFormatter,
                                   MultipleLocator, NullFormatter)

    fig, axes = plt.subplots(n, 1, sharex=True, squeeze=False,
                             figsize=(a.width, height))
    axes = [ax for (ax,) in axes]

    xs_all = [d["chunk_n"] for d in recs]
    lo, hi = xs_all[0], xs_all[-1]
    stale_grid = []

    for ax, (key, ylabel, field, logy) in zip(axes, panels):
        # vertical threshold bands, drawn first so data stays on top
        if runs and (a.shade_stale_scope == "all" or key == "stale"):
            for first, last in runs:
                ax.axvspan(first - 0.5, last + 0.5,
                           color=STALE_COLOR, alpha=0.10,
                           linewidth=0, zorder=0.5)

        use_log = logy
        if key == "difficulty" and a.difficulty_scale == "linear":
            use_log = False
        if key == "block_time" and a.time_scale == "linear":
            use_log = False

        # one y value per chunk; NaN means "no data" and breaks the line
        ys = []
        for d in recs:
            v = d.get(field)
            if v is None or (use_log and v <= 0):
                ys.append(NAN)
            elif (key == "stale" and a.stale_scale in LOG_SCALES
                  and v <= 0):
                ys.append(NAN)  # strict log cannot place a zero
            else:
                ys.append(v)

        finite = [v for v in ys if v == v]
        if not finite:
            ax.text(0.5, 0.5, f"no usable {key} data", transform=ax.transAxes,
                    ha="center", va="center", color="0.5")
            ax.set_ylabel(ylabel)
            ax.grid(True, alpha=0.3)
            continue

        ax.plot(xs_all, ys,
                marker="o" if len(xs_all) <= 60 else None,
                markersize=3.5,
                linewidth=1.2,
                color=COLORS[key],
                zorder=2)

        if key == "stale":
            if a.stale_scale == "symlog":
                ax.set_yscale("symlog", linthresh=a.stale_linthresh)
            elif a.stale_scale in LOG_SCALES:
                ax.set_yscale("log")
        elif use_log:
            ax.set_yscale("log")

        ax.set_ylabel(ylabel)
        ax.grid(True, which="major", alpha=0.35)
        if use_log or (key == "stale" and a.stale_scale != "linear"):
            ax.grid(True, which="minor", axis="y", alpha=0.15)

        lo_y, hi_y = min(finite), max(finite)
        if lo_y == hi_y:
            if use_log or (key == "stale" and a.stale_scale in LOG_SCALES):
                ax.set_ylim(lo_y / 1.5, hi_y * 1.5)
            else:
                pad = abs(lo_y) * 0.5 or 0.5
                ax.set_ylim(lo_y - pad, hi_y + pad)

        if key == "blocksize":
            ax.yaxis.set_major_formatter(FuncFormatter(size_fmt))
        if key == "stale":
            ax.yaxis.set_major_formatter(FuncFormatter(pct_fmt))

            # Octave grid: one line per doubling. For symlog the linear
            # region below linthresh has no octaves, so the ladder starts
            # there; matplotlib keeps its own ticks below, which is what
            # makes zero chunks readable.
            octave = (a.stale_ticks == "octave"
                      or a.stale_scale == "log2")
            if octave and a.stale_scale != "linear":
                lo_t, hi_t = ax.get_ylim()
                if a.stale_scale == "symlog":
                    lo_t = max(lo_t, a.stale_linthresh)
                majors, minors = octave_grid(lo_t, hi_t,
                                             a.stale_octave_anchor)
                if len(majors) >= 2:
                    ax.yaxis.set_major_locator(FixedLocator(majors))
                    if minors:
                        ax.yaxis.set_minor_locator(FixedLocator(minors))
                        ax.yaxis.set_minor_formatter(NullFormatter())
                    stale_grid = majors

        if key == "block_time" and use_log and time_mantissa is not None:
            # 6*10^k grid; widen the view to the enclosing boundaries if the
            # data window holds fewer than two of them, so the grid never
            # collapses to a single line
            lo_v, hi_v = ax.get_ylim()
            ticks = mantissa_ticks(lo_v, hi_v, time_mantissa)
            if len(ticks) < 2:
                lo_v, hi_v = snap_to_mantissa(lo_v, hi_v, time_mantissa)
                ticks = mantissa_ticks(lo_v, hi_v, time_mantissa)
                if ticks:
                    ax.set_ylim(lo_v, hi_v)
            if len(ticks) >= 2:
                ax.yaxis.set_major_locator(FixedLocator(ticks))
            ax.yaxis.set_major_formatter(FuncFormatter(time_fmt))

        if key == "tps_norm":
            # the calibration anchor: 4 tx/s == full 1 MB block at 600 s
            ax.axhline(4.0, color="0.35", linestyle="--", linewidth=0.8,
                       zorder=1)
            ax.annotate("4 tx/s (1 MB, 600 s)",
                        xy=(0.995, 4.0), xycoords=("axes fraction", "data"),
                        ha="right", va="bottom", fontsize=7, color="0.35")

        if key == "stale" and thr > 0:
            # shade the area of the curve above the threshold; NaN counts
            # as "not above", and interpolate=False keeps a gap a gap
            where = [v == v and v > thr for v in ys]
            fill = [v if w else thr for v, w in zip(ys, where)]
            if any(where):
                ax.fill_between(xs_all, thr, fill, where=where,
                                interpolate=False,
                                color=STALE_COLOR, alpha=0.28,
                                linewidth=0, zorder=1)
            ax.axhline(thr, color=STALE_COLOR, linestyle="--",
                       linewidth=0.8, zorder=1)
            ax.annotate(f"{a.shade_stale:g}%", xy=(0.995, thr),
                        xycoords=("axes fraction", "data"),
                        ha="right", va="bottom", fontsize=7,
                        color=STALE_COLOR)

        if a.shade_incomplete:
            for d in recs:
                cov = d["coverage"]
                if cov is not None and cov < 100.0:
                    ax.axvspan(d["chunk_n"] - 0.5, d["chunk_n"] + 0.5,
                               color="0.5", alpha=0.10, linewidth=0,
                               zorder=0.4)

    # clip to the data: no phantom ticks at -10 or past the last chunk
    for ax in axes:
        ax.set_xlim(lo - 0.5, hi + 0.5)

    bottom = axes[-1]
    step = max(0, a.grid_step)
    if step and count_gridlines(lo, hi, step) >= 2:
        bottom.xaxis.set_major_locator(MultipleLocator(step))
    elif step:
        print(f"note: {lo}..{hi} holds fewer than two multiples of {step}; "
              f"using automatic x ticks", file=sys.stderr)
        bottom.xaxis.set_major_locator(AutoLocator())

    bottom.xaxis.set_major_formatter(FuncFormatter(lambda v, _: f"{int(v):,}"))
    bottom.set_xlabel("chunk_n (120-block chunks)")
    for lbl in bottom.get_xticklabels():
        lbl.set_rotation(a.label_rotation)
        lbl.set_horizontalalignment(
            "right" if a.label_rotation else "center")

    fig.suptitle(a.title or a.csv)
    fig.tight_layout(rect=(0, 0, 1, 0.99) if (a.title or a.csv) else None)

    if a.out:
        fig.savefig(a.out, dpi=a.dpi)
        print(f"wrote {a.out}: {len(recs)} chunks, chunk_n {lo}..{hi}")
        for key, _, field, _ in panels:
            vals = [d[field] for d in recs if d.get(field) is not None]
            if vals:
                gaps_n = sum(1 for d in recs if d.get(field) is None)
                tail = f"  ({gaps_n} gap{'s' if gaps_n != 1 else ''})" \
                    if gaps_n else ""
                print(f"  {key:9s} {min(vals):.4g} .. {max(vals):.4g}{tail}")
        if "block_time" in wanted and a.time_scale == "log":
            lo_v, hi_v = axes[[p[0] for p in panels].index("block_time")] \
                .get_ylim()
            label = ("auto" if time_mantissa is None
                     else f"{time_mantissa:g}x10^k")
            print(f"  block_time grid: {label}, view {lo_v:.3g}..{hi_v:.3g} s")
        if "stale" in wanted and stale_grid:
            print(f"  stale grid: octave@{a.stale_octave_anchor * 100:g}% -> "
                  + ", ".join(octave_label(v) for v in stale_grid))
        if "tps_norm" in wanted:
            implied = 1e6 / a.tx_size / 600.0
            print(f"  tps_norm calib: {a.tx_size:g} B/tx -> "
                  f"1 MB @ 600 s = {implied:.2f} tx/s")
        if thr > 0:
            print(f"  stale >{a.shade_stale:g}%: {len(over)} chunk(s) in "
                  f"{len(runs)} run(s)")
            for first, last in runs:
                print(f"    chunk_n {first}..{last}")
    else:
        plt.show()

    if skipped:
        print(f"warning: skipped {len(skipped)} row(s) with bad chunk_n",
              file=sys.stderr)
    if gaps:
        print(f"warning: stale_rate missing for {len(gaps)} chunk(s), drawn "
              f"as breaks: {compact(gaps)}", file=sys.stderr)
    if bad_time:
        print(f"warning: non-positive mean_block_time_s for chunk(s) "
              f"{compact(sorted(bad_time))}; tps/tps_norm left undefined "
              f"there (pulsehawk should not emit this)", file=sys.stderr)
    missing = [k for k, _, f, _ in panels
               if all(d.get(f) is None for d in recs)]
    if missing:
        print(f"warning: no data for panel(s) {missing} - columns absent or "
              f"blank in {a.csv}", file=sys.stderr)


if __name__ == "__main__":
    main()
