#!/usr/bin/env python3
"""Double spend: the tables of security.md.

The attacker pays a recipient X block rewards and starts a secret chain that
omits the payment. The recipient releases the goods when the payment has z
confirmations. From then on the attacker wins the moment his chain has the
work the parking rule asks for, and he has lost when the payment's block is
finalized. Meeting the requirement before the release gains him nothing but
the right to publish and keep his block rewards.

The game and its accounting are in race.py; aging.py adds the real clock of
finalization's aging gate and the two assumptions about where the attacker's
hashpower comes from.

    ./double_spend.py                    # every table, as Markdown
    ./double_spend.py --hash internal    # hashpower taken from the honest chain
    ./double_spend.py --no-aging         # final at depth alone (race.py)
    ./double_spend.py --plots img        # also draw the three figures
    ./double_spend.py --verify           # self-tests only
    ./double_spend.py --z 6 --q 0.4

Needs numpy (and matplotlib for --plots). A full run uses every core.
"""
import argparse
import math
import aging
import race
from race import TODAY, CHIP, TABLE_Q, HEADLINE_Q

ROWS = {TODAY.key: (1, 2, 3, 4, 5, 6, 8, 10, 11, 13, 15, 18, 20),
        CHIP.key: (1, 2, 3, 5, 7, 8, 10, 20, 30, 39, 40, 50, 60, 80, 100,
                   101, 121, 131, 141, 148)}
# z today against z on 1-minute blocks: the same count, then the same
# wall-clock wait.
PAIRS = ((1, 1), (1, 10), (2, 20), (3, 30), (4, 40), (5, 50), (6, 60),
         (10, 100))
FIGURES = ((1, 1), (1, 10), (10, 100))
BCH_Q = (0.33, 0.40, 0.50, 0.60)
GUIDE = {TODAY.key: (6, 10, 11, 12, 13, 14, 15, 16, 18, 20, 23, 26),
         CHIP.key: (60, 100, 101, 111, 121, 131, 141, 148, 157, 170)}
GUIDE_Q = (0.50, 0.60, 0.67, 0.75)
PAIR_Z = {TODAY.key: tuple(sorted({a for a, _ in PAIRS})),
          CHIP.key: tuple(sorted({b for _, b in PAIRS}))}
ALL_Z = {k: tuple(sorted(set(ROWS[k]) | set(GUIDE[k]) | set(PAIR_Z[k])))
         for k in (TODAY.key, CHIP.key)}
# The policy table: for an attacker with a multiple of the honest network's
# hashpower, the fewest confirmations at which no prize up to POLICY_BCH pays.
POLICY_BCH = 1_000_000
POLICY_CEILING = 1e8            # block rewards searched; 31M BCH on 1-minute blocks
POLICY_RATIOS = (0.5, 1.0, 1.5, 2.0)

OPT = {"hash": "external", "aging": True}


def game(rule, q):
    return aging.Game(rule, q, OPT["hash"], OPT["aging"])


def _rows(rule):
    zs = ALL_Z[rule.key]
    return zs if OPT["aging"] else tuple(z for z in zs if z <= rule.fin)


_RULES = {TODAY.key: TODAY, CHIP.key: CHIP}
_CACHE = {}
CHUNKS = 4                  # each table column is solved in this many jobs
SCAN = tuple(round(0.02 * i, 2) for i in range(1, 46))          # 2% .. 90%


def _work(job):
    """One hashpower share, one rule: every row at once (runs in a worker)."""
    kind, q, key, hash_mode, with_aging = job
    OPT["hash"], OPT["aging"] = hash_mode, with_aging
    if kind == "c":             # q is a pair (a, b), key the bracket (x, y, sign)
        return job, _bisect(q, key)
    rule = _RULES[key]
    if kind in "sn":            # the curves: only the waits that are compared
        zs = [z for z in PAIR_Z[key] if with_aging or z <= rule.fin]
        g = (game(rule, q) if kind == "s" else
             aging.Game(rule, q, hash_mode, with_aging, need_fn=race.need_none))
        vals = g.double_spend(zs)
    else:
        kind, part = kind[0], int(kind[1:])
        g, zs = game(rule, q), _rows(rule)[part::CHUNKS]
        vals = (g.double_spend(zs) if kind == "p"
                else g.double_spend_break_even(zs))
    return job, dict(zip(zs, (float(v) for v in vals)))


