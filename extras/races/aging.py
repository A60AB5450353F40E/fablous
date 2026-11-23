#!/usr/bin/env python3
"""The race of race.py with finalization's aging gate on the real clock.

race.py ends the race when the block of interest has `fin` blocks on top. The
rule has a second gate: the block must also have been received two hours ago,
and both gates are checked only when a block connects. So the block is final
at the first honest block that arrives two hours or more after it was
received and leaves it `fin` or more blocks deep. At normal cadence that is
about 12 blocks on top today and about 120 on 1-minute blocks, with a spread:
the race is longer than `fin` blocks, by a random amount.

How the clock enters the recursion. Honest and attacker blocks are two
independent Poisson processes, so the order of the blocks is still a sequence
of independent draws (attacker with probability q), and the number J of blocks
of either kind found in the two hours is independent of that order. The state
therefore gains the count of blocks since the clock started and one bit, gate
passed or not, and nothing else: after i blocks the gate is still closed with
probability surv[i] = P(J >= i), and it closes before the next block with
probability 1 - surv[i + 1] / surv[i]. This is exact for memoryless miners.

Whose hashpower. The rates decide how many blocks fit into two hours:

  external   the attacker brings hashpower from outside. The honest chain
             keeps its cadence, one block per interval, and the attacker adds
             q / (1 - q) per interval. (Default.)
  internal   the attacker's share is taken away from the honest chain, which
             slows to 1 - q blocks per interval; together they still find one
             block per interval.

Difficulty is held constant in both.

Stopping. With a prize at stake the attacker continues or stops at every
block, and also at the moment the two hours pass: he knows when the block was
received, and if he is ahead then he can publish before the next honest block
makes it final.

The clock starts when the block of interest is received. In a double spend
that is the block with the payment, the first honest block of the race; the k
blocks the attacker found before it are a geometric head start, carried as an
extra axis. A sniper starts when the target gets its n-th confirmation, so the
n - 1 blocks before that have already used up part of the two hours.

Needs numpy.

    ./aging.py        # run the self-tests
"""
import math
from functools import lru_cache

import numpy as np

import race

AGING_SECONDS = 7200
TAIL = 1e-10                # probability mass ignored when truncating
SIGMAS = 6.5                # how far into a Poisson tail the grids reach
HASH_MODES = ("external", "internal")


def poisson_sf(lam, n):
    """sf[i] = P(Poisson(lam) >= i) for i = 0..n."""
    lam = float(lam)
    if lam <= 0.0:
        out = np.zeros(n + 1)
        out[0] = 1.0
        return out
    # Sum far enough out that the upper tail is complete.
    top = max(n, int(lam + 10.0 * math.sqrt(lam) + 30))
    i = np.arange(top + 1)
    logpmf = i * math.log(lam) - lam - np.array([math.lgamma(x + 1.0) for x in i])
    pmf = np.exp(logpmf)
    below = np.concatenate(([0.0], np.cumsum(pmf)[:-1]))     # P(X < i)
    above = pmf[::-1].cumsum()[::-1]                          # P(X >= i)
    # Use the complement where it is the accurate one.
    return np.where(below < 0.5, 1.0 - below, above)[:n + 1]


def poisson_cdf(lam, k):
    """P(Poisson(lam) <= k)."""
    if k < 0:
        return 0.0
    return float(1.0 - poisson_sf(lam, k + 1)[k + 1])


def events_rate(q, hash_mode):
    """Blocks of either kind per block interval during the race."""
    if hash_mode == "external":
        return 1.0 / (1.0 - q)
    if hash_mode == "internal":
        return 1.0
    raise ValueError(f"unknown hash mode: {hash_mode}")


