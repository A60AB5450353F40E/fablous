-- Verifies that the post-activation coinbase shape rule covers the whole
-- collidable census in this directory, and reports how much it over-covers.
--
-- Run against the database built by bip_34.sql:
--   sqlite3 bip34.db < census_sweep.sql
--
-- The rule (CHIP-2025-03): from the block built on H_a onward, a coinbase is
-- invalid if nVersion == 1 AND nLockTime == 0 AND sum(vout) >= 25 BCH. It does
-- not read the coinbase script, so coverage is a property of the census's
-- (version, locktime, total_sats_out) columns rather than of 192,401
-- individual scripts. That is why this is one pass and not 192,401 vectors.
--
-- The forbidden-shape predicate is defined once, as the temp view
-- v_forbidden_shape below, and every check reads it. Repeating the literal
-- predicate in each query would make the checks agree with each other by
-- construction while all drifting together from the rule; with one definition
-- the only thing left to check is whether the shipped views still match it,
-- which is what check 5 does.
--
-- Checks 1-3 and 5-8 print PASS or FAIL; a FAIL is a real regression, either
-- the census changed in a way the rule no longer covers, the rule's threshold
-- drifted, the shipped views stopped agreeing with the predicate, or a
-- published total moved. Check 4 is informational: it reports the size of the
-- rule's deliberate over-coverage, and a non-zero count is expected and
-- correct. Its exact value is pinned in check 6, not here.

.bail on
.headers off
.mode list
.separator "  |  "

-- The rule, defined once. Every check below references this view, so the
-- threshold and the shape live in exactly one place.
CREATE TEMP VIEW v_forbidden_shape AS
SELECT *
FROM coinbase_info
WHERE height < 227836
  AND version = 1
  AND locktime = 0
  AND total_sats_out >= 2500000000;

-- 1. Coverage. Every collidable coinbase must be caught by the shape rule.
--    Expected: 0 escapees.
SELECT 'coverage: collidable coinbase caught by the shape rule'
       AS check_name,
       CASE WHEN (
           SELECT COUNT(*) FROM v_collidable_superset c
           WHERE NOT EXISTS (SELECT 1 FROM v_forbidden_shape f
                             WHERE f.height = c.height)
       ) = 0
       THEN 'PASS   (0 escapees out of '
            || (SELECT COUNT(*) FROM v_collidable_superset) || ')'
       ELSE 'FAIL   ('
            || (SELECT COUNT(*) FROM v_collidable_superset c
                WHERE NOT EXISTS (SELECT 1 FROM v_forbidden_shape f
                                  WHERE f.height = c.height))
            || ' escapees)' END AS result;

-- 2. Coverage of the independently-scanned subset. darosior's minimal-int32
--    set is a strict subset of the collidable superset, so this is implied by
--    (1); it is stated separately because those are the rows a second
--    independent scan confirmed, and a consumer may trust only them.
SELECT 'coverage: darosior minimal-int32 subset caught by the shape rule'
       AS check_name,
       CASE WHEN (
           SELECT COUNT(*) FROM v_minimal_int32 m
           WHERE NOT EXISTS (SELECT 1 FROM v_forbidden_shape f
                             WHERE f.height = m.height)
       ) = 0
       THEN 'PASS   (0 escapees out of '
            || (SELECT COUNT(*) FROM v_minimal_int32) || ')'
       ELSE 'FAIL' END AS result;

-- 3. Threshold tightness restated as a property of the rule rather than of the
--    data. The collidable set's minimum output is exactly 25 BCH, so there is
--    no margin on the >= bound: an implementation using > would let the
--    lowest-value collidable coinbases through. Expected: 0 rows below 25 BCH,
--    and a minimum of exactly 25 BCH.
SELECT 'threshold: collidable set has rows at exactly 25 BCH and none below'
       AS check_name,
       CASE WHEN (SELECT MIN(total_sats_out) FROM v_collidable_superset) = 2500000000
             AND (SELECT COUNT(*) FROM v_collidable_superset
                  WHERE total_sats_out < 2500000000) = 0
       THEN 'PASS   (min = 2,500,000,000 sats = 25 BCH)'
       ELSE 'FAIL   (min = '
            || COALESCE((SELECT MIN(total_sats_out) FROM v_collidable_superset),
                        'no rows') || ')' END AS result;

-- 4. Over-coverage (informational). The rule bans a shape, not a list, so it
--    necessarily bans pre-BIP-34 coinbases that could never collide: those
--    whose first push is below BIP-34 activation, or does not decode as a
--    height. Expected to be non-zero and less than the shape-matching count.
--    Measured: 35,433 of 227,834. Pinned exactly in check 6.
SELECT 'INFO (expected non-zero, not a pass/fail): shape-matching coinbases that could never collide'
       AS check_name,
       (SELECT COUNT(*) FROM v_forbidden_shape
        WHERE height_push IS NULL OR height_push < 227836) AS n;

