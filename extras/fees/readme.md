# Block Fee Census

The [sniping analysis](../../security.md#security-against-targeted-tip-rewrite-sniping) gives the prize
that makes a one-block tip rewrite pay. This is the census of that prize: every block's total claimed
fees, counted against the break-even values that analysis computes.

A block's fee total bounds the prize a fee-driven snipe can collect, because re-mining the block's
transactions recovers at most their fees. A block below the break-even therefore cannot pay for the
attack however many transactions it holds, and no per-transaction data is needed: a coinbase-only table
suffices.

## Scope and data

Heights 478,559 to 976,326, the BCH chain from the 2017 fork to the tip of the cut: 497,768 blocks.
The BTC and BSV chains are excluded, as are pre-fork blocks, whose fees and subsidy belong to other
reward regimes.

Figures come from the coinbase cruncher in [aggi](https://gitlab.com/0353F40E/aggi); only `height` and
`total_sats_out` are read. A node reproduces them without aggi: `getblockstats <height>` reports
`subsidy` and `totalfee`, whose sum is `total_sats_out` (the fee fields are only populated where the
node runs with `-txindex`), and `getblock <hash> 2` gives the coinbase outputs to sum where they are
not.

Fees are claimed fees, `total_sats_out - subsidy`. They understate a miner's take by whatever he burned,
which the coinbase hides unless it drops below the subsidy. Nine blocks fall below it here, all within
heights 669,284-669,313 and each exactly 0.25 BCH short.

## Query

`height / 210000` is mainnet's era length. The recursive halving reproduces `(50 * COIN) >> halvings`
exactly, truncation included.

```sql
-- coinbase_info: one row per block, (height, total_sats_out).
WITH RECURSIVE
halvings(k, subsidy_sats) AS (
    SELECT 0, 5000000000
    UNION ALL
    SELECT k + 1, subsidy_sats / 2 FROM halvings WHERE k < 63
),
blk AS (
    SELECT c.height,
           c.total_sats_out - h.subsidy_sats AS fee_sats
    FROM coinbase_info AS c
    JOIN halvings AS h ON h.k = c.height / 210000
    WHERE c.height >= 478559
),
threshold(t, at_least_bch, pays) AS (
    VALUES (  37000000, '0.37', 'CHIP, 40%'),
           (  87000000, '0.87', 'CHIP, 25%'),
           ( 250000000, '2.5',  'today, 50%'),
           ( 410000000, '4.1',  'today, 40%'),
           ( 890000000, '8.9',  'today, 25%'),
           (2790000000, '27.9', 'today, 10%')
)
SELECT th.at_least_bch                                    AS fee_at_least_bch,
       th.pays                                            AS pays_a_sniper_at,
       COUNT(*)                                           AS blocks,
       printf('%.1f', COUNT(*) / (SELECT COUNT(*) / 52560.0 FROM blk))
                                                          AS per_year,
       MAX(b.height)                                      AS last_seen,
       (SELECT MAX(height) FROM coinbase_info) - MAX(b.height)
                                                          AS blocks_ago
FROM blk AS b
JOIN threshold AS th ON b.fee_sats >= th.t
GROUP BY th.t, th.at_least_bch, th.pays
ORDER BY th.t;
```

## Result

| fee at least | pays a sniper at | blocks | per year | last seen | blocks ago |
| --- | --- | ---: | ---: | ---: | ---: |
| 0.37 BCH | CHIP's rule, 40% | 404 | 42.7 | 884,065 | 92,261 |
| 0.87 BCH | CHIP's rule, 25% | 129 | 13.6 | 883,806 | 92,520 |
| 2.5 BCH | today's rule, 50% | 12 | 1.3 | 868,027 | 108,299 |
| 4.1 BCH | today's rule, 40% | 4 | 0.4 | 732,811 | 243,515 |
| 8.9 BCH | today's rule, 25% | 1 | 0.1 | 732,811 | 243,515 |
| 27.9 BCH | today's rule, 10% | 0 | 0.0 | none | none |

Edges are the n = 1 break-even prizes of `extras/races/sniping.py`, rounded: 0.370 BCH pays 40% of the
hashpower under the CHIP's rule and 0.865 BCH pays 25%, while 2.5, 4.08, 8.88 and 27.87 BCH pay 50%, 40%,
25% and 10% of it today. Per year is at the 10-minute target, over the 9.47 years the range spans.

## Reading

- **Fee totals do not accumulate.** 99.92% of the 497,759 blocks with a non-negative total claimed under
  0.37 BCH, averaging 0.0019 BCH each. A block's fees are a handful of transactions, not thousands of
  small ones adding up.
- **Even a full block cannot get there.** At the default 1 sat/byte relay floor, a block filled to the
  32 MB limit holds about 0.32 BCH, below the 0.37 BCH that pays a 40% sniper under the CHIP's rule and
  an order of magnitude below the 4.08 BCH that pays one today. At the same floor a 3.2 MB block holds
  0.032 BCH against the CHIP's 0.37. Fees have to be bid up, not merely packed in.
- **The tail that would pay has gone quiet, not just thin.** The last block with 0.37 BCH of fees is
  92,261 blocks back (about 1.8 years), the last with 2.5 BCH is 108,299 back (2.1 years), and the last
  with 4.1 BCH is 243,515 back (4.6 years).
- **The era-invariant view is stricter.** Measured as a fraction of the era's subsidy, 212 blocks in the
  range exceeded 10%, 91 exceeded 20%, and 20 exceeded 40%; 2 doubled the subsidy. That measure does not
  move with a halving, and it is the one the break-even ratios are stated in.
- **This bounds fee prizes only.** A sniper's target may be a single output rather than a block's fees:
  the segwit-recovery anyone-can-spend UTXO that drew a 2-block reorg carried no unusual block fee and is
  invisible here. The census bounds fee-driven sniping frequency, not extractable value in general.
