#!/usr/bin/env python3
"""Fork matching (a parking chain split): the table of security.md.

An attacker with a share q of the hashpower mines a fork and feeds it, block
by block, to part of the network. Those nodes stay on the fork as long as the
main chain has not out-worked it by what the parking rule asks; the moment it
has, they switch back and the fork is dead. The attacker succeeds when the
fork's nodes finalize its first block, because from then on they can never
return: the split is permanent.

The game, block by block. m is the number of blocks the honest network has
found on the main chain since the fork point, f the number of blocks on the
fork. Each next block is the attacker's with probability q.

The attack starts when the attacker has found a block on the tip before the
network has: (m, f) = (0, 1). Until then there is no fork and nothing at
stake; when the network finds the next block first he simply mines on the
new tip. So the figures are conditional on that first block. (Counted from
the tip instead, every figure is multiplied by q; `from_tip=True`.)

  - The fork is dead when a main-chain block arrives and dies(m, f) holds:
    the rule as the fork's own nodes apply it, with the fork as the defending
    tip (today, m > f + 1/2 up to two blocks, m > f + 1 at three, m > 2f from
    four; under the CHIP, m > 9f/8 below 2,400 ticks of fork and m > 2f from
    there; without parking, m > f).
  - The fork is final when a fork block arrives that leaves its first block
    `fin` blocks deep, two hours or more after that first block was received.
    The clock is aging.py's: the number of blocks of either kind found in the
    two hours is independent of their order, so the state gains the count of
    blocks since the fork's first block and one bit, gate passed or not.

The attacker's hashpower comes from outside by default (the honest chain
keeps its cadence) or is taken out of the honest chain (--hash internal).
--no-aging ends the race at the depth gate alone.

This is not Stone's recursion ("Attacks Against Auto-finalization and Fork
Parking", ported in ../stone/stone_all_attacks.py and kept there as
--fork-model stone). His advances one honest block at a time and draws the
attacker's blocks in that step from a Poisson distribution, as if every
honest block took exactly its expected time; with blocks arriving at random
the count is geometric, and that is the one approximation in it. With the
geometric count his recursion is this race at the depth gate alone, except
that it counts the fork final at `fin` blocks rather than `fin` blocks on top
of its first (0.2852 against 0.2848 for today's rule at half the hashpower).
It has no aging gate.

What the model leaves out, as his does: main-chain nodes never see the fork
and so never switch to it, even where a majority attacker's fork out-works
the main chain; blocks propagate at once; a dead fork is not revived (a new attempt starts
again from a first block).

    ./fork_matching.py                    # the table, as Markdown
    ./fork_matching.py --hash internal
    ./fork_matching.py --no-aging
    ./fork_matching.py --verify           # self-tests only
    ./fork_matching.py --q 0.5

Needs numpy.
"""
import argparse
import math
from functools import lru_cache

import numpy as np

import aging
import race
from race import TODAY, CHIP

HEADLINE_Q = (0.33, 0.50, 0.67)
LEVELS = (0.10, 0.50)


# ---------------------------------------------------------------------------
# When the fork's nodes give it up
# ---------------------------------------------------------------------------
def dies_today(m, f, _tpb=600):
    """Today's rule, keyed on the fork's own block count."""
    if f <= 2:
        return 2 * m > 2 * f + 1
    if f == 3:
        return m > f + 1
    return m > 2 * f


def dies_chip(m, f, tpb=60):
    """The CHIP's rule, keyed on the fork's own span in ticks."""
    if f * tpb < race.LOCK_IN_TICKS:
        return 8 * m > 9 * f
    return m > 2 * f


def dies_none(m, f, _tpb=60):
    """No parking: the fork is dropped as soon as it is behind."""
    return m > f


DIES = {TODAY.key: dies_today, CHIP.key: dies_chip}