def survival(q, intervals, hash_mode, before=0, n_events=None):
    """surv[i] = P(the gate is still closed after i blocks of the race).

    intervals  the aging time in block intervals (12 today, 120 on 1-minute
               blocks)
    before     honest blocks found, at one per interval, between the receipt
               of the block of interest and the start of the race (n - 1 for a
               sniper who starts at n confirmations)
    """
    rate = events_rate(q, hash_mode)
    if n_events is None:
        mean = rate * intervals
        n_events = int(mean + SIGMAS * math.sqrt(mean) + 12)
    if before == 0:
        return poisson_sf(rate * intervals, n_events)
    if rate == 1.0:
        # before + i blocks of one rate-1 process within the aging time
        return poisson_sf(intervals, before + n_events)[before:]
    # The time before the start is `before` waits at rate 1. A wait at rate 1
    # is a geometric number of waits at the faster rate (thinning, success
    # probability 1 / rate), so the whole clock runs in waits at one rate:
    # `before` successes take j >= before of them, negative binomial.
    s = 1.0 / rate
    top = n_events + int(before * rate + 10.0 * math.sqrt(before) * rate + 40)
    sf = poisson_sf(rate * intervals, top)
    j = np.arange(before, top - n_events + 1)
    lognb = (np.array([math.lgamma(x) - math.lgamma(x - before + 1) for x in j])
             - math.lgamma(before) + before * math.log(s)
             + (j - before) * math.log1p(-s))
    nb = np.exp(lognb)
    out = np.zeros(n_events + 1)
    for jj, wj in zip(j, nb):
        out += wj * sf[jj:jj + n_events + 1]
    return out


def _horizon(fin, intervals):
    """Honest depth beyond which the gate is closed with negligible
    probability whatever the attacker does."""
    return max(fin + 2, int(1 + intervals + SIGMAS * math.sqrt(intervals) + 4))


