# Block Parking Penalty — Design Dossier

This document records how the block-parking penalty went from a tiered step
function to a single smooth curve, and how the tie-protection role moved out
of a work floor into the curve's own shallow value. It exists because the
interesting result is not the formula — it is why the formula, and why the
alternatives are worse.

## Notation

All figures assume uniform difficulty, so the defending branch's work since
the fork is D = &rho; &middot; d, with &rho; the fork block's chainwork per
tick and d = T(def) &minus; T(F) the divergence depth in ticks. Penalties are
quoted in units of &rho;. Plots are at a 60-tick fork, the post-activation
cadence where granularity actually exposes what follows.

`T(x)` is the cumulative tick of block `x`, inclusive of its own interval.
`def` is the defending tip, `F` the most recent common ancestor. The competing
tip is `comp` where it appears.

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

**3. A literal tick-rescale (wip1).** A first implementation added an
`EmulateDepth` helper, computed block depth as `floor(tickDiff / 600)` (the
purple curve in the tables and plots), and kept the original window-halving
physics against that emulated depth:

- emulated depth 1: walk nothing back, penalise half of the full span
  (`P = D/2`);
- emulated depth 2 or 3: walk "one full 10-minute block" back, penalise half
  of the remainder;
- emulated depth 0 (`d < 600`): no penalty at all — the first appearance of a
  zero-below-600 idea;
- emulated depth 4+: the full 2&times;.

At uniform difficulty this is exactly the dashed purple curve: P = D/2 for
emulated depth 1, (D &minus; 600&rho;)/2 for depths 2&ndash;3, 0 below 600,
and D at depth 4+. This fixed the count-keying (depth is now measured in
10-minute equivalents), but the halving physics breaks at d = 1200: "half of
D" collides with "half of D minus 600 ticks" at the seam, so the penalty
halves there — non-monotone in P, not just in E/D.

**4. The CHIP's step rule (the previous "current").** In response to the
non-monotonicity above, the CHIP replaced the ramps with flat fixed-excess
bands — 300&rho; from 600 to 1,799 ticks, 600&rho; from 1,800 to 2,399 — and
added a 30&rho; band below 600. A solid fix to non-monotonicity in P, but it
moved the problem: the step has non-monotone E/D (the sawtooth) and the flat
cushion makes shallow tips artificially sticky.

**5. The square.** The curve that keeps the two anchors worth keeping, drops
Amaury's inherited flaws, and is monotone in E/D:
P = D &middot; (d/2400)&sup2;.