def _alive_limit(dies, tpb, top):
    """limit[f] = the deepest main chain a fork of f blocks survives, for
    f = 0..top (-1 where it survives none): one less than the first depth at
    which dies() holds. A dead fork stays dead, so only the first death
    counts, whatever dies() says beyond it.

    `top` follows the hashpower share, so the table is built to the next
    power of two and shared by every share that fits in it."""
    size = 1 << max(int(top), 1).bit_length()
    return _alive_limit_table(dies, tpb, size)[:top + 1]


@lru_cache(maxsize=None)
def _alive_limit_table(dies, tpb, top):
    """_alive_limit for f = 0..top, searched once.

    While the fork is short the tiers of a rule may move the limit either
    way, so it is searched from zero. Past four times the lock-in every rule
    is its plain ratio, and the search continues from the previous limit."""
    limit = np.empty(top + 1, dtype=np.int64)
    m = -1
    for f in range(top + 1):
        if f * tpb <= 4 * race.LOCK_IN_TICKS:
            m = -1
        else:
            while m >= 0 and dies(m, f, tpb):
                m -= 1
        while not dies(m + 1, f, tpb):
            m += 1
        limit[f] = m
    limit.setflags(write=False)
    return limit


# ---------------------------------------------------------------------------
# The recursion
# ---------------------------------------------------------------------------
def success(q, rule, dies=None, hash_mode="external", with_aging=True,
            from_tip=False):
    """Probability that the fork's nodes finalize it, from the moment the
    attacker has the first block of a fork.

    rule      race.TODAY, race.CHIP or any race.Rule (interval and depth)
    dies      dies(m, f, tpb); default: the parking rule of `rule`
    from_tip  count from the tip instead: the attempt is then lost outright,
              at no cost, whenever the network finds the next block first,
              which multiplies the result by q
    """
    q = float(q)
    if q <= 0.0:
        return 0.0
    if q >= 1.0:
        return 1.0
    p = 1.0 - q
    dies = dies or DIES[rule.key]
    fin, tpb = rule.fin, rule.tpb
    intervals = aging.AGING_SECONDS / tpb

    surv = (aging.survival(q, intervals, hash_mode) if with_aging
            else np.zeros(1))
    n_open = len(surv) - 1              # the gate is closed after this many
    limit = _alive_limit(dies, tpb, n_open + fin + 3)

    # ---- gate passed: only the depth is missing. late[f][m], f <= fin ----
    width = int(limit[fin]) + 2
    late = np.zeros((fin + 2, width))
    for f in range(fin, 0, -1):
        top = int(limit[f])
        row, above = late[f], late[f + 1]
        for m in range(top, -1, -1):
            grow = 1.0 if f >= fin else above[m]    # his block: f + 1 on the fork
            row[m] = q * grow + p * (row[m + 1] if m + 1 <= top else 0.0)

    def passed(m, f):
        """Value with the gate passed, for arrays of states (m, f)."""
        m = np.asarray(m)
        f = np.asarray(f)
        lim = limit[np.minimum(f, len(limit) - 1)]
        alive = m <= lim
        # Deep enough already: the next fork block finalizes it, unless the
        # main chain kills the fork first with lim - m + 1 blocks in a row.
        deep = 1.0 - p ** np.maximum(lim - m + 1, 0)
        shallow = late[np.minimum(f, fin + 1), np.minimum(m, width - 1)]
        return np.where(alive, np.where(f > fin, deep, shallow), 0.0)

    start = float(passed(np.array([0]), np.array([1]))[0])
    head = q if from_tip else 1.0
    if not with_aging:
        return head * start

    # ---- gate open: layers by the count i of blocks since the fork's first.
    # State (i, m): the fork has f = i - m + 1 blocks.
    H = aging._horizon(fin, intervals)      # main-chain depth while it is open
    marr = np.arange(H + 1)
    nxt = np.zeros(H + 2)                   # layer i + 1, one spare cell
    for i in range(n_open, -1, -1):
        w = min(H, i) + 1                   # m <= i
        m = marr[:w]
        f = i - m + 1
        c = float(surv[i + 1] / surv[i]) if i < n_open and surv[i] > 0 else 0.0
        lim = limit[f]
        alive = m <= lim
        # his block next: the fork has f + 1
        after_gate = np.where(f >= fin, 1.0, passed(m, f + 1))
        his = c * nxt[:w] + (1.0 - c) * after_gate
        # an honest block next: the fork must survive depth m + 1
        survives = m + 1 <= lim
        ours = np.where(survives,
                        c * nxt[1:w + 1] + (1.0 - c) * passed(m + 1, f), 0.0)
        cur = np.zeros(H + 2)
        cur[:w] = np.where(alive, q * his + p * ours, 0.0)
        nxt = cur
    s0 = float(surv[0])
    return head * (s0 * float(nxt[0]) + (1.0 - s0) * start)


