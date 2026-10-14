# Block Parking Penalty — Design Dossier

This document records how the block-parking penalty went from a tiered step
function to a single smooth curve, and how the tie-protection role was
separated out of the penalty into a tick-tallness condition. It exists because
the interesting result is not the formula — it is why the formula, and why the
alternatives are worse.

## Notation

All figures assume uniform difficulty, so the defending branch's work since
the fork is D = &rho; &middot; d, with &rho; the fork block's chainwork per
tick and d = T(def) &minus; T(F) the divergence depth in ticks. Penalties are
quoted in units of &rho;. Plots are at a 60-tick fork, the post-activation
cadence where granularity actually exposes what follows.

`T(x)` is the cumulative tick of block `x`, inclusive of its own interval.
`def` and `comp` are the defending and competing tips; `F` is their most
recent common ancestor.

## History

The parking penalty went through six distinct stages. They are recorded here
in order, because each stage was a reaction to a specific flaw in the one
before it.

**1. Amaury's original (legacy).** The count-keyed step in BCH ABC / BCHN:
half a block at depth 1 and 2, one block at depth 3, and the 2&times; lock-in
— the full defending span D — at depth 4 and beyond. At 600-tick granularity
this is sampled only at d &isin; {600, 1200, 1800, 2400}, where it reads 1.5,
1.25, 1.333, 2.0 and looks reasonable.

**2. The CHIP's first drafts kept it verbatim.** The early edits of this CHIP
proposed carrying Amaury's count-keyed shape unchanged and defended it in
security.md. It did not pass scrutiny: a count-keyed switch run at 60-tick
blocks means "depth 4" is four one-minute blocks — d = 240 — so the network's
parking lock-in collapses tenfold, and the defence had to argue for a property
the rule no longer had.

**3. Calin's wip1 branch (the literal tick-rescale).** Calin's implementation
added an `EmulateDepth` helper, computed the block depth as
`floor(tickDiff / 600)` (the purple curve in the tables and plots), and kept
the original window-halving physics against that emulated depth:

- emulated depth 1: walk nothing back, penalise half of the full span
  (the `case 1` deltaWork/2, `P = D/2`);
- emulated depth 2 or 3: walk "one full 10-minute block" back, penalise half
  of the remainder (the `case 3`/`case 2` walk-back then fallthrough);
- emulated depth 0 (`d < 600`): no penalty at all — the `case 0` branch was
  the first appearance of the zero-below-600 idea the square keeps;
- emulated depth 4+: the full 2&times;.

At uniform difficulty this is exactly the dashed purple curve in the tables
and plots: P = D/2 for emulated depth 1, (D &minus; 600&rho;)/2 for depths
2&ndash;3, 0 below 600, and D at depth 4+. The walk-back loop's remainder
tie-break (`r <= remainder`) is what makes "one 10-minute block back" exact at
60-tick granularity: it lands on n &minus; 10 and preserves the remainder, so
the depth-2/3 penalty is precisely (D &minus; 600&rho;)/2, not a coarser
approximation.

This fixed the count-keying (depth is now measured in 10-minute equivalents),
but the halving physics breaks at d = 1200: "half of D" collides with "half of
D minus 600 ticks" at the seam, so the penalty itself halves there. Non-
monotone in P, not just in E/D.

**4. The CHIP's step rule (the previous "current").** In response to the purple
curve's non-monotonicity, the CHIP replaced the ramps with flat fixed-excess
bands — 300&rho; from 600 to 1,799 ticks, 600&rho; from 1,800 to 2,399 — and
added a 30&rho; band below 600 to port Amaury's "first-seen is sticky, a
competing chain always needs +1 block to flip it" intent down to the new
one-minute block. This was a solid solution to the non-monotonicity in P. It
merely moved the problem: the step has non-monotone E/D (the sawtooth) and the
flat cushion makes shallow tips artificially sticky — the two objections that
open this dossier's analysis of the blue curve.

