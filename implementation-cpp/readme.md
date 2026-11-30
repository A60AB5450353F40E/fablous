# Reference Implementation (C++)

Stand-alone C++20 reference for every rule this CHIP changes, consensus and weakly subjective alike (parking, finalization and the future time limit included).
Not a node: no Script, no P2P, no storage, no chain selection. It exists for the integer arithmetic — the DAA exponent, ABLA's `muldiv` chain and the subsidy truncation order each have one correct answer that prose cannot fix, so the code is the answer and the Specification defers to it.

```bash
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

CMake 3.16+, C++20. CLI11 v2.6.2 and nlohmann/json v3.11.3 are fetched by
`FetchContent`, so the first configure needs network access.

## Files

| File | Contents |
|---|---|
| `block_ticks.{h,cpp}` | four tick-mapper accessors, schedule validation |
| `subsidy_ticks.h` | chunk-keyed halving schedule, era geometry, totals |
| `asert_ticks.{h,cpp}` | tick-aware ASERT; `asert_common.h` is its 256-bit arithmetic |
| `abla_ticks.{h,cpp}` | interval-aware ABLA, including the closed-form lookahead |
| `timelock_ticks.h` | height-mode locktime, sequence, coinbase maturity |
| `parking_finalization_ticks.h` | parking ratio and unpark threshold, finalization gate and walk |
| `ftl.h` | header timestamp bound: legacy arm, transition floor, 720-second limit |
| `bip34.h` | coinbase shape rule, named-txid ban |
| `sha256.h` | stand-alone SHA-256, used by the tests only |

`abla_legacy` is verbatim BCHN code, kept so the tick-aware ABLA can be diffed against it and driven in lockstep. ASERT has no such copy; `asert_ticks_test` verifies it against BCHN's own golden vectors, where the interval ratio degenerates to a multiply by one at the base interval.

## Tests and tooling

Every `*_test.cpp` except `blockchain_test.cpp` is a self-test by default and a JSON generator under
`--generate`, which re-verifies the reference against hand-derived pins and
refuses to emit on mismatch. Output layout and what each suite covers are in
[../tests/readme.md](../tests/readme.md).

`abla_pins.py` is an independent Python re-derivation, `abla_cli` drives ABLA
interactively, `abla_equiv` re-runs a pinned vector under a finer schedule, and
`dump_chain.py` prepares the sidecars `blockchain_test` needs.

## Conventions

- Integers in generated JSON are decimal strings, so 64-bit values survive a
  consumer that parses numbers as doubles. The exceptions are Unix times and
  durations (`ftl.json`, `parking_finalization.json`) and the integer fields of
  `asert.json`, and in the `abla_equiv` vectors (`tests/abla/config1-*.json`)
  the configuration parameters, ticks, `tau`, `cn`/`bn` and the deviation
  statistics (`min`, `max`, `mean`, `meanAbs`, `maxAtCn`, `count`);
  these are JSON numbers and all fit a double. Chainwork is 64-char hex.
- Where a vector carries both a bound and a drive, `expected` is the bound under
  equality and `legacyExact` the drive under `>=`.
- The schedule constructor throws on a malformed schedule, but that is a
  reference choice, not a consensus requirement — the header says so.
- `CbShape` has no default member initializers on purpose: an under-specified
  call site warns rather than silently meaning `nSequence = 0`.
- `ftl.h` takes the node's clock as an argument and never reads one. It is
  `constexpr` and pure, so the same header serves a validator, a test, and
  `getblocktemplate`'s `maxtime`.
- The parking arm is arithmetic on two numbers, span work and tick depth. It has
  no notion of a block's work or a block's interval, which is what keeps a span
  straddling activation well defined.