def precompute():
    """Fill the cache for every share the report needs, in parallel."""
    from concurrent.futures import ProcessPoolExecutor
    probs = set(TABLE_Q) | set(HEADLINE_Q) | set(GUIDE_Q)
    evens = set(TABLE_Q) | set(BCH_Q) | set(GUIDE_Q)
    kinds = ([(f"x{i}", evens) for i in range(CHUNKS)]
             + [(f"p{i}", probs) for i in range(CHUNKS)] + [("s", set(SCAN))])
    if OPT.get("plots"):
        kinds.append(("n", set(SCAN)))
    jobs = [(kind, q, key, OPT["hash"], OPT["aging"])
            for kind, qs in kinds
            for q in sorted(qs, reverse=True) for key in (CHIP.key, TODAY.key)]
    with ProcessPoolExecutor() as pool:
        for job, row in pool.map(_work, jobs):
            _CACHE[job] = row
        pairs = [(a, b) for a, b in PAIRS
                 if a in _rows(TODAY) and b in _rows(CHIP)]
        jobs = [("c", pr, br, OPT["hash"], OPT["aging"])
                for pr in pairs for br in _brackets(*pr)]
        for job, val in pool.map(_work, jobs):
            _CACHE[job] = val


def _row(kind, q, rule):
    job = (kind, q, getattr(rule, "key", rule), OPT["hash"], OPT["aging"])
    if job not in _CACHE:
        _CACHE[job] = _work(job)[1]
    return _CACHE[job]


def _merged(kind, q, key):
    out = {}
    for i in range(CHUNKS):
        out.update(_row(f"{kind}{i}", q, _RULES[key]))
    return out


def _success_row(q, key):
    return _merged("p", q, key)


def _break_even_row(q, key):
    return _merged("x", q, key)


def success(q, rule, z):
    """The attacker never gives up before finalization."""
    row = _success_row(q, rule.key)
    return float(row[z]) if z in row else float(game(rule, q).double_spend([z])[0]) \
        if OPT["aging"] or z <= rule.fin else 0.0


def break_even(q, rule, z):
    """Smallest payment, in block rewards, worth attacking."""
    row = _break_even_row(q, rule.key)
    if z in row:
        return float(row[z])
    if not OPT["aging"] and z > rule.fin:
        return math.inf
    return float(game(rule, q).double_spend_break_even([z])[0])


def success_at_break_even(q, rule, z):
    x = break_even(q, rule, z)
    if x == math.inf:
        return 0.0
    return float(game(rule, q).double_spend_value([z], [x * 1.000001])[1][0])


def curve(q, rule, z, kind="s"):
    return _row(kind, q, rule)[z]


def _bisect(pair, bracket, eps=1e-6):
    (a, b), (x, y, positive) = pair, bracket
    for _ in range(15):
        mid = 0.5 * (x + y)
        dm = (float(game(TODAY, mid).double_spend([a])[0])
              - float(game(CHIP, mid).double_spend([b])[0]))
        if (dm > 0) == positive and abs(dm) >= eps:
            x = mid
        else:
            y = mid
    return 0.5 * (x + y)


def _brackets(a, b, eps=1e-6):
    """Neighbouring scan points between which the two curves change order."""
    out, prev = [], None
    for q in SCAN:
        v = curve(q, TODAY, a) - curve(q, CHIP, b)
        if abs(v) < eps:
            continue
        if prev is not None and (prev[1] > 0) != (v > 0):
            out.append((prev[0], q, prev[1] > 0))
        prev = (q, v)
    return out


def crossing(a, b):
    """Hashpower at which today's curve for z = a and the CHIP's for z = b
    cross (scan in steps of 2%, then bisection)."""
    return [_row("c", (a, b), br) for br in _brackets(a, b)]


def at(q, rule, z):
    return float(game(rule, q).double_spend([z])[0])


