-- Reproduces the shipped audit CSVs from an aggi database.
-- Run against the aggi.db that contains the full coinbase_info table:
--   sqlite3 aggi.db < dump.sql
-- (writes coinbase_info.csv in the CWD; bip_34_histogram.csv is emitted by
-- bip_34.sql, not here, and darosior.csv is hand-transcribed from darosior's
-- gist, not produced here.)

.headers on
.mode csv
.bail on

-- coinbase_info.csv: the full pre-BIP-34 table, chronological order.
.output coinbase_info.csv
SELECT height,
       coinbase_script,
       height_push,
       total_sats_out,
       version,
       locktime,
       output_count,
       tx_size
FROM coinbase_info
WHERE height < 227836
ORDER BY height ASC;
.output stdout
