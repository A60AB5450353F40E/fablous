#!/usr/bin/env python3
"""The exact block race behind the sniping and double-spend tables of security.md.

One game, two attacks. An attacker with a share q of the hashpower mines a
chain that forks off below a block the honest network has mined. The state is

    m   blocks the honest network has found since the fork
    f   blocks the attacker has found since the fork

and each next block is the attacker's with probability q, otherwise the honest
network's (two memoryless miners, constant shares, equal work per block; this
is exact for such miners, not an approximation). Honest nodes switch to the
attacker's chain when it has the work the parking rule asks for,

    f >= need(m),

and the race is over, lost, when the first honest block after the fork is
finalized: `fin` blocks on top of it, m = fin + 1.

  - Sniping (sniping.py): the first honest block holds a prize. The attacker
    starts when it has n confirmations, at (m, f) = (n, 0), and wins the moment
    he meets the requirement.
  - Double spend (double_spend.py): the first honest block holds the attacker's
    payment. He starts with it, at (0, 0), mines in secret, and can win only
    from the moment the recipient releases the goods, m >= z.

Three quantities are computed, each by exact recursion over every (m, f):

  win_probability   the attacker never gives up before finalization
  value             his expected gain, in block rewards, under the best
                    stopping strategy
  break_even        the smallest prize X / C for which starting pays

Accounting for the last two, against mining honestly with the same hashpower:
a block on the attacker's chain earns its reward if the chain is adopted and
nothing if it is orphaned. Abandoning a chain of f blocks costs f rewards;
publishing a chain that meets the parking requirement costs nothing; winning
adds the prize X. At every state he continues or stops, whichever is worth
more.

This file ends the race at the depth gate. Finalization's second gate, two
hours since the block was received, is added on the real clock by aging.py,
which sniping.py and double_spend.py use by default. Not modelled in either:
changes in hashpower or difficulty during the race, propagation delay, and any
reaction of the honest miners other than following the parking rule.

Standard library only.

    ./race.py        # run the self-tests
"""
import math
import random
import sys
from functools import lru_cache

LOCK_IN_TICKS = 2400
FINALIZATION_TICKS = 6000


class Rule:
    """A parking rule on a chain with a fixed block interval."""

    def __init__(self, key, name, ticks_per_block, need, reward_bch):
        self.key = key
        self.name = name
        self.tpb = ticks_per_block
        self.fin = FINALIZATION_TICKS // ticks_per_block
        self._need = need
        self.reward_bch = reward_bch

    def need(self, m):
        """Attacker blocks that reorganize an honest chain m blocks deep."""
        return self._need(m, self.tpb)

    def table(self):
        return tuple(self.need(m) for m in range(self.fin + 1))

    def minutes(self, blocks):
        return blocks * self.tpb / 60


def need_today(m, _tpb=600):
    """Today's rule, keyed on height: half a block of extra work at depths 1
    and 2, one block at depth 3, double work from depth 4."""
    if m <= 2:
        return m + 1
    if m == 3:
        return 5
    return 2 * m + 1


def need_chip(m, tpb=60):
    """The CHIP's rule, keyed on ticks: one eighth more work below the
    2,400-tick lock-in, double work from it on."""
    if m * tpb < LOCK_IN_TICKS:
        return m + m // 8 + 1
    return 2 * m + 1


def need_none(m, _tpb=60):
    """No parking: a one-block lead."""
    return m + 1


TODAY = Rule("today", "today's rule on 10-minute blocks", 600, need_today, 3.125)
CHIP = Rule("chip", "the CHIP's rule on 1-minute blocks", 60, need_chip, 0.3125)


def chip_at(ticks_per_block):
    """The CHIP's rule at another block interval (for the granularity note)."""
    return Rule("chip", f"the CHIP's rule on {ticks_per_block}-tick blocks",
                ticks_per_block, need_chip, 3.125 * ticks_per_block / 600)


def no_parking(rule):
    return Rule("none", "no parking", rule.tpb, need_none, rule.reward_bch)


# ---------------------------------------------------------------------------
# The recursion
# ---------------------------------------------------------------------------
def _check(need, release, start):
    fin = len(need) - 1
    m0, f0 = start
    if not 0 <= m0 <= fin + 1:
        raise ValueError(f"start depth {m0} outside 0..{fin + 1}")
    if f0 < 0 or release < 0:
        raise ValueError("negative start or release")
    return fin, m0, f0


