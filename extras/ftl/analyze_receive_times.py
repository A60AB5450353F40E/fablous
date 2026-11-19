#!/usr/bin/env python3
"""
Analyze receive_times.csv: forward-excursion tail, MTP relation, node attribution.

  ./analyze_receive_times.py receive_times.csv
  ./analyze_receive_times.py receive_times.csv --inspect 15
  ./analyze_receive_times.py receive_times.csv --margin 12 --cap 0
  ./analyze_receive_times.py receive_times.csv --hist-bin 6 --hist-range -60 900
  ./analyze_receive_times.py receive_times.csv --hist-of both --linear-y
  ./analyze_receive_times.py receive_times.csv --hist-bin 60 --xtick 120

lag  = accepted_at - timestamp    (negative = block stamped ahead of receipt)
fwd  = -lag                       (the forward excursion the margin must cover)
D    = timestamp - MTP_prev(11)   (CONFOUNDED by the MTP lag; use D - median(D))

The FTL acceptance test at the worst peer offset is

    reject  iff  fwd > margin - cap

so "margin - cap" is the column this script checks against the observed tail.
With the default cap of 0 the page is exactly the margin, so the forward figure
carries a single limit rather than a limit plus a "margin with cap 0" twin.

Sign conventions, since two of them meet here:

  fwd > 0   the block's timestamp is ahead of the first observed receipt
  fwd < 0   the block was received before the time it stamps
  lag < 0   same fact as fwd > 0, stated from the acceptor's side
  D - med   the excursion beyond what the cadence alone explains

Figures use fixed-width baskets anchored at zero, so a threshold that is a
multiple of the basket width falls on a boundary. Counts are plotted on a log
axis: the bulk of the distribution runs to thousands of blocks while the tail
that decides the FTL question is one or two, which a linear bar renders as
nothing. The twin step curve is the count at or above each basket floor, the
same number the threshold table reports.

X tick labels are rotated vertical and default to one every --xtick seconds;
raise --xtick (or --hist-bin) when a wide range makes the axis crowded.
"""
import argparse
import csv
import json
import math
import os
import statistics
import sys
import urllib.request
from datetime import datetime, timezone

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as pyplot
import matplotlib.ticker as ticker

ENDPOINT = "https://gql.chaingraph.pat.mn/v1/graphql"

BAR_COLOR = "#1f77b4"
CUM_COLOR = "#d62728"
REJECT_COLOR = "#d62728"


def parse_cell(s):
    try:
        return float(s)
    except ValueError:
        t = s.strip()
        if t.endswith("Z"):
            t = t[:-1] + "+00:00"
        dt = datetime.fromisoformat(t)
        if dt.tzinfo is None:
            dt = dt.replace(tzinfo=timezone.utc)
        return dt.timestamp()


def q(xs, p):
    """Nearest-rank quantile, clamped. NOT a valid estimate above 1 - 1/n."""
    n = len(xs)
    if n == 0:
        return float("nan")
    i = min(n - 1, max(0, math.ceil(p * n) - 1))
    return sorted(xs)[i]


def label(p, n):
    """Honest label: above 1 - 1/n the quantile is just a top-order statistic."""
    if p >= 1 - 1 / max(n, 1):
        return f"max-{round((1 - p) * n)}"
    return f"p{p * 100:.2f}".rstrip("0").rstrip(".")


def load(path):
    rows, gaps_seen = {}, 0
    with open(path, newline="") as f:
        for r in csv.DictReader(f):
            try:
                rows[int(r["height"])] = (int(r["timestamp"]),
                                          parse_cell(r["accepted_at"]))
            except (KeyError, TypeError, ValueError):
                gaps_seen += 1
    return rows, gaps_seen


