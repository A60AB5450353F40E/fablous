#!/usr/bin/env python3
"""Double spend: the tables of security.md.

The attacker pays a recipient X block rewards and starts a secret chain that
omits the payment. The recipient releases the goods when the payment has z
confirmations. From then on the attacker wins the moment his chain has the
work the parking rule asks for, and he has lost when the payment's block is
finalized. Meeting the requirement before the release gains him nothing but
the right to publish and keep his block rewards. The game and its accounting
are in race.py.

    ./double_spend.py              # every table, as Markdown
    ./double_spend.py --verify     # self-tests only
    ./double_spend.py --z 6 --q 0.4
"""
import argparse
import math

import race
from race import TODAY, CHIP, TABLE_Q, HEADLINE_Q

ROWS = {TODAY.key: (1, 2, 3, 4, 5, 6, 8, 10),
        CHIP.key: (1, 2, 3, 5, 7, 8, 10, 20, 30, 39, 40, 50, 60, 80, 100)}
# z today against z on 1-minute blocks: the same count, then the same
# wall-clock wait.
PAIRS = ((1, 1), (1, 10), (2, 20), (3, 30), (4, 40), (5, 50), (6, 60),
         (10, 100))
BCH_Q = (0.33, 0.40, 0.50, 0.60)


def success(q, rule, z):
    """The attacker never gives up before finalization."""
    return race.win_probability(q, rule.table(), z)


def break_even(q, rule, z):
    """Smallest payment, in block rewards, worth attacking."""
    return race.break_even(q, rule.table(), z)


def success_at_break_even(q, rule, z):
    x = break_even(q, rule, z)
    if x == math.inf:
        return 0.0
    return race.win_probability_at(q, rule.table(), z, x * 1.000001)


def matching_wait(q, z_today):
    """Fewest 1-minute confirmations that are at least as safe as z_today
    10-minute ones."""
    target = success(q, TODAY, z_today)
    for z in range(1, CHIP.fin + 1):
        if success(q, CHIP, z) <= target:
            return z
    return None


def report():
    qhead = race.q_header()
    for rule in (TODAY, CHIP):
        print(f"**Table:** Probability to double-spend a recipient who waits "
              f"for `z` confirmations, {rule.name}; `a` is the number of "
              f"blocks the attacker needs at the release depth, `a(z)`.\n")
        race.md_table(["z", "a"] + qhead, [
            [str(z), str(rule.need(z))]
            + [race.fmt_pct(success(q, rule, z)) for q in TABLE_Q]
            for z in ROWS[rule.key]])
    for rule in (TODAY, CHIP):
        print(f"**Table:** Break-even ratio `X / C` for a double spend against "
              f"`z` confirmations, {rule.name} (* indicates a ratio above "
              f"10,000).\n")
        race.md_table(["z"] + qhead, [
            [str(z)] + [race.fmt_ratio(break_even(q, rule, z)) for q in TABLE_Q]
            for z in ROWS[rule.key]])

    print("**Table:** Double-spend success probability, today's rule against "
          "the CHIP's rule. \"a vs b\" is a wait of `a` confirmations on "
          "10-minute blocks against `b` on 1-minute blocks.\n")
    head = ["Wait"]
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
        for a, b in PAIRS])

    print("**Table:** The same 50-minute wait at three block intervals under "
          "the CHIP's rule in ticks (today's rule for the 10-minute "
          "column).\n")
    grid = (0.60, 0.64, 0.70, 0.75)
    fine = race.chip_at(6)
    race.md_table(["Block interval"] + [f"q = {q:.2f}" for q in grid], [
        ["10 minutes"] + [f"{success(q, TODAY, 5):.2f}" for q in grid],
        ["1 minute"] + [f"{success(q, CHIP, 50):.2f}" for q in grid],
        ["6 seconds"] + [f"{race.win_probability(q, fine.table(), 500):.2f}"
                         for q in grid]])

    print("Figures quoted in the text:\n")
    for q in (0.10,):
        for rule in (TODAY, CHIP):
            print(f"- q = {q:.2f}, z = 1, {rule.key}: break-even "
                  f"{break_even(q, rule, 1):.3f} rewards; wins "
                  f"{success_at_break_even(q, rule, 1):.2%} with the strategy "
                  f"that breaks even, {success(q, rule, 1):.2%} if he never "
                  f"gives up")
    for q in (1 / 3, 0.5):
        print(f"- q = {q:.2f}: today's 1, 2, 3 confirmations are matched by "
              + ", ".join(str(matching_wait(q, z)) for z in (1, 2, 3))
              + " one-minute confirmations")
    z, q = 1, 0.33
    none = race.no_parking(CHIP)
    print(f"- z = 1, q = 0.33: at the release only "
          f"{race.I_q(TODAY.need(1), 2, q):.2%}; the race, today "
          f"{success(q, TODAY, 1):.2%}; no parking, no finalization "
          f"{race.unbounded_double_spend(1, q):.2%}")
    lo = race.crossing(lambda q: success(q, TODAY, 1) + 1e-3,
                       lambda q: success(q, CHIP, 1), eps=1e-12)
    print("- 1 vs 1: the CHIP's rule is worse by more than 0.001 from "
          + " to ".join(f"{q:.2%}" for q in lo)
          + f" ({success(0.5, CHIP, 1):.2f} against "
          f"{success(0.5, TODAY, 1):.2f} at 50%)")
    nt, nc = race.no_parking(TODAY), race.no_parking(CHIP)
    cr = race.crossing(lambda q: race.win_probability(q, nt.table(), 1),
                       lambda q: race.win_probability(q, nc.table(), 10))
    print("- no parking, 1 vs 10: curves cross at "
          + ", ".join(f"{q:.2%}" for q in cr))
    print()


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--verify", action="store_true", help="self-tests only")
    ap.add_argument("--z", type=int, help="confirmations the recipient waits")
    ap.add_argument("--q", type=float, help="attacker's hashpower share")
    args = ap.parse_args()

    race.verify(quiet=not args.verify)
    if args.verify:
        return
    if args.z is not None and args.q is not None:
        for rule in (TODAY, CHIP):
            if args.z > rule.fin:
                print(f"{rule.name}: final at {rule.fin} blocks on top")
                continue
            x = break_even(args.q, rule, args.z)
            print(f"{rule.name}: success {success(args.q, rule, args.z):.6f}, "
                  f"break-even X / C {x:.6g} "
                  f"({x * rule.reward_bch:.6g} BCH)")
        return
    report()


if __name__ == "__main__":
    main()