@lru_cache(maxsize=None)
def win_probability(q, need, release=0, start=(0, 0)):
    """Probability that an attacker who never gives up wins before
    finalization.

    need     tuple, need[m] for m = 0..fin
    release  he can win only at m >= release (0: at any depth)
    start    (m, f) at which he begins
    """
    fin, m0, f0 = _check(need, release, start)
    if release > fin or m0 > fin:
        return 0.0                  # final before he can win
    if q >= 1.0:
        return 1.0 if m0 >= release else 0.0   # no honest block ever comes
    p = 1.0 - q
    cap = max(max(need), f0)        # with cap blocks he meets every need[m]
    nxt = [0.0] * (cap + 1)                     # m = fin + 1: finalized
    for m in range(fin, m0 - 1, -1):
        cur = [0.0] * (cap + 1)
        cur[cap] = 1.0              # m reaches `release` for sure, cap >= need
        win_from = need[m] if m >= release else cap
        for f in range(cap - 1, -1, -1):
            cur[f] = 1.0 if f >= win_from else q * cur[f + 1] + p * nxt[f]
        nxt = cur
    return nxt[f0]


def _value_tables(q, need, release, X, m0):
    """V[f] at depth m0 and the stop/continue policy for every state."""
    fin = len(need) - 1
    p = 1.0 - q
    cap = max(need)
    nxt = [-float(f) for f in range(cap + 1)]   # finalized: f blocks orphaned
    policy = {}
    for m in range(fin, m0 - 1, -1):
        cur = [0.0] * (cap + 1)
        cur[cap] = X
        for f in range(cap - 1, -1, -1):
            if f >= need[m]:
                if m >= release:
                    cur[f] = X                  # publish and take the prize
                    policy[m, f] = "win"
                    continue
                stop = 0.0                      # publish early: rewards kept
            else:
                stop = -float(f)                # abandon: f blocks orphaned
            go = q * cur[f + 1] + p * nxt[f]
            cur[f] = max(stop, go)
            policy[m, f] = "go" if go > stop else "stop"
        nxt = cur
    return nxt, policy


def value(q, need, release, X, start=(0, 0)):
    """Expected gain, in block rewards, of an attack on a prize worth X under
    the best stopping strategy, measured from `start` (blocks already mined
    there are at stake: abandoning at (m, f) is worth -f)."""
    fin, m0, f0 = _check(need, release, start)
    if m0 > fin:
        return -float(f0)
    v, _ = _value_tables(q, need, release, X, m0)
    return v[f0]


@lru_cache(maxsize=None)
def break_even(q, need, release=0, start=(0, 0), ceiling=1e7):
    """Smallest prize X / C for which continuing from `start` beats stopping
    there. From a start with f = 0 that is the prize for which the attack has
    a positive expected gain; below it no strategy pays. math.inf above
    `ceiling`."""
    fin, m0, f0 = _check(need, release, start)
    if release > fin or m0 > fin or q <= 0.0:
        return math.inf
    stop = -float(f0)

    def pays(X):
        return value(q, need, release, X, start) > stop

    hi = 1.0
    while not pays(hi):
        hi *= 2.0
        if hi > ceiling:
            return math.inf
    lo = 0.0
    for _ in range(60):
        mid = 0.5 * (lo + hi)
        if pays(mid):
            hi = mid
        else:
            lo = mid
    return hi


def win_probability_at(q, need, release, X, start=(0, 0)):
    """Probability of winning for an attacker who follows the best stopping
    strategy for a prize X (he abandons where continuing no longer pays)."""
    fin, m0, f0 = _check(need, release, start)
    if m0 > fin:
        return 0.0
    _, policy = _value_tables(q, need, release, X, m0)
    p = 1.0 - q
    cap = max(need)
    nxt = [0.0] * (cap + 1)
    for m in range(fin, m0 - 1, -1):
        cur = [0.0] * (cap + 1)
        cur[cap] = 1.0
        for f in range(cap - 1, -1, -1):
            act = policy[m, f]
            if act == "win":
                cur[f] = 1.0
            elif act == "go":
                cur[f] = q * cur[f + 1] + p * nxt[f]
        nxt = cur
    return nxt[f0]


# ---------------------------------------------------------------------------
# Closed forms and helpers
# ---------------------------------------------------------------------------
def binom_tail(n, q, a):
    """P(Bin(n, q) >= a), exact summation."""
    if a <= 0:
        return 1.0
    if a > n:
        return 0.0
    p = 1.0 - q
    return sum(math.comb(n, k) * q ** k * p ** (n - k) for k in range(a, n + 1))


def I_q(a, b, q):
    """Probability that the attacker finds a blocks before the rest of the
    network finds b: P(Bin(a + b - 1, q) >= a)."""
    return binom_tail(a + b - 1, q, a)