def query_acceptors(heights, endpoint=ENDPOINT, timeout=40.0):
    """All acceptors for these heights, no node filter: {height: (ts, [(n, lag)])}."""
    hl = ", ".join(str(h) for h in heights)
    query = ("query {\n"
             "  block(where: {height: {_in: [" + hl + "]}}) {\n"
             "    height\n"
             "    timestamp\n"
             "    accepted_by {\n"
             "      accepted_at\n"
             "      node { name }\n"
             "    }\n"
             "  }\n"
             "}")
    req = urllib.request.Request(
        endpoint, data=json.dumps({"query": query}).encode(),
        headers={"Content-Type": "application/json",
                 "User-Agent": "fablous-ftl-check/1.0"})
    with urllib.request.urlopen(req, timeout=timeout) as resp:
        payload = json.loads(resp.read().decode())
    if payload.get("errors"):
        sys.exit("query rejected: " + json.dumps(payload["errors"])[:400])
    out = {}
    for b in (payload.get("data") or {}).get("block") or []:
        h, ts = int(b["height"]), int(b["timestamp"])
        entries = []
        for a in b.get("accepted_by") or []:
            name = ((a.get("node") or {}).get("name")) or "?"
            s = a.get("accepted_at")
            if not s:
                continue
            try:
                entries.append((name, parse_cell(s) - ts))
            except ValueError:
                pass
        out[h] = (ts, entries)
    return out


def attribution(heights, tag, endpoint):
    """Print every acceptor's lag and the spread.

    The decisive test for a forward excursion: if a block has >= 2 acceptors
    and their lags AGREE, the block is stamped ahead (all nodes see it). If the
    spread is large and one node is the outlier, that node's clock is behind
    and the block is not the anomalous one.
    """
    if not heights:
        return
    res = query_acceptors(heights, endpoint)
    print(f"\n--- {tag}: {len(heights)} heights, every acceptor ---")
    for h in heights:
        if h not in res:
            print(f"  {h}: no block returned")
            continue
        ts, entries = res[h]
        if not entries:
            print(f"  {h}: no accepted_at")
            continue
        lags = [l for _n, l in entries]
        spread = max(lags) - min(lags) if len(lags) > 1 else 0.0
        when = datetime.fromtimestamp(ts, timezone.utc).strftime(
            "%Y-%m-%d %H:%M:%SZ")
        print(f"  height {h}  {when}  acceptors {len(entries)}  "
              f"spread {spread:8.1f}s")
        for name, lag in entries:
            print(f"    {name:28s} lag {lag:9.1f}s")


# ---------------------------------------------------------------- histogram

def basket_counts(values, bin_s):
    """Basket index -> count. Basket k covers [k*bin, (k+1)*bin)."""
    counts = {}
    for v in values:
        k = math.floor(v / bin_s)
        counts[k] = counts.get(k, 0) + 1
    return counts


