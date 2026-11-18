#!/usr/bin/env python3
"""Print a per-chunk CSV of chain stats and stale-race counts, all from RPC.

Columns with --header:

  chunk_n,first_height,last_height,start_utc,mean_difficulty,
  mean_block_time_s,median_block_time_s,sum_blocksize,sum_txcount,
  block_count,stale_events,stale_forks,stale_blocks,stale_max_fork_depth

Chunks are CHUNK_SIZE (120) blocks wide:

    chunk_n = (height - --start) // 120 + 1

--no-min-difficulty is the only counting switch. Without it every fork and
every block is counted as the node reports them. With it:

  blocks  Main-chain blocks at difficulty 1 are excluded from mean and median
          difficulty, block times, sum_blocksize, sum_txcount and
          block_count. block_count reports survivors; when none survive, every
          stat column for that chunk is empty.

  races   A fork is measured only when the main-chain block at the contending
          slot F+1 and the fork's own block at that slot are BOTH above
          difficulty 1. Each fork is judged independently, so at one slot one
          fork can be dropped while another is counted. A surviving fork is
          trimmed before its first min-difficulty block, so a fork that goes
          quiet mid-branch contributes only its early blocks.

Stale columns, all attributed to the chunk holding the contending slot F+1:

  stale_events          1 per slot with at least one surviving fork.
  stale_forks           surviving fork tips at that slot, i.e. contenders
                        beyond the main block. A dropped fork is no fork.
  stale_blocks          distinct stale block hashes in all surviving spans of
                        that slot. Forks at one height are distinct hashes and
                        both count; a stem two tips trim back to is one hash
                        and counts once. Can exceed 120 in a chunk when a fork
                        is deeper than the chunk is wide.
  stale_max_fork_depth  longest surviving span in that chunk, as
                        trimmed_tip - F, so a 5-block fork reports 5.

  ./dump_difficulty.py --start 327989 --rpcport 8332
  ./dump_difficulty.py --start 327989 --count 240 --rpcport 8332
  ./dump_difficulty.py --start 327989 --no-min-difficulty --header > chunks.csv
"""
import argparse
import datetime
import json
import shlex
import statistics
import subprocess
import sys
import time

CHUNK_SIZE = 120
MIN_DIFFICULTY = 1.0
DIFF_EPS = 1e-9

COLUMNS = ("chunk_n,first_height,last_height,start_utc,mean_difficulty,"
           "mean_block_time_s,median_block_time_s,sum_blocksize,sum_txcount,"
           "block_count,stale_events,stale_forks,stale_blocks,"
           "stale_max_fork_depth")


def rpc(cli, *args):
    p = subprocess.run(cli + [str(a) for a in args],
                       capture_output=True, text=True)
    if p.returncode != 0:
        sys.exit(f"{' '.join(cli)} {' '.join(map(str, args))} failed: "
                 f"{p.stderr.strip()}")
    return p.stdout.strip()


def rpc_soft(cli, *args):
    """stdout, or None when the call fails (pruned node, missing hash)."""
    p = subprocess.run(cli + [str(a) for a in args],
                       capture_output=True, text=True)
    return p.stdout.strip() if p.returncode == 0 else None


def is_min(d):
    return d is not None and d <= MIN_DIFFICULTY + DIFF_EPS


def iso_utc(ts):
    if ts is None:
        return ""
    return (datetime.datetime.fromtimestamp(ts, datetime.timezone.utc)
            .strftime("%Y-%m-%dT%H:%M:%SZ"))


def fmt(v):
    return "" if v is None else f"{v:.10g}"


def compact(nums):
    out, i = [], 0
    while i < len(nums):
        j = i
        while j + 1 < len(nums) and nums[j + 1] == nums[j] + 1:
            j += 1
        out.append(f"{nums[i]}" if i == j else f"{nums[i]}..{nums[j]}")
        i = j + 1
    return ",".join(out)


