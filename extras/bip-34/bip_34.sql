-- Builds the local SQLite database backing the BIP-34 audit.
-- Run from extras/bip-34/:
--   sqlite3 bip34.db < bip_34.sql
--
-- Requires SQLite >= 3.32 for `.import --skip 1`.
--
-- Inputs, trusted as produced (provenance in readme.md):
--   coinbase_info.csv     output of dump.sql: 227,931 rows, 10 columns
--   darosior.csv          independent minimal-int32 scan, hand-transcribed
--
-- Output, rewritten by this script:
--   bip_34_histogram.csv  serialized from v_histogram. A copy is shipped with
--                         the CHIP so the histogram can be read without running
--                         SQL, but it is derived, not an input: running this
--                         script overwrites it, and a build that passes the
--                         integrity check at the end reproduces the shipped
--                         file byte for byte.
--
-- A coinbase is collidable when its first push names a future height at or
-- beyond BIP-34 enforcement:
--
--   height_push > height      the named height had not been mined yet, so the
--                             coinbase could one day be reproduced byte for byte
--   height_push >= 227931     and that height is one where BIP-34 makes the
--                             height push mandatory, so a duplicate would have
--                             to commit the same height in the minimal encoding
--
-- Both arms are needed. Height 209,920 pushes 209,921, one above its own
-- height, but both sit far below enforcement: the opportunity passed before the
-- commitment existed. It is the only pre-activation coinbase satisfying the
-- first arm and failing the second.

.mode csv
.bail on

CREATE TABLE coinbase_info (
    height          INTEGER PRIMARY KEY,
    coinbase_script TEXT NOT NULL,
    height_push     INTEGER,
    total_sats_out  INTEGER NOT NULL,
    version         INTEGER NOT NULL,
    locktime        INTEGER NOT NULL,
    output_count    INTEGER NOT NULL,
    tx_size         INTEGER NOT NULL,
    sequence        TEXT NOT NULL,
    output_0_spk    TEXT NOT NULL
);

.import --skip 1 coinbase_info.csv coinbase_info

-- sqlite3 writes NULL as an empty CSV field and .import reads it back as '',
-- which sorts above every integer, so an unparsed push would satisfy any
-- `height_push >= n` test. Restore the NULLs.
--
-- Only height_push can be absent. sequence is a mandatory 4-byte field and
-- output_0_spk is NOT NULL with '' meaning an empty script, so neither is
-- touched.
UPDATE coinbase_info SET height_push = NULL WHERE height_push = '';

CREATE TABLE darosior (
    original_block_height   INTEGER PRIMARY KEY,
    duplicable_block_height INTEGER NOT NULL
);

.import --skip 1 darosior.csv darosior

-- The one height boundary, read everywhere.
CREATE VIEW v_bounds AS SELECT 227931 AS bip34_enforced;

-- Every pre-BIP-34 coinbase whose first push names a future height at or beyond
-- enforcement, under the loosest (unsigned int64) reading of the push.
CREATE VIEW v_collidable_superset AS
SELECT c.height, c.height_push, c.total_sats_out, c.version, c.locktime,
       c.output_count, c.tx_size, c.sequence, c.output_0_spk, c.coinbase_script
FROM coinbase_info c, v_bounds b
WHERE c.height < b.bip34_enforced
  AND c.height_push IS NOT NULL
  AND c.height_push > c.height
  AND c.height_push >= b.bip34_enforced;

-- The subset darosior's independent scan identified. Built as a join, so a
-- darosior row outside the superset would just lower this count: the pinned
-- total in census_sweep.sql is what catches it.
CREATE VIEW v_minimal_int32 AS
SELECT c.height, c.height_push, c.total_sats_out, c.version, c.locktime,
       c.output_count, c.tx_size, c.sequence, c.output_0_spk, c.coinbase_script
FROM v_collidable_superset c
JOIN darosior d ON d.original_block_height = c.height;

-- Superset rows the independent scan did not identify: expected 3,378, all
-- pushes of four or more bytes a minimal signed-int32 scan cannot admit.
CREATE VIEW v_gap AS
SELECT c.height, c.height_push, c.total_sats_out, c.version, c.locktime,
       c.output_count, c.tx_size, c.sequence, c.output_0_spk, c.coinbase_script,
       substr(lower(c.coinbase_script), 1, 2) AS opcode
FROM v_collidable_superset c
LEFT JOIN darosior d ON d.original_block_height = c.height
WHERE d.original_block_height IS NULL;

-- Histogram CSV generator: serializes v_histogram, rewriting the shipped
-- bip_34_histogram.csv in place. Ordering is applied here rather than inside
-- the view, where it would not be guaranteed to survive.
CREATE VIEW v_histogram AS
SELECT height_push           AS hazardous_height,
       COUNT(*)              AS matching_coinbases,
       MIN(height)           AS lowest_block_with_push,
       MIN(total_sats_out)   AS min_total_sats_out,
       MIN(version)          AS min_version,
       MAX(locktime)         AS max_locktime
FROM v_collidable_superset
GROUP BY height_push;

.headers on
.mode csv
.bail on
.output bip_34_histogram.csv
SELECT * FROM v_histogram ORDER BY hazardous_height;
.output stdout

-- Integrity: dump.sql's own cut figures plus the three view totals the readme
-- quotes. A mismatch means the import or a view definition drifted.
.headers off
.mode list
.separator "  |  "
SELECT 'build' AS check_name,
       COUNT(*)                     AS rows_,
       MIN(height)                  AS min_height,
       MAX(height)                  AS max_height,
       SUM(height_push IS NULL)     AS null_push,
       (SELECT COUNT(*) FROM v_collidable_superset) AS collidable,
       (SELECT COUNT(*) FROM v_minimal_int32)       AS minimal_int32,
       (SELECT COUNT(*) FROM v_gap)                 AS gap,
       CASE WHEN COUNT(*) = 227931 AND MAX(height) = 227930
                 AND SUM(height_push IS NULL) = 20849
                 AND (SELECT COUNT(*) FROM v_collidable_superset) = 192401
                 AND (SELECT COUNT(*) FROM v_minimal_int32) = 189023
                 AND (SELECT COUNT(*) FROM v_gap) = 3378
            THEN 'PASS' ELSE 'FAIL' END AS result
FROM coinbase_info;
