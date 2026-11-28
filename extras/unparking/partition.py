#!/usr/bin/env python3
"""
Partition-healing model: the probability that a network partition ends in
conflicting finalization ("permanent split") rather than healing automatically.

Reproduces the mechanism behind the CHIP review's claim 2, "Balanced partitions
stop healing by themselves". The parking thresholds sit at the same wall-clock
times at 1-minute and 10-minute blocks, but the block-count variance does not:
a 50/50 split that heals within a block or two today needs three blocks of lead
40 minutes into the split, and more as both tips grow.

Model (two-sided chain selection; this is not Stone's attack model):

  * a group holding hash share s is cut off for tp minutes, then the network
    heals;
  * during the partition each group extends only its own tip, at its own rate.
    Hash rate is constant and difficulty does not adjust: the review's model
    has no ASERT feedback;
  * after healing, a group re-tests the other tip every time that tip is
    EXTENDED, which is when validation.cpp re-tests a parked chain (it is
    re-tested when it is the highest-work candidate, i.e. when extended);
  * the test is the parking rule: with n on the defending tip and f on the
    competitor, the competitor is accepted iff f >= penalty_blocks(n). That is
    the same exact-integer threshold stone_all_attacks.py uses, so the rule is
    not transcribed a second time and the model cannot drift from it;
  * a block finalizes once it is 6000 ticks below the tip AND its header was
    received at least 2 hours earlier. The candidate is the block exactly
    DEPTH_TICKS below the tip, so a group's FIRST block is its deepest
    candidate and the first to qualify -- which is why the aging gate is
    tracked from the group's first block time;
  * a group that has finalized cannot switch, because it rejects any chain that
    does not contain its finalized block; conversely a group that has NOT
    finalized can still follow the other.

Split iff BOTH groups finalize a conflicting block before either switches.

penalty_blocks() is defender-keyed, so this model is unaffected by
stone_all_attacks.py's --fork-dies-convention: that flag only changes
fork_dies(), which is the abandonment test and is not used here.

Today's baseline is always today's rule, the count-keyed tiers (chip1), at
600-tick blocks. The rule tested on the 60-tick chain defaults to the CHIP's
rule (flatratio8: P = D/8 below 2400 ticks, P = D from 2400); the other modes
are earlier candidates, kept so they can be compared on this criterion too.

The comparison "today vs the CHIP's rule" is not one-sided. For short
partitions the CHIP's rule ends in conflicting finalization less often than
today. For long ones it does so more often at a 50/50 and at a 60/40 split,
the two curves crossing at a duration that depends on the split; at 70/30 the
CHIP's rule stays below today over the whole default range. The default
durations are chosen to resolve the crossovers, and the run prints where each
falls.

Usage (the stone script is found relative to this file, so the working
directory does not matter):
    ./partition.py                                  today vs the CHIP's rule
    ./partition.py --parking all --suffix _all      every candidate
    ./partition.py --parking chip2,chip3,chip4
    ./partition.py --by-share --cut-shares 50 49 48 47.06 45 40 35 33.3 30 \
        --durations 60 120 240 --jobs 8        by share instead of duration
    ./partition.py --parking chip3 --against-review --trials 2000 \
        --min-events 200

Caveats, all of which the review also states:
  * equal work per block, no ASERT feedback, no propagation delay, no clock
    skew, no operator action;
  * the re-test happens on extension, so a split that is already resolvable at
    the instant of healing resolves one block later (a one-block delay);
    --heal-delivery adds the one-shot delivery at the healing instant, where
    only the side behind on work re-tests (a delivered tip is a candidate only
    if its work is >= the receiver's tip);
  * absolute percentages move by a point or two with modelling detail: the
    review's own two independent simulations give 32/74/94 at 40/60/80 minutes
    against its tabulated 30/72/93;
  * the two-node reproduction shows the mechanism, not the rate.

Trial counting is adaptive. --trials is the floor; if fewer than --min-events
splits have been seen, drawing continues up to --max-trials (which by default
equals the default --trials, so a default run draws a flat 50,000 per cell).
Every cell reports its standard error; the plots carry Wilson 95% intervals.

Every cell has its own random stream, seeded from (--seed, block interval,
rule, split, duration). A cell's value therefore does not depend on which
other cells, rules or durations were requested in the same run, and a repeated
run reproduces every number and figure exactly.

The absolute-probability figure is linear by default and 0-105%, so the three
panels share one comparable scale. --log-y restores the logarithmic axis, which
makes the 0.3-1% cells legible at the cost of compressing the top decade.
"""

import argparse
import math
import os
import random
import sys

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as pyplot
import matplotlib.ticker as ticker

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)),
                                "..", "stone"))
from stone_all_attacks import (BCH_COLOR, CHIP_MODE, MODE_COLOR, MODE_LABELS,
                               PARKING_MODES, STATUS_QUO_MODE, curve_label,
                               parking_spec, penalty_blocks)

DEPTH_TICKS = 6000        # finalization depth gate, in ticks
AGING_S = 2 * 60 * 60     # -finalizationdelay default, in seconds
TODAY_MODE = STATUS_QUO_MODE   # today's rule (chip1), at 600-tick blocks
TODAY_LABEL = curve_label(TODAY_MODE, 600)