def unbounded_double_spend(z, q):
    """Exact double spend against z confirmations with no parking and no
    finalization (Rosenfeld's form with a strict lead)."""
    if q >= 0.5:
        return 1.0
    p = 1.0 - q
    lose = 0.0
    for k in range(z + 1):
        at = math.comb(z + k - 1, k) * p ** z * q ** k
        lose += at * (1.0 - (q / p) ** (z + 1 - k))
    return 1.0 - lose


def crossing(fa, fb, lo=0.01, hi=0.99, steps=197, eps=1e-6):
    """Hashpower shares at which fa - fb changes sign, refined by bisection.
    Stretches where the two differ by less than eps are not crossings."""
    xs = [lo + (hi - lo) * i / (steps - 1) for i in range(steps)]
    out = []
    prev = None
    for x in xs:
        d = fa(x) - fb(x)
        if abs(d) < eps:
            continue
        if prev is not None and (prev[1] > 0) != (d > 0):
            a, b = prev[0], x
            for _ in range(50):
                mid = 0.5 * (a + b)
                dm = fa(mid) - fb(mid)
                if (dm > 0) == (prev[1] > 0) and abs(dm) >= eps:
                    a = mid
                else:
                    b = mid
            out.append(0.5 * (a + b))
        prev = (x, d)
    return out


def simulate(q, need, release, start, trials, rnd):
    """Monte Carlo of the game as stated, attacker never gives up."""
    fin = len(need) - 1
    wins = 0
    for _ in range(trials):
        m, f = start
        while m <= fin:
            if m >= release and f >= need[m]:
                wins += 1
                break
            if rnd.random() < q:
                f += 1
            else:
                m += 1
    return wins / trials


# ---------------------------------------------------------------------------
# Output helpers shared by the two scripts
# ---------------------------------------------------------------------------
TABLE_Q = (0.10, 0.25, 0.33, 0.40, 0.50, 0.60, 0.67, 0.75, 0.90)
HEADLINE_Q = (0.33, 0.50, 0.67)


def q_header(qs=TABLE_Q):
    return [f"q = {qs[0]:.2f}"] + [f"{q:.2f}" for q in qs[1:]]


def md_table(header, rows, out=sys.stdout):
    print(" | ".join(header), file=out)
    print(" | ".join("--" for _ in header), file=out)
    for r in rows:
        print(" | ".join(r), file=out)
    print(file=out)


def fmt_pct(v):
    if v >= 0.99995:
        return "100%"
    if v >= 0.9995:
        return "99.9%"
    if v >= 0.995:
        return f"{100 * v:.1f}%"
    if v < 0.00005:
        return "0%"
    if v < 0.0995:
        return f"{100 * v:.2f}%" if v < 0.00995 else f"{100 * v:.1f}%"
    return f"{100 * v:.0f}%"


def fmt_ratio(v):
    if v > 10000:
        return "*"
    if v < 0.995:
        return f"{v:.2f}"
    if v < 9.95:
        return f"{v:.1f}"
    return f"{v:,.0f}"


def fmt_bch(v):
    if v == math.inf or v > 1e6:
        return "*"
    if v < 0.995:
        return f"{v:.2f}"
    if v < 99.5:
        return f"{v:.1f}"
    return f"{v:,.0f}"