**5. The square.** The curve that keeps the two anchors worth keeping, drops
both of Amaury's inherited flaws, and is monotone in E/D:
P = D &middot; (d/2400)&sup2;.

**6. The late-session correction (the important one).** After the square, we
tried to restore Amaury's "+1 flips a tie" with a half-block work floor below
600, and went down a fork-vs-tip interval rabbit hole: a fork-keyed floor
demands five short blocks to clear a straddle tie, a tip-keyed floor drops the
cushion tenfold at the boundary, and neither pins the property we actually
wanted. The resolution is that "+1" is a *count/tick* property, not a *work*
property — so it should be a tick comparison, not a work band. The floor is
deleted; tie protection is stated directly as a tick-tallness condition
(`T(comp) > T(def)`), and the penalty is the square, unqualified. See [The tie
problem](#the-tie-problem) below.

## Where we started (the step rule)

The CHIP's step rule — stage 4 in the [History](#history) — was not a new
shape; it was Amaury's block-count step shape, stretched to ticks. Amaury's
shape, at uniform difficulty, is a penalty of half a block at depths 1 and 2,
one block at depth 3, and the full defending span D — the 2&times; lock-in —
from depth 4 on. Stretched by &times;600 and re-keyed to tick bands, it
reproduces Amaury's steps exactly at 600-tick granularity:

- depth 1 (d = 600) &rarr; 300&rho; (half a block)
- depth 2 (d = 1200) &rarr; 300&rho; (half a block)
- depth 3 (d = 1800) &rarr; 600&rho; (one block)
- depth 4+ (d &ge; 2400) &rarr; D (the 2&times; lock-in)

The one genuinely new element was a band below 600 ticks, carrying Amaury's
depth-1 half-block cushion down to the new sub-block depths. On the old cadence
that band is unreachable — the shallowest divergence is one block, d = 600 — so
it is invisible at 600-tick granularity and only manifests post-activation,
where depth 1 is a single 60-tick block. There it preserves the original
intent: a first-seen tip is sticky, and a competing chain always needs +1 block
to flip it (at 60 ticks the cushion is 30&rho;, half a block).

Two objections were raised against this shape, and both are visible in the
same curve:

- The required-work multiple (P+D)/D is non-monotone. It runs
  1.5 &rarr; 1.17 &rarr; 1.5 &rarr; 1.2 &rarr; 1.33 &rarr; 1.29 &rarr; 2.0
  as depth grows. A rule whose demand, expressed as a multiple of the work at
  stake, falls then jumps as the divergence deepens is hard to reason about.
- Shallow tips are artificially sticky. The flat half-block cushion means a
  tip that is ahead by even a hair cannot be displaced until the competitor
  accumulates an entire half block more. That felt wrong, not just cosmetic.

Both are Amaury's own properties, carried over faithfully by the stretch. So
the question became: is there a function that keeps Amaury's anchors while
dropping his two flaws?

## What Amaury's function actually is

Stages 2 and 3 above are the two concrete attempts to carry Amaury forward,
both already rejected before this dossier. Amaury's penalty is a step in block
counts, and the 600-grid was a property of the cadence, not of the function.
There are two ways to port a block-count switch to a tick schedule, and they
coincide with Amaury only at the 600-grid sample points {600, 1200, 1800,
2400}:

- Stretch the shape (what the step rule did): keep the values {half, half,
  one, 2&times;} and re-key the depth thresholds to ticks. Between the sample
  points this is flat bands. It is correct at the sample points, but it
  inherits Amaury's sawtooth E/D and sticky-shallow behavior unchanged.
- Keep the switch but interpret the depths as ticks (Calin's wip1, the literal
  window-halving): the penalty ramps between the sample points and, at
  d = 1200, "half of D" collides with "half of D minus 600 ticks", so the
  penalty itself halves — non-monotone in P, not just in E/D.

And the block-count switch run unmodified at a 60-tick cadence is the third,
worst case: depth 4 lands at d = 240 — four blocks — collapsing the 2&times;
lock-in tenfold.

So Amaury's function is not a good curve that the 600-grid happened to sample
favourably: it is a step in blocks, and only one tick-rescaling (the
shape-stretch) even reproduces it at the sample points, carrying its two flaws
verbatim.

## The linear attempt

The natural next move was to keep the four 600-grid sample points and connect
them with straight segments — continuous P, matching Amaury's values at every
old band edge. It fails the second test: the flat middle makes (P+D)/D dip
(1.5 &rarr; 1.25 &rarr; 2.0). Linearity and monotonicity are incompatible
here, because any flat segment makes the multiple fall.

## The square

Stepping back, the properties we actually wanted were:

1. (P+D)/D monotone (no sawtooth, no mid-ramp dip);
2. zero slope at the origin (shallow divergences barely penalised — the
   anti-stickiness requirement, but smoothly rather than by a hard cutoff);
3. pass through the two anchors that carried Amaury's intent: half a block at
   d = 1200, the full 2&times; at d = 2400.

The unique quadratic through (0, 0), (1200, 1/4), (2400, 1) — the square of
the depth ratio — satisfies all three:

P = D &middot; (d / 2400)&sup2;

(P+D)/D = 1 + (d / 2400)&sup2;

It is the only curve in this dossier that is monotone in the required-work
multiple, and the only one that is flat at the origin. It agrees with Amaury
exactly at depths 2 and 4+ on the old cadence, and deliberately relaxes depth 1
(no half-block cushion — first-seen now wins only the equal-work tie) and
tightens depth 3 (1.333 &rarr; 1.5625) as the structural price of monotonic
interpolation through the two anchors that mattered.

The square is used *unclipped*: P = D &middot; (d/2400)&sup2; runs all the way
down to d = 0, so E/D = 1 + (d/2400)&sup2; is monotone and smooth everywhere,
with no flat region and no jump. The tie protection that the earlier
"clamp to 0 below 600" was contorted into providing is handled separately, by
the tick-tallness condition — see [The tie problem](#the-tie-problem).

## The tie problem

The one property the square does not provide on its own is Amaury's "+1 flips
a tie": at equal work and equal height, P = 0 and E &gt; D reduces to a
same-work comparison, which drift settles arbitrarily. We first tried to
restore this with a half-block work floor below 600 (a flat P = W/2 band), and
went down a fork-vs-tip interval rabbit hole:

- keyed to the fork block, the floor is W/2 = 300&rho; at a 600-tick fork but
  30&rho; at a 60-tick fork, so a straddle tie (fork pre-activation, tips
  post-activation) demands five short blocks of extra work to clear;
- keyed to the defending tip, the floor drops tenfold at the activation
  boundary, silently weakening first-seen at depth 1;
- neither keying pins the property we actually wanted, because "+1" is a
  *count/tick* property, not a *work* property.

The resolution is to state the tie protection directly, as a tick comparison
rather than a work band:

> Unpark iff **`E > D + P`** AND **`T(comp) > T(def)`**

`T(F)` is identical on both branches (shared ancestry), so the tallness
condition is simply "the competing tip is taller than the defending tip":
cadence-agnostic by construction, no interval arithmetic, no straddle
special-casing. A true tie (`T(comp) = T(def)`) fails the condition, so
first-seen holds; a genuine +1 lead passes it, and then more work by a hair
flips the tip. The "2&ndash;9 deep, +1 from behind" case is a tie on ticks, so
it does not flip — the competitor needs a genuine +2.

Block count is *not* tallness once cadences differ. Fork at 990; defender
activates at 1000 (tip 1011 &rarr; 6,660 ticks); competitor activates at 1020
(tip 1010, still 600-tick &rarr; 12,000 ticks). Count says the competitor is
shorter (1010 &lt; 1011) and would wrongly block the flip; tick says ~2&times;
taller, correctly.

### Hysteresis: with vs without

"Hysteresis" here = a switching deadband: below the threshold the node holds
the parked state, so a tie doesn't flip on drift and a +1 lead does. The width
of that deadband is the penalty P plus the tick-tallness condition. P = 0 and
no tallness = no hysteresis (pure most-work, drift settles ties).

| Dimension | With hysteresis (tallness + square) | Without hysteresis (P = 0, no tallness) |
|---|---|---|
| Shallow tie (equal work) | first-seen holds | first-seen holds |
| +1 lead | flips | flips only if heavier than drift |
| +1 from behind | no flip (tie); needs +2 | flips if drift favours it (~50%) |
| Depth-1 selection policy | stays first-seen | drifts to "extend the lower-timestamp tip" |
| MTP-shading equilibrium | none | persistent low-timestamp bias, difficulty trends up |
| FTL&minus;MTP gap | never widens | grows over time &rarr; ~2-day tail exploit becomes conceivable |
| Stubborn-miner incentive | removed | present ("stick if +1 flips them") |
| Lead stickiness at 2&ndash;9 deep | 1 block (cleared by a genuine +1) | none |
| Accidental-split persistence | slightly higher (lead must be genuine) | slightly lower (anything heavier flips fast) |
| Complexity | +1 tick comparison (already computed) | none |
| Matches Amaury `case 1` / flat-DAA | yes | no |
| Cost in the rare 2&ndash;9-deep race | ~1 block of resolution time | none |

The two options are identical except in the rare 2&ndash;9-deep race
(~p<sub>orphan</sub>&sup2;), but the standing costs differ: hysteresis carries
no per-block cost, while no-hysteresis carries a continuous MTP-shading
equilibrium that no single event makes visible. We land on the left column.

The third reason the tie must not be settled by drift is that drift is
deterministic: the two same-height tips' timestamps are already in their
headers, so which tip's child will be heavier is computable before any
second block is mined. A miner can therefore determine in advance which
tied tip the network will prefer, and build on it in secret — buying, at
~0.01% difficulty cost, an option to win the tie with certainty. This is
the failure mode identified in [a 2013 bitcointalk discussion of tiebreaking
rules](https://bitcointalk.org/index.php?topic=355644.msg3814317): a deterministic tiebreak removes the
"broadcast as fast as possible" incentive, because it no longer matters who
propagates first. First-seen (and, under this CHIP, the tick-tallness
condition) keeps the winner unpredictable until the second block, which is
exactly the property that preserves the broadcast incentive.

## Branch-locality

The penalty keys on the *defending tip's schedule*, which is correct.
Pre-activation the whole span is 600-tick, so Amaury's step and the square
agree exactly at the sample points; post-activation the square runs. This is
sound because no consensus rule compares tick values across branches — every
tick-dependent rule is evaluated within a single branch. Chain selection
itself never inspects absolute ticks: competing branches are compared on
chainwork exactly as before, so a boundary reorg resolves through the same
first-seen and parking mechanics as any other reorg, with each branch's
tick-delta quantities computed under its own schedule.

Mutual-unpark flip-flop is impossible: a simultaneous mutual unpark would
require both penalties to satisfy P<sub>A</sub> + P<sub>B</sub> &le; 0, which
cannot hold once either penalty is positive, and unpark only runs on a newly
connected block. Pre-activation depth-0 (fork == tip) is safe: D = 0, so
P = 0 regardless of which schedule is in force — no "case 0" regression.

## The five curves side by side

| # | Curve | P for d &lt; 2400 | P for d &lt; 600 | Key feature |
|---|---|---|---|---|
| 1 | CHIP original (Amaury's 1-2-3-4 shape, stretched &times;600) | 300&rho;, then 600&rho; | 30&rho; flat | faithful port + new 30&rho; band; sawtooth E/D, sticky shallow |
| 2 | Amaury height-keyed (block switch, &tau; = 60) | already P = D (2&times; at d = 240) | 30&rho; / 30&rho; / 60&rho; / 240&rho; | 600-grid illusion breaks at 60-grid |
| 3 | Calin's wip1 / Amaury literal tick-rescale | d&rho;/2, then (d &minus; 600)&rho;/2 | 0 | penalty halves at d = 1200 |
| 4 | Linear through Amaury's points | 300&rho; &rarr; 600&rho; &rarr; D | 0.5 &middot; d | matches Amaury's samples; non-monotone E/D |
| 5 | Square m = (d/2400)&sup2; (unclipped) | D &middot; d&sup2; / 5,760,000 | &rho; &middot; d&sup3; / 5,760,000 | smooth, monotone, flat at origin |

Plot colours: CHIP original / Amaury shape-stretch blue (#1f77b4), Amaury
height-keyed red dashed (#d62728), Calin's wip1 / literal tick-rescale purple
dashed (#9467bd), Linear green (#2ca02c), Square pink (#e377c2).

### Penalty P vs tick depth

Values in units of &rho;.

| d | CHIP step | Amaury height | Amaury tick | Linear | Square |
|---|---:|---:|---:|---:|---:|
| 60 | 30 | 30 | 0 | 30 | 0.04 |
| 120 | 30 | 30 | 0 | 60 | 0.3 |
| 180 | 30 | 60 | 0 | 90 | 1.01 |
| 240 | 30 | 240 | 0 | 120 | 2.4 |
| 600 | 300 | 600 | 300 | 300 | 37.5 |
| 900 | 300 | 900 | 450 | 300 | 126.6 |
| 1200 | 300 | 1200 | 300 | 300 | 300 |
| 1500 | 300 | 1500 | 450 | 450 | 585.9 |
| 1800 | 600 | 1800 | 600 | 600 | 1012.5 |
| 2100 | 600 | 2100 | 750 | 1500 | 1607.8 |
| 2400 | 2400 | 2400 | 2400 | 2400 | 2400 |

![Penalty P vs tick depth](img/parking_penalty.png)

### Required-work multiple E/D vs tick depth

E/D = (D+P)/D.

| d | CHIP step | Amaury height | Amaury tick | Linear | Square |
|---|---:|---:|---:|---:|---:|
| 60 | 1.500 | 1.500 | 1.000 | 1.500 | 1.0006 |
| 120 | 1.250 | 1.250 | 1.000 | 1.500 | 1.0025 |
| 180 | 1.167 | 1.333 | 1.000 | 1.500 | 1.0056 |
| 240 | 1.125 | 2.000 | 1.000 | 1.500 | 1.0100 |
| 600 | 1.500 | 2.000 | 1.500 | 1.500 | 1.0625 |
| 900 | 1.333 | 2.000 | 1.500 | 1.333 | 1.1406 |
| 1200 | 1.250 | 2.000 | 1.250 | 1.250 | 1.2500 |
| 1500 | 1.200 | 2.000 | 1.300 | 1.300 | 1.3906 |
| 1800 | 1.333 | 2.000 | 1.333 | 1.333 | 1.5625 |
| 2100 | 1.286 | 2.000 | 1.357 | 1.714 | 1.7656 |
| 2400 | 2.000 | 2.000 | 2.000 | 2.000 | 2.0000 |

![Required-work multiple E/D vs tick depth](img/parking_required_multiple.png)

## How to read the dossier

- CHIP original (blue) — Amaury's shape stretched to ticks, plus the new
  30&rho; band below 600. It inherits Amaury's two flaws verbatim: E/D
  sawtooths, and the flat half-block cushion (now 30&rho; below 600) makes
  shallow tips sticky.
- Amaury height-keyed (red) — the block-count switch run at 60-tick blocks
  without rescaling: the 2&times; lock-in lands at d = 240, four blocks.
- Calin's wip1 / literal tick-rescale (purple) — the window-halving port;
  coincides with Amaury at the 600-grid but ramps in between and halves the
  penalty at d = 1200.
- Linear through Amaury's points (green) — continuous P, but E/D is
  non-monotone; the flat middle is where it dips.
- Square (pink) — the only monotone curve, and the only one flat at the origin.
  It pins exactly Amaury's depth-2 half-block at d = 1200 (E/D = 1.25) and the
  unchanged 2&times; at d = 2400. Used unclipped, and paired with the
  tick-tallness condition for tie protection.
- Neither plot shows the tick-tallness condition `T(comp) > T(def)`; it is a
  boolean AND applied after the penalty, orthogonal to both axes.

The conclusion in one line: the step was a fine function sampled at
{600, 1200, 1800, 2400}; at finer granularity only the square survives all
three properties — monotone E/D, matches the two anchors that matter, no band
seams — and the tie protection is separated out as a tick-tallness condition
rather than a work floor.

## Normative rule

- **Block parking.**
  With `def` the defending tip, `comp` the competing tip, `F` the most recent
  common ancestor of the two chains, `D` the defending branch's work since
  `F`, `E` the competing branch's work since `F`, and `d = T(def) - T(F)` the
  divergence depth in ticks, the competing chain is accepted only if BOTH
  conditions hold:
    - `E > D + P`, where `P` is:
      - `D * d^2 / 5,760,000` when `d < 2400`;
      - `D`                    when `d >= 2400`;
    - `T(comp) > T(def)`.
  `T(F)` is identical on both branches (shared ancestry), so the second
  condition is simply "the competing tip is taller than the defending tip":
  cadence-agnostic by construction, no interval arithmetic, no straddle
  special-casing.
  The quotient is floored. `d^2 < 5,760,000`, so it fits in 32 bits; `D` is
  256-bit chainwork, and the product `D * d^2` needs up to 279 bits, so a
  256-bit multiply-by-32-bit must not be used with wrapping (the reference's
  `operator*=(uint32_t)` drops the carry and would violate this). Let
  `H = 2^256 - 1`. If `D <= H / 5,760,000` (integer division), then
  `P = (D * d^2) / 5,760,000` (multiply first, then divide); otherwise
  `P = (D / 5,760,000) * d^2` (divide first, then multiply). The threshold
  `H / 5,760,000` on `D` is normative: every implementation MUST select the
  branch with this exact predicate.
  See [Block Parking](#block-parking).

## Remaining to-dos

1. **Spec bullet** — two-part rule above: `E > D + P` AND `T(comp) > T(def)`,
   square for `P`. No "floor" and no "P = 0 below 600" arm (the square is
   unclipped; tie protection is the tallness condition).
2. **Reference** — add the tick-tallness test to the unpark condition; drop
   the `d < 600` arm from the penalty (two arms only).
3. **Stone port + figures** — re-run `extras/stone/stone_all_attacks.py`; the
   52%&rarr;57% / 33%&rarr;45% numbers were for the step-with-deadband and are
   now stale.
4. **Vectors** — pin the tick-tie no-flip (equal `T`, drift in `E`), the +1
   flip, and the slow-vs-fast straddle (fork at 990, defender activates at
   1000, competitor at 1020); the last is the count-vs-tick discriminator and
   is currently untested.
5. **Prose** — the `## Block Parking` section and its band-edge tables,
   `parking_finalization_ticks.h` / `.cpp` (`ParkingBand`,
   `RequiredWorkToUnpark`), and any security.md mentions of the step all need
   the same update.

## Open item (unresolved, flagged honestly)

The "let drift settle the tie" position (no tallness condition, pure
most-work) versus "tie is first-seen" (tallness condition) was discussed with
Calin. His core argument: drift-tiebreaking is acceptable and even mildly
useful (punishes timestamp games), and at realistic hash splits variance
dominates drift anyway. The cw-144 empirical check is **not available** —
orphans are not in the canonical chain, so we cannot reconstruct them, and
the base orphan rate puts 2-deep races below the noise floor regardless. This
stays a first-principles call.

Our position: the tallness condition is the cheaper mistake — it just restores
the flat-DAA "+1 to usurp" that Amaury's `case 1` encoded. The
drift-punishes-timestamp-games argument is wrong in direction: early
timestamps produce heavier children, which *win* ties, which shades MTP low —
the damaging direction. Flagged, not relitigated here.