def solve(q, need_fn, fin, intervals, release, m0, ks, surv, X=None,
          final_if_passed=False):
    """Value at the start of the clock for every release depth and head start.

    need_fn   need_fn(m): attacker blocks that reorganize m honest ones
    fin       blocks on top for the depth gate
    release   1-D array of release depths (0: he may win at any depth)
    m0        honest depth when the clock starts (the block of interest is the
              first honest block, so m0 >= 1)
    ks        1-D array, attacker blocks when the clock starts
    surv      survival() of the gate, None for no aging gate (final at depth)
    final_if_passed  the block is already final if the gate has passed when
              the clock index starts (a sniper who starts at a depth of `fin`
              or more blocks on top)
    X         None: probability that an attacker who never gives up wins.
              Otherwise an array of prizes, one per release depth: returns
              (value, probability of winning under the best strategy).

    Returns arrays of shape (len(release), len(ks)).
    """
    p = 1.0 - q
    release = np.asarray(release, dtype=np.int64)
    ks = np.asarray(ks, dtype=np.int64)
    M = _horizon(fin, intervals) if surv is not None else fin + 1
    M = max(M, m0 + 1, int(release.max()) + 1)
    need = np.array([need_fn(m) for m in range(M + 2)], dtype=np.int64)
    cap = int(need[M])
    marr = np.arange(m0, M + 1)                     # honest depths in play
    Mn = len(marr)
    R, K = len(release), len(ks)
    value_mode = X is not None
    Xr = (np.asarray(X, dtype=float).reshape(R, 1, 1) if value_mode
          else np.ones((R, 1, 1)))
    if surv is None:
        surv = np.zeros(1)                          # gate passed from the start
    n_surv = len(surv)

    def cont_ratio(i):
        """P(the next block arrives before the gate closes | open after i)."""
        if i + 1 >= n_surv or surv[i] <= 0.0:
            return 0.0
        return float(surv[i + 1] / surv[i])

    can_win = marr[None, None, :] >= release[:, None, None]      # (R, 1, Mn)
    deep = (marr >= fin)[None, None, :]         # next honest block finalizes
    I_full = (M - m0) + cap                     # beyond it every f >= cap
    I_big = max(I_full + 1, n_surv)

    # ---- far region: f >= cap in every state, values do not depend on k ----
    def far_step(v0n, v1n, pw0n, pw1n, i):
        c = cont_ratio(i)
        shift = lambda a: np.concatenate((a[..., 1:], np.zeros(a.shape[:-1] + (1,))), axis=-1)
        lose = -float(cap) if value_mode else 0.0
        h1 = np.where(deep, lose, shift(v1n))
        c1 = q * v1n + p * h1
        if value_mode:
            ph1 = np.where(deep, 0.0, shift(pw1n))
            pc1 = q * pw1n + p * ph1
            # He sees the two hours pass and may publish at that moment.
            at_gate = np.maximum(c1, 0.0)
            p_gate = np.where(c1 > 0.0, pc1, 0.0)
            c0 = c * (q * v0n + p * shift(v0n)) + (1.0 - c) * at_gate
            pc0 = c * (q * pw0n + p * shift(pw0n)) + (1.0 - c) * p_gate
            go1, go0 = c1 > 0.0, c0 > 0.0
            v1 = np.where(can_win, Xr, np.where(go1, c1, 0.0))
            v0 = np.where(can_win, Xr, np.where(go0, c0, 0.0))
            pw1 = np.where(can_win, 1.0, np.where(go1, pc1, 0.0))
            pw0 = np.where(can_win, 1.0, np.where(go0, pc0, 0.0))
            return v0, v1, pw0, pw1
        c0 = c * (q * v0n + p * shift(v0n)) + (1.0 - c) * c1
        v1 = np.where(can_win, 1.0, c1)
        v0 = np.where(can_win, 1.0, c0)
        return v0, v1, None, None

    shape_far = (R, 1, Mn)
    v0 = np.zeros(shape_far)
    v1 = np.zeros(shape_far)
    pw0 = np.zeros(shape_far) if value_mode else None
    pw1 = np.zeros(shape_far) if value_mode else None
    # With the gate passed the far values do not depend on i, and an attacker
    # block changes nothing, so v1[m] is the value after the next honest
    # block: solve it backwards over m.
    lose_far = -float(cap) if value_mode else 0.0
    for j in range(Mn - 1, -1, -1):
        m = int(marr[j])
        nxt_v = lose_far if m >= fin else (v1[..., j + 1] if j + 1 < Mn else 0.0)
        nxt_p = 0.0 if m >= fin else (pw1[..., j + 1] if value_mode and j + 1 < Mn else 0.0)
        won = can_win[..., j]
        if value_mode:
            go = np.asarray(nxt_v) > 0.0
            v1[..., j] = np.where(won, Xr[..., 0], np.where(go, nxt_v, 0.0))
            pw1[..., j] = np.where(won, 1.0, np.where(go, nxt_p, 0.0))
        else:
            v1[..., j] = np.where(won, 1.0, nxt_v)
    v0, pw0 = v1.copy(), (pw1.copy() if value_mode else None)
    for i in range(I_big, I_full, -1):
        v0, _, pw0, _ = far_step(v0, v1, pw0, pw1, i)

    # ---- full region ----
    V0 = np.broadcast_to(v0, (R, K, Mn)).copy()
    V1 = np.broadcast_to(v1, (R, K, Mn)).copy()
    if value_mode:
        P0 = np.broadcast_to(pw0, (R, K, Mn)).copy()
        P1 = np.broadcast_to(pw1, (R, K, Mn)).copy()
    zeros = np.zeros((R, K, 1))
    needm = need[marr][None, None, :]
    def nxt(a, w):
        """The same array one honest block deeper, on the first w depths."""
        if w < Mn:
            return a[..., 1:w + 1]
        return np.concatenate((a[..., 1:], zeros), axis=-1)

    for i in range(I_full, -1, -1):
        # After i blocks the honest chain is at most i deeper than at the
        # start, so only the first w depths can be occupied.
        w = min(Mn, i + 1)
        f = ks[None, :, None] + i - (marr[None, None, :w] - m0)  # (1, K, w)
        fx = f.astype(float)
        nd, dp, cw = needm[..., :w], deep[..., :w], can_win[..., :w]
        win = cw & (f >= nd)
        c = cont_ratio(i)
        a1, a0 = V1[..., :w], V0[..., :w]
        h1 = np.where(dp, -fx if value_mode else 0.0, nxt(V1, w))
        c1 = q * a1 + p * h1
        if value_mode:
            b1, b0 = P1[..., :w], P0[..., :w]
            pc1 = q * b1 + p * np.where(dp, 0.0, nxt(P1, w))
            stop = np.where(f >= nd, 0.0, -fx)
            # He sees the two hours pass and may stop at that moment too.
            at_gate = np.maximum(c1, stop)
            p_gate = np.where(c1 > stop, pc1, 0.0)
            c0 = c * (q * a0 + p * nxt(V0, w)) + (1.0 - c) * at_gate
            pc0 = c * (q * b0 + p * nxt(P0, w)) + (1.0 - c) * p_gate
            go1, go0 = c1 > stop, c0 > stop
            V1[..., :w] = np.where(win, Xr, np.where(go1, c1, stop))
            V0[..., :w] = np.where(win, Xr, np.where(go0, c0, stop))
            P1[..., :w] = np.where(win, 1.0, np.where(go1, pc1, 0.0))
            P0[..., :w] = np.where(win, 1.0, np.where(go0, pc0, 0.0))
        else:
            c0 = c * (q * a0 + p * nxt(V0, w)) + (1.0 - c) * c1
            V1[..., :w] = np.where(win, 1.0, c1)
            V0[..., :w] = np.where(win, 1.0, c0)
    s0 = float(surv[0])
    late = 0.0 if final_if_passed else 1.0 - s0
    val = s0 * V0[..., 0] + late * V1[..., 0]
    if value_mode:
        return val, s0 * P0[..., 0] + late * P1[..., 0]
    return val


