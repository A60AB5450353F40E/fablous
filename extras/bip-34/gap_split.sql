-- Classifies the 3,378-row gap between the collidable superset and darosior's
-- minimal-int32 scan, by first-push encoding. Backs the split quoted in
-- readme.md, "Census scope: int64, loosest rules".
--
-- Run against the database built by bip_34.sql:
--   sqlite3 bip34.db < gap_split.sql
--
-- The gap is every v_gap row: a push of four or more bytes that a minimal
-- signed-int32 scan cannot admit. Each row's first push is decoded from
-- coinbase_script directly (all gap opcodes are direct pushes 04..07, pinned
-- by the opcode guard below), and classified under the STANDARD signed
-- script-number minimality rule:
--
--   non-minimal        trailing 0x00 or 0x80 that the preceding byte's high
--                      bit does not require (a redundant tail byte)
--   minimal-negative   minimal, sign bit set: a negative script number,
--                      whose loose unsigned value is >= 2^31
--   minimal-positive   minimal, no sign bit, value >= 2^31: does not fit
--                      signed int32
--
-- The three buckets are disjoint and exhaustive over the gap. The readme's
-- earlier two-way split (1,193 / 2,185) grouped minimal-negative rows with
-- the non-minimal ones, which is only correct under a positive-only
-- minimality predicate; a reviewer applying the standard rule derives
-- 760 / 2,618 instead. Both totals are visible here as groupings:
-- 760 + 433 = 1,193 and 433 + 2,185 = 2,618.
--
-- height_push is trusted as the loose unsigned parse, the census's own
-- convention, so the >= 2^31 test reads it directly.
--
-- Expected: gap_total 3378, bad_opcode 0, short_script 0,
--           nonminimal 760, minimal_signed_negative 433,
--           minimal positive >= 2^31: 2185.
-- A mismatch means the import, the v_gap definition, or the decoding drifted.
.bail on
.headers on
.mode column

WITH g AS (
    SELECT height, height_push,
           lower(coinbase_script) AS s,
           (instr('0123456789abcdef', substr(lower(coinbase_script), 1, 1)) - 1) * 16
         + (instr('0123456789abcdef', substr(lower(coinbase_script), 2, 1)) - 1) AS op
    FROM v_gap
),
b AS (
    -- Pushed byte i lives at hex chars 3+2i, 4+2i (opcode takes chars 1-2).
    -- lastb = byte op-1, prevb = byte op-2. All gap opcodes are 04..07
    -- (direct pushes, pinned by the section-4 opcode table), so no
    -- OP_PUSHDATA handling is needed; the guard below fails loudly if that
    -- ever changes.
    SELECT height, height_push, op, s,
           (instr('0123456789abcdef', substr(s, 1 + 2*op,     1)) - 1) * 16
         + (instr('0123456789abcdef', substr(s, 2 + 2*op,     1)) - 1) AS lastb,
           (instr('0123456789abcdef', substr(s, 1 + 2*(op-1), 1)) - 1) * 16
         + (instr('0123456789abcdef', substr(s, 2 + 2*(op-1), 1)) - 1) AS prevb
    FROM g
),
f AS (
    SELECT *,
           -- sign bit set: negative under signed script-number rules
           (lastb & 128) != 0 AS sign_set,
           -- standard minimality: a trailing 0x00 or 0x80 is redundant
           -- unless the preceding byte's high bit requires it
           (lastb IN (0, 128) AND (prevb & 128) = 0) AS redundant_tail
    FROM b
)
SELECT
    COUNT(*)                                            AS gap_total,      -- expect 3378
    SUM(op NOT BETWEEN 4 AND 7)                         AS bad_opcode,     -- expect 0
    SUM(length(s) < 2 + 2*op)                           AS short_script,   -- expect 0
    SUM(redundant_tail)                                 AS nonminimal,     -- tail-redundant rows
    SUM(sign_set AND NOT redundant_tail)                AS minimal_signed_negative,
    -- Split A: minimality allowing sign (standard script-number rule).
    -- "minimal, value >= 2^31 unsigned" vs everything else.
    SUM(NOT redundant_tail AND height_push >= 2147483648) AS a_minimal_ge231,
    SUM(redundant_tail OR  height_push <  2147483648)     AS a_rest,
    -- Split B: positive-only minimality (DecodeMinimalPositive style).
    SUM(NOT redundant_tail AND NOT sign_set
        AND height_push >= 2147483648)                    AS b_minimal_pos_ge231,
    SUM(redundant_tail OR sign_set
        OR  height_push <  2147483648)                    AS b_rest
FROM f;
