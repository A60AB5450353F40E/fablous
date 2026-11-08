-- Verifies that the post-activation coinbase shape rule covers the collidable
-- census, and reports how much it over-covers.
--
-- Run against the database built by bip_34.sql:
--   sqlite3 bip34.db < census_sweep.sql
--
-- The rule: from its gate onward (3,708,179 on mainnet, H_a + 1 elsewhere) a coinbase is invalid if
--   nVersion == 1  AND  nLockTime == 0  AND  sum(vout) >= 25 BCH
--   AND  the single input's nSequence == 0xffffffff
-- It never reads the coinbase script, so coverage is a property of four columns
-- and one pass settles all 192,401 rows.
--
-- Check 1 is the whole soundness claim: every collidable coinbase already has
-- that shape, so banning the shape rejects any attempt to reproduce one.
-- Checks 2-5 pin the boundary it rests on and the totals the readme quotes, so
-- a re-cut census moves them loudly rather than quietly.

.bail on
.headers off
.mode list
.separator "  |  "

-- The rule, defined once. Every check reads this view, so the threshold and the
-- four arms cannot drift apart between checks.
CREATE TEMP VIEW v_forbidden_shape AS
SELECT c.height, c.height_push, c.total_sats_out, c.version, c.locktime,
       c.sequence
FROM coinbase_info c, v_bounds b
WHERE c.height < b.bip34_enforced
  AND c.version = 1
  AND c.locktime = 0
  AND c.total_sats_out >= 2500000000
  AND c.sequence = 'ffffffff';

-- 1. Coverage. The claim. darosior's subset lies inside the superset, so this
--    covers it too; its size is pinned in check 4.
SELECT 'coverage: every collidable coinbase has the forbidden shape'
       AS check_name,
       CASE WHEN (SELECT COUNT(*) FROM v_collidable_superset c
                  WHERE NOT EXISTS (SELECT 1 FROM v_forbidden_shape f
                                    WHERE f.height = c.height)) = 0
       THEN 'PASS   (0 escapees out of '
            || (SELECT COUNT(*) FROM v_collidable_superset) || ')'
       ELSE 'FAIL   ('
            || (SELECT COUNT(*) FROM v_collidable_superset c
                WHERE NOT EXISTS (SELECT 1 FROM v_forbidden_shape f
                                  WHERE f.height = c.height))
            || ' escapees)' END AS result;

-- 2. Threshold tightness. The collidable minimum is exactly 25 BCH and nothing
--    sits below it, so the bound must be >=: a > would let the lowest-value
--    collidable coinbases through.
SELECT 'threshold: the collidable set reaches exactly 25 BCH and no lower'
       AS check_name,
       CASE WHEN (SELECT MIN(total_sats_out) FROM v_collidable_superset)
                 = 2500000000
             AND (SELECT COUNT(*) FROM v_collidable_superset
                  WHERE total_sats_out < 2500000000) = 0
       THEN 'PASS   (min = 2,500,000,000 sats)'
       ELSE 'FAIL   (min = '
            || COALESCE((SELECT MIN(total_sats_out)
                         FROM v_collidable_superset), 'no rows') || ')'
       END AS result;

-- 3. Over-coverage. A shape rule necessarily bans coinbases that could never
--    collide: those with no parsed push, and those whose push names a height
--    below enforcement. Non-zero is correct; both halves are pinned so a drift
--    between them cannot hide inside the total.
WITH oc AS (
    SELECT COUNT(*) FILTER (WHERE f.height_push IS NULL)           AS no_push,
           COUNT(*) FILTER (WHERE f.height_push < b.bip34_enforced) AS past_window
    FROM v_forbidden_shape f, v_bounds b
    WHERE f.height_push IS NULL OR f.height_push < b.bip34_enforced
)
SELECT 'over-coverage: 20,849 with no push + 10,860 below enforcement'
       AS check_name,
       no_push, past_window, no_push + past_window AS total,
       CASE WHEN no_push = 20849 AND past_window = 10860
            THEN 'PASS' ELSE 'FAIL' END AS result
FROM oc;

-- 4. Totals. Checks 1-3 are relations, so a census that changed uniformly would
--    move every count together and still pass. These are the readme's figures.
SELECT 'counts: 227,931 pre-BIP-34 / 224,110 shape / 192,401 collidable / 189,023 minimal-int32'
       AS check_name,
       CASE WHEN (SELECT COUNT(*) FROM coinbase_info c, v_bounds b
                  WHERE c.height < b.bip34_enforced)        = 227931
             AND (SELECT COUNT(*) FROM v_forbidden_shape)     = 224110
             AND (SELECT COUNT(*) FROM v_collidable_superset) = 192401
             AND (SELECT COUNT(*) FROM v_minimal_int32)       = 189023
            THEN 'PASS' ELSE 'FAIL' END AS result;

-- 5. What the rule leaves untouched. 3,821 pre-activation coinbases fall
--    outside the shape and they split cleanly: 2 take the version escape
--    (heights 209,920 and 226,837, the only historical ones) and 3,819 take the
--    sequence escape. The third bucket is empty, so locktime and value exclude
--    nothing on their own -- which is what makes those two arms free rather
--    than a constraint.
SELECT 'non-shape: 2 version-2 rows + 3,819 sequence escapes = 3,821'
       AS check_name,
       (SELECT COUNT(*) FROM coinbase_info c, v_bounds b
         WHERE c.height < b.bip34_enforced AND c.version != 1
           AND NOT EXISTS (SELECT 1 FROM v_forbidden_shape f
                           WHERE f.height = c.height))            AS non_v1,
       (SELECT COUNT(*) FROM coinbase_info c, v_bounds b
         WHERE c.height < b.bip34_enforced AND c.version = 1
           AND c.sequence != 'ffffffff'
           AND NOT EXISTS (SELECT 1 FROM v_forbidden_shape f
                           WHERE f.height = c.height))            AS seq_escape,
       (SELECT COUNT(*) FROM coinbase_info c, v_bounds b
         WHERE c.height < b.bip34_enforced AND c.version = 1
           AND c.sequence = 'ffffffff'
           AND NOT EXISTS (SELECT 1 FROM v_forbidden_shape f
                           WHERE f.height = c.height))            AS lt_or_value_only,
       CASE WHEN (SELECT COUNT(*) FROM coinbase_info c, v_bounds b
                  WHERE c.height < b.bip34_enforced AND c.version != 1
                    AND NOT EXISTS (SELECT 1 FROM v_forbidden_shape f
                                    WHERE f.height = c.height)) = 2
             AND (SELECT COUNT(*) FROM coinbase_info c, v_bounds b
                  WHERE c.height < b.bip34_enforced AND c.version = 1
                    AND c.sequence != 'ffffffff'
                    AND NOT EXISTS (SELECT 1 FROM v_forbidden_shape f
                                    WHERE f.height = c.height)) = 3819
             AND (SELECT COUNT(*) FROM coinbase_info c, v_bounds b
                  WHERE c.height < b.bip34_enforced AND c.version = 1
                    AND c.sequence = 'ffffffff'
                    AND NOT EXISTS (SELECT 1 FROM v_forbidden_shape f
                                    WHERE f.height = c.height)) = 0
            THEN 'PASS' ELSE 'FAIL' END AS result;

-- Caveat, not a check: this establishes that the shape rule rejects every shape
-- a duplicate could take. It does not exhibit a duplicate, which additionally
-- requires the historical first push to be the minimal script-number encoding
-- of the future height. The rule is a necessary condition superset by design.