class Game:
    """One rule, one hashpower share, one treatment of the aging gate."""

    def __init__(self, rule, q, hash_mode="external", aging=True,
                 need_fn=None, fin=None):
        self.rule = rule
        self.q = float(q)
        self.hash_mode = hash_mode
        self.aging = aging
        self.need_fn = need_fn or rule.need
        self.fin = rule.fin if fin is None else fin
        self.intervals = AGING_SECONDS / rule.tpb

    def _surv(self, before=0):
        if not self.aging:
            return None
        return survival(self.q, self.intervals, self.hash_mode, before)

    def _solve(self, release, m0, ks, surv, X=None):
        late = surv is not None and m0 - 1 >= self.fin
        return solve(self.q, self.need_fn, self.fin, self.intervals, release,
                     m0, ks, surv, X, final_if_passed=late)

    # -- sniping: start at n confirmations, f = 0 --
    def snipe(self, n):
        if self.q >= 1.0:
            return 1.0
        return float(self._solve([0], n, [0], self._surv(n - 1))[0, 0])

    def snipe_value(self, n, X):
        v, pw = self._solve([0], n, [0], self._surv(n - 1), X=[X])
        return float(v[0, 0]), float(pw[0, 0])

    # -- double spend: start with the payment, release at z --
    def _head_starts(self, zmax):
        q = self.q
        M = max(_horizon(self.fin, self.intervals), zmax + 1)
        cap = self.need_fn(M)
        K = cap if q >= 1.0 else min(cap, int(math.log(TAIL) / math.log(q)) + 1)
        ks = np.arange(K + 1)
        w = (1.0 - q) * q ** ks.astype(float)
        w[K] = q ** K                                   # the tail, lumped
        return ks, w

    def double_spend(self, zs):
        """Success probability for each release depth in zs (never gives up)."""
        zs = list(zs)
        if self.q >= 1.0:
            return [0.0] * len(zs)      # the payment never confirms
        ks, w = self._head_starts(max(zs))
        v = self._solve(zs, 1, ks, self._surv(0))
        return list(v @ w)

    def double_spend_value(self, zs, X):
        """(value, probability of winning) under the best stopping strategy,
        for each release depth in zs and its prize in X."""
        zs = list(zs)
        ks, _ = self._head_starts(max(zs))
        v, pw = self._solve(zs, 1, ks, self._surv(0), X=X)
        q, p = self.q, 1.0 - self.q
        # Before the payment confirms (m = 0): with f >= 1 blocks he may
        # publish them and keep the rewards, so stopping is worth 0.
        u = np.maximum(v[:, -1], 0.0)
        up = np.where(v[:, -1] > 0.0, pw[:, -1], 0.0)
        for k in range(len(ks) - 2, -1, -1):
            go = q * u + p * v[:, k]
            gp = q * up + p * pw[:, k]
            up = np.where(go > 0.0, gp, 0.0)
            u = np.maximum(go, 0.0)
        return u, up

    # -- break-even by Newton's method on the convex, piecewise linear value --
    def _break_even(self, value_fn, n_rows, ceiling=1e7):
        X = np.full(n_rows, ceiling)
        done = np.zeros(n_rows, dtype=bool)
        out = np.full(n_rows, math.inf)
        for _ in range(200):
            v, pw = value_fn(X)
            v, pw = np.asarray(v, float), np.asarray(pw, float)
            hit = ~done & ((v <= 1e-12 * np.maximum(X, 1.0)) | (pw <= 0.0))
            # First pass: no gain even at the ceiling means "never".
            out = np.where(hit & (X < ceiling), np.maximum(X, 0.0), out)
            done |= hit
            if done.all():
                break
            X = np.where(done, X, X - v / np.where(pw > 0, pw, 1.0))
        return out

    def snipe_break_even(self, n):
        f = lambda X: tuple(np.array([a]) for a in self.snipe_value(n, X[0]))
        return float(self._break_even(f, 1)[0])

    def double_spend_break_even(self, zs, ceiling=1e7):
        """Break-even prize for each release depth in zs; math.inf where no
        prize up to `ceiling` block rewards pays."""
        zs = list(zs)
        return list(self._break_even(
            lambda X: self.double_spend_value(zs, X), len(zs), ceiling))


