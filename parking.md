# Rationale: Block Unparking Penalty

Parking holds back a chain that would reorganize more than one block of the active tip; unparking accepts it once it out-works the tip by a penalty.
The rule is specified in [Block Parking and Unparking](./readme.md#block-parking-and-unparking).

Today's rule is keyed on block count: half a block of extra work at depths 1 and 2, one block at depth 3, the whole defending span from depth 4.
Kept as is on 1-minute blocks, its tiers would fall at 1, 2, 3 and 4 minutes instead of 10, 20, 30 and 40, so a rule keyed on ticks had to be chosen.
This document records the search: the criteria, the shapes that were tried, how each scores, why the CHIP specifies a flat 1/8 ratio with the full-span cap at 2,400 ticks, and what that costs.

Notation: `d` is the divergence depth in ticks and `m` the same depth in blocks, `D` the defending chain's work since the fork, `E` the competing chain's, `P` the penalty in `E > D + P`, `W` one block's work, and `ρ` one tick's work, so `D = ρd` at constant difficulty.
The lead is the number of blocks the competing chain needs beyond the defender's `m`.

## Criteria

The earlier evaluation, which selected a parabolic ramp, used five criteria: the lock-in depth, a requirement that rises with each confirmation, a requirement that never falls with depth, the shallow tie, and the rule's inputs.
It did not consider partition healing.
It also treated grading with depth as a goal in itself, without measuring what grading costs, and used the attack models as a sanity check only.
The refined criteria are each a property that can be checked:

| | criterion | measured by | kind |
|---|---|---|---|
| a | One-block tie-break hysteresis: a depth-2 tie is settled by work, not by timestamp drift | `P/D` at two blocks, as the ASERT timestamp deviation that would clear it, `172,800 × log2(1 + P/D)` seconds, against the reachable window of roughly 1,100 seconds | rule |
| b | No weakening against deep reorganizations, and no earlier lock-in | depth from which `P = D`; today 2,400 ticks | rule |
| c | The requirement never falls with depth | `(D + P)/D` non-decreasing in `d` | rule |
| d | Accidental escalation: ordinary orphan races resolve before more than a one-block lead is needed | first depth `m` needing a lead above 1; a mutual tie at depth `m` takes `m - 1` deliberate refusals, so at equal hashpower the race gets there with probability `0.5^(m-1)` | rule |
| e | Chain split by fork matching | Fork-matching race: attacker success at 50% hashpower, and hashpower for 10% success | model |
| f | Double spend at confirmation counts of equal expected waiting time | double-spend race, 1 confirmation at 10 minutes against 10 at 1 minute: hashpower below which the candidate beats today | model |
| g | Partition healing | partition model: longest partition for which the candidate ends in conflicting finalization less often than today, at 50/50 and 60/40 | model |
| h | Simple, exact arithmetic | inputs read; operations needed on the work values | rule |

"Rule" rows are arithmetic on `P`; "model" rows are results of a model.
The fork-matching race (the drip attack of [Stone](https://github.com/bitcoin-unlimited/BUwiki/blob/master/autofinalization_parking.md), followed block by block; [security.md](./security.md#security-against-parking-chain-split)) and the double-spend race hold the attacker's hashpower share fixed and count every block as equal work. Fork matching ends at finalization with both gates, the depth (10 blocks at 10 minutes, 100 at 1 minute) and two hours of age; the double-spend comparison of the candidates ends at the depth gate.
In the double-spend race the attacker wins once the honest chain has reached the recipient's wait and he holds the blocks the rule asks at the honest chain's depth ([security.md](./security.md#the-double-spend-race)).
The abandonment test is keyed on the fork for every rule. The figures are the attacker's chance from the moment he has the first block of a fork. Stone's own recursion, which this file used up to v1.1.0, counts from the tip and so includes the chance that he does not get that block (0.40 for today's rule at 50% hashpower under the fork convention, 0.48 as he published it, keyed on the main chain); `--fork-model stone` reproduces them.
The partition model cuts the network in two for a given time, then lets each side re-test the other's chain under the parking rule until one switches or both finalize (6,000 ticks and 2 hours); at reconnection both tips are delivered once, and only the side behind on work re-tests then.
It has constant hashpower, equal work per block and no difficulty adjustment (50,000 trials per cell; standard error at most 0.22 points), so its percentages compare rules and are not forecasts.

## Candidates

Every candidate is for the 1-minute chain and applies `P = D` from its lock-in.
The mode name reproduces the candidate in the scripts.

| candidate | mode | `P` below the lock-in | intent |
|---|---|---|---|
| unscaled tiers | `chip1` | `W/2` at 1–2 blocks, `W` at 3; lock-in at 4 blocks (240 ticks) | today's rule run unchanged |
| window-halving port | `wip1` | `0` below 600 ticks, `ρd/2` to 1,200, `ρ(d − 600)/2` to 2,400 | today's code with depth read as `floor(d / 600)` |
| tick-scaled tiers | `chip2` | `30ρ` below 600 ticks, `300ρ` to 1,800, `600ρ` to 2,400 | today's values with the thresholds re-keyed to ticks, plus `30ρ` below 600 ticks |
| fixed half block | `halfblock` | `30ρ` | today's shallowest tier, half a block, held to the lock-in |
| flat ratio 1/32 | `flatratio32` | `D/32` | the same idea as a ratio of the span |
| **flat ratio 1/8** | `flatratio8` | `D >> 3` | **the CHIP's rule** |
| parabola | `chip3` | `D × clamp(d, 600, 2400)² / 2400²` | `(d/2400)²` of the span: half a 10-minute block's work at 1,200 ticks and `D` at 2,400, floored at `D/16` below 600 |
| linear ramp | `chip4` | `D × max(32 × (min(d, 2400) − 1500), 900) / 28,800` | `D/32` up to about 1,500 ticks, then linear through today's depth-3 value to `D` |

<p align="center"><img src="img/parking_penalty_all.png" width="560"></img></p>

**Figure:** Penalty `P` against divergence depth, in units of `ρ`.
Today's rule (blue) exists only at the dots; the CHIP's rule is the thick red line.
The unscaled tiers reach `P = D` at `d = 240`; every other curve reaches it at `d = 2400`.
The tick-scaled tiers lie on today's line from 600 ticks on, and the fixed half block, the 1/32 ratio and the linear ramp are hard to separate below 1,500 ticks.

<p align="center"><img src="img/parking_required_multiple_all.png" width="560"></img></p>

**Figure:** Required multiple `(D + P)/D`, the quantity the acceptance test constrains.
The two flat ratios are level at 1.125 and 1.031 and step to 2; the parabola and the linear ramp rise to 2; the tiers saw-tooth; the window-halving port drops at `d = 1200`; the fixed half block decays toward 1 before the step.

## Evaluation

| candidate | a: `P/D` at 2 blocks (drift to clear) | b: lock-in, ticks | c: never falls | d: first `m` with lead above 1 (lead) | e: success at 50% / hashpower for 10% | f: beats today below | g: beats today up to, 50/50 / 60/40 | h: inputs; operations |
|---|---|---|---|---|---|---|---|---|
| today, 10-minute chain | 1/4 (15.5 h) | 2,400 | no | 3 (2) | 0.5693 / 28.57% | | | count, `W` |
| unscaled tiers | 1/4 (15.5 h) | 240 | no | 3 (2) | 0.5670 / 34.48% | 67.70% | never / never | count, `W` |
| window-halving port | 0 (none) | 2,400 | no | 10 (6) | 0.3167 / 42.46% | 56.98% | never / never | `d`, `W` |
| tick-scaled tiers | 1/4 (15.5 h) | 2,400 | no | 10 (6) | 0.2974 / 43.39% | 54.93% | never / 60 to 85 min only | `d`, `W` |
| fixed half block | 1/4 (15.5 h) | 2,400 | no | 40 (41) | 0.1779 / 47.27% | 45.06% | 80 / 90 min | `d`, `W` |
| flat ratio 1/32 | 1/32 (2.1 h) | 2,400 | yes | 32 (2) | 0.1838 / 47.05% | 45.25% | 80 / 90 min | `D`, `d`; shift, add |
| **flat ratio 1/8** | **1/8 (8.2 h)** | **2,400** | **yes** | **8 (2)** | **0.2404 / 45.37%** | **48.76%** | **70 / 90 min** | **`D`, `d`; shift, add** |
| parabola | 1/16 (4.2 h) | 2,400 | yes | 12 (2) | 0.2831 / 42.81% | 50.51% | never / 20 min | `D`, `d`; multiply, divide |
| linear ramp | 1/32 (2.1 h) | 2,400 | yes | 26 (2) | 0.2172 / 45.54% | 46.30% | 40 / 50 min | `D`, `d`; multiply, divide |

Lower is better in the first figure of column e, higher in its second and in f and g; `m` is in blocks, so today's 3 is 30 minutes and the candidates' `m` is minutes.
For today and the unscaled tiers the "no" in column c comes from the depth-1 tier (1.5), which is never parked; from depth 2 their multiple rises (1.25, 1.333, 2).
The grid of the partition model is 20 to 120 minutes, in 5-minute steps from 60 to 100 and 10-minute steps elsewhere.
At a 70/30 split every candidate except the unscaled tiers is below today at every duration examined.
With no parking the 1-minute chain scores 0.1019 / 49.95% in column e.

**Unscaled tiers.**
The lock-in moves from 40 minutes to 4.
That gives the best double-spend figure, because a 10-block embargo is already past the lock-in, and little else: fork matching equals today's from about 52% hashpower, a two-block lead is needed from the third minute (25% for an even race), and 78.04% of even 20-minute partitions end in conflicting finalization against today's 0.28%.

**Window-halving port and tick-scaled tiers.**
The port has no penalty below 600 ticks, so a divergence shorter than ten blocks is left to drift.
The tiers' requirement falls inside each band and the port's drops at 1,200 ticks; both jump to a six-block lead at the tenth block, and both are worse than today in an even partition at every duration.

**Parabola and linear ramp.**
Both pass a to d, and on the criteria considered earlier the parabola passed all five.
Their grading is what fails criterion g: the lead that a healing partition has to produce grows through the range below the lock-in.
At 30 blocks it is 17 for the parabola and 11 for the linear ramp, against 4 for the flat 1/8 ratio.
The parabola is worse than today at every duration examined at 50/50 (9.09% against 1.52% at 30 minutes and 72.59% against 15.64% at 60); the linear ramp from 50 minutes at 50/50 and 60 at 60/40.
Without its `D/16` floor the parabola also fails criterion a: at two blocks `P/D = (120/2400)² = 1/400`, which 622 seconds of drift clears.

**Fixed half block and flat ratio 1/32.**
These score best in e and g and worst where a penalty is supposed to act: a one-block lead suffices until the 40th and the 32nd block, so against a double spend they add little to no parking (success at 50% hashpower 0.7832 and 0.7753 for 1 against 10 confirmations; 0.8664 with no parking, 0.6730 for the 1/8 ratio, 0.6322 today; here and in the figures of this file the race ends at finalization's depth gate).
The fixed half block also fails c and needs a block's work, which has no clean meaning for a span that straddles activation.

<p align="center"><img src="img/fork_attack_plot_all.png" width="560"></img></p>

**Figure:** Fork-matching success, fork convention.
Today's rule is the upper solid blue line, and the unscaled tiers (dotted) join it from about 52% hashpower.
The other seven candidates lie between 0.18 and 0.32 at 50% hashpower, most of them between the two dashed no-parking curves (0.10 and 0.30 there); the CHIP's rule is the thick red line.
Above about 88% all curves coincide.

<p align="center"><img src="img/double_spend_plot_1_10_all.png" width="560"></img></p>

**Figure:** Double spend at confirmation counts with the same expected waiting time: 1 confirmation at 10 minutes against 10 at 1 minute.
The candidates fan out between 40% and 70% hashpower, the unscaled tiers far to the right; the fixed half block and the 1/32 ratio are one line.
The CHIP's rule (thick red) crosses today's (solid blue) at 48.76%.

Two further double-spend figures separate less.
With the confirmation count held at 1 ([figure](img/double_spend_plot_1_1_all.png)) no candidate is visibly better than today: the unscaled tiers coincide with it up to about 48% hashpower, and the rest lie together above it.
At 10 against 100 confirmations ([figure](img/double_spend_plot_10_100_all.png)) all eight candidates are a single line, because a 100-block embargo is past every candidate's lock-in; they cross today's curve at 66.90% (66.81% with the aging gate on the real clock, as in the Costs table below).

<p align="center"><img src="img/partition_split_all.png" width="840"></img></p>

**Figure:** Share of partitions ending in conflicting finalization, by duration, at three splits.
Today is the solid blue line with round markers and the CHIP's rule the solid red line; the earlier candidates are all dashed and differ by color only.
At 50/50 and 60/40 the fixed half block and the 1/32 ratio run at or below the CHIP's rule and merge with it from about 100 minutes, and every 1-minute curve ends above today's.
At 70/30 all 1-minute curves except the unscaled tiers stay below today's.

## The Choice

Three candidates beat today on g beyond an hour at both splits: the fixed half block and the two flat ratios.
The fixed half block fails c and h, and the 1/32 ratio leaves a one-block lead sufficient until the 32nd block.
The CHIP specifies the 1/8 ratio.
From the rule:

- **Tie-break.** At two blocks the penalty is `D/8`; clearing it takes 29,363 seconds (8.2 hours) of timestamp deviation, about 27 times the reachable window.
- **Lock-in.** `P = D` from 2,400 ticks, as today.
- **Monotone.** The required multiple is 9/8, to within one unit of work, and then 2.
- **Escalation.** The lead is `1 + floor(m/8)`: one block through the 7th, two from the 8th (`0.5^7 ≈ 0.78%`), whatever the block interval.
- **Arithmetic.** `E > D + (D >> 3)` reads `D` and `d` only, is exact, and needs no multiplication, division or widening; it has no block count or block work in it, so it is defined for a span that straddles activation.

From the models:

- **Fork matching.** Success at 50% hashpower is 0.2404 against today's 0.5693, and 10% success needs 45.37% hashpower against 28.57%; the curve is never above today's.
- **Double spend.** At confirmation counts with the same expected waiting time it beats today below a crossing hashpower, given under Costs.
- **Partitions.** It beats today up to 70 minutes at 50/50 (10.15% against 15.64% at 60 minutes), up to 90 minutes at 60/40, and at every duration to 120 minutes at 70/30; it is worse from 75 and 95 minutes at the first two (see Costs).

Against the 1/32 ratio it has four times the penalty (drift 8.2 against 2.1 hours), asks for a second block of lead from the 8th block instead of the 32nd, and moves the double-spend crossing from 45.25% to 48.76%; it gives up 0.06 in column e and ten minutes at 50/50 in column g.

The flat shape gives up grading below the lock-in.
The requirement is 1.125 × `D` at every depth short of 2,400 ticks, where the parabola asked 1.25 × `D` at 20 minutes and 1.56 × `D` at 30, and the lead steps from 5 blocks at `m = 39` to 41 at `m = 40`.
This was accepted because every graded candidate heals partitions worse than today from 50 minutes at the latest, and the step is at the lock-in, where today's rule has it too.

## Costs

**Long partitions heal worse than today when the weaker side holds more than about one third of the hashpower.**
At 50/50 the rule is worse from 75 minutes (28.31% against 26.41%), and at 100 and 120 minutes it is 88.37% and 99.51% against 44.78% and 56.81%.
At 60/40 it is worse from 95 minutes (39.50% against 30.34%) and reaches 83.62% against 41.68% at 120.
This follows from the gap between the 2,400-tick lock-in and 6,000-tick finalization: once the weaker side's own chain is past the lock-in, the other side needs more than double its work, a lead of 41 blocks or more at 1-minute blocks against 5 or more today.
Staying under today's curve there would require moving the lock-in closer to finalization; the 40-minute mark is kept deliberately.
Once the weaker side is past the lock-in, the share that matters is about one third.
At 240 minutes a weaker side with 40%, 33.3% and 30% of the hashpower ends in conflicting finalization 97.32%, 36.23% and 6.31% of the time, against today's 66.57%, 38.84% and 25.46%; the two rules cross between 33.3% and 35%.
No share is safe once the partition outlasts the weaker side's own finalization, about `101 / share` minutes: at 30% and 360 minutes, 76.02% against today's 53.63%.

**Double spends are worse than today above a crossing hashpower.**

| confirmations, 10-minute vs 1-minute | 1 vs 10 | 2 vs 20 | 3 vs 30 | 4 vs 40 | 5 vs 50 | 6 vs 60 | 10 vs 100 |
|---|---|---|---|---|---|---|---|
| better than today below | 48.76% | 49.99% | 48.60% | 66.45% | 66.52% | 66.58% | 66.81% |

At 50% hashpower and 1 against 10 confirmations the attacker succeeds 0.6730 of the time against today's 0.6324; from 4 against 40, where both rules ask for double work, the crossing is near two thirds.
At 67% the rule is worse at every pair: 0.998 or more up to 3 against 30, where today gives 0.87 to 0.93, and 0.82 against 0.79 at 4 against 40.
At the same confirmation count (1 against 1) it is worse at every hashpower where the two differ, 0.8488 against 0.6324 at 50%; every candidate that keeps the lock-in at 40 minutes is above today here, and the unscaled tiers, locked in at 4 blocks, match it only up to about 48% hashpower.
These are the figures of [security.md](./security.md#double-spend-today-versus-the-chips-rule), with finalization's aging gate on the real clock. The comparison of the candidates among themselves (criterion f and its figures) ends the race at the depth gate; the two models differ by more than 0.001 only above half the hashpower. The CHIP's crossing, 1 against 10, lies below it; the four crossings above 50% in column f (unscaled tiers, window-halving port, tick-scaled tiers, parabola) are depth-gate figures.

**Any parking rule makes fork matching easier than no parking.**
On the 1-minute chain the rule gives 0.2404 at 50% hashpower against 0.1019 with no parking; today's gives 0.5693 against 0.2953 on the 10-minute chain.

**The shallow penalty is a smaller share of the span.**
Below the lock-in the rule asks for 12.5% more work, where today asks for 25% at depth 2 and 33% at depth 3.
More than a one-block lead is first needed at the 8th minute instead of the 30th.

## Reproduction

From the repository root (numpy and matplotlib):

```sh
./extras/unparking/unparking.py --curves all --suffix _all --tables   # shape figures; columns a to c
./extras/stone/stone_all_attacks.py --bch-parking chip1 --parking all --suffix _all --out-dir img   # columns e, f; fork and double-spend figures
./extras/stone/stone_all_attacks.py --no-plots   # today against the CHIP's rule: fork matching under Costs
./extras/races/double_spend.py                   # today against the CHIP's rule: the double-spend crossings under Costs
./extras/unparking/partition.py --parking all --heal-delivery --suffix _all --img-dir img   # column g; partition figure
./extras/unparking/partition.py --by-share --heal-delivery --cut-shares 50 40 35 33.3 30 --durations 240 360 --no-plots   # partitions by share under Costs
```

The fork convention is the default; `verify_stone` checks Stone's published values, the parking ones under the main-chain convention, before any figure is written.
Leads (column d) are `penalty_blocks(m) − m` in the Stone script.
Drift values are `172,800 × log2(1 + P/D)` seconds, with 172,800 the ASERT half-life.
