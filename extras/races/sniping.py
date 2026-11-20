#!/usr/bin/env python3
"""Sniping (targeted tip rewrite): the tables of security.md.

A block holds a prize worth X block rewards: an unusually high fee or other
extractable value. A pool with a share q of the hashpower starts mining a
competing chain from that block's parent when the block has n confirmations
(itself and n - 1 on top). It wins the moment its chain has the work the
parking rule asks for, and has lost when the target block is finalized. The
game and its accounting are in race.py.

    ./sniping.py              # every table, as Markdown
    ./sniping.py --verify     # self-tests only
    ./sniping.py --n 1 --q 0.4
"""
import argparse
import math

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


def success(q, rule, n):
    """The sniper starts at n confirmations and never gives up."""
    return race.win_probability(q, rule.table(), 0, (n, 0))


def break_even(q, rule, n):
    """Smallest prize, in block rewards, worth starting for at n."""
    return race.break_even(q, rule.table(), 0, (n, 0))


def success_at_break_even(q, rule, n):
    """Odds of a sniper who plays the best strategy for a prize just above
    the break-even (he stops where continuing no longer pays)."""
    x = break_even(q, rule, n)
    if x == math.inf:
        return 0.0
    return race.win_probability_at(q, rule.table(), 0, x * 1.000001, (n, 0))


def keep_going_prize(q, rule, m, f):
    """Smallest prize for which a sniper holding f blocks against m continues
    rather than abandons them."""
    return race.break_even(q, rule.table(), 0, (m, f))


def report():
    qhead = race.q_header()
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
        cr = race.crossing(lambda q: success(q, TODAY, a),
                           lambda q: success(q, CHIP, b))
        row += [", ".join(f"{q:.2%}" for q in cr) if cr else "never",
                ", ".join(f"{success(q, TODAY, a):.4f}" for q in cr)]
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
    for q in (0.40, 0.50, 0.60, 0.67, 0.75):
        print(f"- q = {q:.2f}: prize to keep going with 3 blocks against 4 "
              f"today: {race.fmt_ratio(keep_going_prize(q, TODAY, 4, 3))}; "
              f"with 39 against 40 under the CHIP's rule: "
              f"{race.fmt_ratio(keep_going_prize(q, CHIP, 40, 39))}")
    for q in (0.40, 0.50, 0.60):
        odds = max(n for n in range(1, CHIP.fin + 1)
                   if success(q, CHIP, n) >= success(q, TODAY, 1))
        prize = max(n for n in range(1, CHIP.fin + 1)
                    if break_even(q, CHIP, n) * CHIP.reward_bch
                    <= break_even(q, TODAY, 1) * TODAY.reward_bch)
        print(f"- q = {q:.2f}: against an immediate start today (n = 1), a "
              f"start on 1-minute blocks has odds at least as good up to "
              f"n = {odds} and needs no larger a prize in BCH up to "
              f"n = {prize}")
    none_t, none_c = race.no_parking(TODAY), race.no_parking(CHIP)
    for a, b in ((1, 1), (2, 11)):
        cr = race.crossing(lambda q: success(q, none_t, a),
                           lambda q: success(q, none_c, b))
        print(f"- no parking, {a} vs {b}: curves cross at "
              + (", ".join(f"{q:.2%}" for q in cr) if cr else "never"))
    print()


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--verify", action="store_true", help="self-tests only")
    ap.add_argument("--n", type=int, help="confirmations at the start")
    ap.add_argument("--q", type=float, help="attacker's hashpower share")
    args = ap.parse_args()

    race.verify(quiet=not args.verify)
    if args.verify:
        return
    if args.n is not None and args.q is not None:
        for rule in (TODAY, CHIP):
            if args.n > rule.fin:
                print(f"{rule.name}: final at {rule.fin} blocks on top")
                continue
            x = break_even(args.q, rule, args.n)
            print(f"{rule.name}: success {success(args.q, rule, args.n):.6f}, "
                  f"break-even X / C {x:.6g} "
                  f"({x * rule.reward_bch:.6g} BCH)")
        return
    report()


if __name__ == "__main__":
    main()