def finalized_by(rule, confirmations, rate=1.0):
    """Probability that a block is final when it has this many confirmations,
    on a chain that finds `rate` blocks per interval."""
    on_top = confirmations - 1
    if on_top < rule.fin:
        return 0.0
    # Final iff the block that brings it to this depth arrives after the
    # aging time: fewer than `on_top` blocks in the aging time.
    return poisson_cdf(rate * AGING_SECONDS / rule.tpb, on_top - 1)


# ---------------------------------------------------------------------------
# Self-tests
# ---------------------------------------------------------------------------
def simulate(rule, q, hash_mode, release, n, trials, rnd):
    """Monte Carlo in continuous time. n = 0: double spend released at
    `release`; n >= 1: sniping from n confirmations."""
    lam_h = 1.0 if hash_mode == "external" else 1.0 - q
    lam_a = q / (1.0 - q) if hash_mode == "external" else q
    T = AGING_SECONDS / rule.tpb
    wins = 0
    for _ in range(trials):
        if n:
            m, f = n, 0
            t = sum(rnd.expovariate(1.0) for _ in range(n - 1))   # since receipt
        else:
            m, f, t = 0, 0, None
        while True:
            if m >= max(release, 1) and f >= rule.need(m):
                wins += 1
                break
            dt = rnd.expovariate(lam_h + lam_a)
            if t is not None:
                t += dt
            if rnd.random() < lam_a / (lam_h + lam_a):
                f += 1
                continue
            m += 1
            if t is None:
                t = 0.0                     # the payment's block is received
            elif m - 1 >= rule.fin and t >= T:
                break                       # final
    return wins / trials


