# Block Parking Penalty — Design Dossier

This document records how the block-parking penalty went from a tiered step
function to a single smooth curve. It exists because the interesting result is
not the formula — it is why the formula, and why the alternatives are worse.

## Notation

All figures assume uniform difficulty, so the defending branch's work since
the fork is D = &rho; &middot; d, with &rho; the fork block's chainwork per
tick and d = T(tip) &minus; T(fork) the divergence depth in ticks. Penalties
are quoted in units of &rho;. Plots are at a 60-tick fork, the post-activation
cadence where granularity actually exposes what follows.

## Where we started

The CHIP's original rule was a step function keyed to the defending tip's own
block: a flat half-block deadband below 600 ticks, a half 10-minute block
(300&rho;) from 600 to 1,799 ticks, a full one (600&rho;) from 1,800 to 2,399,
and the 2&times; lock-in (P = D) from 2,400 on.

Two objections were raised against it, and both are visible in the same curve:

- The required-work multiple (P+D)/D is non-monotone. It runs
  1.5 &rarr; 1.17 &rarr; 1.5 &rarr; 1.2 &rarr; 1.33 &rarr; 1.29 &rarr; 2.0
  as depth grows. A rule whose demand, expressed as a multiple of the work at
  stake, falls then jumps as the divergence deepens is hard to reason about.
- Shallow tips are artificially sticky. The flat half-block cushion means a
  tip that is ahead by even a hair cannot be displaced until the competitor
  accumulates an entire half block more. That felt wrong, not just cosmetic.

So the question became: is there a function that is monotone in (P+D)/D,
smooth, and still preserves the parts of the original that were doing real
work?

## What Amaury's function actually is

The original parking code sampled its penalty only at whole-block depths, and
at 600-tick blocks that meant d &isin; {600, 1200, 1800, 2400, ...}. At those
four points the function reads 1.5, 1.25, 1.333, 2.0 — a curve that looks
reasonable. But the function itself is a step in block counts, and the
600-grid was a property of the cadence, not of the function.

Increase the granularity and both ways of "rescaling to ticks" break, each in
its own direction:

- Rescaled by intent (keep the block-count switch, just interpret depths as
  ticks) collapses the 2&times; lock-in to four blocks — d = 240 — hard-sticking
  the tip ten times too early.
- Rescaled literally (switch on 600/1200/1800 ticks with the original
  window-halving) exposes a penalty that halves at d = 1200: "half of D"
  collides with "half of D minus 600 ticks" at the seam, so the function is
  non-monotone in P itself.

The conclusion: Amaury's original is not a good function that the 600-grid
happened to sample favourably — it is a step function in blocks, and any honest
tick-rescaling either hard-sticks too early or is non-monotone.

## The linear attempt

The natural next move was to keep Amaury's sampled points and connect them
with straight segments — continuous P, matching his values at every old band
edge. It fails the second test: the flat middle makes (P+D)/D dip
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

Clipping is a separate concern, applied after. The unclipped square already
stays below one block of penalty through the first nine blocks (0.456 blocks,
or 27.3&rho;, at d = 540); setting P = 0 below d = 600 is a rule-clarity
choice layered on top of the smooth function, not a change to it.

## The five curves side by side

| # | Curve | P for 600 &le; d &lt; 2400 | P for d &lt; 600 | Key feature |
|---|---|---|---|---|
| 1 | CHIP original (tip-keyed step) | 300&rho;, then 600&rho; | 30&rho; flat | first-seen deadband; sawtooth E/D |
| 2 | Amaury height-keyed (block switch, &tau; = 60) | already P = D (2&times; at d = 240) | 30&rho; / 30&rho; / 60&rho; / 240&rho; | 600-grid illusion breaks at 60-grid |
| 3 | Amaury tick-tiers (literal) | d&rho;/2, then (d &minus; 600)&rho;/2 | 0 | penalty halves at d = 1200 |
| 4 | Linear through Amaury's points | 300&rho; &rarr; 600&rho; &rarr; D | 0.5 &middot; d | matches Amaury's samples; non-monotone E/D |
| 5 | Square m = (d/2400)&sup2; (unclipped) | D &middot; d&sup2; / 5,760,000 | &rho; &middot; d&sup3; / 5,760,000 | smooth, monotone, flat at origin |

Plot colours: CHIP original blue (#1f77b4), Amaury height-keyed red dashed
(#d62728), Amaury tick-tiers purple dashed (#9467bd), Linear green (#2ca02c),
Square pink (#e377c2).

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

- CHIP original (blue) — both objections in one curve. E/D sawtooths, and the
  flat 30&rho; deadband makes shallow tips sticky.
- Amaury height-keyed (red) — the "sampled at the 600-grid it looks right"
  illusion. At 60-tick granularity the 2&times; lock-in lands at d = 240 — four
  blocks — hard-sticking the tip ten times too early.
- Amaury tick-tiers (purple) — the literal rescale halves the penalty at
  d = 1200: non-monotone in P and in E/D. Amaury's intent, rescaled, is just
  the CHIP step.
- Linear through Amaury's points (green) — continuous P, but E/D is
  non-monotone; the flat middle is where it dips.
- Square (pink) — the only monotone curve, and the only one flat at the origin.
  It pins exactly Amaury's depth-2 half-block at d = 1200 (E/D = 1.25) and the
  unchanged 2&times; at d = 2400, and softens everything below 600 to near-zero
  without a hard cutoff. The 0-below-600 clamp is applied after, as a separate
  concern.

The conclusion in one line: the step was a fine function sampled at
{600, 1200, 1800, 2400}; at finer granularity only the square survives all
three properties — monotone E/D, matches the two anchors that matter, no band
seams.

## Normative rule

- **Block parking.**
  With `tip` the defending tip, `fork` the most recent common ancestor of the
  two chains, `D` the defending branch's work since `fork`, `E` the competing
  chain's work over that same span, and `d` the divergence depth in ticks
  (`d = T(tip) - T(fork)`), the competing chain is accepted only if `E > D + P`,
  where the required excess `P` is:
    - `0`                         when `d < 600`;
    - `D * d^2 / 5,760,000`       when `600 <= d < 2400`;
    - `D`                         when `d >= 2400`.
  The quotient is floored. `d^2 <= 5,760,000`, so it fits in 32 bits; `D` is
  256-bit chainwork, and the product `D * d^2` needs up to 279 bits, so a
  256-bit multiply-by-32-bit must not be used with wrapping (the reference's
  `operator*=(uint32_t)` drops the carry and would violate this). Let
  `H = 2^256 - 1`. If `D <= H / 5,760,000` (integer division), then
  `P = (D * d^2) / 5,760,000` (multiply first, then divide); otherwise
  `P = (D / 5,760,000) * d^2` (divide first, then multiply). The threshold
  `H / 5,760,000` on `D` is normative: every implementation MUST select the
  branch with this exact predicate.
  See [Block Parking](#block-parking).

## Follow-ups

The switch from the step rule to the square leaves the following still
describing the old curve and needing the same update:

- the `## Block Parking` prose and its band-edge tables;
- `parking_finalization_ticks.h` / `.cpp` (`ParkingBand`, `RequiredWorkToUnpark`);
- `extras/stone/stone_all_attacks.py` and the 52%&rarr;57% / 33%&rarr;45% figures,
  which were computed for the step;
- the parking vectors, which use uniform `nBits` (every curve coincides at the
  band edges) and need mid-band depth points plus a non-uniform-difficulty
  straddle to actually pin the square.
