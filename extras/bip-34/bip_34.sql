-- Builds the local SQLite database backing the BIP-34 audit.
-- Run from the extras/bip-34/ directory:
--   sqlite3 bip34.db < bip_34.sql
--
-- Requires SQLite >= 3.32 for `.import --skip 1`.
--
-- Input CSVs (see readme.md for provenance):
--   coinbase_info.csv     full pre-BIP-34 coinbase table (227,836 rows)
--   bip_34_histogram.csv  one row per hazardous height (derived; kept as a
--                         convenience export, mirrored by v_histogram)
--   darosior.csv          darosior's independent minimal-int32 scan

.mode csv
.bail on

-- Master table: every pre-BIP-34 block. job_id is an aggi-internal column and
-- is not shipped.
CREATE TABLE coinbase_info (
    height          INTEGER PRIMARY KEY,
    coinbase_script TEXT NOT NULL,
    height_push     INTEGER,
    total_sats_out  INTEGER NOT NULL,
    version         INTEGER NOT NULL,
    locktime        INTEGER NOT NULL,
    output_count    INTEGER NOT NULL,
    tx_size         INTEGER NOT NULL
);

.import --skip 1 coinbase_info.csv coinbase_info

-- .import turns empty CSV fields into '' (TEXT), not NULL; SQLite sorts
-- TEXT above INTEGER, so '' >= 227836 would be TRUE. Normalize so the local
-- DB matches aggi's actual NULLs and every existing query works unchanged.
UPDATE coinbase_info SET height_push = NULL WHERE height_push = '';

CREATE TABLE darosior (
    original_block_height   INTEGER PRIMARY KEY,
    duplicable_block_height INTEGER NOT NULL
);

.import --skip 1 darosior.csv darosior

-- Hazardous-height histogram (mirrors bip_34_histogram.csv).
CREATE VIEW v_histogram AS
SELECT height_push                          AS hazardous_height,
       COUNT(*)                             AS matching_coinbases,
       MIN(height)                          AS lowest_block_with_push,
       MIN(total_sats_out)                  AS min_total_sats_out,
       MIN(version)                         AS min_version,
       MAX(locktime)                        AS max_locktime
FROM coinbase_info
WHERE height < 227836
  AND height_push IS NOT NULL
  AND height_push >= 227836
GROUP BY height_push
ORDER BY height_push;

-- Collidable superset: every pre-BIP-34 coinbase whose first push names a
-- height >= 227,836, under the loosest (unsigned int64) reading.
CREATE VIEW v_collidable_superset AS
SELECT height, height_push, total_sats_out, version, locktime,
       output_count, tx_size, coinbase_script
FROM coinbase_info
WHERE height < 227836
  AND height_push IS NOT NULL
  AND height_push >= 227836;

-- Minimal-int32 set: the subset darosior's scan identified.
CREATE VIEW v_minimal_int32 AS
SELECT ci.height, ci.height_push, ci.total_sats_out, ci.version, ci.locktime,
       ci.output_count, ci.tx_size, ci.coinbase_script
FROM coinbase_info ci
JOIN darosior d ON d.original_block_height = ci.height;

-- The gap between the two sets (expected: 3,378 rows).
CREATE VIEW v_gap AS
SELECT ci.height, ci.height_push, ci.total_sats_out, ci.version, ci.locktime,
       ci.output_count, ci.tx_size, ci.coinbase_script,
       substr(lower(ci.coinbase_script), 1, 2) AS opcode
FROM coinbase_info ci
LEFT JOIN darosior d ON d.original_block_height = ci.height
WHERE ci.height < 227836
  AND ci.height_push IS NOT NULL
  AND ci.height_push >= 227836
  AND d.original_block_height IS NULL;

-- Histogram CSV generator: serializes v_histogram
.headers on
.mode csv
.bail on
.output bip_34_histogram.csv
SELECT * FROM v_histogram;
.output stdout