DEFAULT_TRIALS = 50_000
# 5-minute steps where the today-vs-CHIP curves cross (about 75-80 minutes at
# 50/50, 90-95 at 60/40), 10-minute steps elsewhere.
DEFAULT_DURATIONS = [20, 30, 40, 50, 60, 65, 70, 75, 80, 85, 90, 95, 100,
                     110, 120]

# Plot styling, matching stone_all_attacks.py: today blue, one colour per rule.
TODAY_COLOR = BCH_COLOR
PLOT_FLOOR = 0.02         # log-axis floor, in percent (a cell can be 0.00%)


def wilson(k, n, z=1.96):
    """95% Wilson interval for a binomial proportion, in percent."""
    if n == 0:
        return 0.0, 100.0
    p = k / n
    den = 1.0 + z * z / n
    centre = (p + z * z / (2 * n)) / den
    half = z * math.sqrt(p * (1 - p) / n + z * z / (4 * n * n)) / den
    return max(0.0, 100.0 * (centre - half)), min(100.0, 100.0 * (centre + half))


def lead_needed(n, tau, mode):
    """Competitor blocks beyond the defender's n. 1 = a bare +1 suffices."""
    return penalty_blocks(n, tau, mode) - n


def one_trial(rng, tau, tp_s, s_cut, mode, heal_delivery=False):
    """
    Returns (split, t_end).

    split = True   both groups finalized conflicting blocks
    split = False  one group switched to the other before that

    heal_delivery: at the healing instant, deliver both tips once. Only the
    side behind on work re-tests: a delivered tip enters the candidate set
    only if its work is >= the receiver's tip (ReceivedBlockTransactions),
    so the stronger node never re-tests the weaker tip on delivery. The
    weaker node receives the stronger tip as a deep reorg, parks it, and
    FindMostWorkChain tests unpark immediately -- no new block needed.
    Equal work is a tie: no switch (first-seen holds, and E > D + P fails).
    """
    rate_m = (1.0 - s_cut) / tau   # the majority side, or the 50% side
    rate_c = s_cut / tau           # the cut-off group
    nfin = DEPTH_TICKS // tau + 1  # blocks needed for the depth gate

    n_m = n_c = 0
    next_m = rng.expovariate(rate_m)
    next_c = rng.expovariate(rate_c)
    first_m = first_c = 0.0
    fin_m = fin_c = False
    delivered = False

    for _ in range(200_000):        # safety net; the loop exits well before
        if next_m <= next_c:
            t, extended = next_m, 1
        else:
            t, extended = next_c, 0

        # One-shot delivery at the healing instant, before the first
        # post-healing block is processed: n_m / n_c are the counts at tp_s.
        if heal_delivery and not delivered and t >= tp_s:
            delivered = True
            if n_m > n_c and not fin_c:
                if n_m >= penalty_blocks(n_c, tau, mode):
                    return False, tp_s
            elif n_c > n_m and not fin_m:
                if n_c >= penalty_blocks(n_m, tau, mode):
                    return False, tp_s

        if extended == 1:
            n_m += 1
            if n_m == 1:
                first_m = t
            next_m = t + rng.expovariate(rate_m)
            if not fin_m and n_m >= nfin and t >= first_m + AGING_S:
                fin_m = True
        else:
            n_c += 1
            if n_c == 1:
                first_c = t
            next_c = t + rng.expovariate(rate_c)
            if not fin_c and n_c >= nfin and t >= first_c + AGING_S:
                fin_c = True

        if t >= tp_s:
            # The other group re-tests the tip that was just extended. A group
            # that has already finalized cannot switch.
            if extended == 1:
                if not fin_c and n_m >= penalty_blocks(n_c, tau, mode):
                    return False, t
            else:
                if not fin_m and n_c >= penalty_blocks(n_m, tau, mode):
                    return False, t

        if fin_m and fin_c:
            return True, t

    return True, next_m     # both keep mining forever: both end up finalized


def cell_rng(seed, tau, tp_min, share_pct, mode):
    """
    The cell's own random stream. Seeding per cell (rather than drawing every
    cell from one stream) makes a cell independent of what else the run
    computes: flatratio8 at 50/50 and 60 minutes is the same number whether
    it is run alone or with seven other rules.
    """
    return random.Random(f"{seed}|{tau}|{mode}|{share_pct:g}|{tp_min}")


def run_cell(rng, tau, tp_min, s_cut, mode, trials, min_events, max_trials,
             heal_delivery=False):
    """
    Adaptive trial count. Returns a dict with the percentage, its standard
    error (percentage points), the actual trial count, the split count, and
    the Wilson 95% bounds (percent).
    """
    tp_s = tp_min * 60.0
    splits = 0
    n = 0
    while n < trials or (splits < min_events and n < max_trials):
        split, _t = one_trial(rng, tau, tp_s, s_cut, mode, heal_delivery)
        splits += split
        n += 1
    lo, hi = wilson(splits, n)
    p = splits / n
    return {"pct": 100.0 * p, "se": 100.0 * math.sqrt(p * (1.0 - p) / n),
            "n": n, "k": splits, "lo": lo, "hi": hi}