def matching_wait(q, z_today):
    """Fewest 1-minute confirmations at least as safe as z_today 10-minute
    ones."""
    target = at(q, TODAY, z_today)
    zs = list(range(1, 61))
    for z, v in zip(zs, game(CHIP, q).double_spend(zs)):
        if v <= target:
            return z
    return None


def fewest_confirmations(job):
    """(z, X / C, chance the block is final at z) for the fewest confirmations
    whose break-even prize exceeds POLICY_BCH, for one (rule, q, hash mode);
    None if no count does.

    The break-even rises with z, so the count is found by narrowing a bracket,
    eight candidates per solve. X / C is math.inf where nothing up to
    POLICY_CEILING pays. The chance of finality is at the honest chain's own
    rate: one block per interval with outside hashpower, 1 - q without.
    """
    key, q, mode = job
    rule = _RULES[key]
    g = aging.Game(rule, q, mode)
    def passes(x):
        return x * rule.reward_bch > POLICY_BCH

    lo, hi = 0, aging._horizon(rule.fin, g.intervals)   # final for sure at hi
    best = None                 # the break-even at hi, once it has been solved
    while hi - lo > 1:
        step = max(1, (hi - lo) // 9)
        zs = list(range(lo + step, hi, step))[:8]
        for z, x in zip(zs, g.double_spend_break_even(zs, POLICY_CEILING)):
            if passes(x):
                hi, best = z, float(x)
                break
            lo = z
    if best is None:            # no candidate passed: the horizon itself
        best = float(g.double_spend_break_even([hi], POLICY_CEILING)[0])
        if not passes(best):
            return job, None
    rate = 1.0 if mode == "external" else 1.0 - q
    return job, (hi, best, aging.finalized_by(rule, hi, rate))


def policy_report(show_prize=False, modes=("external",)):
    """The confirmation policy by threat model, as Markdown."""
    from concurrent.futures import ProcessPoolExecutor
    if not OPT["aging"]:
        print("The policy table needs the aging gate; drop --no-aging.\n")
        return
    qs = {r: r / (1.0 + r) for r in POLICY_RATIOS}
    jobs = [(key, q, mode) for mode in modes for q in qs.values()
            for key in (CHIP.key, TODAY.key)]
    with ProcessPoolExecutor() as pool:
        found = dict(pool.map(fewest_confirmations, jobs))
    for mode in modes:
        print(f"**Table:** Confirmation policy by threat model, {mode} "
              f"hashpower: the fewest confirmations whose break-even prize "
              f"passes {POLICY_BCH:,} BCH, the wall-clock wait at the honest "
              f"chain's own rate, and the chance the payment's block is "
              f"final at that count.\n")
        rows = []
        for ratio, q in qs.items():
            rate = 1.0 if mode == "external" else 1.0 - q
            cells = [f"{ratio:g}x honest", f"{q:.4f}"]
            for rule in (TODAY, CHIP):
                if found[rule.key, q, mode] is None:
                    cells.append("--")
                    continue
                z, x, p = found[rule.key, q, mode]
                prize = ("" if not show_prize else "inf BCH; " if x == math.inf
                         else f"{x * rule.reward_bch:,.0f} BCH; ")
                cells.append(f"{z} ({rule.minutes(z) / rate:.0f} min; {prize}"
                             f"{race.fmt_pct(p)} final)")
            rows.append(cells)
        race.md_table(["Attacker", "q", "Today", "CHIP"], rows)
    print("Above about 2x the honest hashpower no confirmation count makes a "
          "reversal prohibitive before the block is final: at two thirds the "
          "double-work requirement is met almost immediately at release "
          "depth, so the attacker's odds collapse to one minus the chance "
          "the block is already final. A recipient in that range should read "
          "the node's finalized block rather than count.\n")


def probe(q, z):
    """Value and win probability at four prizes, for both rules and both hash
    modes: a check on a break-even that looks too small or too large. At a
    true break-even X the value is about 0 and the win probability about
    (expected loss) / X."""
    print(f"probe: q = {q:.4f}, z = {z}\n")
    print("  rule   hash      X (rewards)  value        P(win)")
    for rule in (TODAY, CHIP):
        for mode in aging.HASH_MODES:
            g = aging.Game(rule, q, mode)
            for X in (1.0, 1e3, 1e6, 1e8):
                v, pw = g.double_spend_value([z], [X])
                print(f"  {rule.key:<6} {mode:<9} {X:<10.0e} "
                      f"{float(v[0]):>12.4e} {float(pw[0]):>12.4e}")
            print()


def plots(out_dir):
    """The three figures of security.md."""
    import os
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    xs = list(SCAN)
    for a, b in FIGURES:
        fig = plt.figure(figsize=(10, 7))
        ax = fig.add_subplot()
        ax.grid(color=(0.85, 0.85, 0.85), linewidth=0.6)
        ax.set_axisbelow(True)
        ax.set_xticks([i / 10 for i in range(11)])
        ax.set_yticks([i / 10 for i in range(11)])
        ax.set_xlim(0.0, 1.0)
        ax.set_ylim(-0.02, 1.02)
        ax.set_xlabel("Attacker hash proportion", fontsize=14)
        ax.set_ylabel("Success probability", fontsize=14)
        grey, blue, red = "#555555", "#2a78d6", "#e34948"
        if a == b:
            ax.plot(xs, [race.unbounded_double_spend(a, q) for q in xs],
                    color=grey, lw=1.2,
                    label=f"Unbounded, no parking ({a}-block wait, any block time)")
        else:
            ax.plot(xs, [race.unbounded_double_spend(a, q) for q in xs],
                    color=grey, lw=1.2,
                    label=f"Unbounded, no parking ({a}-block wait, 10-min blocks)")
            ax.plot(xs, [race.unbounded_double_spend(b, q) for q in xs],
                    color=grey, lw=1.4, ls=":",
                    label=f"Unbounded, no parking ({b}-block wait, 1-min blocks)")
        ax.plot(xs, [curve(q, TODAY, a, "n") for q in xs], color=blue, lw=1.2,
                ls="--", label="10-min blocks, no parking")
        ax.plot(xs, [curve(q, CHIP, b, "n") for q in xs], color=red, lw=1.2,
                ls="--", label="1-min blocks, no parking")
        ax.plot(xs, [curve(q, TODAY, a) for q in xs], color=blue, lw=2.0,
                label="10-min blocks, today's rule")
        ax.plot(xs, [curve(q, CHIP, b) for q in xs], color=red, lw=2.0,
                label="1-min blocks, the CHIP's rule")
        ax.set_title(f"Double-spend attack: {a}-block wait on 10-min blocks "
                     f"vs {b}-block wait on 1-min blocks", fontsize=13)
        fig.legend(*ax.get_legend_handles_labels(), loc="lower center", ncol=2,
                   fontsize=10, frameon=False, handlelength=3.2)
        plt.tight_layout(rect=(0, 0.11, 1, 1))
        name = os.path.join(out_dir, f"double_spend_plot_{a}_{b}.png")
        plt.savefig(name, dpi=150)
        plt.close(fig)
        print(f"Plot saved to {name}")


def report():
    qhead = race.q_header()
    mode = ("the aging gate on the real clock, attacker's hashpower "
            + ("from outside" if OPT["hash"] == "external"
               else "taken from the honest chain")) if OPT["aging"] \
        else "final at depth alone"
    print(f"Model: {mode}.\n")
    for rule in (TODAY, CHIP):
        rows = [z for z in ROWS[rule.key] if z in _rows(rule)]
        print(f"**Table:** Probability to double-spend a recipient who waits "
              f"for `z` confirmations, {rule.name}; `a` is the number of "
              f"blocks the attacker needs at the release depth, `a(z)`.\n")
        race.md_table(["z", "a"] + qhead, [
            [str(z), str(rule.need(z))]
            + [race.fmt_pct(success(q, rule, z)) for q in TABLE_Q]
            for z in rows])
    for rule in (TODAY, CHIP):
        rows = [z for z in ROWS[rule.key] if z in _rows(rule)]
        print(f"**Table:** Break-even ratio `X / C` for a double spend against "
              f"`z` confirmations, {rule.name} (* indicates a ratio above "
              f"10,000).\n")
        race.md_table(["z"] + qhead, [
            [str(z)] + [race.fmt_ratio(break_even(q, rule, z)) for q in TABLE_Q]
            for z in rows])

    pairs = [(a, b) for a, b in PAIRS if a in _rows(TODAY) and b in _rows(CHIP)]
    print("**Table:** Double-spend success probability, today's rule against "
          "the CHIP's rule. \"a vs b\" is a wait of `a` confirmations on "
          "10-minute blocks against `b` on 1-minute blocks.\n")
    head = ["Wait"]
    for q in HEADLINE_Q:
        head += [f"Today at {q:.0%}", f"CHIP at {q:.0%}"]
    rows = []
    for a, b in pairs:
        row = [f"{a} vs {b}"]
        for q in HEADLINE_Q:
            row += [f"{success(q, TODAY, a):.4f}", f"{success(q, CHIP, b):.4f}"]
        cr = crossing(a, b)
        row += [", ".join(f"{q:.2%}" for q in cr) if cr else "never",
                ", ".join(f"{at(q, TODAY, a):.4f}" for q in cr)]
        rows.append(row)
    race.md_table(head + ["Curves cross at", "Success at the crossing"], rows)

    print("**Table:** Largest payment a wait covers, in BCH (break-even ratio "
          f"times the block reward, {TODAY.reward_bch} BCH today and "
          f"{CHIP.reward_bch} BCH on 1-minute blocks; * indicates more than "
          "a million BCH).\n")
    head = ["Wait"]
    for q in BCH_Q:
        head += [f"Today at {q:.0%}", f"CHIP at {q:.0%}"]
    race.md_table(head, [
        [f"{a} vs {b}"] + [s for q in BCH_Q for s in (
            race.fmt_bch(break_even(q, TODAY, a) * TODAY.reward_bch),
            race.fmt_bch(break_even(q, CHIP, b) * CHIP.reward_bch))]
        for a, b in pairs])

    for rule in (TODAY, CHIP):
        zs = [z for z in GUIDE[rule.key] if z in _rows(rule)]
        print(f"**Table:** Waiting by confirmation count, {rule.name}: the "
              f"chance that the payment's block is final at `z` confirmations "
              f"on a chain at normal cadence, and what is left to an attacker "
              f"against a recipient who releases then (success probability, "
              f"and break-even `X / C` in brackets; * above 10,000). "
              f"`Minutes` is `z` block intervals.\n")
        race.md_table(
            ["z", "Minutes", "Final at z"] + [f"q = {q:.2f}" for q in GUIDE_Q],
            [[str(z), f"{rule.minutes(z):.0f}",
              race.fmt_pct(aging.finalized_by(rule, z))]
             + [f"{race.fmt_pct(success(q, rule, z))} "
                f"({race.fmt_ratio(break_even(q, rule, z))})" for q in GUIDE_Q]
             for z in zs])

    policy_report()

    print("**Table:** Double-spend success against a 50-minute wait at three "
          "block intervals: today's rule on 10-minute blocks, the CHIP's rule "
          "on 1-minute blocks, and the same rule in ticks on a hypothetical "
          "6-second block. All three with the depth gate alone, so that only "
          "the block interval differs.\n")
    grid = (0.60, 0.64, 0.70, 0.75)
    fine = race.chip_at(6)
    race.md_table(["Block interval"] + [f"q = {q:.2f}" for q in grid], [
        [name] + [f"{race.win_probability(q, rule.table(), z):.2f}"
                  for q in grid]
        for name, rule, z in (("10 minutes", TODAY, 5), ("1 minute", CHIP, 50),
                              ("6 seconds", fine, 500))])

    print("Figures quoted in the text:\n")
    for rule in (TODAY, CHIP):
        q = 0.10
        print(f"- q = {q:.2f}, z = 1, {rule.key}: break-even "
              f"{break_even(q, rule, 1):.3f} rewards; wins "
              f"{success_at_break_even(q, rule, 1):.2%} with the strategy "
              f"that breaks even, {success(q, rule, 1):.2%} if he never "
              f"gives up")
    for q in (1 / 3, 0.5):
        print(f"- q = {q:.2f}: today's 1, 2, 3 confirmations are matched by "
              + ", ".join(str(matching_wait(q, z)) for z in (1, 2, 3))
              + " one-minute confirmations")
    q = 0.33
    print(f"- z = 1, q = 0.33: at the release only "
          f"{race.I_q(TODAY.need(1), 2, q):.2%}; the race, today "
          f"{success(q, TODAY, 1):.2%}; no parking, no finalization "
          f"{race.unbounded_double_spend(1, q):.2%}")
    lo = [q for q in SCAN if curve(q, CHIP, 1) - curve(q, TODAY, 1) > 1e-3]
    print(f"- 1 vs 1: the CHIP's rule is worse by more than 0.001 from "
          f"{lo[0]:.0%} to {lo[-1]:.0%} of the hashpower (scan in steps of 2%)")
    for a, b in ((1, 10), (2, 11)):
        cr = [q for q, r in zip(SCAN, SCAN[1:])
              if (curve(q, TODAY, a, "n") - curve(q, CHIP, b, "n"))
              * (curve(r, TODAY, a, "n") - curve(r, CHIP, b, "n")) < 0] \
            if OPT.get("plots") and (b in PAIR_Z[CHIP.key]) else []
        cr = [q for q in cr if abs(curve(q, TODAY, a, "n")
                                   - curve(q, CHIP, b, "n")) > 1e-4]
        if cr:
            print(f"- no parking, {a} vs {b}: curves cross between "
                  + ", ".join(f"{q:.0%} and {q + 0.02:.0%}" for q in cr))
    for rule in (TODAY, CHIP):
        for q in (0.50, 0.60, 0.67, 0.75):
            zs = [1, rule.fin]
            old = aging.Game(rule, q, aging=False).double_spend(zs)
            ext = aging.Game(rule, q, "external").double_spend(zs)
            inn = aging.Game(rule, q, "internal").double_spend(zs)
            print(f"- {rule.key}, q = {q:.2f}, z = 1 and z = {rule.fin}: final "
                  f"at depth alone {old[0]:.4f}, {old[1]:.4f}; aging gate, "
                  f"outside hashpower {ext[0]:.4f}, {ext[1]:.4f}; aging gate, "
                  f"hashpower from the honest chain {inn[0]:.4f}, {inn[1]:.4f}")
    print()


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--verify", action="store_true", help="self-tests only")
    ap.add_argument("--hash", choices=aging.HASH_MODES, default="external",
                    help="where the attacker's hashpower comes from")
    ap.add_argument("--no-aging", action="store_true",
                    help="final at depth alone, as in race.py")
    ap.add_argument("--plots", metavar="DIR",
                    help="also draw the figures of security.md into DIR")
    ap.add_argument("--policy", nargs="?", const="external",
                    choices=aging.HASH_MODES + ("both",),
                    help="confirmation policy by threat model, then exit "
                         "(default: external; 'both' prints the footnote "
                         "table too)")
    ap.add_argument("--policy-prizes", action="store_true",
                    help="with --policy, also print the break-even in BCH")
    ap.add_argument("--probe", nargs=2, metavar=("Q", "Z"),
                    help="value and win probability at four prizes for one "
                         "(q, z), then exit")
    ap.add_argument("--z", type=int, help="confirmations the recipient waits")
    ap.add_argument("--q", type=float, help="attacker's hashpower share")
    args = ap.parse_args()
    OPT["hash"], OPT["aging"] = args.hash, not args.no_aging
    OPT["plots"] = args.plots

    if args.verify:
        race.verify()
        aging.verify()
        return
    if args.z is not None and args.q is not None:
        for rule in (TODAY, CHIP):
            x = break_even(args.q, rule, args.z)
            print(f"{rule.name}: success {success(args.q, rule, args.z):.6f}, "
                  f"break-even X / C {x:.6g} "
                  f"({x * rule.reward_bch:.6g} BCH); final at z on an honest "
                  f"chain {aging.finalized_by(rule, args.z):.4f}")
        return
    if args.policy:
        modes = (aging.HASH_MODES if args.policy == "both"
                 else (args.policy,))
        policy_report(args.policy_prizes, modes)
        return
    if args.probe:
        probe(float(args.probe[0]), int(args.probe[1]))
        return
    precompute()
    report()
    if args.plots:
        plots(args.plots)


if __name__ == "__main__":
    main()
