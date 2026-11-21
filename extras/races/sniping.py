#!/usr/bin/env python3
"""Sniping (targeted tip rewrite): the tables of security.md.

A block holds a prize worth X block rewards: an unusually high fee or other
extractable value. A pool with a share q of the hashpower starts mining a
competing chain from that block's parent when the block gets its n-th
confirmation (itself and n - 1 on top). It wins the moment its chain has the
work the parking rule asks for, and has lost when the target block is
finalized.

The game and its accounting are in race.py; aging.py adds the real clock of
finalization's aging gate and the two assumptions about where the sniper's
hashpower comes from.

    ./sniping.py                    # every table, as Markdown
    ./sniping.py --hash internal    # hashpower taken from the honest chain
    ./sniping.py --no-aging         # final at depth alone (race.py)
    ./sniping.py --verify           # self-tests only
    ./sniping.py --n 1 --q 0.4

Needs numpy.
"""
import argparse
import math

import aging
import race
from race import TODAY, CHIP, TABLE_Q, HEADLINE_Q

ROWS = {TODAY.key: (1, 2, 3, 4, 5, 6, 8, 10),
        CHIP.key: (1, 2, 3, 5, 7, 8, 10, 20, 30, 39, 40, 50, 60, 80, 100)}
# n today against n on 1-minute blocks: the same count, then the same
# wall-clock delay since the target block was mined. A target with n
# confirmations has n - 1 blocks on top, so a delay of 10, 20, ... minutes
# is on average 2, 3, ... confirmations today and 11, 21, ... on 1-minute
# blocks.
PAIRS = ((1, 1), (2, 11), (3, 21), (4, 31), (5, 41))
BCH_Q = (0.10, 0.25, 0.40, 0.50)
SCAN = tuple(round(0.02 + 0.02 * i, 2) for i in range(49))      # 2% .. 98%
_RULES = {TODAY.key: TODAY, CHIP.key: CHIP}
_CACHE = {}

OPT = {"hash": "external", "aging": True}


def game(rule, q):
    return aging.Game(rule, q, OPT["hash"], OPT["aging"])


def _work(job):
    kind, q, key, n, hash_mode, with_aging = job
    OPT["hash"], OPT["aging"] = hash_mode, with_aging
    g = game(_RULES[key], q)
    return job, (g.snipe(n) if kind == "p" else g.snipe_break_even(n))


def _get(kind, q, rule, n):
    job = (kind, q, rule.key, n, OPT["hash"], OPT["aging"])
    if job not in _CACHE:
        _CACHE[job] = _work(job)[1]
    return _CACHE[job]


def success(q, rule, n):
    """The sniper starts at n confirmations and never gives up."""
    return _get("p", q, rule, n)


def break_even(q, rule, n):
    """Smallest prize, in block rewards, worth starting for at n."""
    return _get("x", q, rule, n)


def precompute():
    from concurrent.futures import ProcessPoolExecutor
    jobs = set()
    for rule in (TODAY, CHIP):
        for n in ROWS[rule.key]:
            for q in TABLE_Q:
                jobs.add(("p", q, rule.key, n))
                jobs.add(("x", q, rule.key, n))
    for a, b in PAIRS:
        for q in set(HEADLINE_Q) | set(SCAN):
            jobs.add(("p", q, TODAY.key, a))
            jobs.add(("p", q, CHIP.key, b))
        for q in BCH_Q:
            jobs.add(("x", q, TODAY.key, a))
            jobs.add(("x", q, CHIP.key, b))
    jobs = [j + (OPT["hash"], OPT["aging"]) for j in sorted(jobs)]
    with ProcessPoolExecutor() as pool:
        for job, val in pool.map(_work, jobs, chunksize=8):
            _CACHE[job] = val


def success_at_break_even(q, rule, n):
    """Odds of a sniper who plays the best strategy for a prize just above
    the break-even (he stops where continuing no longer pays)."""
    x = break_even(q, rule, n)
    if x == math.inf:
        return 0.0
    return game(rule, q).snipe_value(n, x * 1.000001)[1]


def crossing(a, b, eps=1e-6):
    def d(q):
        return success(q, TODAY, a) - success(q, CHIP, b)
    out, prev = [], None
    for q in SCAN:
        v = d(q)
        if abs(v) < eps:
            continue
        if prev is not None and (prev[1] > 0) != (v > 0):
            x, y = prev[0], q
            for _ in range(16):
                mid = 0.5 * (x + y)
                dm = game(TODAY, mid).snipe(a) - game(CHIP, mid).snipe(b)
                if (dm > 0) == (prev[1] > 0) and abs(dm) >= eps:
                    x = mid
                else:
                    y = mid
            out.append(0.5 * (x + y))
        prev = (q, v)
    return out