def crossover(durations, a, b):
    """
    Where curve b first rises above curve a, by linear interpolation between
    the two bracketing durations. Returns (tp_lo, tp_hi, tp_cross), or None if
    b never goes from at-or-below a to above it on the grid.
    """
    for t0, t1 in zip(durations, durations[1:]):
        d0 = b[t0]["pct"] - a[t0]["pct"]
        d1 = b[t1]["pct"] - a[t1]["pct"]
        if d0 <= 0.0 < d1:
            return t0, t1, t0 + (t1 - t0) * (-d0) / (d1 - d0)
    return None


def verify_lead_table():
    """
    Pin the deterministic lead table. This is the only exact part of the model
    and every prose claim in the review rests on it, so a mismatch here means
    penalty_blocks() drifted and no amount of simulation can be trusted.
    """
    cases = [
        # (tp, tau, mode, expected lead)
        (20, 600, TODAY_MODE, 1),
        (40, 600, TODAY_MODE, 1),
        (60, 600, TODAY_MODE, 2),
        (80, 600, TODAY_MODE, 5),
        (120, 600, TODAY_MODE, 7),
        (20, 60, "chip3", 1),
        (40, 60, "chip3", 6),
        (60, 60, "chip3", 17),
        (80, 60, "chip3", 41),
        (120, 60, "chip3", 61),
        (20, 60, "chip4", 1),
        (40, 60, "chip4", 1),
        (60, 60, "chip4", 11),
        (80, 60, "chip4", 41),
        (120, 60, "chip4", 61),
        # The CHIP's rule: 1 + floor(n/8) below the lock-in (n < 40 blocks),
        # n + 1 from it.
        (20, 60, "flatratio8", 2),
        (30, 60, "flatratio8", 2),
        (40, 60, "flatratio8", 3),
        (50, 60, "flatratio8", 4),
        (60, 60, "flatratio8", 4),
        (70, 60, "flatratio8", 5),
        (78, 60, "flatratio8", 5),
        (80, 60, "flatratio8", 41),
        (120, 60, "flatratio8", 61),
    ]
    fails = 0
    # Today's rule is keyed on block count; at 600 ticks the tick-scaled
    # staircase (chip2), which earlier versions used as the baseline, is the
    # same rule. Pin that, so the baseline cannot silently change meaning.
    for n in range(0, 201):
        if penalty_blocks(n, 600, TODAY_MODE) != penalty_blocks(n, 600, "chip2"):
            print(f"  FAIL today's rule != chip2 at 600 ticks, n={n}")
            fails += 1
    for tp, tau, mode, exp in cases:
        n = max(1, round(tp * 60 / tau / 2))
        got = lead_needed(n, tau, mode)
        if got != exp:
            print(f"  FAIL lead tp={tp} tau={tau} [{mode}] n={n}: "
                  f"expected {exp} got {got}")
            fails += 1
    if fails:
        raise SystemExit(f"lead-table verification: {fails} failure(s)")
    print("Lead-table verification: PASS "
          f"({len(cases)} cells; today, chip3, chip4 and flatratio8 pinned; "
          "today's rule equals chip2 at 600 ticks)")


# The review's published 50/50 cells (MR2184-SECURITY-CLAIMS.md section 2.5),
# today vs after, in percent.
REVIEW_50_50 = {
    20: (0.3, 0.5),
    30: (1.5, 9.0),
    40: (4.5, 30.0),
    50: (9.2, 53.0),
    60: (15.0, 72.0),
    80: (30.0, 93.0),
    120: (56.0, 99.9),
}


def print_lead_table(durations, modes):
    print("\nLead needed beyond the defender's depth (1 = a bare +1 suffices)")
    print("n = blocks per side after a 50/50 partition of that duration\n")
    for mode in modes:
        print(f"  today = {TODAY_LABEL} (600t);  "
              f"60t = [{mode}] {MODE_LABELS.get(mode, mode)}")
        print(f"  {'tp':>6}  {'n(600t)':>7} {'lead':>5}  "
              f"{'n(60t)':>7} {'lead':>5}")
        for tp in durations:
            n600 = max(1, round(tp * 60 / 600 / 2))
            n60 = max(1, round(tp * 60 / 60 / 2))
            print(f"  {tp:>6}  {n600:>7} "
                  f"{lead_needed(n600, 600, TODAY_MODE):>5}  "
                  f"{n60:>7} {lead_needed(n60, 60, mode):>5}")
        print()


def _mode_plot_label(mode):
    return curve_label(mode, 60)


def _duration_axis(ax, durations):
    """Linear minutes axis: the default grid is too dense for a log axis."""
    ax.set_xlim(durations[0] - 5, durations[-1] + 5)
    ax.xaxis.set_major_locator(ticker.MultipleLocator(20))
    ax.xaxis.set_minor_locator(ticker.MultipleLocator(10))
    ax.set_xlabel("partition duration (minutes)", fontsize=12)


