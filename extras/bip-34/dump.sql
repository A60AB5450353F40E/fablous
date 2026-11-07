-- Reproduces the shipped audit CSVs from an aggi database.
-- Run against the aggi.db that contains the full coinbase_info table:
--   sqlite3 aggi.db < dump.sql
-- (writes coinbase_info.csv in the CWD; bip_34_histogram.csv is emitted by
-- bip_34.sql, not here, and darosior.csv is hand-transcribed from darosior's
-- gist, not produced here.)

.headers on
.mode csv
.bail on

-- The enforcement height, defined once. Both statements below read it.
-- To move the boundary, change this one line and re-derive every pinned total.
.output coinbase_info.csv
WITH boundary(bip34_enforced) AS (VALUES (227931))
SELECT height,              -- int64
       coinbase_script,     -- variable-length hex, can be '' (empty script)
       height_push,         -- int64 or NULL if coinbase_script doesn't start with a valid push
       total_sats_out,      -- int64
       version,             -- fixed-width 4-byte field decoded as int64
       locktime,            -- fixed-width 4-byte field decoded as uint64
       output_count,        -- int64
       tx_size,             -- int64
       sequence,            -- fixed-width 4-byte field as hex: '00000000', ..., 'ffffffff'
       output_0_spk         -- variable-length hex, can be '' (empty script)
FROM coinbase_info, boundary
WHERE height < boundary.bip34_enforced
ORDER BY height ASC;
.output stdout

WITH boundary(bip34_enforced) AS (VALUES (227931))
SELECT COUNT(*) AS rows_, MIN(height) AS min_height, MAX(height) AS max_height,
       SUM(height_push IS NULL) AS null_push,
       SUM(height >= 227836 AND height_push IS NOT NULL AND height_push >= 227836) AS in_window,
       SUM(height >= 227836 AND height_push IS NOT NULL AND height_push >  height) AS in_window_future
FROM coinbase_info, boundary
WHERE height < boundary.bip34_enforced;
-- expected: 227931,0,227930,20849,95,0