# ---------------------------------------------------------------------------
# Self-tests
# ---------------------------------------------------------------------------
def verify(quiet=False):
    """Check the recursion against results obtained another way. Raises on
    the first failure; returns the number of checks."""
    n = 0

    def check(ok, msg):
        nonlocal n
        n += 1
        if not ok:
            raise AssertionError(msg)

    # The requirement tables, as stated in security.md.
    check([need_today(m) for m in (1, 2, 3, 4, 10)] == [2, 3, 5, 9, 21],
          "today's requirement")
    check([need_chip(m) for m in (1, 7, 8, 39, 40, 100)]
          == [2, 8, 10, 44, 81, 201], "the CHIP's requirement")

    for q in (0.1, 0.33, 0.5, 0.67, 0.9):
        for rule in (TODAY, CHIP, no_parking(CHIP)):
            for z in (1, 2, 3, 4, 5, 8, 10, 39, 40, 41, 100):
                # Double spend with finalization right after the release: he
                # needs need(z) blocks before the network has z + 1.
                need = tuple(rule.need(m) for m in range(z + 1))
                got = win_probability(q, need, z)
                want = I_q(rule.need(z), z + 1, q)
                check(abs(got - want) < 1e-9,
                      f"double spend, closed form q={q} z={z} {rule.key}")
            for nconf in (1, 3, rule.fin):
                # Sniping at the last depth before finalization: need(fin)
                # blocks in a row.
                need = rule.table()
                got = win_probability(q, need, 0, (rule.fin, 0))
                check(abs(got - q ** rule.need(rule.fin)) < 1e-12,
                      f"sniping at the last depth q={q} {rule.key}")
                # A sniper cannot do better from a deeper start.
                if nconf < rule.fin:
                    a = win_probability(q, need, 0, (nconf, 0))
                    b = win_probability(q, need, 0, (nconf + 1, 0))
                    check(a >= b - 1e-15, f"monotone in n q={q} {rule.key}")

    # Far finalization, no parking: the unbounded forms.
    far = tuple(m + 1 for m in range(601))
    for q in (0.1, 0.25, 0.4):
        for z in (1, 2, 6):
            check(abs(win_probability(q, far, z)
                      - unbounded_double_spend(z, q)) < 1e-9,
                  f"unbounded double spend q={q} z={z}")
        for nconf in (1, 2, 5):
            want = (q / (1 - q)) ** (nconf + 1)     # gambler's ruin
            check(abs(win_probability(q, far, 0, (nconf, 0)) - want) < 1e-9,
                  f"unbounded sniping q={q} n={nconf}")

    # Monte Carlo of the game as stated, fixed seed, 4.5 sigma.
    rnd = random.Random(20270515)
    for q, rule, release, start, trials in (
            (0.33, TODAY, 1, (0, 0), 40000),
            (0.50, TODAY, 3, (0, 0), 40000),
            (0.67, TODAY, 5, (0, 0), 40000),
            (0.50, CHIP, 10, (0, 0), 8000),
            (0.67, CHIP, 40, (0, 0), 8000),
            (0.40, TODAY, 0, (1, 0), 40000),
            (0.60, TODAY, 0, (3, 0), 40000),
            (0.50, CHIP, 0, (10, 0), 8000),
            (0.70, CHIP, 0, (40, 0), 8000)):
        need = rule.table()
        want = win_probability(q, need, release, start)
        got = simulate(q, need, release, start, trials, rnd)
        sigma = math.sqrt(max(want * (1 - want), 1e-12) / trials)
        check(abs(got - want) < 4.5 * sigma + 1e-9,
              f"Monte Carlo q={q} {rule.key} release={release} start={start}: "
              f"{got:.4f} vs {want:.4f}")

    # Break-even, two cases solved by hand.
    for q in (0.25, 0.5, 0.75):
        p = 1.0 - q
        # Double spend, z = fin = 1, no parking: X / C = p^2 / (q (1 + p)).
        check(abs(break_even(q, (1, 2), 1) - p * p / (q * (1.0 + p))) < 1e-9,
              f"double-spend break-even by hand q={q}")
        # Sniping from n = fin = 1 with a one-block lead: two blocks before
        # the network finds one. Holding one block he always continues, so
        # starting pays iff q * X > p.
        check(abs(break_even(q, (1, 2), 0, (1, 0)) - p / q) < 1e-9,
              f"sniping break-even by hand q={q}")

    # Threshold property: nothing to gain just below, a gain just above.
    for q, rule, release, start in ((0.4, TODAY, 2, (0, 0)),
                                    (0.5, CHIP, 10, (0, 0)),
                                    (0.4, TODAY, 0, (1, 0)),
                                    (0.5, CHIP, 0, (10, 0))):
        need = rule.table()
        x = break_even(q, need, release, start)
        check(value(q, need, release, x * 0.999, start) == 0.0
              and value(q, need, release, x * 1.001, start) > 0.0,
              f"threshold q={q} {rule.key} release={release} start={start}")
        # Following the best strategy never beats never giving up on odds.
        check(win_probability_at(q, need, release, x * 1.001, start)
              <= win_probability(q, need, release, start) + 1e-12,
              f"strategy odds q={q} {rule.key}")

    # Pinned figures quoted in security.md since v1.1.1.
    for got, want in (
            (win_probability(0.5, TODAY.table(), 1), 0.6322),
            (win_probability(0.5, CHIP.table(), 1), 0.8488),
            (win_probability(0.5, CHIP.table(), 10), 0.6730),
            (win_probability(0.5, TODAY.table(), 4), 0.1795),
            (win_probability(0.67, CHIP.table(), 100), 0.5597)):
        check(round(got, 4) == want, f"pinned double-spend figure {want}")

    if not quiet:
        print(f"race: {n} checks passed (closed forms, unbounded limits, "
              f"Monte Carlo, break-even)")
    return n


if __name__ == "__main__":
    verify()