def plot_histogram(values, title, xlabel, out_path, bin_s=6.0, lo=None,
                   hi=None, marks=(), log_y=True, reject_from=None,
                   note=None, xtick=60.0, dpi=150):
    """Render one fixed-width basket histogram to a PNG.

    Bars are the count per basket; the twin step curve is the count at or
    above each basket floor, resolved over the whole distribution so a clipped
    view still reports the true tail. `reject_from` shades the region beyond
    that value. `marks` is a list of (value, label) drawn as vertical rules.

    X tick labels are rotated vertical: with 6 s baskets over a 2,000 s range
    an unrotated axis sets ~34 labels that cannot fit, and even a 60 s tick
    collides at the default figure width. `xtick` sets the major spacing; the
    minor spacing is a sixth of it.
    """
    vals = [v for v in values if v is not None and math.isfinite(v)]
    n = len(vals)
    if n == 0:
        print(f"  {out_path}: no data, not written")
        return None

    counts = basket_counts(vals, bin_s)
    ks = sorted(counts)
    klo = math.floor(lo / bin_s) if lo is not None else ks[0]
    khi = (math.ceil(hi / bin_s) - 1) if hi is not None else ks[-1]
    if khi < klo:
        print(f"  {out_path}: empty rendering range, not written")
        return None

    below = sum(c for k, c in counts.items() if k < klo)
    run = n - below
    xs, cs, cums = [], [], []
    for k in range(klo, khi + 1):
        c = counts.get(k, 0)
        xs.append(k * bin_s)
        cs.append(c)
        cums.append(run)
        run -= c

    fig, ax = pyplot.subplots(figsize=(11.5, 6.8))
    ax.set_facecolor("#fbfbfb")
    ax.grid(color=(0.85, 0.85, 0.85), linewidth=0.6, which="major")
    ax.set_axisbelow(True)

    nz = [(x, c) for x, c in zip(xs, cs) if c > 0]
    ax.bar([x for x, _ in nz], [c for _, c in nz], width=bin_s * 0.9,
           align="edge", color=BAR_COLOR, linewidth=0, zorder=3,
           label="blocks per basket")

    ax2 = ax.twinx()
    ax2.step(xs, cums, where="post", color=CUM_COLOR, linewidth=1.6,
             zorder=4, label="blocks at or above basket floor")
    ax2.set_facecolor("none")

    top = max(n * 1.6, max(counts.values()) * 6.0)
    bottom = 0.75
    if log_y:
        ax.set_yscale("log")
        ax2.set_yscale("log")
        ax.set_ylim(bottom, top)
        ax2.set_ylim(bottom, top)
        ax.yaxis.set_major_formatter(ticker.FuncFormatter(
            lambda v, _p: f"{v:g}"))
        ax2.yaxis.set_major_formatter(ticker.FuncFormatter(
            lambda v, _p: f"{v:g}"))
    else:
        ax.set_ylim(0, max(counts.values()) * 1.15)
        ax2.set_ylim(0, n * 1.05)

    if reject_from is not None and reject_from >= xs[0]:
        ax.axvspan(max(reject_from, xs[0]), xs[-1] + bin_s, color=REJECT_COLOR,
                   alpha=0.07, zorder=1, linewidth=0)

    for mv, ml in marks:
        if not (xs[0] <= mv <= xs[-1] + bin_s):
            continue
        ax.axvline(mv, color=REJECT_COLOR, linestyle="--", linewidth=1.3,
                   zorder=5)
        ax.annotate(ml, xy=(mv, 0.985), xycoords=("data", "axes fraction"),
                    xytext=(2, 0), textcoords="offset points",
                    rotation=90, va="top", ha="left", fontsize=8,
                    color=REJECT_COLOR, zorder=6)

    ax.axvline(0, color="#555555", linewidth=1.0, zorder=5)
    ax.set_xlim(xs[0], xs[-1] + bin_s)
    ax.xaxis.set_major_locator(ticker.MultipleLocator(xtick))
    ax.xaxis.set_minor_locator(
        ticker.MultipleLocator(max(xtick / 6.0, 1.0)))
    ax.tick_params(axis="x", labelsize=8, which="major")
    for lbl in ax.get_xticklabels():
        lbl.set_rotation(90)
        lbl.set_ha("center")
        lbl.set_va("top")
    ax.set_xlabel(xlabel, fontsize=11, labelpad=6)
    ax.set_ylabel("blocks per basket" + (" (log)" if log_y else ""),
                  fontsize=11, color=BAR_COLOR)
    ax2.set_ylabel("blocks at or above (log)" if log_y
                   else "blocks at or above", fontsize=11, color=CUM_COLOR)
    ax.tick_params(axis="y", labelcolor=BAR_COLOR)
    ax2.tick_params(axis="y", labelcolor=CUM_COLOR)

    subtitle = f"{n} blocks, {bin_s:g} s baskets"
    if (klo, khi) != (ks[0], ks[-1]):
        subtitle += (f", view {xs[0]:g} to {xs[-1] + bin_s:g} s "
                     f"of {ks[0] * bin_s:g} to {(ks[-1] + 1) * bin_s:g} s")
    ax.set_title(f"{title}\n{subtitle}", fontsize=12)

    if note:
        ax.annotate(note, xy=(0.5, -0.18), xycoords="axes fraction",
                    ha="center", va="top", fontsize=8.5, color="#444444")

    h1, l1 = ax.get_legend_handles_labels()
    h2, l2 = ax2.get_legend_handles_labels()
    ax.legend(h1 + h2, l1 + l2, fontsize=9, loc="upper left",
              framealpha=0.9)

    fig.tight_layout()
    fig.savefig(out_path, dpi=dpi)
    pyplot.close(fig)
    print(f"Figure saved to {out_path}")
    return out_path


