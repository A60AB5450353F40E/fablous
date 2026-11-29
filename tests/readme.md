# Test Cases

One committed vector suite per consensus module, plus two cross-checks and a full-chain replay.

Pinned fields do not share a name across files. Most are called `expected*`, but
`ftl.json` pins `maxTime`, `validTimestamps` and `probes[].valid`; `subsidy.json`
pins `subsidySats`, `halvingsCount` and `totalSats`; `parking_finalization.json`
pins `penalty`, `requiredWork`, `slackVsThreshold` and `accept` in `parking`, and
`candidate` and `finalizedBlock` in `finalization`; the `validation` rows of
`ticks.json` and `abla_ticks.json` pin `accept`.
Every pin is hand-derived, bar the ASERT wrapper row and the testnet-half-life ASERT rows that the generator labels reference output, and the reference is checked against it and never the other way round, and every generator
refuses to emit on any mismatch.
Fields the file does not pin — per-step
after-states, derived maxima, `configs` echoes, `cumulativeSats` — are
reference-computed conveniences.

## Suites

| Suite | Binary | Pins |
|---|---|---|
| ticks mapper | `ticks_test` | four accessors, schedule validation, saturation |
| ABLA identities | `abla_ticks_test` | scaling, rate identities, edges, lookahead |
| ABLA equivalence | `abla_equiv` | split blocks vs a pinned 600-tick base |
| ABLA cross-check | `abla_pins.py` | independent Python re-derivation |
| ASERT | `asert_ticks_test` | BCHN golden vectors, tick identities, wrapper |
| timelocks | `timelock_ticks_test` | locktime, sequence, maturity, exemption |
| parking, finalization | `parking_finalization_ticks_test` | ratio and threshold, seam straddles, finalization walk |
| future time limit | `ftl_test` | three arms, dead second, seam pair, exhaustive sweep |
| subsidy | `subsidy_ticks_test` | era structure, totals, shortfall table |
| BIP-34 | `bip34_test` | shape domain, gates, census, named txid |

```bash
# run from implementation-cpp/
for t in ticks_test abla_ticks_test asert_ticks_test timelock_ticks_test \
         parking_finalization_ticks_test ftl_test subsidy_ticks_test bip34_test; do
    ./build/$t || exit 1
done
python3 src/abla_pins.py --json ../tests/abla/abla_ticks.json
```

Generators write to stdout, or to the path given with `--out`; `implementation-cpp/generate_test_vectors.sh` writes them under `tests/<suite>/<name>.json` in the repository.

## Caveats worth knowing before reading a vector file

- **The reject rows are not conformance targets.** They record this reference's
  construction-time checks. An implementation that accepts a non-conforming
  schedule voids the guarantees of the mechanisms depending on it rather than
  producing an invalid consensus state, so a consumer should not score an
  implementation on those rows.
- **ABLA lookahead rows carry two numbers.** `expected` is the closed-form bound
  and must be reproduced exactly; `legacyExact` is the deployed per-block drive
  and no implementation may return less than it. Comparing them as equals is a
  category error, which is why they are separate fields.
- **The equivalence files are development artifacts, not regenerated pins.**
  The 13 `config1-*` files in `tests/abla/` were produced by `abla_equiv`
  during development, to verify the tick-aware ABLA against BCHN's published
  `abla_test_vectors`: each takes one of those pre-existing 600-tick vectors
  as its base, re-runs it under a finer schedule, and records the deviation.
  The base vectors are BCHN's, not shipped here; `generate_test_vectors.sh`
  regenerates the identity suites but not these.
- **The parking suite covers one of two arms.** Its vectors describe a
  defending branch that already contains `H_a + 1`. A branch still at or
  below `H_a` takes the legacy count-keyed penalty, which the CHIP
  specifies normatively as a pre-existing rule, restated for convenience
  with BCHN v29.2.0 designated authoritative; upstream's coverage is
  `abc-parkedchain.py` at that tag.