def census_stale(cli, filtering, start, last, say):
    """(events, forks, blocks, max_depth) per chunk, from getchaintips alone.

    A fork is a chain tip that is not active. Its contending slot is
    forkHeight + 1, where forkHeight = height - branchlen. With `filtering`
    on, a fork needs the main block and its own slot block above difficulty 1
    and is trimmed before its first min-difficulty block. Every surviving
    fork contributes to its slot's chunk.
    """
    tips = json.loads(rpc(cli, "getchaintips"))
    if not any(t["status"] == "active" for t in tips):
        sys.exit("getchaintips returned no 'active' tip")

    hdr_cache, hash_cache = {}, {}

    def header(bh):
        if not bh:
            return None
        if bh not in hdr_cache:
            raw = rpc_soft(cli, "getblockheader", bh)
            hdr_cache[bh] = None if raw is None else json.loads(raw)
        return hdr_cache[bh]

    def main_hash(h):
        if h not in hash_cache:
            hash_cache[h] = rpc_soft(cli, "getblockhash", h)
        return hash_cache[h]

    def difficulty(bh):
        hd = header(bh)
        d = None if hd is None else hd.get("difficulty")
        return None if d is None else float(d)

    drops = {"main_min": 0, "sibling_min": 0, "trimmed": 0,
             "unknown": 0, "out_of_range": 0, "guarded": 0}
    slots = {}          # slot height -> {forks, depths, blocks}
    seen = set()        # dedupes stems shared by fork-of-fork tips

    for t in tips:
        if t["status"] == "active":
            continue
        tip_h, bl = int(t["height"]), int(t["branchlen"])
        if bl < 1:
            continue
        fork, slot = tip_h - bl, tip_h - bl + 1
        if not (start <= slot <= last):
            drops["out_of_range"] += 1
            continue

        # walk the fork back from its tip, one header per block, cached
        nodes, bh, h = {}, t["hash"], tip_h
        while h >= slot and bh:
            hd = header(bh)
            if hd is None:
                break
            d = hd.get("difficulty")
            nodes[h] = (bh, None if d is None else float(d))
            bh = hd.get("previousblockhash")
            h -= 1

        # the slot block must be a real sibling of the main-chain block
        mh = main_hash(slot)
        if mh is not None and slot in nodes:
            b1 = nodes[slot][0]
            if b1 == mh:
                sys.exit(f"fork at {tip_h}: block at slot height {slot} is "
                         f"the main-chain block; getchaintips is inconsistent")
            parent = (header(b1) or {}).get("previousblockhash")
            mf = main_hash(fork)
            if parent and mf and parent != mf:
                sys.exit(f"fork at {tip_h}: slot block parent "
                         f"{parent[:16]} is not the main-chain block at "
                         f"height {fork}")
            drops["guarded"] += 1

        span = (1, bl)
        if filtering:
            main_d = difficulty(mh)
            if main_d is not None and is_min(main_d):
                drops["main_min"] += 1
                continue
            if main_d is None:
                # pruned main header: cannot apply the rule, keep untrimmed
                drops["unknown"] += 1
            else:
                cut = None
                for depth in range(1, bl + 1):
                    node = nodes.get(fork + depth)
                    if node is None or node[1] is None:
                        drops["unknown"] += 1
                        break
                    if is_min(node[1]):
                        cut = depth
                        break
                if cut == 1:
                    drops["sibling_min"] += 1
                    continue
                if cut is not None:
                    span = (1, cut - 1)
                    drops["trimmed"] += 1

        lo, hi = span
        s = slots.setdefault(slot, {"forks": 0, "depths": [], "blocks": 0})
        s["forks"] += 1
        s["depths"].append(hi - lo + 1)
        for depth in range(lo, hi + 1):
            node = nodes.get(fork + depth)
            if node is None:
                continue
            if node[0] in seen:      # shared stem: count the block once
                continue
            seen.add(node[0])
            s["blocks"] += 1

    events, forks, blocks, max_depth = {}, {}, {}, {}
    for slot, s in slots.items():
        cn = (slot - start) // CHUNK_SIZE + 1
        events[cn] = events.get(cn, 0) + 1
        forks[cn] = forks.get(cn, 0) + s["forks"]
        blocks[cn] = blocks.get(cn, 0) + s["blocks"]
        max_depth[cn] = max(max_depth.get(cn, 0), max(s["depths"]))

    parts = [f"{len(slots)} event(s)", f"{sum(forks.values())} fork(s)",
             f"{sum(blocks.values())} block(s)"]
    for key, label in (("trimmed", "trimmed"), ("main_min", "main-min"),
                       ("sibling_min", "sibling-min"),
                       ("unknown", "kept-unknown"), ("guarded", "guarded")):
        if drops[key]:
            parts.append(f"{drops[key]} {label}")
    say(f"# stale: {', '.join(parts)}")
    if drops["out_of_range"]:
        say(f"# {drops['out_of_range']} fork(s) with slot outside "
            f"{start}..{last} ignored")

    for slot in sorted(slots)[:12]:
        s = slots[slot]
        depths = ",".join(str(d) for d in s["depths"])
        say(f"#   slot {slot}: {s['forks']} fork(s), depth(s) {depths}, "
            f"{s['blocks']} block(s)")
    if len(slots) > 12:
        say(f"#   ... {len(slots) - 12} more slot(s)")

    return events, forks, blocks, max_depth


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--cli", default="./bitcoin-cli",
                    help="bitcoin-cli command (may include extra args)")
    ap.add_argument("--rpcport", type=int, default=None,
                    help="append -rpcport=<port> to the cli argv")
    ap.add_argument("--start", type=int, default=327989,
                    help="first block height (default 327989)")
    ap.add_argument("--count", type=int, default=0,
                    help="number of blocks (default 0: from --start to tip)")
    ap.add_argument("--no-min-difficulty", action="store_true",
                    help="exclude difficulty-1 blocks from every statistic "
                         "and count only forks whose main block and slot "
                         "block are both above difficulty 1, trimmed before "
                         "their first difficulty-1 block")
    ap.add_argument("--header", action="store_true",
                    help="write the CSV header row")
    ap.add_argument("-q", "--quiet", action="store_true",
                    help="suppress progress output on stderr")
    a = ap.parse_args()

    cli = shlex.split(a.cli)
    if a.rpcport is not None:
        cli.append(f"-rpcport={a.rpcport}")

    tip = int(rpc(cli, "getblockcount"))
    count = a.count or tip - a.start + 1
    last = a.start + count - 1
    if a.start < 0:
        sys.exit(f"--start must be >= 0 (got {a.start})")
    if count < 1 or last > tip:
        sys.exit(f"range {a.start}..{last} is invalid for node tip {tip}")

    nblocks = last - a.start + 1
    nchunks = (nblocks + CHUNK_SIZE - 1) // CHUNK_SIZE
    tty = sys.stderr.isatty()

    def say(msg, end="\n"):
        if not a.quiet:
            print(msg, file=sys.stderr, end=end, flush=True)

    say(f"# {a.start}..{last}: {nblocks} blocks in {nchunks} chunk(s)"
        + (" (min-difficulty excluded)" if a.no_min_difficulty else ""))

    events, forks, blocks, max_depth = census_stale(
        cli, a.no_min_difficulty, a.start, last, say)

    t0 = time.monotonic()

    if a.header:
        print(COLUMNS)

    chunks = {}
    n_excluded = 0
    for h in range(a.start, last + 1):
        chunk_n = (h - a.start) // CHUNK_SIZE + 1
        acc = chunks.get(chunk_n)
        if acc is None:
            # first_height/start_utc describe the chunk, not the surviving
            # subset, so they stay stable under the block filter
            acc = chunks[chunk_n] = {
                "first_height": h, "last_height": h, "start_utc": None,
                "prev_t": None, "gaps": [], "dsum": 0.0, "n": 0,
                "size": 0, "tx": 0,
            }
        acc["last_height"] = h

        bh = rpc(cli, "getblockhash", h)
        hdr = json.loads(rpc(cli, "getblockheader", bh))
        t = int(hdr["time"])
        diff = float(hdr["difficulty"])
        ntx = int(hdr["nTx"])
        if acc["start_utc"] is None:
            acc["start_utc"] = t

        if a.no_min_difficulty and is_min(diff):
            n_excluded += 1
        else:
            # only qualifying blocks need the body; skips a getblock per
            # excluded block
            size = len(rpc(cli, "getblock", bh, 0)) // 2
            acc["n"] += 1
            acc["dsum"] += diff
            acc["size"] += size
            acc["tx"] += ntx
            if acc["prev_t"] is not None:
                # gap to the previous qualifying block, so a run of excluded
                # blocks is spanned rather than dropped
                acc["gaps"].append(t - acc["prev_t"])
            acc["prev_t"] = t

        done = h - a.start + 1
        pct = done * 100 // nblocks
        if tty:
            say(f"\rchunk {chunk_n}/{nchunks} block {h} "
                f"{done}/{nblocks} {pct:3d}%", end="")
        elif done % CHUNK_SIZE == 0 or done == nblocks:
            say(f"# chunk {chunk_n}/{nchunks} done at height {h} "
                f"({done}/{nblocks}, {pct}%)")

    if tty:
        sys.stderr.write("\n")
    say(f"# done: {nblocks} blocks in {time.monotonic() - t0:.1f}s")
    if n_excluded:
        say(f"# excluded {n_excluded} block(s) at difficulty "
            f"{MIN_DIFFICULTY:g} ({n_excluded * 100 / nblocks:.1f}%)")

    empty = []
    for chunk_n in sorted(chunks):
        c = chunks[chunk_n]
        n, gaps = c["n"], c["gaps"]
        if n == 0:
            empty.append(chunk_n)
        row = [
            chunk_n, c["first_height"], c["last_height"],
            iso_utc(c["start_utc"]),
            fmt(c["dsum"] / n if n else None),
            fmt(sum(gaps) / len(gaps) if gaps else None),
            fmt(statistics.median(gaps) if gaps else None),
            str(c["size"]) if n else "",
            str(c["tx"]) if n else "",
            n,
            events.get(chunk_n, 0), forks.get(chunk_n, 0),
            blocks.get(chunk_n, 0), max_depth.get(chunk_n, 0),
        ]
        print(",".join(str(x) for x in row))

    if empty:
        say(f"# {len(empty)} chunk(s) had no qualifying blocks, stats left "
            f"empty: {compact(empty)}")


if __name__ == "__main__":
    main()