# ---------------------------------------------------------------- main

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("csv", nargs="?", default="receive_times.csv")
    ap.add_argument("--margin", type=float, default=12.0,
                    help="FTL margin in minutes (default: 12)")
    ap.add_argument("--cap", type=float, default=0.0,
                    help="peer-offset cap in minutes (default: 0)")
    ap.add_argument("--inspect", type=int, default=0, metavar="N",
                    help="re-query the N most forward-stamped blocks with no "
                         "node filter and print every acceptor")
    ap.add_argument("--controls", type=int, default=5, metavar="N",
                    help="also inspect N near-median blocks as a reference "
                         "(default: 5)")
    ap.add_argument("--endpoint", default=ENDPOINT)
    ap.add_argument("--hist-of", choices=("fwd", "ddev", "both", "none"),
                    default="fwd",
                    help="which distribution to plot (default: fwd). 'ddev' "
                         "is D - median(D), the MTP-relative excursion with "
                         "the median lag removed")
    ap.add_argument("--hist-bin", type=float, default=60.0,
                    help="basket width in seconds (default: 6)")
    ap.add_argument("--hist-range", type=float, nargs=2, default=None,
                    metavar=("LO", "HI"),
                    help="x-range for the forward figure; default is the "
                         "whole distribution")
    ap.add_argument("--xtick", type=float, default=60.0,
                    help="major x tick spacing in seconds (default: 60); "
                         "raise it when the axis is crowded")
    ap.add_argument("--linear-y", action="store_true",
                    help="use a linear count axis instead of log")
    ap.add_argument("--img-dir", default=".",
                    help="PNG output directory (default: .)")
    ap.add_argument("--dpi", type=int, default=150)
    args = ap.parse_args()

    rows, dropped = load(args.csv)
    if not rows:
        sys.exit(f"{args.csv}: no usable rows")
    hs = sorted(rows)
    span = hs[-1] - hs[0] + 1
    print(f"{len(hs)} blocks, {hs[0]}..{hs[-1]}, "
          f"{span - len(hs)} missing heights"
          + (f", {dropped} unparsable rows" if dropped else ""))

    lags = {h: rows[h][1] - rows[h][0] for h in hs}
    fwd = {h: -lags[h] for h in hs}
    fv = list(fwd.values())
    n = len(fv)

    print("\nforward excursion  timestamp - accepted_at (s), positive = stamped ahead")
    for p in (0.5, 0.9, 0.99, 0.999):
        print(f"  {label(p, n):>8} {q(fv, p):9.1f}")
    print(f"  {'max':>8} {max(fv):9.1f}")
    print(f"  (n = {n}: reliable to about p{100 * (1 - 2 / n):.2f}; "
          f"anything finer is a top-order statistic)")

    window = (args.margin - args.cap) * 60.0
    print(f"\nconfig: margin {args.margin:g} min, cap {args.cap:g} min "
          f"-> window {window:g} s ({window / 60:g} min)")
    print(f"  {'threshold (min)':>15}  {'blocks above':>12}")
    for thr_s in (60, 120, 180, 240, 300, 360, 420, 480, 540, 600, 660, 720,
                  780, 840):
        cnt = sum(1 for v in fv if v > thr_s)
        flag = "  <- this config" if abs(thr_s - window) < 1 else ""
        print(f"  {thr_s / 60:15.1f}  {cnt:12d}{flag}")

    observed = sum(1 for v in fv if v > window)
    print(f"\n  blocks above the window: {observed} of {n} "
          f"({100 * observed / n:.3f}%)")
    if observed == 0:
        print("  bounded above by the 95% rule-of-three rate "
              f"{100 * 3 / n:.3f}%/block = {3 / n * 525600:.0f}/year at 60 ticks")
    else:
        print(f"  projected at 60 ticks: "
              f"{observed / n * 525600:.0f}/year")

    # D, clearly marked as confounded
    ts = {h: rows[h][0] for h in hs}
    ds = {}
    for h in hs:
        if all((h - k) in ts for k in range(1, 12)):
            ds[h] = ts[h] - statistics.median([ts[h - k] for k in range(1, 12)])
    dv, med_d, mtp_lag = [], 0.0, 0.0
    if ds:
        dv = list(ds.values())
        med_d = statistics.median(dv)
        mtp_lag = statistics.median([lags[h] + ds[h] for h in ds])
        print(f"\nD = timestamp - MTP_prev(11), {len(ds)} blocks "
              f"(confounded by the MTP lag; compare D - median(D))")
        for p in (0.5, 0.9, 0.99):
            print(f"  {label(p, len(dv)):>8} {q(dv, p):9.1f}")
        print(f"  {'max':>8} {max(dv):9.1f}")
        print(f"\naccepted_at - MTP_prev median = {mtp_lag:.1f}s "
              f"(MTP lag at this cadence)")
        print(f"  projected at 60-tick cadence: {mtp_lag / 10:.0f}s "
              f"= {mtp_lag / 600:.1f} min")

    top = sorted(fwd, key=lambda h: -fwd[h])[:20]
    print("\nmost forward-stamped blocks:")
    print(f"  {'height':>8} {'timestamp':>12} {'lag':>9} {'D-med':>8}")
    for h in top:
        dev = f"{ds[h] - med_d:8.0f}" if h in ds else "       -"
        print(f"  {h:>8} {ts[h]:>12} {lags[h]:9.1f} {dev}")

    # ---- figures ----
    if args.hist_of != "none":
        stem = os.path.splitext(os.path.basename(args.csv))[0]
        os.makedirs(args.img_dir, exist_ok=True)
        print()

        if args.hist_of in ("fwd", "both"):
            marks = [(0.0, "on time")]
            if args.cap:
                marks.append((window, f"limit at cap {args.cap:g} min"))
                marks.append((args.margin * 60.0, "margin with cap 0"))
            else:
                marks.append((window, f"limit at margin {args.margin:g} min"))
            for h in sorted(fwd, key=lambda h: -fwd[h])[:3]:
                if fwd[h] > window:
                    marks.append((fwd[h], f"#{h}"))
            hr = args.hist_range
            plot_histogram(
                fv, "Forward excursion: how far ahead of receipt a block is stamped",
                "timestamp - accepted_at (s); positive = block stamped ahead",
                os.path.join(args.img_dir, f"{stem}_fwd_hist.png"),
                bin_s=args.hist_bin,
                lo=hr[0] if hr else None, hi=hr[1] if hr else None,
                marks=marks, log_y=not args.linear_y,
                reject_from=window,
                note=(f"Shaded region is beyond the {window:g} s window "
                      f"(margin {args.margin:g} min minus cap {args.cap:g} min). "
                      "Red step is the count at or above each basket floor."),
                xtick=args.xtick, dpi=args.dpi)

        if args.hist_of in ("ddev", "both") and dv:
            plot_histogram(
                [v - med_d for v in dv],
                "MTP relation: timestamp minus median-time-past, median removed",
                "D - median(D) (seconds)",
                os.path.join(args.img_dir, f"{stem}_ddev_hist.png"),
                bin_s=args.hist_bin, marks=[(0.0, "median")],
                log_y=not args.linear_y,
                note=("D = timestamp - MTP_prev(11). Its median is subtracted "
                      "because the raw value carries the MTP lag; the residual "
                      "is the excursion beyond what the cadence alone explains."),
                xtick=args.xtick, dpi=args.dpi)

    if args.inspect:
        attribution(sorted(top[:args.inspect]),
                    f"forward outliers (top {min(args.inspect, len(top))})",
                    args.endpoint)
        if args.controls:
            ordered = sorted(fwd)
            mid = len(ordered) // 2
            lo = max(0, mid - args.controls // 2)
            ctrl = ordered[lo:lo + args.controls]
            attribution(sorted(ctrl), "control (near-median)", args.endpoint)
            print("\n  If the outlier rows show a small spread while the "
                  "control rows also do, the excursion is block-side.")
            print("  If one node is the outlier only on the forward set, that "
                  "node's clock is behind.")


if __name__ == "__main__":
    main()