- **`bip34` has no per-census-row vectors.** The shape rule never reads the
  coinbase script, so one vector per census row would assert the same boolean
  192,401 times. That coverage is `extras/bip-34/census_sweep.sql` instead.
- **The `timelock` time-mode rows gate the coinbase exemption by height while
  holding `blockTime` constant.** A node derives both from the same
  median-time-past, so a consumer must set its activation gate separately from
  the cutoff it passes; the rows that pin the exemption therefore use an
  `nLockTime` far above any cutoff a chain can have near the upgrade.
- **Every `ftl` vector treats the clock as an input.** The vectors pin the
  function, not where a node gets its time from. Correctly-clocked nodes differ only by their own clock error; the subjectivity is in the clock, and it is a caller property.
- **The vectors are frozen; hand-transcription is a conformant way to consume
  them.** A node may hard-code the rows as compiled tables rather than load the
  JSON at build or test time — the same posture as BCHN's existing
  `calculate_args` golden table. A transcription SHOULD pin each suite's row
  count, keep the JSON row names as comments beside the copied rows, and
  document deliberate omissions rather than drop rows silently: for example,
  the ASERT `wrapper_min_600_below` row is redundant given
  `wrapper_min_600_at` and `wrapper_min_600_above`, which together pin the
  strict `>` threshold uniquely, and `wrapper_testnet_halflife_fast` carries
  no independent golden. Completeness is checked once per specification
  version against the regenerated files, in this repository, not in a node's
  build.

## Full-chain replay

`blockchain_test` replays a raw block stream against the reference and fails if
any block disagrees. It is the only test driven by chain data rather than by
hand-derived expectation, and it is sharpest on ABLA: the state comparison is an
equality, not a bound, so a mistake in any single interval-scaled term surfaces
at the first block where the interval differs.

It starts from a checkpoint, which must supply the tip's ABLA state, the 11-block
MTP window, and the prevouts of every coin funded before the checkpoint and spent
inside the range. `dump_chain.py` collects all of it and writes a ready-to-source
env file plus the matching command line.

Measured on tempnet, 2026-10:

| Quantity | Value |
|---|---|
| Blocks verified | 21,583 (heights 327,900..349,482) |
| Activation | height 327,988, tick 196,792,800 |
| Interval change | 327,989, tick 196,792,860 |
| ABLA and header rows compared | 21,583 each |
| Subsidy total | 5,596,000,000,000 sats |
| Fees resolved | 489,305,902 sats, no unresolved inputs |
| Timelocks | 293,290 checked, 21,494 coinbase-exempt, 0 skipped |
| Failures | 0 |

The 89:21,494 split between 600-tick and 60-tick blocks makes the subsidy total
independently checkable: no halving boundary was crossed, so it must equal
`89 × 2.5e9 + 21,494 × 2.5e8`, and a schedule seeded one block off at activation
misses it by 22.5 BCH.

**One caveat.** Tempnet was mined under the earlier three-arm shape rule and
under a locktime-enforcing coinbase predicate. Both current rules are strictly
looser — the fourth arm is one more conjunct, and the exemption only relaxes
finality — so a coinbase valid under the tighter rule cannot violate the looser
one. Passing is therefore partly forced by monotonicity. It shows that the current rules reject none of the 21,583 blocks; the loosened conditions are pinned by
`bip34_test` and by `timelock_ticks_test`'s coinbase vectors instead.

What the replay does not check: Script and VM execution, sigchecks, parking and
finalization (linear replay has one tip), the future time limit (it is evaluated
against the validating node's own clock, which a replay has no access to — its
arithmetic is pinned by `ftl_test` instead), and orphaned blocks (only the active
chain is dumped). The orphaned blocks the replay skips are counted separately:
per-chunk chain statistics and the stale-tip census from the same tempnet runs
are in [extras/tempnet](../extras/tempnet/readme.md).