def verify(quiet=False):
    import random
    n = 0

    def check(ok, msg):
        nonlocal n
        n += 1
        if not ok:
            raise AssertionError(msg)

    # Without the gate the recursion is race.py's.
    for rule in (race.TODAY, race.CHIP):
        need = rule.table()
        for q in (0.1, 0.33, 0.5, 0.67, 0.9):
            g = Game(rule, q, aging=False)
            zs = [z for z in (1, 2, 3, 4, 10, 39, 40, 100) if z <= rule.fin]
            for z, got in zip(zs, g.double_spend(zs)):
                want = race.win_probability(q, need, z)
                check(abs(got - want) < 1e-9, f"no gate, double spend {rule.key} q={q} z={z}: {got} vs {want}")
            for z, got in zip(zs, g.double_spend_break_even(zs)):
                want = race.break_even(q, need, z)
                check((got == want == math.inf) or abs(got - want) <= 1e-5 * want + 1e-6,
                      f"no gate, double-spend break-even {rule.key} q={q} z={z}: {got} vs {want}")
            for s in zs:
                got = g.snipe(s)
                want = race.win_probability(q, need, 0, (s, 0))
                check(abs(got - want) < 1e-9, f"no gate, sniping {rule.key} q={q} n={s}")
                got = g.snipe_break_even(s)
                want = race.break_even(q, need, 0, (s, 0))
                check((got == want == math.inf) or abs(got - want) <= 1e-5 * want + 1e-6,
                      f"no gate, sniping break-even {rule.key} q={q} n={s}: {got} vs {want}")

    # The gate only ever gives the attacker more time, less so when his
    # hashpower comes out of the honest chain... (not a theorem for internal
    # against external; checked for the gate against no gate)
    for rule in (race.TODAY, race.CHIP):
        for q in (0.25, 0.5, 0.67):
            for mode in HASH_MODES:
                a = Game(rule, q, mode).double_spend([1, rule.fin])
                b = Game(rule, q, aging=False).double_spend([1, rule.fin])
                check(all(x >= y - 1e-12 for x, y in zip(a, b)),
                      f"gate lowers success {rule.key} q={q} {mode}")

    # Finalization on an honest chain, the figures of the exchange guidance.
    check(abs(finalized_by(race.CHIP, 121) - 0.4879) < 2e-4, "121 confirmations")
    check(abs(finalized_by(race.CHIP, 101) - 0.0279) < 2e-4, "101 confirmations")
    check(abs(finalized_by(race.CHIP, 131) - 0.8082) < 2e-4, "131 confirmations")
    check(abs(finalized_by(race.TODAY, 13) - 0.4616) < 2e-4, "13 confirmations")
    check(finalized_by(race.CHIP, 100) == 0.0 and finalized_by(race.TODAY, 10) == 0.0,
          "depth gate")

    # Monte Carlo in continuous time, fixed seed, 4.5 sigma.
    rnd = random.Random(20270515)
    for rule, q, mode, release, start, trials in (
            (race.TODAY, 0.33, "external", 1, 0, 40000),
            (race.TODAY, 0.50, "external", 6, 0, 40000),
            (race.TODAY, 0.60, "internal", 10, 0, 40000),
            (race.TODAY, 0.67, "external", 13, 0, 40000),
            (race.CHIP, 0.60, "external", 60, 0, 6000),
            (race.CHIP, 0.67, "external", 110, 0, 6000),
            (race.CHIP, 0.67, "internal", 100, 0, 6000),
            (race.TODAY, 0.50, "external", 0, 1, 40000),
            (race.TODAY, 0.70, "external", 0, 6, 40000),
            (race.TODAY, 0.75, "internal", 0, 8, 40000),
            (race.CHIP, 0.70, "external", 0, 40, 6000)):
        g = Game(rule, q, mode)
        want = g.snipe(start) if start else g.double_spend([release])[0]
        got = simulate(rule, q, mode, release, start, trials, rnd)
        sigma = math.sqrt(max(want * (1 - want), 1e-12) / trials)
        check(abs(got - want) < 4.5 * sigma + 1e-9,
              f"Monte Carlo {rule.key} q={q} {mode} release={release} "
              f"n={start}: {got:.4f} vs {want:.4f} (sigma {sigma:.4f})")

    # Break-even is a threshold: nothing to gain just below, a gain above.
    for rule, q, z in ((race.TODAY, 0.4, 2), (race.TODAY, 0.6, 12),
                       (race.CHIP, 0.5, 10)):
        g = Game(rule, q)
        x = g.double_spend_break_even([z])[0]
        lo = g.double_spend_value([z], [x * 0.999])[0][0]
        hi = g.double_spend_value([z], [x * 1.001])[0][0]
        check(lo <= 1e-12 and hi > 0.0, f"threshold {rule.key} q={q} z={z}: {lo} {hi}")
    if not quiet:
        print(f"aging: {n} checks passed (no-gate limit, Monte Carlo in "
              f"continuous time, break-even)")
    return n


if __name__ == "__main__":
    verify()
