# Rationale: Block Unparking Penalty

Parking stops a chain from being replaced by one that merely matches its work: a competing chain must beat the active tip by a margin that grows with the depth of the reorg.
This document argues for the CHIP's chosen shape of that margin.

Notation, used sparingly: `d` is the divergence depth in ticks, `D` the defending chain's work since the fork, `P` the extra work a competing chain must produce, and `W` one block's work at the tip's difficulty.
At constant difficulty `D` grows in proportion to `d`, which is what makes the ratio `P/D` the interesting quantity.

## The current rule has no answer between its sample points

The pre-CHIP rule is a step in *block counts*: half a block of extra work at depths 1–2, one block at depth 3, twice the defending span from depth 4 on.
It was written for a chain where one block is one 600-tick interval, so it only ever gets evaluated at 600, 1200, 1800 and 2400 ticks.
Read those depths as ticks on a one-minute chain and they become 10, 20, 30 and 40 blocks; read them as block counts and the lock-in arrives at four blocks — four minutes.

So "keep the current rule" is underdetermined, and there are four defensible readings of it:

| candidate | how it extends the old rule | lock-in lands at |
|---|---|---|
| **CHIP-1** | run the block-count switch unchanged | 4 blocks (240 ticks) |
| **wip1** | same switch, but read depth in 600-tick units, and halve the span | 2400 ticks |
| **CHIP-2** | keep the old values, re-key the thresholds to ticks | 2400 ticks |
| **CHIP-3** | replace the step with a smooth curve | 2400 ticks |

The first three reproduce the old rule exactly at 600-tick sampling.
CHIP-3 deliberately does not: it differs at depth 3 (see below), and its depth-1 value also differs, though that tier is never reached because a depth-1 reorg is not parked.
So sampling cannot choose between them.
The first discriminator is therefore not the shape of the ramp but *where the lock-in sits*: CHIP-1 moves the ~40-minute milestone to ~4 minutes, and is set aside for that reason alone.

<p align="center"><img src="img/parking_penalty.png" width="560"></img></p>