def _bottom_legend(fig, handles, labels):
    """Figure-level legend under the panels; returns the height it takes."""
    ncol = 2 if len(labels) <= 4 else 3
    rows = math.ceil(len(labels) / ncol)
    fig.legend(handles, labels, loc="lower center", ncol=ncol, fontsize=9.5,
               frameon=False)
    return 0.035 + 0.04 * rows


def plot_partitions(today, results, shares, durations, modes, img_dir,
                    log_y=False, suffix=""):
    """
    One panel per cut share. Today's rule at 600 ticks is drawn once per panel
    as the reference; each requested mode is the rule on the 60-tick chain,
    in its own colour.

    y-axis: linear by default, 0-105%, so the panels share a comparable scale
    and the full range reads at a glance; log_y=True restores the log axis
    (0.02-130%) with error bars clamped to a floor, which is the only way to
    see the 0.3-1% cells as anything but a flat line on the baseline.
    """

    ns = len(shares)
    single = len(modes) == 1
    fig, axes = pyplot.subplots(1, ns, figsize=(5.6 * ns, 6.2),
                                sharey=True, squeeze=False)
    handles_seen = {}

    for k, share in enumerate(shares):
        ax = axes[0][k]
        if log_y:
            ax.set_yscale("log")
            ax.grid(color=(0.85, 0.85, 0.85), which="both", linewidth=0.6)
        else:
            ax.set_yscale("linear")
            ax.grid(color=(0.85, 0.85, 0.85), linewidth=0.6)
        ax.set_axisbelow(True)
        _duration_axis(ax, durations)
        if k == 0:
            ax.set_ylabel(
                "conflicting finalization (%, log)" if log_y
                else "conflicting finalization (%)", fontsize=12)
        ax.set_title(f"{100 - share:g}/{share:g} hashrate split", fontsize=13)

        floor = PLOT_FLOOR if log_y else 0.0

        def draw(ys, lo, hi, color, ls, marker, lw, label, z):
            ys = [max(y, floor) for y in ys]
            err = [[max(y - max(l, floor), 0) for y, l in zip(ys, lo)],
                   [max(h - y, 0) for y, h in zip(ys, hi)]]
            line = ax.errorbar(durations, ys, yerr=err, color=color,
                               linestyle=ls, marker=marker, markersize=4.5,
                               linewidth=lw, capsize=2, elinewidth=0.8,
                               label=label, zorder=z)
            handles_seen.setdefault(label, line.lines[0])

        t = today[share]
        draw([t[tp]["pct"] for tp in durations],
             [t[tp]["lo"] for tp in durations],
             [t[tp]["hi"] for tp in durations],
             TODAY_COLOR, "-", "o", 2.0, TODAY_LABEL, 5)

        for mode in modes:
            r = results[(share, mode)]
            chip = mode == CHIP_MODE
            draw([r[tp]["pct"] for tp in durations],
                 [r[tp]["lo"] for tp in durations],
                 [r[tp]["hi"] for tp in durations],
                 MODE_COLOR.get(mode, "#555555"),
                 "-" if (single or chip) else "--", "s",
                 2.0 if single else (2.4 if chip else 1.4),
                 _mode_plot_label(mode), 6 if chip else 4)

        if log_y:
            ax.set_ylim(PLOT_FLOOR, 130)
            ax.set_yticks([0.1, 1, 10, 100])
        else:
            ax.set_ylim(0, 105)
            ax.yaxis.set_major_locator(ticker.MultipleLocator(20))
            ax.yaxis.set_minor_locator(ticker.MultipleLocator(5))
        ax.yaxis.set_major_formatter(ticker.FuncFormatter(
            lambda v, _p: f"{v:g}"))

    labels = [TODAY_LABEL] + [_mode_plot_label(m) for m in modes]
    foot = _bottom_legend(fig, [handles_seen[l] for l in labels], labels)

    fig.suptitle("Partition healing: probability that a partition ends in "
                 "conflicting finalization"
                 + (" (log scale)" if log_y else ""), fontsize=14)
    fig.tight_layout(rect=(0, foot, 1, 0.96))
    os.makedirs(img_dir, exist_ok=True)
    log_tag = "_log" if log_y else ""
    path = os.path.join(img_dir, f"partition_split{log_tag}{suffix}.png")
    fig.savefig(path, dpi=150)
    pyplot.close(fig)
    print(f"Plot saved to {path}")

    # A second, normalised view: the ratio "after / today". This is the
    # quantity the review's "2.5-7 times more likely" sentence names, and it
    # removes the shared baseline so the modes can be compared directly.
    fig, axes = pyplot.subplots(1, ns, figsize=(5.6 * ns, 5.4),
                                sharey=True, squeeze=False)
    handles, labels = [], []
    for k, share in enumerate(shares):
        ax = axes[0][k]
        ax.set_yscale("log")
        ax.grid(color=(0.85, 0.85, 0.85), which="both", linewidth=0.6)
        ax.set_axisbelow(True)
        _duration_axis(ax, durations)
        if k == 0:
            ax.set_ylabel("split rate relative to today (log)", fontsize=12)
        ax.set_title(f"{100 - share:g}/{share:g} hashrate split", fontsize=13)
        ax.axhline(1.0, color=TODAY_COLOR, linestyle="-", linewidth=1.6)
        for mode in modes:
            r = results[(share, mode)]
            t = today[share]
            ys = []
            for tp in durations:
                base = t[tp]["pct"]
                # A cell with no split at all has no place on a log axis.
                ok = base > 0 and r[tp]["pct"] > 0
                ys.append(r[tp]["pct"] / base if ok else float("nan"))
            chip = mode == CHIP_MODE
            line, = ax.plot(durations, ys, color=MODE_COLOR.get(mode, "#555555"),
                            linestyle="-" if (single or chip) else "--",
                            marker="s", markersize=4.5,
                            linewidth=2.0 if (single or chip) else 1.4)
            if k == 0:
                handles.append(line)
                labels.append(_mode_plot_label(mode))
        ax.yaxis.set_major_formatter(ticker.FuncFormatter(
            lambda v, _p: f"{v:g}"))
    foot = _bottom_legend(fig, handles, labels)
    fig.suptitle("Partition split rate relative to today "
                 "(blue line = unchanged; below it = fewer splits than today)",
                 fontsize=14)
    fig.tight_layout(rect=(0, foot, 1, 0.94))
    path = os.path.join(img_dir, f"partition_ratio{suffix}.png")
    fig.savefig(path, dpi=150)
    pyplot.close(fig)
    print(f"Plot saved to {path}")