**6. The final shape (this dossier's conclusion).** Two further corrections
collapsed three candidates into one.

First, tie protection. We tried to restore Amaury's "+1 flips a tie" with a
half-block work floor below 600, and went down a fork-vs-tip interval rabbit
hole: a fork-keyed floor demands five short blocks to clear a straddle tie, a
tip-keyed floor drops the cushion tenfold at the boundary. We then tried a
tick-tallness condition (`T(comp) > T(def)`) stated directly. That is
*correct* as a mechanism — a tick comparison captures "+1" precisely where a
work band only approximates it — but it is also a genuinely different thing
from a work penalty: it makes the parking code depend on the tick schedule,
whose branch-local nature pre-solidification complicates a chain-selection
path that is currently schedule-agnostic and upgrade-agnostic. It was set
aside, not as wrong but as out of scope: if a tick-tallness rule is worth
having, it is a change to tip-selection policy that deserves a proposal of its
own.

Second, the magnitude of the shallow floor. Saturated at the square's own
10-block value rather than at half a block, the floor is not an arbitrary
constant: it is the parabola evaluated at d = 600, so the whole penalty
remains one expression with no free constant, and the shallow flat is simply
the ramp's own starting height. That resolves the "monotone E/D" tension: the
curve is flat-then-rising, never decreasing, so the sawtooth is gone and the
tie is still protected.

## Where the final shape came from

The question the whole history converges on is: what two things must a parking
rule provide, and does one expression serve both?

**Tie protection.** At equal work and equal height, the penalty must be
positive enough that a same-work competitor cannot flip the tip on drift, and
small enough that a single genuine +1 block clears it. On the old flat-DAA
cadence this was free: chainwork per block was constant, so a +1 was always
exactly one block of work, and the tie was settled by first-seen with no one
able to cheat the comparison.

**Deep protection.** From d = 2400 on, the penalty must be the full 2&times;
(P = D) — the lock-in that carries the ~33% maintenance floor and the
~40-minute wall-clock milestone. Every candidate in this dossier shares this;
the disagreement was never about the deep end.

The square supplies the deep end exactly (P = D at d = 2400) and supplies tie
protection *approximately* at the shallow end — too approximately, because
d/2400 is tiny for d &lt; 600 and drift is not. Saturating the curve at its
own d = 600 value (P = D/16 below 600) closes that gap while keeping the
one-expression shape.

## What Amaury's function actually is

Amaury's penalty is a step in block counts, and the 600-grid was a property of
the cadence, not of the function. There are two ways to port a block-count
switch to a tick schedule, and they coincide with Amaury only at the 600-grid
sample points {600, 1200, 1800, 2400}:

- Stretch the shape (what the step rule did): keep the values {half, half,
  one, 2&times;} and re-key the depth thresholds to ticks. Between the sample
  points this is flat bands — correct at the sample points, but it inherits
  Amaury's sawtooth E/D and sticky-shallow behaviour unchanged.
- Keep the switch but interpret the depths as ticks (the literal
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

There is, however, a reading under which Amaury's shallow tiers were doing
real work: they re-introduce the flat-DAA "$+1$ to usurp" hysteresis that the
per-block cw-144 target adjustment removed. That reading is worth stating
because "drop the shallow penalty entirely" is not a neutral simplification —
it would discard the property the shallow tiers were quietly restoring. The
dossier treats this as an inference about function, not a claim about intent.

## The cw-144 drift fragility

Amaury's depth 3 was the one tier that sat on a quantization knife-edge. Its
penalty was keyed to exactly one block of work (the work of the first two
blocks after the fork), so accumulated drift across those blocks decided
whether clearing it needed one more block or two:

- if the defending span's per-block work drifted down so the penalty read
  ~0.99 blocks, one extra block (4 total) cleared it;
- if it drifted up to ~1.01 blocks, a competing fork needed a *second* extra
  block (5 total).

A ~1% drift across three blocks moved the answer. Tiers 1 and 2 were safe: a
half-block penalty needs a full half-block of drift to round the block count
up, which is unreachable in a shallow split. Tier 4+ (the ratio) was safe for
the same reason. Only depth 3, with its penalty pegged flush against one
block, let drift decide the fork's outcome — the one place Amaury's rule was
observably fragile even on the cadence it was written for.

The square fixes exactly this: its depth-3 penalty is D &middot; (3/4)&sup2;
= 1.69 blocks, sitting firmly *between* one and two, with ~0.31 blocks of
margin on each side. Drift cannot round it either way, so depth 3 always
requires two clean blocks to clear — the "5 total" outcome Amaury's formula
intended but could only express as a drift-decided coin flip once difficulty
started moving.

## The linear attempt

The natural next move was to keep the four 600-grid sample points and connect
them with straight segments — continuous P, matching Amaury's values at every
old band edge. It fails the second test: the flat middle makes (P+D)/D dip
(1.5 &rarr; 1.25 &rarr; 2.0). Linearity and monotonicity are incompatible
here, because any flat segment makes the multiple fall.

## The square

The properties actually wanted:

1. (P+D)/D monotone (no sawtooth, no mid-ramp dip);
2. near-zero slope at the origin (shallow divergences barely penalised);
3. pass through the two anchors that carried Amaury's intent: half a block at
   d = 1200, the full 2&times; at d = 2400.

The unique quadratic through (0, 0), (1200, 1/4), (2400, 1) satisfies all
three:

P = D &middot; (d / 2400)&sup2;

(P+D)/D = 1 + (d / 2400)&sup2;

It agrees with Amaury exactly at depths 2 and 4+ on the old cadence, and
deliberately relaxes depth 1 and tightens depth 3 as the structural price of
monotonic interpolation through the two anchors that mattered.

Because the square runs to nearly nothing at the origin, it is **saturated at
its own 10-block value** rather than left unclipped:

P = D &middot; (clamp(d, 600, 2400) / 2400)&sup2;

so below 600 ticks the penalty is the flat D/16 = 6.25% of the span since the
fork, and above 2400 it is D. One function, monotone in E/D, no free
constants, no band edges, no separate tie condition.

## The tie problem

The property the square's shallow end must still deliver is Amaury's "+1 flips
a tie": at equal work and equal height, a same-work competitor must not flip
the tip on drift, while a single genuine +1 must. The half-block floor
(P = W/2 below 600) delivered this on the old cadence but broke on the tick
cadence:

- keyed to the fork block, a straddle tie (fork pre-activation, tips
  post-activation) demands five short blocks of extra work to clear;
- keyed to the defending tip, the floor drops tenfold at the activation
  boundary, silently weakening first-seen at depth 1;
- neither pins the property, because "+1" is a count/tick property, not a work
  property.

The alternative — a tick-tallness condition `T(comp) > T(def)` — is correct as
a mechanism but is a comparison against a branch-local schedule, not a work
penalty. It was set aside for encapsulation and scope (see History stage 6),
not because it is wrong.

The saturated square supplies the same tie protection as a work penalty, at
D/16, without any of that machinery: positive (so a same-work competitor
cannot flip on drift), far below one block (so a single +1 clears it), and a
pure function of D (so no tick comparison, no schedule lookup, no straddle
special-casing).

### Hysteresis: with vs without

"Hysteresis" here = a switching deadband: below the threshold the node holds
the parked state, so a tie doesn't flip on drift and a +1 lead does. The width
of that deadband is the penalty P. A zero penalty at shallow depth = no
hysteresis (pure most-work, drift settles ties).

| Dimension | With hysteresis (D/16 floor + square) | Without hysteresis (P = 0 below 600) |
|---|---|---|
| Shallow tie (equal work) | first-seen holds | first-seen holds |
| +1 lead | flips | flips only if heavier than drift |
| +1 from behind | no flip (tie); needs +2 | flips if drift favours it (~50%) |
| Depth-1 selection policy | stays first-seen | drifts to "extend the lower-timestamp tip" |
| MTP-shading equilibrium | none | persistent low-timestamp bias, difficulty trends up |
| FTL&minus;MTP gap | never widens | grows over time &rarr; ~2-day tail exploit becomes conceivable |
| Stubborn-miner incentive | removed | present ("stick if +1 flips them") |
| Lead stickiness at 2&ndash;9 deep | ~1 block (cleared by a genuine +1) | none |
| Accidental-split persistence | slightly higher (lead must be genuine) | slightly lower (anything heavier flips fast) |
| Complexity | 0 (P = D/16 is f(D)) | 0 |
| Matches Amaury `case 1` / flat-DAA | yes | no |
| Cost in the rare 2&ndash;9-deep race | ~1 block of resolution time | none |

The two options are identical except in the rare 2&ndash;9-deep race
(~p<sub>orphan</sub>&sup2;), but the standing costs differ: hysteresis carries
no per-block cost, while no-hysteresis carries a continuous MTP-shading
equilibrium that no single event makes visible. We land on the left column.

The third reason the tie must not be settled by drift is that drift is
deterministic: the two same-height tips' timestamps are already in their
headers, so which tip's child will be heavier is computable before any second
block is mined. A miner can therefore determine in advance which tied tip the
network will prefer, and build on it in secret — buying, at ~0.01% difficulty
cost, an option to win the tie with certainty. This is the failure mode
identified in [a 2013 bitcointalk discussion of tiebreaking
rules](https://bitcointalk.org/index.php?topic=355644.msg3814317): a
deterministic tiebreak removes the "broadcast as fast as possible" incentive,
because it no longer matters who propagates first. First-seen keeps the winner
unpredictable until the second block, which is exactly the property that
preserves the broadcast incentive — and the D/16 floor is what keeps the
comparison unpredictable against a same-work competitor.

## Flat-DAA outcome equivalence

At 600-tick granularity under a *constant* per-block difficulty, the
saturated square and Amaury's step demand the same integer number of blocks
to flip at every divergence depth, even though their continuous penalties
differ at depths 1 and 3:

| depth | Amaury penalty | square penalty | blocks to flip (both) | drift-sensitive for Amaury? |
|---|---|---|---|---|
| 1 | w/2 | w/16 | 2 | no |
| 2 | w/2 | w/4 | 3 | no |
| 3 | w | 1.69 w | 5 | **yes** |
| 4 | D (= 4w) | D | 8 | no |
| 5+ | D | D | double | no |

The race is quantized in whole blocks: any penalty strictly between 0 and one
block, or between one and two blocks, requires the same whole-block count to
overcome. The square was anchored at exactly Amaury's depth-2 half-block and
depth-4 2&times;, so the two rules agree wherever the quantization binds, and
differ only in sub-block slack — how *tempted* a competitor is to stay, not in
the fork-winner outcome. On the cadence that actually ran under flat DAA, the
new rule and Amaury's rule produce identical outcomes; the change is confined
to the smoothness of the in-between, where Amaury's curve was never sampled
anyway.

The one place flat DAA did *not* save Amaury is the drift-sensitive depth-3
cell above: his "one block" penalty sat flush against the quantization
boundary, so once cw-144's per-block target made drift non-zero, the fork's
outcome at depth 3 became a coin flip between 4 and 5 blocks. The square's
1.69-block penalty removes that sensitivity — see [The cw-144 drift
fragility](#the-cw-144-drift-fragility). So the equivalence is exact on the
cadence that ran flat DAA, and the square is strictly *better* the moment
difficulty drifts, which is the actual regime the network has been in since
cw-144 and remains in under ASERT.

## Branch-locality

The penalty keys on the defending branch's own schedule, which is correct.
Pre-activation the whole span is 600-tick, so Amaury's step and the saturated
square agree exactly at the sample points; post-activation the square runs.
No consensus rule compares tick values across branches — every tick-dependent
rule is evaluated within a single branch, and chain selection itself never
inspects absolute ticks; competing branches are compared on chainwork exactly
as before.

Mutual-unpark flip-flop is impossible: a simultaneous mutual unpark would
require both penalties to satisfy P<sub>A</sub> + P<sub>B</sub> &le; 0, which
cannot hold once either penalty is positive, and unpark only runs on a newly
connected block. Pre-activation depth-0 (fork == tip) is safe: D = 0, so
P = 0 regardless of schedule — no "case 0" regression.

## Attack-surface result (Stone fork-matching, re-run)

Re-running Stone's fork-matching model against the saturated square at
depth-consistent finalization (100 one-minute blocks vs 10 ten-minute blocks)
gives a strictly *better* outcome than before. With the step-plus-deadband the
1-minute parking curve crossed above the 10-minute no-parking curve near 0.60
hash proportion; with the saturated square the 1-minute parking curve sits
strictly below 10-minute no-parking across the whole sub-majority range, and
the even-odds intercept reads ~0.57 hash (vs ~0.52 for 10-minute parking).

The security implication is the strongest form of the claim: under the new
rule, 1-minute parking is *strictly* harder to exploit than having no parking
at all on the old cadence, at every attack strength below the majority
intercept — the earlier crossing is gone, not merely shifted.

![Fork-matching attack](img/fork_attack_plot.png)

## The five curves side by side

The first four are historical stages, kept as evidence. The fifth is the final
saturated square.

| # | Curve | P for 600 &le; d &lt; 2400 | P for d &lt; 600 | Key feature |
|---|---|---|---|---|
| 1 | CHIP original (Amaury's shape, stretched &times;600) | 300&rho;, then 600&rho; | 30&rho; flat | sawtooth E/D, sticky shallow |
| 2 | Amaury height-keyed (block switch, &tau; = 60) | already P = D | 30&rho;/60&rho;/240&rho; | 600-grid illusion breaks at 60-grid |
| 3 | Literal tick-rescale (wip1) | d&rho;/2, then (d &minus; 600)&rho;/2 | 0 | penalty halves at d = 1200 |
| 4 | Linear through Amaury's points | 300&rho; &rarr; 600&rho; &rarr; D | 0.5 &middot; d | non-monotone E/D |
| 5 | Saturated square (final) | D &middot; d&sup2; / 5,760,000 | D/16 flat | monotone, one expression, tie-protective |

Plot colours: CHIP original / Amaury shape-stretch blue (#1f77b4), Amaury
height-keyed red dashed (#d62728), literal tick-rescale purple dashed
(#9467bd), Linear green (#2ca02c), Saturated square pink (#e377c2).

### Penalty P vs tick depth

Values in units of &rho;.

| d | CHIP step | Amaury height | Amaury tick | Linear | Square |
|---|---:|---:|---:|---:|---:|
| 60 | 30 | 30 | 0 | 30 | 3.75 |
| 120 | 30 | 30 | 0 | 60 | 7.5 |
| 180 | 30 | 60 | 0 | 90 | 11.25 |
| 240 | 30 | 240 | 0 | 120 | 15 |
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
| 60 | 1.500 | 1.500 | 1.000 | 1.500 | 1.0625 |
| 120 | 1.250 | 1.250 | 1.000 | 1.500 | 1.0625 |
| 180 | 1.167 | 1.333 | 1.000 | 1.500 | 1.0625 |
| 240 | 1.125 | 2.000 | 1.000 | 1.500 | 1.0625 |
| 600 | 1.500 | 2.000 | 1.500 | 1.500 | 1.0625 |
| 900 | 1.333 | 2.000 | 1.500 | 1.333 | 1.1406 |
| 1200 | 1.250 | 2.000 | 1.250 | 1.250 | 1.2500 |
| 1500 | 1.200 | 2.000 | 1.300 | 1.300 | 1.3906 |
| 1800 | 1.333 | 2.000 | 1.333 | 1.333 | 1.5625 |
| 2100 | 1.286 | 2.000 | 1.357 | 1.714 | 1.7656 |
| 2400 | 2.000 | 2.000 | 2.000 | 2.000 | 2.0000 |

![Required-work multiple E/D vs tick depth](img/parking_required_multiple.png)

## How to read the dossier

- CHIP original (blue) — Amaury's shape stretched to ticks, plus the 30&rho;
  band below 600. Inherits Amaury's two flaws verbatim: E/D sawtooths, and the
  flat half-block cushion makes shallow tips sticky.
- Amaury height-keyed (red) — the block-count switch run at 60-tick blocks
  without rescaling: the 2&times; lock-in lands at d = 240, four blocks.
- Literal tick-rescale (purple) — the window-halving port; coincides with
  Amaury at the 600-grid but ramps in between and halves the penalty at
  d = 1200.
- Linear through Amaury's points (green) — continuous P, but E/D is
  non-monotone; the flat middle is where it dips.
- Saturated square (pink) — the final shape: flat at D/16 below 600, the
  square from 600 to 2400, 2&times; from 2400. One expression, monotone in
  E/D, tie-protective at the shallow end, no work floor, no tick comparison.

The conclusion in one line: the step was a fine function sampled at
{600, 1200, 1800, 2400}; at finer granularity only the square survives the two
requirements — monotone E/D and a positive-but-sub-block shallow penalty — and
saturating the square at its own 10-block value gives the shallow end its tie
protection for free.

## Normative rule

- **Block parking.**
  With `def` the defending tip, `F` the most recent common ancestor of the two
  chains, `D` the defending branch's work since `F`, `E` the competing
  branch's work since `F`, and `d = T(def) - T(F)` the divergence depth in
  ticks, the competing chain is accepted only if `E > D + P`, where the
  required excess `P` is:
    - `D * clamp(d, 600, 2400)^2 / 5,760,000` when `d < 2400`;
    - `D`                                          when `d >= 2400`.
  Equivalently, with `x = clamp(d, 600, 2400)`: `P = D * x^2 / 5,760,000`
  (and `P = D` at `d >= 2400`). Below 600 ticks this is the flat `D/16`.
  The quotient is floored. `d^2 < 5,760,000` fits in 32 bits; `D` is 256-bit
  chainwork, so the product is computed in wide-enough arithmetic (a 256-bit
  multiply-by-32-bit used with wrapping would violate this). `P` grows
  monotonically from `D/16` at `d = 600` through `D/4` at `d = 1200` to `D`
  at `d = 2400`, where the rule is `E > 2D`.
  See [Block Parking](#block-parking).

## Remaining to-dos

1. **Spec bullet** — the single expression above (`x = clamp(d, 600, 2400)`;
   `P = D*x^2/5,760,000`; `D` at `d >= 2400`), with the `clamp` stated so the
   `d < 600` flat `D/16` is implicit in the formula rather than a separate
   arm.
2. **Reference** — replace the `d < 600 → P = 0` arm with `x = clamp(d, 600,
   2400)` and compute `P = D*x^2/5,760,000` in wide arithmetic; drop the old
   `ParkingBand` / step `RequiredWorkToUnpark`.
3. **Stone port + figures** — the re-run plot above replaces the stale one;
   update the caption in security.md from "above the crossing near 0.60" to
   "strictly below, no crossing", and the even-odds figure to ~57%.
4. **Vectors** — pin the flat `D/16` region (d = 120, 300), the ramp
   (d = 900, 1500, 2100), the seam (d = 600), and the lock-in (d = 2400);
   the existing boundary-only suite passes the earlier curves identically.
5. **Prose** — the `## Block Parking` section, its band-edge tables,
   `parking_finalization_ticks.h` / `.cpp`, and any security.md mentions of
   the step all need the same update to the saturated square.

## Open item (unresolved, flagged honestly)

Whether a tick-tallness condition (`T(comp) > T(def)`) should ever gate
unparking, separate from the work penalty, was considered and set aside —
not because it is wrong, but because it is a different mechanism from work:
it depends on the tick schedule, whose branch-local nature pre-solidification
makes it awkwardly coupled to a chain-selection path that is currently
schedule-agnostic. If it is worth adopting, it should be proposed and defended
as a change to tip-selection policy in its own right. Recorded here so future
readers know it was weighed, not overlooked.

The drift-vs-first-seen question motivating it does not need the cw-144
empirical check people hoped for: orphans are not in the canonical chain, so
they cannot be reconstructed, and the base orphan rate puts 2-deep races below
the noise floor regardless. The case rests instead on the deterministic-drift
argument above, which stands without magnitude estimates.
