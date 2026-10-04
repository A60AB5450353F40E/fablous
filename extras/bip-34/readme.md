# BIP-34 Coinbase Collision Audit

Audit behind the BIP-34 coinbase collision-mitigation rule in [CHIP-2025-03](../../readme.md#coinbase-transaction-block-height-commitment-bip-34).

## Provenance

The full pre-BIP-34 coinbase dataset was produced by [aggi](https://gitlab.com/0353F40E/aggi), a Bitcoin Cash aggregates indexer that indexes the chain into SQLite and runs configurable crunchers over every block.
The `coinbase_info` cruncher extracts, per block: the coinbase script, the first-push script number (`height_push`), total outputs, version, locktime, output count, and serialized size.
The full pre-BIP-34 table shipped as `coinbase_info.csv` holds 227,836 rows.

Independent verification: [darosior's scan](https://gist.githubusercontent.com/darosior/3a5ac0a8d935fa9d3e90310590ca6699/raw/69b87217e9053807d4b1365743ccb5efbb075dcb/cb_dup.md) posted in the [Great Consensus Cleanup Revival](https://delvingbitcoin.org/t/great-consensus-cleanup-revival/710/4) thread.
His dataset ships here as [darosior.csv](./darosior.csv).

## Census scope: int64, loosest rules

The guard must hold under the loosest plausible coinbase-script rules, not just today's.
The coinbase scriptSig is never executed, so Script's integer width and minimality rules do not constrain it; the commitment's only purpose is to encode the block index as bytes, and a future consensus could encode it wider (BCH's bigint CHIP already made Script integers 64-bit) or relax minimality.
The collidable census is therefore every pre-BIP-34 coinbase whose first push decodes to a non-negative int64, up to 8 bytes, any encoding: **192,401 rows**.

Under today's rules (minimal, signed int32) the set is **189,023 rows**, matching darosior's scan exactly in both directions.
The 3,378-row difference is entirely pushes of four or more bytes that darosior's signed-int32, minimal-encoding scan excludes: 1,193 non-minimal encodings and 2,185 minimal encodings whose value does not fit signed int32 (>= 2^31).
By push length: 1,421 five-byte, 1,063 seven-byte, 889 six-byte, and 5 four-byte pushes; the per-opcode breakdown is in section 4 below.

Both sets are entirely `version 1`, `locktime 0`, and `>= 25 BCH` outputs, with minimum output exactly 25 BCH (2,500,000,000 sats).
3,245 rows sit in \[25 BCH, 50 BCH), all within the minimal int32 set, so a 50 BCH threshold would leave them exposed even under current rules; 25 BCH is exactly tight.

## Constants

- BIP-34 activates at height `227,836`.
- 25 BCH = `2,500,000,000` sats.
- 50 BCH = `5,000,000,000` sats.
- Activation height estimate `H_a = 1,003,670` (use the locked-in value).

## Local database

```bash
sqlite3 bip34.db < bip_34.sql
```

This builds `bip34.db` from the shipped CSVs and materializes the helper views `v_histogram`, `v_collidable_superset`, `v_minimal_int32`, and `v_gap`.
Sections 1–5 are reproducible against this database; section 6 is a full-chain query computed against aggi's complete database (the shipped `coinbase_info.csv` covers only pre-BIP-34 blocks), with its result recorded below.

## Queries and results

### 1. Pre-BIP-34 census

```sql
SELECT
    COUNT(*)                                               AS pre_bip34_total,
    COUNT(height_push)                                     AS with_height_push,
    SUM(CASE WHEN height_push >= 227836 THEN 1 ELSE 0 END) AS collidable_candidates
FROM coinbase_info
WHERE height < 227836;
```

| pre_bip34_total | with_height_push | collidable_candidates |
|---|---|---|
| 227836 | 206987 | 192401 |

### 2. Shape of the collidable superset (the load-bearing check)

For the rule to be sound, `non_v1`, `nonzero_locktime`, and `below_25bch` must all be zero.

```sql
SELECT
    COUNT(*) AS candidates,
    SUM(CASE WHEN version != 1 THEN 1 ELSE 0 END)             AS non_v1,
    SUM(CASE WHEN locktime != 0 THEN 1 ELSE 0 END)            AS nonzero_locktime,
    SUM(CASE WHEN total_sats_out < 2500000000 THEN 1 ELSE 0 END) AS below_25bch
FROM coinbase_info
WHERE height < 227836
  AND height_push IS NOT NULL
  AND height_push >= 227836;
```

| candidates | non_v1 | nonzero_locktime | below_25bch |
|---|---|---|---|
| 192401 | 0 | 0 | 0 |

### 3. Reconciliation with darosior

```sql
-- Our superset minus his set: expected 3,378, all int32-incompatible or
-- non-minimal encodings.
SELECT COUNT(*) AS ours_minus_his
FROM coinbase_info ci
LEFT JOIN darosior d ON d.original_block_height = ci.height
WHERE ci.height < 227836
  AND ci.height_push IS NOT NULL
  AND ci.height_push >= 227836
  AND d.original_block_height IS NULL;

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
SELECT substr(lower(coinbase_script), 1, 2) AS opcode,
       COUNT(*) AS n
FROM coinbase_info
WHERE height < 227836
  AND height_push IS NOT NULL
  AND height_push >= 227836
  AND height NOT IN (SELECT original_block_height FROM darosior)
GROUP BY opcode
ORDER BY n DESC;
```

| opcode | n | Reason darosior drops them |
|---|---|---|
| 05 | 1421 | 5-byte push: non-minimal or value >= 2^32 |
| 07 | 1063 | 7-byte push: value >= 2^48 |
| 06 | 889 | 6-byte push: non-minimal or value >= 2^40 |
| 04 | 5 | 4-byte push: value in \[2^31, 2^32) |

### 5. Threshold tightness

```sql
-- Minimum output over the full superset: exactly 25 BCH.
SELECT MIN(total_sats_out) AS min_total_sats_out
FROM coinbase_info
WHERE height < 227836
  AND height_push IS NOT NULL
  AND height_push >= 227836;

-- Rows in [25 BCH, 50 BCH): all within darosior's minimal set.
SELECT COUNT(*) AS below_50bch
FROM coinbase_info
WHERE height < 227836
  AND height_push IS NOT NULL
  AND height_push >= 227836
  AND total_sats_out < 5000000000;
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

## Files

- [coinbase_info.csv](./coinbase_info.csv) — the full pre-BIP-34 coinbase table (227,836 rows), the master dataset from which the superset and histogram are derived.
- [bip_34_histogram.csv](./bip_34_histogram.csv) — one row per hazardous height, with matching-coinbase count, lowest block carrying the push, minimum outputs, minimum version, and maximum locktime (mirrors `v_histogram`).
- [darosior.csv](./darosior.csv) — darosior's independent minimal-int32 scan (189,023 rows), for the reconciliation above.
- [bip_34.sql](./bip_34.sql) — builds the local SQLite database and the views referenced here.
- [dump.sql](./dump.sql) — reproduces `coinbase_info.csv` and `bip_34_histogram.csv` from an aggi database.

## Caveat: necessary, not sufficient

`height_push` is the parsed first-push script number.
A byte-identical TXID collision additionally requires the historical first push to be the minimal script-number encoding of the future height, because BIP-34 commits the minimal encoding.
The census above is therefore a necessary-condition superset, deliberately: it must cover the loosest plausible coinbase-script rules, not just today's.