def _compute_cell(job):
    """One cell, from a picklable description (so cells can run in a pool)."""
    (seed, tau, tp, share, mode, trials, min_events, max_trials,
     heal_delivery) = job
    return run_cell(cell_rng(seed, tau, tp, share, mode), tau, tp,
                    share / 100.0, mode, trials, min_events, max_trials,
                    heal_delivery)


def compute_cells(jobs, n_procs):
    """
    Run the cells, in order. Each cell seeds its own stream, so the results
    do not depend on n_procs or on the order of evaluation.
    """
    if n_procs <= 1:
        return [_compute_cell(j) for j in jobs]
    import multiprocessing
    with multiprocessing.Pool(n_procs) as pool:
        return pool.map(_compute_cell, jobs, chunksize=1)


# Shares the parking rule itself singles out: while the weaker side holds at
# least 1/(2 + P/D) of the hashpower, neither side out-works the other by the
# required multiple in expectation. P/D = 1/8 below the lock-in, 1 from it.
# (share in percent, label, height of the label on the 0-100 axis)
SHARE_MARKS = ((100.0 * 8 / 17, "8/17 = 47.06%", 45.0),
               (100.0 / 3, "1/3 = 33.3%", 75.0))


def _share_threshold(shares, col, limit):
    """
    The largest share such that the probability is below `limit` percent at
    that share and at every smaller share examined; None if even the smallest
    share is not below it. `shares` is in descending order.
    """
    best = None
    for share in reversed(shares):              # ascending
        if col[share]["pct"] < limit:
            best = share
        else:
            break
    return best


def _share_crossover(shares, a, b):
    """
    Going from the even split towards uneven ones (descending share), the
    first place where b - a changes sign, linearly interpolated: the share at
    which the two rules give the same probability. Returns
    (share_hi, share_lo, share_cross) or None.
    """
    for s0, s1 in zip(shares, shares[1:]):
        d0 = b[s0]["pct"] - a[s0]["pct"]
        d1 = b[s1]["pct"] - a[s1]["pct"]
        if d0 == 0.0 and d1 == 0.0:
            continue
        if (d0 > 0.0) != (d1 > 0.0):
            return s0, s1, s0 + (s1 - s0) * d0 / (d0 - d1)
    return None


