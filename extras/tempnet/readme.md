Per-chunk chain statistics for a CPU-mined testnet, built from RPC only.

    dump_chunks.py       -> chunks.csv      (blocks, stats, stale counts)
    join_chunks.sh       -> joined.csv      (join with pulsehawk.csv on chunk_n)
    plot_chunks.py       -> chunks.png      (six stacked panels)

## Chunking

    CHUNK_SIZE = 120
    chunk_n    = (height - start) // 120 + 1

Numbering starts at the first block queried, so the same height gets a
different chunk_n if `--start` moves. Every row carries `first_height` and
`last_height`, which are also what `pulsehawk.csv` uses, so a misaligned join
is detectable rather than silent.

## Columns

| column | source | meaning |
| --- | --- | --- |
| `first_height`, `last_height` | chunk | span, independent of filtering |
| `start_utc` | chunk's first block time | always present |
| `mean_difficulty` | qualifying blocks | arithmetic mean |
| `mean_block_time_s` | qualifying blocks | mean gap between consecutive |
| `median_block_time_s` | qualifying blocks | median of those gaps |
| `sum_blocksize` | qualifying blocks | serialized size, bytes |
| `sum_txcount` | qualifying blocks | `nTx` sum |
| `block_count` | qualifying blocks | how many passed |
| `stale_events` | slot | slots with >= 1 surviving fork |
| `stale_forks` | slot | surviving fork tips |
| `stale_blocks` | slot | distinct fork block hashes |
| `stale_max_fork_depth` | slot | longest span, `trimmed_tip - F` |

`first_height`, `last_height`, `start_utc` describe the chunk itself, never the
surviving subset, so they are identical with and without filtering.

## Empty vs zero

Stat columns are *empty* when `block_count = 0` — nothing was measured, so there
is no mean to report. They are never `0`, which would average as if real.
Stale columns are always integers: `0` means measured zero, not missing.

Gaps for block time are taken between consecutive *qualifying* blocks, so a run
of excluded blocks is spanned rather than dropped, and a chunk with fewer than
two qualifying blocks has no gap and reports an empty time.

## Stale races

A fork is a non-active `getchaintips` entry with `forkHeight = height - branchlen`.
Its contending slot is `F+1`, and all four stale columns are attributed to the
chunk containing that slot — a fork is one event in one chunk, however deep.

Blocks are deduplicated by hash across the whole scan:

- two forks at one height are distinct hashes, both count
- a stem two tips trim back to is one hash, counted once

Example: slot `F+1` with S1 at `d=1`, S2 kept to depth 2, S3 kept to depth 2

| events | forks | blocks | max depth |
| --- | --- | --- | --- |
| 1 | 2 | 4 | 2 |

S1 disappears entirely: no event share, no fork, no block.

## The `d=1` convention

Two independent rules, both switched by `--no-min-difficulty`.

**Blocks.** Main-chain blocks at difficulty 1 are excluded from every stat
column and from `block_count`.

**Forks.** A fork is measured only if its own slot block is above difficulty 1
*and* the main-chain block at that slot is too. Each fork is judged on its own,
so one slot can drop one fork and keep another. A surviving fork is trimmed
before its first difficulty-1 block.

| | all forks | only `d>1` |
| --- | --- | --- |
| trigger | none | main block at `F+1` must be `d>1`, and fork block at `F+1` must be `d>1` |
| fork body | full `branchlen` | cut before first `d=1` block |
| `d=1` at slot | counted | fork dropped |
| `d=1` mid-fork | counted | trimmed, earlier blocks kept |
| main block `d=1` | counted | every fork at that slot dropped |

Rationale: a `d=1` block follows a gap past twice the target interval, so it is
a timing carveout carrying no comparable work. Counting a race against it
measures the carveout, not propagation. Same for a fork that goes quiet
mid-branch: only the part that raced at full weight is a race.

Failure mode: if the node cannot supply a header (pruned), the fork is kept
untrimmed and a `kept-unknown` tally is printed on stderr. Over-counting is
visible; silently under-counting would look like an absence of races.

## Caveats

- `stale_blocks` can exceed 120 in a chunk: a fork deeper than the chunk is
  wide lands entirely in the slot's chunk. `stale_max_fork_depth` is the hint.
- Forks whose slot falls outside `--start .. last` are ignored completely,
  including blocks that would have fallen inside the window.
- Without the flag the run is an upper bound; with it, the measurement.

## Results

Plots:

all | nomin
-- | --
![img](./chunks.png) | ![img](./chunks_nomin.png)
