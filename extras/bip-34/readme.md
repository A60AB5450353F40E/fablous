# BIP-34 Coinbase Collision Audit

Audit behind the BIP-34 coinbase collision-mitigation rule in [CHIP-2025-03](../../readme.md#coinbase-transaction-block-height-commitment-bip-34).

## Provenance

The full pre-BIP-34 coinbase dataset was produced by [aggi](https://gitlab.com/0353F40E/aggi), a Bitcoin Cash aggregates indexer that indexes the chain into SQLite and runs configurable crunchers over every block.
The `coinbase_info` cruncher extracts, per block: the coinbase script, the first-push script number (`height_push`), total outputs, version, locktime, output count, serialized size, the coinbase input's `nSequence`, and the first output's scriptPubKey.
The full pre-BIP-34 table shipped as `coinbase_info.csv` holds 227,931 rows, one per block from genesis through 227,930.

Independently, the same table is reproducible from BCHN, so aggi's parsing has a second implementation to agree with rather than standing on its own authority.

Independent verification of the *collidable subset*: [darosior's scan](https://gist.githubusercontent.com/darosior/3a5ac0a8d935fa9d3e90310590ca6699/raw/69b87217e9053807d4b1365743ccb5efbb075dcb/cb_dup.md) posted in the [Great Consensus Cleanup Revival](https://delvingbitcoin.org/t/great-consensus-cleanup-revival/710/4) thread.
His dataset ships here as [darosior.csv](./darosior.csv).

## Census scope: int64, loosest rules

The guard must hold under the loosest plausible coinbase-script rules, not just today's.
The coinbase scriptSig is never executed, so Script's integer width and minimality rules do not constrain it; the commitment's only purpose is to encode the block index as bytes, and a future consensus could encode it wider (BCH's Bigger Script Integers CHIP already made Script integers 64-bit) or relax minimality.

The collidable census is every pre-BIP-34 coinbase whose first push names a future height at or beyond BIP-34 enforcement, under that loosest reading. Two conditions, both required:

- `height_push > height` — the named height had not been mined when the coinbase was created, so the coinbase could one day be reproduced byte for byte.
- `height_push >= 227,931` — and that height is one where BIP-34 makes the height push mandatory, so a duplicate would have to commit the same height in the minimal encoding.

Inside the census window the first condition follows from the second, because `height < 227,931 <= height_push`. It is stated and tested anyway, because it is the condition the argument actually turns on. The second condition, by contrast, does real work: it is what excludes the one pre-activation coinbase that is future-dated but names a height below enforcement (height 209,920, pushing 209,921 — see [Shape-rule coverage](#shape-rule-coverage)).

That set is **192,401 rows**.

Under today's rules (minimal, signed int32) the set is **189,023 rows**, matching darosior's scan exactly in both directions.
The 3,378-row difference is entirely pushes of four or more bytes that darosior's signed-int32, minimal-encoding scan excludes: 760 non-minimal encodings (a redundant trailing byte), 433 minimal encodings of negative script numbers (the sign bit is set; their loose unsigned value is >= 2^31), and 2,185 minimal positive encodings whose value does not fit signed int32 (>= 2^31).
By push length: 1,421 five-byte, 1,063 seven-byte, 889 six-byte, and 5 four-byte pushes; the per-opcode breakdown is in section 4 below.

All 192,401 are `version 1`, `locktime 0`, at least 25 BCH of outputs, and carry an input `nSequence` of `0xffffffff`; the minimum output is exactly 25 BCH (2,500,000,000 sats).
3,245 rows sit in \[25 BCH, 50 BCH), all within the minimal int32 set, so a 50 BCH threshold would leave them exposed even under current rules; 25 BCH is exactly tight.

## Constants

- BIP-34 enforcement height, and the census cut: `227,931`. The last block in the census is 227,930.
- 25 BCH = `2,500,000,000` sats.
- 50 BCH = `5,000,000,000` sats.
- Activation height estimate `H_a = 1,003,670` (use the locked-in value).

## Local database

```bash
sqlite3 bip34.db < bip_34.sql
```

This builds `bip34.db` from the shipped CSVs and materializes the helper views `v_bounds`, `v_collidable_superset`, `v_minimal_int32`, `v_gap`, and `v_histogram`.
It prints one integrity line covering the row count, the null-push count and the three view totals; a mismatch there means the import or a view definition drifted.
Sections 1–5 are reproducible against this database; sections 6, 7, and 8 are full-chain queries computed against aggi's complete database (the shipped `coinbase_info.csv` covers only pre-BIP-34 blocks), with their results recorded below.

## Queries and results

### 1. Pre-BIP-34 census

```sql
SELECT COUNT(*)           AS pre_bip34_total,
       COUNT(height_push) AS with_height_push,
       (SELECT COUNT(*) FROM v_collidable_superset) AS collidable_candidates
FROM coinbase_info
WHERE height < 227931;
```

| pre_bip34_total | with_height_push | collidable_candidates |
|---|---|---|
| 227931 | 207082 | 192401 |

### 2. Shape of the collidable superset (the load-bearing check)

For the rule to be sound, every arm must be universal over the set: `non_v1`, `nonzero_locktime`, `below_25bch` and `non_final_sequence` must all be zero.

```sql
SELECT COUNT(*)                          AS candidates,
       SUM(version != 1)                 AS non_v1,
       SUM(locktime != 0)                AS nonzero_locktime,
       SUM(total_sats_out < 2500000000)  AS below_25bch,
       SUM(sequence != 'ffffffff')       AS non_final_sequence
FROM v_collidable_superset;
```

| candidates | non_v1 | nonzero_locktime | below_25bch | non_final_sequence |
|---|---|---|---|---|
| 192401 | 0 | 0 | 0 | 0 |

### 3. Reconciliation with darosior

```sql
-- Our superset minus his set: expected 3,378, all int32-incompatible or
-- non-minimal encodings.
SELECT COUNT(*) AS ours_minus_his FROM v_gap;

-- His set minus ours: expected 0 (he missed nothing).
SELECT COUNT(*) AS his_minus_ours
FROM darosior d
LEFT JOIN coinbase_info ci ON ci.height = d.original_block_height
WHERE ci.height IS NULL
   OR ci.height_push IS NULL
   OR ci.height_push != d.duplicable_block_height;
```

| ours_minus_his | his_minus_ours |
|---|---|
| 3378 | 0 |

### 4. The 3,378 gap by opcode

```sql
SELECT opcode, COUNT(*) AS n
FROM v_gap
GROUP BY opcode
ORDER BY n DESC;
```

| opcode | n | Reason darosior drops them |
|---|---|---|
| 05 | 1421 | 5-byte push: non-minimal or value >= 2^31 |
| 07 | 1063 | 7-byte push: value >= 2^48 |
| 06 | 889 | 6-byte push: non-minimal or value >= 2^40 |
| 04 | 5 | 4-byte push: value in \[2^31, 2^32) |

### 5. Threshold tightness

```sql
-- Minimum output over the full superset: exactly 25 BCH. Rows in
-- [25 BCH, 50 BCH) are all within darosior's minimal set.
SELECT MIN(total_sats_out)                 AS min_total_sats_out,
       SUM(total_sats_out < 5000000000)    AS below_50bch
FROM v_collidable_superset;
```

| min_total_sats_out | below_50bch |
|---|---|
| 2500000000 | 3245 |

### 6. Last coinbase at or above 25 BCH

(full-chain query; run against the aggi database, not the local bip34.db)

The rule never triggers naturally if the last block meeting the threshold is `470,189`.

```sql
SELECT MAX(height) AS last_ge_25bch_height
FROM coinbase_info
WHERE total_sats_out >= 2500000000;

SELECT COUNT(*) AS ge_25bch_after_470189
FROM coinbase_info
WHERE total_sats_out >= 2500000000
  AND height > 470189;
```

| last_ge_25bch_height | ge_25bch_after_470189 |
|---|---|
| 470189 | 0 |

### 7. Template conditions by window

(full-chain query; run against the aggi database, not the local bip34.db)

The exposure argument in [Why the one height is banned by TXID](../../readme.md#coinbase-transaction-block-height-commitment-bip-34) turns on the template part of the forbidden shape — version 1, locktime 0, and a final input sequence — because those are the fields a miner sets before knowing what fees will be offered. The histogram behind the two figures it quotes is not shipped; this query replaces it.

```sql
-- Template part of the shape: every arm except the value floor.
-- Both windows are fixed heights, not offsets from the tip, so a re-cut of
-- the database moves neither.  900069..976326 is the last 76,258 blocks of
-- the census cut (tip 976,326).
WITH w(label, lo, hi) AS (
    VALUES ('300000s',   300000, 399999),
           ('last_76258', 900069, 976326)
)
SELECT w.label                                                       AS window,
       COUNT(*)                                                      AS blocks,
       SUM(c.version = 1 AND c.locktime = 0
           AND c.sequence = 'ffffffff')                              AS template_match,
       SUM(c.total_sats_out >= 2500000000)                            AS at_or_above_25bch,
       printf('%.1f', 100.0 * SUM(c.version = 1 AND c.locktime = 0
                                  AND c.sequence = 'ffffffff')
                         / COUNT(*))                                 AS template_pct
FROM w
JOIN coinbase_info c ON c.height BETWEEN w.lo AND w.hi
GROUP BY w.label
ORDER BY w.lo;
```

Recorded on the current aggi database:

| window | blocks | template_match | at_or_above_25bch | template_pct |
|---|---|---|---|---|
| 300,000–399,999 | 100,000 | 53,762 | 100,000 | 53.8 |
| 900,069–976,326 | 76,258 | 54,301 | 0 | 71.2 |

`at_or_above_25bch` is a self-check on the qualifier, not a statistic: the value arm holds for every block in the first window, where the subsidy alone is exactly 25 BCH, and for none in the second, since nothing after 470,189 pays at least 25 BCH. In the first window the full shape and the template are therefore the same predicate, and past 470,189 the template fields are the only part of the shape a miner can escape. Anything but 100,000 in the first row or a non-zero in the second would mean the qualifier does not hold, and both this table and the prose would need revisiting.

Percentages are rounded to one decimal; the exact matching counts are recorded so a re-cut diffs exactly rather than to a rounding boundary.

### 8. BIP-54 coinbase stamps

(full-chain query; run against the aggi database, not the local bip34.db)

```sql
-- nLockTime = height - 1 with a non-final nSequence, over the cut at 976,326
-- (the same endpoint extras/fees uses).
SELECT COUNT(*)    AS bip54_coinbases,
       MIN(height) AS first_height
FROM coinbase_info
WHERE height BETWEEN 954246 AND 976326
  AND locktime = height - 1
  AND sequence != 'ffffffff';
```

| bip54_coinbases | first_height |
|---|---|
| 855 | 954246 |

[readme.md](../../readme.md#coinbase-exemption) quotes both figures. The stamp is height-mode by construction — every such height is far below `LOCKTIME_THRESHOLD`, so the `- 1` is what makes the field bind — and BIP-54 pairs it with a non-final sequence, without which the `nLockTime` is inert. The lower bound is the first stamped height and excludes nothing; the upper one pins the count to the cut, so a re-cut census moves this figure loudly instead of drifting with the database.

## Files

- [coinbase_info.csv](./coinbase_info.csv) — the full pre-BIP-34 coinbase table (227,931 rows, heights 0–227,930), the master dataset from which the superset and histogram are derived.
- [darosior.csv](./darosior.csv) — darosior's independent minimal-int32 scan (189,023 rows), for the reconciliation above.
- [bip_34.sql](./bip_34.sql) — builds the local SQLite database and the views referenced here, and rewrites `bip_34_histogram.csv`.
- [dump.sql](./dump.sql) — reproduces `coinbase_info.csv` from an aggi database and prints the figures it expects (row count, null pushes, the in-window counts).
- [census_sweep.sql](./census_sweep.sql) — verifies the CHIP's coinbase shape rule against the census.
- [gap_split.sql](./gap_split.sql) — classifies the 3,378-row gap by encoding: 760 non-minimal, 433 minimal-negative (sign bit set), 2,185 minimal positive >= 2^31. Reproduces the split quoted in Census scope.
- [bip_34_histogram.csv](./bip_34_histogram.csv) — one row per hazardous height, with matching-coinbase count, lowest block carrying the push, minimum outputs, minimum version, and maximum locktime.
  This is an artifact, not an input: it is serialized from `v_histogram` and rewritten on every build, and it ships so the histogram can be read without running any SQL.

## Shape-rule coverage

The post-activation rule forbids the shape the collidable set shares — `nVersion == 1`, `nLockTime == 0`, outputs summing to at least 25 BCH, and an input `nSequence` of `0xffffffff` — rather than a list of transaction IDs, so it needs no consensus table.
It does not read the coinbase script, and the predicate therefore depends only on the census's `(version, locktime, total_sats_out, sequence)`.

`census_sweep.sql` checks that in one pass over all 192,401 collidable rows, rather than materializing 192,401 vectors that would assert the same boolean while varying a field the rule ignores:

```bash
sqlite3 bip34.db < census_sweep.sql
```

The checks are coverage (zero collidable rows escape the shape), threshold tightness at exactly 25 BCH, the size and decomposition of the rule's deliberate over-coverage, the four published totals, and the split of the rows the rule leaves untouched.
Only the over-coverage count is expected to be non-zero: the rule bans a shape, so it also bans coinbases that could never collide.

Measured on the shipped dataset:

| Bucket | Rows |
|---|---|
| Pre-BIP-34 coinbases | 227,931 |
| Matching the forbidden shape | 224,110 |
| — collidable | 192,401 |
| — over-covered (no parsed push, or push below enforcement) | 31,709 |
| Not matching the forbidden shape (version-2 or non-final sequence) | 3,821 |

Over-coverage is therefore 14.1% of the shape-matching set, and 20,849 of it is coinbases with no parseable first-push height at all; the other 10,860 name a height below enforcement, where a duplicate would be legal whatever its script.
That is a margin rather than a cost: the shape rule never reads `height_push`, so a row the census misclassified as non-collidable is still rejected by shape, and the rule cannot silently lose coverage if the census arithmetic is ever revisited.

### The rows the rule leaves untouched

3,821 pre-activation coinbases fall outside the four-arm shape, and they split cleanly into two causes:

- **3,819 carry a non-final input sequence.** They are `version 1`, `locktime 0`, at least 25 BCH, and their `nSequence` is anything other than `0xffffffff`. Under the three-arm reading of the rule these would all be forbidden; the fourth arm permits them.
- **2 are `version 2`**, at heights 209,920 and 226,837.

No row is excluded by locktime or value alone, so those two arms add nothing to the exclusions that version and sequence already make.

The split matters because it is the empirical justification for the fourth arm, and it is the opposite of the intuition that the sequence condition must be a redundant formality.
The escape is producible — miners emitted it 3,819 times before BIP-34 — so the arm has more historical support than the version arm by three orders of magnitude.
Both escapes are free to take: a coinbase is always final whatever its `nLockTime` and whatever the `nSequence` of its single input ([CHIP: Coinbase Exemption](../../readme.md#coinbase-exemption)), so a miner can leave the shape at no cost by changing either field, or by bumping the version, or by forgoing fees.

The one nuance among the two version-2 rows: 209,920 pushes 209,921, one above its own height, which makes it the only pre-activation coinbase that is future-dated but names a height below enforcement. 226,837's push is at or below its own height. Both sit far below enforcement, so neither was ever a collision opportunity.

```sql
SELECT height, version, locktime, total_sats_out, height_push, sequence
FROM coinbase_info
WHERE height < 227931
  AND NOT (version = 1 AND locktime = 0
           AND total_sats_out >= 2500000000 AND sequence = 'ffffffff')
ORDER BY height;
```

The predicate itself, with hand-derived vectors for its full domain and for the locktime escape, is `bip34.h` with vectors generated from `bip34_test.cpp` into `tests/bip34/bip34.json`.
The header's field set must include the coinbase input's `nSequence`; a three-armed implementation forbids all 3,819 shapes that history shows are producible, which is a consensus split rather than a cosmetic gap. No vector taken from the collidable set distinguishes the two, because the fourth arm never fires there — the distinguishing vectors come from the escape rows above.
Neither covers byte-identical TXID collisions, which additionally require the historical first push to be the minimal script-number encoding of the future height — the necessary-but-not-sufficient caveat below.

## Caveat: necessary, not sufficient

`height_push` is the parsed first-push script number.
A byte-identical TXID collision additionally requires the historical first push to be the minimal script-number encoding of the future height, because BIP-34 commits the minimal encoding.
The census is therefore a necessary-condition superset, deliberately: it must cover the loosest plausible coinbase-script rules, not just today's.
Note also that the census's minimum hazardous height (490,897, from `v_histogram`) is a much lower figure than the first actually reachable collision (1,983,702): the former has already been mined (block 176,684 pushes it minimally, and it is in darosior's set too), the latter is the lowest hazardous height still ahead of the chain.