def hashpower_for(level, fn, lo=0.01, hi=0.99):
    """Smallest hashpower share at which fn reaches `level` (fn rising)."""
    if fn(hi) < level:
        return None
    for _ in range(40):
        mid = 0.5 * (lo + hi)
        if fn(mid) < level:
            lo = mid
        else:
            hi = mid
    return hi


# ---------------------------------------------------------------------------
# Self-tests
# ---------------------------------------------------------------------------
def simulate(q, rule, dies, hash_mode, with_aging, trials, rnd):
    """Monte Carlo in continuous time, straight from the rule."""
    lam_h = 1.0 if hash_mode == "external" else 1.0 - q
    lam_a = q / (1.0 - q) if hash_mode == "external" else q
    T = aging.AGING_SECONDS / rule.tpb
    wins = 0
    for _ in range(trials):
        m = f = 0
        t = None                            # since the fork's first block
        while True:
            dt = rnd.expovariate(lam_h + lam_a)
            if t is not None:
                t += dt
            if rnd.random() < lam_a / (lam_h + lam_a):
                f += 1
                if t is None:
                    t = 0.0
                elif f - 1 >= rule.fin and (t >= T or not with_aging):
                    wins += 1
                    break
            else:
                m += 1
                if dies(m, f, rule.tpb):
                    break
    return wins / trials


def _reference(q, rule, dies):
    """The depth gate alone, by a plain recursion over (m, f)."""
    p = 1.0 - q
    fin, tpb = rule.fin, rule.tpb

    @lru_cache(maxsize=None)
    def win(m, f):
        # the fork is alive at (m, f)
        his = 1.0 if f + 1 - 1 >= fin else win(m, f + 1)
        ours = 0.0 if dies(m + 1, f, tpb) else win(m + 1, f)
        return q * his + p * ours
    return win(0, 0) if not dies(0, 0, tpb) else 0.0