def report():
    qhead = race.q_header()
    mode = ("the aging gate on the real clock, sniper's hashpower "
            + ("from outside" if OPT["hash"] == "external"
               else "taken from the honest chain")) if OPT["aging"] \
        else "final at depth alone"
    print(f"Model: {mode}.\n")
    for rule in (TODAY, CHIP):
        print(f"**Table:** Probability that a sniper who starts at `n` "
              f"confirmations and never gives up wins before finalization, "
              f"{rule.name}; `a` is the number of blocks he needs if the "
              f"network finds none in the meantime, `a(n)`.\n")
        race.md_table(["n", "a"] + qhead, [
            [str(n), str(rule.need(n))]
            + [race.fmt_pct(success(q, rule, n)) for q in TABLE_Q]
            for n in ROWS[rule.key]])
    for rule in (TODAY, CHIP):
        print(f"**Table:** Break-even ratio `X / C` for a sniper who starts at "
              f"`n` confirmations, {rule.name} (* indicates a ratio above "
              f"10,000).\n")
        race.md_table(["n"] + qhead, [
            [str(n)] + [race.fmt_ratio(break_even(q, rule, n)) for q in TABLE_Q]
            for n in ROWS[rule.key]])

    print("**Table:** Sniping success probability, today's rule against the "
          "CHIP's rule. \"a vs b\" is a start at `a` confirmations on "
          "10-minute blocks against `b` on 1-minute blocks.\n")
    head = ["Start"]
    for q in HEADLINE_Q:
        head += [f"Today at {q:.0%}", f"CHIP at {q:.0%}"]
    rows = []
    for a, b in PAIRS:
        row = [f"{a} vs {b}"]
        for q in HEADLINE_Q:
            row += [f"{success(q, TODAY, a):.4f}", f"{success(q, CHIP, b):.4f}"]
        cr = crossing(a, b)
        row += [", ".join(f"{q:.2%}" for q in cr) if cr else "never",
                ", ".join(f"{game(TODAY, q).snipe(a):.4f}" for q in cr)]
        rows.append(row)
    race.md_table(head + ["Curves cross at", "Success at the crossing"], rows)

    print("**Table:** Prize worth sniping for, in BCH (break-even ratio times "
          f"the block reward, {TODAY.reward_bch} BCH today and "
          f"{CHIP.reward_bch} BCH on 1-minute blocks; * indicates more than "
          "a million BCH).\n")
    head = ["Start"]
    for q in BCH_Q:
        head += [f"Today at {q:.0%}", f"CHIP at {q:.0%}"]
    race.md_table(head, [
        [f"{a} vs {b}"] + [s for q in BCH_Q for s in (
            race.fmt_bch(break_even(q, TODAY, a) * TODAY.reward_bch),
            race.fmt_bch(break_even(q, CHIP, b) * CHIP.reward_bch))]
        for a, b in PAIRS])

    print("Figures quoted in the text:\n")
    for q in (0.10, 0.40):
        for rule in (TODAY, CHIP):
            print(f"- q = {q:.2f}, n = 1, {rule.key}: break-even "
                  f"{break_even(q, rule, 1):.3f} rewards = "
                  f"{break_even(q, rule, 1) * rule.reward_bch:.3f} BCH; wins "
                  f"{success_at_break_even(q, rule, 1):.2%} with the strategy "
                  f"that breaks even, {success(q, rule, 1):.2%} if he never "
                  f"gives up")
    for q in (0.40, 0.50, 0.60):
        ns = range(1, 41)
        base_p, base_x = success(q, TODAY, 1), break_even(q, TODAY, 1) * TODAY.reward_bch
        g = game(CHIP, q)
        odds = max(n for n in ns if g.snipe(n) >= base_p)
        prize = max(n for n in ns
                    if g.snipe_break_even(n) * CHIP.reward_bch <= base_x)
        print(f"- q = {q:.2f}: against an immediate start today (n = 1), a "
              f"start on 1-minute blocks has odds at least as good up to "
              f"n = {odds} and needs no larger a prize in BCH up to "
              f"n = {prize}")
    for rule in (TODAY, CHIP):
        for q in (0.60, 0.67, 0.75, 0.90):
            ns = (1, rule.fin)
            old = [aging.Game(rule, q, aging=False).snipe(n) for n in ns]
            ext = [aging.Game(rule, q, "external").snipe(n) for n in ns]
            inn = [aging.Game(rule, q, "internal").snipe(n) for n in ns]
            print(f"- {rule.key}, q = {q:.2f}, n = 1 and n = {rule.fin}: final "
                  f"at depth alone {old[0]:.4f}, {old[1]:.4f}; aging gate, "
                  f"outside hashpower {ext[0]:.4f}, {ext[1]:.4f}; aging gate, "
                  f"hashpower from the honest chain {inn[0]:.4f}, {inn[1]:.4f}")
    print()


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--verify", action="store_true", help="self-tests only")
    ap.add_argument("--hash", choices=aging.HASH_MODES, default="external",
                    help="where the sniper's hashpower comes from")
    ap.add_argument("--no-aging", action="store_true",
                    help="final at depth alone, as in race.py")
    ap.add_argument("--n", type=int, help="confirmations at the start")
    ap.add_argument("--q", type=float, help="attacker's hashpower share")
    args = ap.parse_args()
    OPT["hash"], OPT["aging"] = args.hash, not args.no_aging

    if args.verify:
        race.verify()
        aging.verify()
        return
    if args.n is not None and args.q is not None:
        for rule in (TODAY, CHIP):
            x = break_even(args.q, rule, args.n)
            print(f"{rule.name}: success {success(args.q, rule, args.n):.6f}, "
                  f"break-even X / C {x:.6g} "
                  f"({x * rule.reward_bch:.6g} BCH)")
        return
    precompute()
    report()


if __name__ == "__main__":
    main()