def report_by_share(today, results, shares, durations, modes):
    """
    The by-share view: one table per duration, rows = the weaker side's
    share. For every tested rule: its probability, the difference to today,
    the share at which it equals today, and the largest share below which it
    stays under 1% and under 5%.
    """
    width = 60 + 33 * len(modes)
    for tp in durations:
        print("=" * width)
        print(f"Conflicting finalization, %   partition = {tp} minutes"
              f"   (rows: weaker side's share; percent +- 1 standard error)")
        print("=" * width)
        head = f"  {'share':>6}  {'today':>14}"
        for mode in modes:
            head += f"  {mode:>14}  {'minus today':>15}"
        print(head)
        tcol = {s: today[s][tp] for s in shares}
        for share in shares:
            t = tcol[share]
            row = f"  {share:>6.2f}  {t['pct']:6.2f} +-{t['se']:5.2f}"
            for mode in modes:
                r = results[(share, mode)][tp]
                row += (f"  {r['pct']:6.2f} +-{r['se']:5.2f}"
                        f"  {r['pct'] - t['pct']:+7.2f} "
                        f"+-{math.hypot(r['se'], t['se']):5.2f}")
            print(row)

        def thr(col, limit):
            s = _share_threshold(shares, col, limit)
            if s is None:
                return (f"not below {limit:g}% even at the smallest share "
                        f"examined")
            if s == shares[0]:
                return f"below {limit:g}% at every share examined"
            return f"below {limit:g}% for shares <= {s:g}%"

        print(f"  today: {thr(tcol, 1.0)}; {thr(tcol, 5.0)}")
        for mode in modes:
            col = {s: results[(s, mode)][tp] for s in shares}
            x = _share_crossover(shares, tcol, col)
            if x is None:
                above = col[shares[0]]["pct"] > tcol[shares[0]]["pct"]
                xs = ("above" if above else "at or below") + \
                     " today at every share examined"
            else:
                xs = (f"equals today between shares {x[0]:g}% and {x[1]:g}% "
                      f"(interpolated: {x[2]:.1f}%)")
            print(f"  [{mode}]: {thr(col, 1.0)}; {thr(col, 5.0)}; {xs}")
        print()

    print("=" * width)
    print(f"Across all durations examined "
          f"({', '.join(str(d) for d in durations)} minutes)")
    print("=" * width)
    cols = [("today", {s: {"pct": max(today[s][tp]["pct"]
                                       for tp in durations)}
                       for s in shares})]
    for mode in modes:
        cols.append((mode, {s: {"pct": max(results[(s, mode)][tp]["pct"]
                                           for tp in durations)}
                            for s in shares}))
    print(f"  {'share':>6}  " + "  ".join(f"{'max ' + n:>16}"
                                           for n, _c in cols))
    for share in shares:
        print(f"  {share:>6.2f}  " + "  ".join(
            f"{c[share]['pct']:>16.2f}" for _n, c in cols))
    for name, col in cols:
        parts = []
        for limit in (1.0, 5.0):
            s = _share_threshold(shares, col, limit)
            parts.append(f"under {limit:g}% at every duration for shares "
                         + (f"<= {s:g}%" if s is not None
                            else "(none examined)"))
        print(f"  [{name}] " + "; ".join(parts))
    print()


def plot_by_share(today, results, shares, durations, panels, modes, img_dir,
                  suffix=""):
    """
    Probability of conflicting finalization against the weaker side's share,
    one panel per duration in `panels`. The two shares the parking rule
    singles out are marked.
    """
    xs = sorted(shares)
    single = len(modes) == 1
    fig, axes = pyplot.subplots(1, len(panels),
                                figsize=(5.6 * len(panels), 6.2),
                                sharey=True, squeeze=False)
    handles, labels = [], []
    for k, tp in enumerate(panels):
        ax = axes[0][k]
        ax.grid(color=(0.85, 0.85, 0.85), linewidth=0.6)
        ax.set_axisbelow(True)
        for x, text, y in SHARE_MARKS:
            if xs[0] <= x <= xs[-1]:
                ax.axvline(x, color="#777777", linestyle=":", linewidth=1.2,
                           zorder=2)
                ax.text(x, y, text, rotation=90, ha="center", va="center",
                        fontsize=9, color="#333333", zorder=3,
                        bbox=dict(facecolor="white", edgecolor="none",
                                  pad=1.5))

        def draw(col, color, ls, marker, lw, label, z):
            ys = [col[s]["pct"] for s in xs]
            err = [[max(y - col[s]["lo"], 0) for y, s in zip(ys, xs)],
                   [max(col[s]["hi"] - y, 0) for y, s in zip(ys, xs)]]
            line = ax.errorbar(xs, ys, yerr=err, color=color, linestyle=ls,
                               marker=marker, markersize=4.5, linewidth=lw,
                               capsize=2, elinewidth=0.8, zorder=z)
            if k == 0:
                handles.append(line.lines[0])
                labels.append(label)

        draw({s: today[s][tp] for s in xs}, TODAY_COLOR, "-", "o", 2.0,
             TODAY_LABEL, 5)
        for mode in modes:
            chip = mode == CHIP_MODE
            draw({s: results[(s, mode)][tp] for s in xs},
                 MODE_COLOR.get(mode, "#555555"),
                 "-" if (single or chip) else "--", "s",
                 2.0 if single else (2.4 if chip else 1.4),
                 _mode_plot_label(mode), 6 if chip else 4)

        ax.set_xlim(xs[0] - 1, xs[-1] + 1)
        ax.xaxis.set_major_locator(ticker.MultipleLocator(5))
        ax.xaxis.set_minor_locator(ticker.MultipleLocator(1))
        ax.set_ylim(0, 105)
        ax.yaxis.set_major_locator(ticker.MultipleLocator(20))
        ax.yaxis.set_minor_locator(ticker.MultipleLocator(5))
        ax.set_xlabel("weaker side's share of hashpower (%)", fontsize=12)
        if k == 0:
            ax.set_ylabel("conflicting finalization (%)", fontsize=12)
        ax.set_title(f"{tp}-minute partition", fontsize=13)

    foot = _bottom_legend(fig, handles, labels)
    fig.suptitle("Partition healing by hashpower split: probability that a "
                 "partition ends in conflicting finalization", fontsize=14)
    fig.tight_layout(rect=(0, foot, 1, 0.96))
    os.makedirs(img_dir, exist_ok=True)
    path = os.path.join(img_dir, f"partition_by_share{suffix}.png")
    fig.savefig(path, dpi=150)
    pyplot.close(fig)
    print(f"Plot saved to {path}")