def verify(quiet=False):
    import random
    import sys
    sys.setrecursionlimit(20000)
    n = 0

    def check(ok, msg):
        nonlocal n
        n += 1
        if not ok:
            raise AssertionError(msg)

    rules = ((TODAY, dies_today), (CHIP, dies_chip), (TODAY, dies_none),
             (CHIP, dies_none))
    for rule, dies in rules:
        # _alive_limit against a search from zero for every fork length.
        top = 12 * rule.fin
        got = _alive_limit(dies, rule.tpb, top)
        for f in range(top + 1):
            m = 0
            while not dies(m, f, rule.tpb):
                m += 1
            check(got[f] == m - 1, f"alive limit {rule.key} f={f}")
        for q in (0.2, 0.4, 0.5, 0.6, 0.75):
            got = success(q, rule, dies, with_aging=False, from_tip=True)
            want = _reference(q, rule, dies)
            check(abs(got - want) < 1e-10,
                  f"depth gate alone {rule.key} {dies.__name__} q={q}: "
                  f"{got} vs {want}")
            # The aging gate can only make the attacker wait.
            for mode in aging.HASH_MODES:
                check(success(q, rule, dies, mode, from_tip=True) <= got + 1e-12,
                      f"aging gate lowers success {rule.key} q={q} {mode}")
    # Without parking and with far finalization the attacker must simply
    # never be behind... at q > 1/2 a lead that never returns to a deficit.
    rnd = random.Random(20270515)
    for rule, dies, q, mode, with_aging, trials in (
            (TODAY, dies_today, 0.40, "external", True, 40000),
            (TODAY, dies_today, 0.55, "external", True, 40000),
            (TODAY, dies_today, 0.67, "internal", True, 40000),
            (TODAY, dies_none, 0.60, "external", True, 40000),
            (TODAY, dies_today, 0.50, "external", False, 40000),
            (CHIP, dies_chip, 0.50, "external", True, 6000),
            (CHIP, dies_chip, 0.60, "external", True, 6000),
            (CHIP, dies_chip, 0.67, "internal", True, 6000),
            (CHIP, dies_none, 0.60, "external", True, 6000)):
        want = success(q, rule, dies, mode, with_aging, from_tip=True)
        check(abs(want - q * success(q, rule, dies, mode, with_aging)) < 1e-15,
              f"from the tip is q times from the first block, q={q}")
        got = simulate(q, rule, dies, mode, with_aging, trials, rnd)
        sigma = math.sqrt(max(want * (1 - want), 1e-12) / trials)
        check(abs(got - want) < 4.5 * sigma + 1e-9,
              f"Monte Carlo {rule.key} {dies.__name__} q={q} {mode} "
              f"aging={with_aging}: {got:.4f} vs {want:.4f}")
    if not quiet:
        print(f"fork matching: {n} checks passed (depth-gate recursion, "
              f"Monte Carlo in continuous time)")
    return n


# ---------------------------------------------------------------------------
# Report
# ---------------------------------------------------------------------------
def report(hash_mode, with_aging):
    cols = (("10-minute blocks, no parking", TODAY, dies_none),
            ("Today's rule", TODAY, dies_today),
            ("1-minute blocks, no parking", CHIP, dies_none),
            ("CHIP's rule", CHIP, dies_chip))
    fns = [lambda q, r=r, d=d: success(q, r, d, hash_mode, with_aging)
           for _, r, d in cols]
    mode = ("the aging gate on the real clock, attacker's hashpower "
            + ("from outside" if hash_mode == "external"
               else "taken from the honest chain")) if with_aging \
        else "final at depth alone"
    print(f"Model: {mode}.\n")
    rows = []
    for q in HEADLINE_Q:
        rows.append([f"Success at {q:.0%} hashpower"]
                    + [f"{fn(q):.4f}" for fn in fns])
    for level in LEVELS:
        cells = []
        for fn in fns:
            x = hashpower_for(level, fn)
            cells.append("never" if x is None else f"{x:.2%}")
        rows.append([f"Hashpower for {level:.0%} success"] + cells)
    race.md_table([""] + [name for name, _, _ in cols], rows)
    print("**Table:** Fork-matching success probability, today's rule "
          "against the CHIP's rule, each next to the same chain without "
          "parking.\n")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--verify", action="store_true", help="self-tests only")
    ap.add_argument("--hash", choices=aging.HASH_MODES, default="external",
                    help="where the attacker's hashpower comes from")
    ap.add_argument("--no-aging", action="store_true",
                    help="final at depth alone")
    ap.add_argument("--q", type=float, help="attacker's hashpower share")
    args = ap.parse_args()
    if args.verify:
        verify()
        return
    if args.q is not None:
        for rule, dies in ((TODAY, dies_today), (CHIP, dies_chip)):
            print(f"{rule.name}: "
                  f"{success(args.q, rule, dies, args.hash, not args.no_aging):.6f}"
                  f" (no parking "
                  f"{success(args.q, rule, dies_none, args.hash, not args.no_aging):.6f})")
        return
    report(args.hash, not args.no_aging)


if __name__ == "__main__":
    main()