**Figure:** Penalty `P` against divergence depth, in units of `ρ` (one tick's work).
CHIP-1's lock-in arrives at `d = 240`; every other candidate holds it at `d = 2400`.
The flat-then-jump candidate is introduced below.

## The three questions that decide the rest

Three different attacks care about the penalty, and they do not want the same thing.

| question | what it needs from the rule |
|---|---|
| **What does an attack cost?** | the lock-in at the intended wall-clock depth |
| **Can a hidden chain overtake a confirmed payment?** | the requirement to rise with each confirmation, and to stop rising into a cap |
| **Will a public race drag on?** | each additional block to make the race harder, not easier |

The first is about end-to-end cost.
The second and third are both about race length, differing only in who sets it: the recipient's confirmation policy fixes it in one case, and either side can extend it in the other.
They are worth keeping apart, because a curve can pass one and fail another.

### Cost

Parking's practical value is that holding a competing chain alive to maintain a split requires sustained hashpower, and the power requirement falls as the parking penalty falls.
The lock-in depth fixes how long the maximum requirement lasts: at 2400 ticks an attacker must hold their share for roughly forty minutes; at 240 ticks, roughly four.
The same success probability at one tenth the price is not the same security.
This eliminates CHIP-1, whose end-to-end probability curve is otherwise fine.

### Secret reorganisations

A double-spend does not choose its minimum race length; the recipient's confirmation policy does.
The recipient releases at `m-1` confirmations, so the race is at least `m` blocks long and at most the finalization cut-off long, and the only question is whether the attacker can out-produce the requirement at that depth before the target block is finalized.

That needs two things.

First, the requirement must rise with every confirmation, or waiting buys no extra security on top of classic Nakamoto.
This is what eliminates **wip1**: its penalty halves at 1200 ticks, so a payment with 20 confirmations is protected *less* than one with 19.

Second, the protection must be graded across the depths a recipient might plausibly choose, not a step.
Here the flat-fix candidate is instructive: a single half-block for everything below the lock-in, then a jump to the full 2×.
Its penalty never decreases, so the first test passes — but because it is a fixed amount, its *relative* requirement shrinks as the span grows:

| confirmations (60-tick blocks) | flat rule | smooth curve |
|---|---|---|
| 20 | 1.025 × D | 1.25 × D |
| 30 | 1.017 × D | 1.56 × D |
| 39 | 1.013 × D | 1.95 × D |
| 40 | 2 × D | 2 × D |

Every policy short of the lock-in gets almost nothing extra, then one extra confirmation doubles the requirement.
A service wanting a twenty- or thirty-minute window — an entirely reasonable policy — sits inside the less protected band.
The smooth curve instead approaches the cap gradually, so the deeper the reorg attempted, the closer the wall sits.

The ramp's shape matters least at the extremes.
At one confirmation every candidate that imposes any positive penalty gives the same answer, because a sub-block penalty rounds up to one extra block; at and beyond the lock-in every candidate has the same 2× rule.
It matters in between.
What shapes a given policy's curve there is not only the penalty at its depth, but how many blocks separate that depth from the 2× threshold and from finalization, since those two distances set how much runway the attacker has to converge.
Convergence improves above-hashpower-threshold attacker's odds, and reduces below-threshold attacker's odds.

### Public races

In an open race neither side has a minimum race length nor a fixed finishing line except finalization, so what matters is whether extending the race helps or hurts the attacker.
If the requirement grows with depth, the side that establishes a lead becomes progressively more entrenched, and the trailing side's rational move is to concede early rather than fight a race whose terms keep worsening.
If it shrinks, dragging it out remains an option.

This eliminates **CHIP-2**, whose flat bands make the requirement fall across each band (the "sawtooth"), and the flat-then-jump candidate, whose requirement is constant across the whole shallow range and then collapses onto the 2× rule on a single block.

<p align="center"><img src="img/parking_required_multiple.png" width="560"></img></p>

**Figure:** Required multiple `E/D = 1 + P/D`, the quantity the acceptance test actually constrains.
CHIP-3 rises monotonically toward 2; CHIP-2 sawtooths across its bands; the flat-then-jump candidate decays across the shallow range and then steps; wip1 dips at `d = 1200`; CHIP-1 sits at 2 from its early lock-in.

## The shallow end: keeping ties decided by work

The base rule is that most work wins, with first-seen breaking a tie.
Two blocks sharing a parent also share the parent's target — ASERT derives it from the parent's timestamp — so they carry identical work, and a depth-1 race is an exact tie: a challenger needs a full block of extra work, never parity.
That margin is what stops ties being settled by luck.

It was free under Bitcoin's original DAA, where difficulty was constant across the 2,016-block window.
cw-144 made difficulty adjust every block, and ASERT kept it that way: siblings still tie, but once a one-behind tip catches up the two equal-height tips have different parents and may carry different work, so parity stops meaning "tie" and drift alone can flip a tip.
The legacy rule's shallow tiers — half a block, half a block, one block — are plausibly an attempt to restore that margin.
That is an inference about function, not a documented intent.

A curve whose shallow penalty is zero or negligible loses it again.
**wip1** has no penalty below 600 ticks, so the first ten one-minute blocks of a divergence are unprotected and drift decides.
The unsaturated parabola fails for the same reason: at two blocks its penalty is about `W/200`, which a timestamp deviation of roughly twenty minutes can clear — well inside the reachable window.

Restoring the margin by comparing ticks directly — requiring `T(comp) > T(def)` — was considered and set aside: it is a schedule-dependent comparison rather than a work penalty, and belongs in a tip-selection proposal of its own.

The saturated parabola keeps a floor of `D/16`, which at the shallowest parked depth is `W/8`.
That is enough: clearing it requires 6.25% more work across the span, which under ASERT needs about four hours of timestamp drift, whereas the reachable window is bounded by a median-time-past floor of about five minutes and a future-time-limit ceiling of two hours — just over two hours in total, well short of four.
Drift cannot reach it, so the tie is settled by work — which is all the shallow end has to do.

## The sanity check

The fork-matching model asks a fourth question: given an attacker with a sustained share of hashpower, what is their probability of success?
Parking *helps* the attacker in this model, because the 2× tolerance lets a split survive while behind on raw chainwork.
Every parking rule scores worse than no parking at 50% hashpower; that is the price of the maintenance floor, not a regression.

Read that way, it confirms rather than ranks:

| 1-minute chain | success at 50% hash | hashpower for 10% success |
|---|---|---|
| today's rule, rescaled (CHIP-1) | 47% | 36% |
| no parking | 8% | 51% |
| CHIP-3 | 22% | 46% |

No candidate is worse than today, and the rescaled ones are stronger.
The spread among the rescaled curves is small — much smaller than the gap to no parking — which is exactly why the decision rests on the questions above rather than on this model.
The model holds hashpower fixed and integrates a race; it has no term for how long that hashpower must be rented, which is the cost question, and no term for deterrence, which is the race question.

<p align="center"><img src="img/fork_attack_plot_all.png" width="560"></img></p>

**Figure:** Fork-matching success for all five candidates, at depth-consistent finalization (100 one-minute blocks against 10 ten-minute blocks).
The parking curves sit above the no-parking pair throughout the middle of the range, which is the model telling on itself: it measures split maintenance, not overall security.

### Double-spend configurations

The same model run for three confirmation policies, included for completeness.
The first holds the count fixed and is the wall-clock trade-off of faster blocks rather than a property of the penalty shape; the other two scale the count to preserve wall clock, which is the policy-equivalent comparison.

<p align="center"><img src="img/double_spend_plot_1_1_all.png" width="560"></img></p>

**Figure:** Confirmation count held fixed at 1 (no scaling).

<p align="center"><img src="img/double_spend_plot_1_10_all.png" width="560"></img></p>

**Figure:** Scaled to equal wall clock: 1 × 10-minute against 10 × 1-minute confirmations.

<p align="center"><img src="img/double_spend_plot_10_100_all.png" width="560"></img></p>

**Figure:** Scaled at ten confirmations: 10 × 10-minute against 100 × 1-minute.

## Why this curve

Three anchors carry the old rule's intent: no penalty at zero depth, half a block at depth 2 (1200 ticks), the full 2× at depth 4 (2400 ticks).
The lowest-order curve through them is the parabola, `P/D = (d/2400)²`, held flat below 600 ticks at its own value there (`D/16`) so the shallow end never reaches zero.

Two further properties fall out and matter more than the elegance:

- **It reads only two numbers**, the span's work `D` and its depth `d`.
  The step rules need a block's worth of work and a block's interval, which have no clean meaning for a span that straddles the activation boundary — the launch-day case.
- **It is smooth everywhere**, so no confirmation policy sits on a cliff edge.

One legacy artefact is worth a footnote: on a 600-tick chain the old rule's depth-3 penalty sat exactly on a whole block of work, so a hair of difficulty drift decided whether the fork needed four blocks or five.
The parabola puts that depth comfortably between one and two blocks.
This only matters for a 600-tick chain, which is not the one being deployed, so it is a remark rather than an argument.

## Verdict

| candidate | cost | secret reorg | public race | shallow tie | needs only `D`, `d` |
|---|---|---|---|---|---|
| CHIP-1 | **fails** (4 min lock-in) | yes | yes | yes | no |
| wip1 | yes | **fails** (penalty halves) | **fails** | **fails** (no floor) | no |
| CHIP-2 | yes | yes | **fails** (sawtooth) | yes | no |
| flat-then-jump | yes | **fails** (ungraded) | **fails** (cliff) | yes | no |
| **CHIP-3** | yes | yes | yes | yes | yes |

Each rejection has a distinct cause, and none of them is "it is weaker against an attacker" — on the one model available, all the rescaled candidates are comparable and all improve on today.
The choice is about *where the protection sits*, *whether it is graded*, and *whether the shallow end survives drift* — not about the size of the final number.

Note:

- A tick-tallness rule (`T(comp) > T(def)`) was considered as a means to have the 1-block hysteresis.
  It was quickly dismissed as it is a schedule-dependent comparison rather than a work penalty, and offers no benefit over the saturated approach.

## Appendix

- Shape tables and plots: `./extras/unparking/unparking.py --tables`.
- Attack numbers: `./extras/stone/stone_all_attacks.py --parking all`.
- The deployed rule needs `(D, d)` only; the block-work and interval arguments in the reference exist for the rejected curves.