def main():
    ap = argparse.ArgumentParser(
        description="Partition-healing model: probability of conflicting "
                    "finalization after a network partition.")
    ap.add_argument("--parking", type=parking_spec, default=[CHIP_MODE],
                    metavar="MODE[,MODE...]",
                    help="the rule(s) to test on the 1-min chain (default: "
                         f"{CHIP_MODE}, the CHIP's rule; 'all' = every "
                         "candidate). Today's baseline is always today's "
                         f"rule ({TODAY_MODE}) at 600-tick blocks.")
    ap.add_argument("--trials", type=int, default=DEFAULT_TRIALS,
                    help=f"minimum trials per cell (default: {DEFAULT_TRIALS})")
    ap.add_argument("--min-events", type=int, default=50,
                    help="keep drawing below --trials until this many split "
                         "events are seen, or --max-trials is hit (default: "
                         "50; the review used ~200,000 flat trials)")
    ap.add_argument("--max-trials", type=int, default=DEFAULT_TRIALS,
                    help="cap on trials per cell when extending for "
                         f"--min-events (default: {DEFAULT_TRIALS})")
    ap.add_argument("--seed", type=int, default=0)
    ap.add_argument("--durations", type=int, nargs="+",
                    default=DEFAULT_DURATIONS,
                    help="partition durations in minutes (default: "
                         + " ".join(str(d) for d in DEFAULT_DURATIONS) + ")")
    ap.add_argument("--cut-shares", type=float, nargs="+",
                    default=[50, 40, 30],
                    help="hash share of the cut-off (weaker) group, percent: "
                         "50 -> a 50/50 split, 40 -> 60/40, 30 -> 70/30; "
                         "fractions are allowed (47.06)")
    ap.add_argument("--by-share", action="store_true",
                    help="tabulate and plot against the weaker side's share "
                         "instead of against duration: one table per "
                         "duration, with the share at which each rule equals "
                         "today and the shares below which it stays under 1%% "
                         "and 5%%; writes partition_by_share.png. Meant for a "
                         "fine --cut-shares list.")
    ap.add_argument("--share-panels", type=int, nargs="+", default=None,
                    metavar="MIN",
                    help="with --by-share: the durations drawn, one panel "
                         "each (default: at most three of --durations, "
                         "first, middle and last)")
    ap.add_argument("--jobs", type=int, default=1,
                    help="worker processes (default: 1). Every cell has its "
                         "own random stream, so the results are identical "
                         "for any value.")
    ap.add_argument("--against-review", action="store_true",
                    help="print the review's published 50/50 cells next to "
                         "the model's (chip3 run)")
    ap.add_argument("--img-dir", default=".",
                    help="PNG output directory (default: .)")
    ap.add_argument("--suffix", default="",
                    help="appended to every output file name before the "
                         "extension, e.g. `--suffix _all` writes "
                         "partition_split_all.png (default: none)")
    ap.add_argument("--no-plots", action="store_true",
                    help="skip PNG generation (numbers only)")
    ap.add_argument("--heal-delivery", action="store_true",
                    help="deliver both tips once at the healing instant; "
                         "only the side behind on work re-tests (the work "
                         "gate in ReceivedBlockTransactions). Default: "
                         "re-test on extension only, the steady-state case")
    ap.add_argument("--log-y", action="store_true",
                    help="plot the absolute-probability figure on a "
                         "logarithmic y-axis instead of linear; the cells "
                         "span 0.3 to 99.9 percent, so log makes the shallow "
                         "end legible but flattens the top decade")
    args = ap.parse_args()

    modes = args.parking
    durations = sorted(args.durations)
    shares = sorted(args.cut_shares, reverse=True)

    print("=" * 74)
    print("Partition-healing model")
    print(f"reproduce: python3 partition.py --parking {','.join(modes)} "
          f"--seed {args.seed} --trials {args.trials} "
          f"--min-events {args.min_events} --max-trials {args.max_trials} "
          f"--durations {' '.join(str(d) for d in durations)} "
          f"--cut-shares {' '.join(f'{c:g}' for c in shares)}"
          + (" --by-share" if args.by_share else "")
          + (" --share-panels " + " ".join(str(d) for d in args.share_panels)
             if args.share_panels else "")
          + (" --against-review" if args.against_review else "")
          + (" --log-y" if args.log_y else "")
          + (" --no-plots" if args.no_plots else "")
          + (" --heal-delivery" if args.heal_delivery else "")
          + (f" --img-dir {args.img_dir}" if args.img_dir != "." else "")
          + (f" --suffix {args.suffix}" if args.suffix else ""))
    print(f"today: {TODAY_LABEL}")
    for mode in modes:
        print(f"tested on 1-min blocks: [{mode}] {MODE_LABELS.get(mode, mode)}")
    print(f"trials: >= {args.trials} per cell, extended to "
          f"{args.min_events} events (cap {args.max_trials}); "
          f"each cell has its own stream, seed {args.seed}")
    print("=" * 74)

    verify_lead_table()
    print_lead_table(durations, modes)

    # ---- compute every cell once ----
    cells = [(600, tp, share, TODAY_MODE)
             for share in shares for tp in durations]
    cells += [(60, tp, share, mode)
              for mode in modes for share in shares for tp in durations]
    done = compute_cells(
        [(args.seed, tau, tp, share, mode,
          args.trials, args.min_events, args.max_trials, args.heal_delivery)
         for tau, tp, share, mode in cells], args.jobs)
    today = {share: {} for share in shares}
    results = {(share, mode): {} for mode in modes for share in shares}
    for (tau, tp, share, mode), cell in zip(cells, done):
        if tau == 600:
            today[share][tp] = cell
        else:
            results[(share, mode)][tp] = cell

    if args.by_share:
        report_by_share(today, results, shares, durations, modes)
        if not args.no_plots:
            panels = args.share_panels or sorted(
                {durations[0], durations[len(durations) // 2], durations[-1]})
            missing = [d for d in panels if d not in durations]
            if missing:
                raise SystemExit(f"--share-panels {missing} not in --durations")
            plot_by_share(today, results, shares, durations, panels, modes,
                          args.img_dir, suffix=args.suffix)
        return 0

    # ---- text tables ----
    # One block per split: today, then each tested rule, each as
    # "percent +- standard error", then the difference to today in points.
    width = 74 + 33 * max(0, len(modes) - 1)
    for share in shares:
        print("=" * width)
        print(f"Conflicting finalization, %   split = {100 - share:g}/{share:g}"
              f"   (today = {TODAY_MODE} @ 600 ticks; cells are "
              f"percent +- 1 standard error)")
        print("=" * width)
        head = f"  {'tp':>4}  {'today':>14}"
        for mode in modes:
            head += f"  {mode:>14}  {'minus today':>15}"
        print(head)
        for tp in durations:
            t = today[share][tp]
            row = f"  {tp:>4}  {t['pct']:6.2f} +-{t['se']:5.2f}"
            for mode in modes:
                r = results[(share, mode)][tp]
                diff = r["pct"] - t["pct"]
                dse = math.hypot(r["se"], t["se"])
                row += (f"  {r['pct']:6.2f} +-{r['se']:5.2f}"
                        f"  {diff:+7.2f} +-{dse:5.2f}")
            print(row)
        ns = sorted({today[share][tp]["n"] for tp in durations}
                    | {results[(share, m)][tp]["n"]
                       for m in modes for tp in durations})
        print(f"  (trials per cell: {ns[0]}"
              + (f" to {ns[-1]}" if ns[-1] != ns[0] else "") + ")")
        for mode in modes:
            x = crossover(durations, today[share], results[(share, mode)])
            below = [tp for tp in durations
                     if results[(share, mode)][tp]["pct"]
                     < today[share][tp]["pct"]]
            if x is None:
                if len(below) == len(durations):
                    msg = (f"below today at every duration examined "
                           f"({durations[0]}-{durations[-1]} min)")
                elif not below:
                    msg = (f"at or above today at every duration examined "
                           f"({durations[0]}-{durations[-1]} min)")
                else:
                    msg = ("below today at " +
                           ", ".join(str(tp) for tp in below) + " min only")
            else:
                t0, t1, tc = x
                first = (f"below today up to {t0} min"
                         if all(tp in below for tp in durations if tp <= t0)
                         else f"mixed up to {t0} min (see the rows)")
                later = [tp for tp in durations if tp >= t1]
                then = (f"above today from {t1} min"
                        if not any(tp in below for tp in later)
                        else f"mixed from {t1} min (see the rows)")
                msg = (f"{first}, {then}; curves first cross between {t0} "
                       f"and {t1} min (interpolated: {tc:.0f} min)")
            print(f"  [{mode}] vs today: {msg}")
        print()

    # ---- against the review's published cells ----
    if args.against_review:
        print("=" * 74)
        print("The review's 50/50 cells (section 2.5) vs this model, chip3")
        print("=" * 74)
        print(f"  {'tp':>6}  {'today':>14}  {'after':>14}")
        print(f"  {'':>6}  {'model':>6} {'review':>7}  "
              f"{'model':>6} {'review':>7}")
        for tp in sorted(REVIEW_50_50):
            if tp not in durations:
                continue
            t = today[50][tp]
            rt, ra = REVIEW_50_50[tp]
            after = (results[(50, "chip3")][tp]
                     if (50, "chip3") in results else None)
            a_s = f"{after['pct']:6.2f}" if after else "   n/a"
            print(f"  {tp:>6}  {t['pct']:6.2f} {rt:6.1f}%  "
                  f"{a_s} {ra:6.1f}%")
        print("\n  Ordering and rough size are the claim; the review's own two")
        print("  simulations differ from its table by 1-3 points.")

    # ---- plots ----
    if not args.no_plots:
        print()
        plot_partitions(today, results, shares, durations, modes,
                        args.img_dir, log_y=args.log_y, suffix=args.suffix)
    return 0


if __name__ == "__main__":
    sys.exit(main())