-- 5. The shipped views against the literal predicate. This is the check the
--    earlier partition identity claimed to be but was not: the two buckets were
--    complementary predicates on the same table, so their sum equalled the
--    total algebraically regardless of whether the shipped view was right.
--    Here the sets are compared directly, in both directions, so a drifted
--    v_collidable_superset definition fails rather than cancelling out.
--    Expected: both differences empty.
SELECT 'views: v_collidable_superset == forbidden shape with height_push >= 227836'
       AS check_name,
       CASE WHEN (
           SELECT COUNT(*) FROM (
               SELECT height FROM v_collidable_superset
               EXCEPT
               SELECT height FROM v_forbidden_shape WHERE height_push >= 227836
           )
       ) = 0
       AND (
           SELECT COUNT(*) FROM (
               SELECT height FROM v_forbidden_shape WHERE height_push >= 227836
               EXCEPT
               SELECT height FROM v_collidable_superset
           )
       ) = 0
       THEN 'PASS   ('
            || (SELECT COUNT(*) FROM v_collidable_superset)
            || ' rows agree both ways)'
       ELSE 'FAIL   (collidable-only: '
            || (SELECT COUNT(*) FROM (
                    SELECT height FROM v_collidable_superset
                    EXCEPT
                    SELECT height FROM v_forbidden_shape
                    WHERE height_push >= 227836))
            || ', shape-only: '
            || (SELECT COUNT(*) FROM (
                    SELECT height FROM v_forbidden_shape
                    WHERE height_push >= 227836
                    EXCEPT
                    SELECT height FROM v_collidable_superset))
            || ')' END AS result;

-- 6. Over-coverage decomposition, with both the split and the total pinned: a
--    drift between the two halves would otherwise print PASS with shifted
--    numbers. Measured: 20,849 NULL-push + 14,584 past-window = 35,433. The
--    message is composed from the counted values rather than restating them.
--    (Requires SQLite >= 3.30 for FILTER; bip_34.sql already requires 3.32.)
WITH oc AS (
    SELECT COUNT(*) FILTER (WHERE height_push IS NULL) AS no_push,
           COUNT(*) FILTER (WHERE height_push IS NOT NULL
                              AND height_push < 227836)  AS past_window,
           COUNT(*)                                      AS total
    FROM v_forbidden_shape
    WHERE height_push IS NULL OR height_push < 227836
)
SELECT 'over-coverage: NULL-push + past-window = 35,433'
       AS check_name,
       CASE WHEN no_push + past_window = total
             AND no_push = 20849
             AND past_window = 14584
             AND total = 35433
            THEN 'PASS   (' || no_push || ' NULL-push + ' || past_window
                 || ' past-window = ' || total || ')'
            ELSE 'FAIL   (' || no_push || ' + ' || past_window || ' = '
                 || (no_push + past_window) || ', total ' || total || ')' END
       AS result
FROM oc;

-- 7. Absolute counts. Checks 1-3 and 5-6 are relations, so a census that
--    changed uniformly (a re-cut CSV, a fresh aggi run) would move every count
--    together and still pass. Pinning the four published totals makes that
--    drift loud, including the two rows that match neither bucket.
--    Expected: 227,836 pre-BIP-34, of which 227,834 match the shape, 192,401
--    collidable and 189,023 in darosior's set, leaving 2 non-matching.
SELECT 'counts: 227,836 pre-BIP-34 / 227,834 shape / 192,401 collidable / 189,023 minimal-int32 / 2 neither'
       AS check_name,
       CASE WHEN (SELECT COUNT(*) FROM coinbase_info WHERE height < 227836) = 227836
             AND (SELECT COUNT(*) FROM v_forbidden_shape)                   = 227834
             AND (SELECT COUNT(*) FROM v_collidable_superset)               = 192401
             AND (SELECT COUNT(*) FROM v_minimal_int32)                     = 189023
             AND (SELECT COUNT(*) FROM coinbase_info ci
                  WHERE ci.height < 227836
                    AND NOT EXISTS (SELECT 1 FROM v_forbidden_shape f
                                    WHERE f.height = ci.height))            = 2
       THEN 'PASS'
       ELSE 'FAIL   (pre-BIP-34 = '
            || (SELECT COUNT(*) FROM coinbase_info WHERE height < 227836)
            || ', shape = ' || (SELECT COUNT(*) FROM v_forbidden_shape)
            || ', collidable = ' || (SELECT COUNT(*) FROM v_collidable_superset)
            || ', minimal_int32 = ' || (SELECT COUNT(*) FROM v_minimal_int32)
            || ', neither = '
            || (SELECT COUNT(*) FROM coinbase_info ci
                WHERE ci.height < 227836
                  AND NOT EXISTS (SELECT 1 FROM v_forbidden_shape f
                                  WHERE f.height = ci.height))
            || ')' END AS result;

-- 8. The two rows outside the shape are named. The audit's claim that the
--    version arm of the rule has real historical data behind it rests on these
--    being the coinbases that already took the version-2 escape, so they are
--    pinned rather than described. Expected: 2 non-matching rows, exactly
--    heights 209,920 and 226,837, both nVersion != 1.
SELECT 'non-matching: the two pre-BIP-34 rows outside the shape are the version-2 pair'
       AS check_name,
       CASE WHEN (SELECT COUNT(*) FROM coinbase_info ci
                  WHERE ci.height < 227836
                    AND NOT EXISTS (SELECT 1 FROM v_forbidden_shape f
                                    WHERE f.height = ci.height)) = 2
             AND (SELECT COUNT(*) FROM coinbase_info ci
                  WHERE ci.height IN (209920, 226837)
                    AND NOT EXISTS (SELECT 1 FROM v_forbidden_shape f
                                    WHERE f.height = ci.height)) = 2
             AND (SELECT COUNT(*) FROM coinbase_info
                  WHERE height < 227836 AND version != 1) = 2
       THEN 'PASS   (209,920 and 226,837, both nVersion != 1; the version arm has real data)'
       ELSE 'FAIL' END AS result;

-- Caveat, not a check: this sweep establishes that the shape rule rejects
-- every shape a duplicate could take. It does not demonstrate a duplicate,
-- which additionally requires the historical first push to be the minimal
-- script-number encoding of the future height. The rule is a necessary
-- condition superset by design.
