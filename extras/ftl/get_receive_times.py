#!/usr/bin/env python3
"""
Fetch mainnet block timestamps and node accept times from Chaingraph.

Walks heights downward from the tip, writing one row per block:

    height,timestamp,accepted_at

`timestamp` is the block header time (epoch seconds, from the API).
`accepted_at` is the earliest accept time recorded by a node whose name
matches --node, as epoch seconds with millisecond precision, unless
--iso-accept is given.

A height with no usable accept time is skipped, not fatal: the indexer may not
have caught up, the row may be momentarily absent, or every matching acceptor
may report a null accepted_at. Each such height is retried --retries times
before being counted, its height is appended to --gaps-out, and the walk
continues. The walk stops only on evidence of a boundary:

  * --max-gap-streak consecutive heights with no usable accept time
    (default 50): the live-receipt window has ended;
  * --max-lag-streak consecutive heights whose accepted_at - timestamp
    exceeds --max-lag (default 25): the node is bulk-syncing history;
  * a height whose timestamp precedes the node's first-connection time
    (or --since, when given): the block predates the node, so no live
    receipt can exist. This one is immediate -- it is the intended
    boundary, not a transient -- and retries are skipped there.

Rows are appended and flushed individually, so an interrupt leaves a usable
file; --resume continues it and re-attempts previously skipped heights, which
never entered the CSV. On a clean exit the CSV is rewritten sorted by
ascending height with duplicates removed, and the receive-lag quantiles are
printed.

Usage:
    ./dump_receive_times.py                     # auto tip, 1 req/s
    ./dump_receive_times.py --batch 25          # ~25x faster
    ./dump_receive_times.py --resume            # continue, retry holes
    ./dump_receive_times.py --since 1784300000  # explicit epoch cutoff
    ./dump_receive_times.py --print-query       # dump the GraphQL
"""

from __future__ import annotations

import argparse
import csv
import json
import os
import re
import statistics
import sys
import time
import urllib.error
import urllib.request
from datetime import datetime, timezone

ENDPOINT_DEFAULT = "https://gql.chaingraph.pat.mn/v1/graphql"
NODE_LIKE_DEFAULT = "%mainnet"
UPTIME_DEFAULT = "2025-05-24T20:28:36.299636"
MAX_LAG_DEFAULT = 1800.0         # 30 min: anything slower is a sync artifact
MAX_GAP_STREAK_DEFAULT = 50      # consecutive holes before calling the end
MAX_LAG_STREAK_DEFAULT = 25      # consecutive slow rows before calling sync
RETRIES_DEFAULT = 2
RETRY_DELAY_DEFAULT = 3.0


# ---------------------------------------------------------------- time

def parse_ts(s: str, offset: float = 0.0) -> float:
    """Parse 'YYYY-MM-DDTHH:MM:SS[.ffffff]' as UTC epoch seconds.

    Chaingraph emits no timezone suffix, so a naive value is taken as UTC;
    pass --accept-offset if the server's timestamps are not UTC.
    """
    s = s.strip()
    if s.endswith("Z"):
        s = s[:-1] + "+00:00"
    try:
        dt = datetime.fromisoformat(s)
    except ValueError:
        head, _, tail = s.partition(".")
        frac = "".join(c for c in tail if c.isdigit())[:6]
        dt = datetime.fromisoformat(f"{head}.{frac}" if frac else head)
    if dt.tzinfo is None:
        dt = dt.replace(tzinfo=timezone.utc)
    return dt.timestamp() + offset


def iso(epoch: float) -> str:
    return datetime.fromtimestamp(epoch, timezone.utc).strftime(
        "%Y-%m-%dT%H:%M:%SZ")


def parse_cell(s: str, offset: float = 0.0) -> float:
    """Epoch seconds from either output format this script writes."""
    try:
        return float(s)
    except ValueError:
        return parse_ts(s, offset)


# ---------------------------------------------------------------- transport

class QueryError(RuntimeError):
    """The server rejected the query itself: deterministic, never retried."""

    def __init__(self, message: str, query: str):
        super().__init__(message)
        self.query = query


def _gql(endpoint: str, query: str, timeout: float) -> dict:
    body = json.dumps({"query": query}).encode()
    req = urllib.request.Request(
        endpoint,
        data=body,
        headers={
            "Content-Type": "application/json",
            "Accept": "application/json",
            "User-Agent": "fablous-receive-times/1.2",
        },
    )
    with urllib.request.urlopen(req, timeout=timeout) as resp:
        raw = resp.read().decode()
    payload = json.loads(raw)            # JSONDecodeError -> caller retries
    if payload.get("errors"):
        msgs = "; ".join(
            str(e.get("message", e)) if isinstance(e, dict) else str(e)
            for e in payload["errors"])
        raise QueryError(msgs[:600], query)
    return payload.get("data") or {}


def gql(endpoint: str, query: str, timeout: float = 40.0,
        attempts: int = 4) -> dict:
    """Post one query. Transport errors retry with backoff; a rejected query
    raises QueryError immediately."""
    last: Exception | None = None
    for i in range(attempts):
        try:
            return _gql(endpoint, query, timeout)
        except QueryError:
            raise
        except urllib.error.HTTPError as e:
            body = ""
            try:
                body = e.read().decode()[:300]
            except Exception:
                pass
            if 400 <= e.code < 500:
                raise QueryError(
                    f"HTTP {e.code} {e.reason} {body}".strip(), query)
            last = e
        except (urllib.error.URLError, OSError, json.JSONDecodeError) as e:
            last = e
        if i + 1 < attempts:
            pause = 2 ** i
            print(f"  transport failure ({last}); retrying in {pause}s",
                  file=sys.stderr)
            time.sleep(pause)
    raise SystemExit(f"giving up after {attempts} attempts: {last}")


def braces_balanced(q: str) -> bool:
    """True if every { matches a } outside string literals."""
    depth = 0
    in_str = False
    esc = False
    for ch in q:
        if in_str:
            if esc:
                esc = False
            elif ch == "\\":
                esc = True
            elif ch == '"':
                in_str = False
            continue
        if ch == '"':
            in_str = True
        elif ch == "{":
            depth += 1
        elif ch == "}":
            depth -= 1
            if depth < 0:
                return False
    return depth == 0 and not in_str


def checked(q: str) -> str:
    if not braces_balanced(q):
        raise RuntimeError("generated GraphQL has unbalanced braces:\n" + q)
    return q


# ---------------------------------------------------------------- queries

def build_blocks_query(heights: list[int], node_like: str) -> str:
    """One request for a set of heights.

    Braces are written literally by concatenation, never inside an f-string:
    f-strings double every literal brace, which is exactly how the closing
    count goes wrong.

    The where-clause selects which BLOCKS come back (at least one matching
    acceptor); it does not filter the nested array, so node names are
    requested and the accept time is chosen client-side.
    """
    hl = ", ".join(str(int(h)) for h in heights)
    pat = json.dumps(node_like)
    return checked(
        "query {\n"
        "  block(where: {height: {_in: [" + hl + "]},"
        " accepted_by: {node: {name: {_like: " + pat + "}}}}) {\n"
        "    height\n"
        "    timestamp\n"
        "    accepted_by {\n"
        "      accepted_at\n"
        "      node { name }\n"
        "    }\n"
        "  }\n"
        "}"
    )


def fetch_tip(endpoint: str, timeout: float) -> int:
    """Highest height, via aggregate if available, else order_by."""
    agg = checked("query { block_aggregate { aggregate { max { height } } } }")
    try:
        d = gql(endpoint, agg, timeout)
        mx = ((d.get("block_aggregate") or {}).get("aggregate") or {}).get("max")
        if mx and mx.get("height") is not None:
            return int(mx["height"])
    except QueryError:
        pass
    ob = checked("query { block(limit: 1, order_by: {height: desc})"
                 " { height } }")
    d = gql(endpoint, ob, timeout)
    rows = d.get("block") or []
    if not rows:
        raise QueryError("could not read the chain tip; pass --tip", ob)
    return int(rows[0]["height"])


def fetch_blocks(endpoint: str, heights: list[int], node_like: str,
                 timeout: float) -> list[dict]:
    if not heights:
        return []
    q = build_blocks_query(heights, node_like)
    return gql(endpoint, q, timeout).get("block") or []


def inspect_accepted(block: dict, matches) -> tuple[float | None, list[str]]:
    """(earliest matching accept epoch or None, node names seen).

    The minimum guards against a reorg re-acceptance being recorded beside
    the original; the names are returned so a wrong --node is visible.
    """
    accs: list[float] = []
    names: list[str] = []
    for a in block.get("accepted_by") or []:
        node = a.get("node") or {}
        name = node.get("name") or ""
        if name:
            names.append(name)
        if not matches(name):
            continue
        s = a.get("accepted_at")
        if not s:
            continue
        try:
            accs.append(parse_ts(s))
        except ValueError:
            pass
    return (min(accs) if accs else None), names


# ---------------------------------------------------------------- helpers

def like_matcher(pattern: str):
    """SQL LIKE -> regex: % any run, _ one character."""
    parts = []
    for ch in pattern:
        if ch == "%":
            parts.append(".*")
        elif ch == "_":
            parts.append(".")
        else:
            parts.append(re.escape(ch))
    rx = re.compile("".join(parts), re.DOTALL)
    return lambda name: bool(rx.fullmatch(name or ""))


def chunked(it, size: int):
    buf: list = []
    for x in it:
        buf.append(x)
        if len(buf) >= size:
            yield buf
            buf = []
    if buf:
        yield buf


def read_heights(path: str) -> set[int]:
    done: set[int] = set()
    if not os.path.exists(path):
        return done
    with open(path, newline="") as f:
        for row in csv.reader(f):
            if not row or row[0] == "height":
                continue
            try:
                done.add(int(row[0]))
            except ValueError:
                pass
    return done


def sort_csv(path: str) -> None:
    """Sort ascending by height, dropping duplicates and malformed rows."""
    if not os.path.exists(path):
        return
    with open(path, newline="") as f:
        rows = list(csv.reader(f))
    if not rows or rows[0][:1] != ["height"]:
        return
    head, body = rows[0], rows[1:]
    seen: dict[int, list[str]] = {}
    for r in body:
        try:
            seen[int(r[0])] = r
        except (IndexError, ValueError):
            continue
    tmp = path + ".tmp"
    with open(tmp, "w", newline="") as f:
        w = csv.writer(f)
        w.writerow(head)
        w.writerows([seen[h] for h in sorted(seen)])
    os.replace(tmp, path)


def write_gaps(path: str, heights: list[int]) -> None:
    """Record skipped heights so a later pass can target just those."""
    if not heights:
        if os.path.exists(path):
            os.remove(path)
        return
    with open(path, "w") as f:
        for h in sorted(set(heights)):
            f.write(f"{h}\n")


def summarize(path: str, offset: float) -> None:
    if not os.path.exists(path):
        print(f"\n{path}: not written", file=sys.stderr)
        return
    heights: list[int] = []
    lags: list[float] = []
    with open(path, newline="") as f:
        for row in csv.DictReader(f):
            try:
                h = int(row["height"])
                ts = int(row["timestamp"])
                acc = parse_cell(row["accepted_at"], offset)
            except (KeyError, TypeError, ValueError):
                continue
            heights.append(h)
            lags.append(acc - ts)
    if not heights:
        print("\nno rows written", file=sys.stderr)
        return
    lags.sort()
    n = len(lags)

    def p(q: float) -> float:
        return lags[min(n - 1, max(0, round(q * (n - 1))))]

    print(f"\n{path}: {n} blocks, heights {min(heights)}..{max(heights)}")
    print("receive lag (accepted_at - timestamp), seconds:")
    print(f"  min {lags[0]:8.1f}   p50 {statistics.median(lags):8.1f}   "
          f"p90 {p(0.90):8.1f}")
    print(f"  p99 {p(0.99):8.1f}   p999 {p(0.999):8.1f}   "
          f"max {lags[-1]:8.1f}")


# ---------------------------------------------------------------- main

def main() -> int:
    ap = argparse.ArgumentParser(
        description="Dump mainnet block timestamps and node accept times.")
    ap.add_argument("--endpoint", default=ENDPOINT_DEFAULT)
    ap.add_argument("--node", default=NODE_LIKE_DEFAULT, metavar="PATTERN",
                    help="SQL LIKE pattern matched against the accepting "
                         "node's name, both server-side and client-side "
                         "(default: %(default)s)")
    ap.add_argument("--out", default="receive_times.csv")
    ap.add_argument("--tip", type=int, help="top height (default: query it)")
    ap.add_argument("--uptime", default=UPTIME_DEFAULT,
                    help="node first-connection time, ISO-8601 UTC; a block "
                         "mined before it cannot have a live receipt "
                         "(default: %(default)s)")
    ap.add_argument("--since", type=float,
                    help="explicit cutoff epoch; overrides --uptime")
    ap.add_argument("--max-lag", type=float, default=MAX_LAG_DEFAULT,
                    help="seconds; a larger accepted_at - timestamp counts "
                         "as a sync artifact (default: %(default)s)")
    ap.add_argument("--max-lag-streak", type=int,
                    default=MAX_LAG_STREAK_DEFAULT,
                    help="consecutive sync-artifact heights before the walk "
                         "concludes the node is bulk-syncing "
                         "(default: %(default)s)")
    ap.add_argument("--max-gap-streak", type=int,
                    default=MAX_GAP_STREAK_DEFAULT,
                    help="consecutive heights with no usable accept time "
                         "before the walk concludes the live window ended "
                         "(default: %(default)s)")
    ap.add_argument("--retries", type=int, default=RETRIES_DEFAULT,
                    help="re-fetch attempts for a height with no usable "
                         "accept time, before it is recorded as a gap "
                         "(default: %(default)s)")
    ap.add_argument("--retry-delay", type=float, default=RETRY_DELAY_DEFAULT,
                    help="seconds before each re-fetch (default: %(default)s)")
    ap.add_argument("--delay", type=float, default=1.0,
                    help="seconds between requests (default: %(default)s)")
    ap.add_argument("--batch", type=int, default=1,
                    help="heights per request (default: %(default)s)")
    ap.add_argument("--max-blocks", type=int, default=0,
                    help="hard cap on heights visited (default: all)")
    ap.add_argument("--resume", action="store_true",
                    help="skip heights already in --out and append; heights "
                         "recorded as gaps are re-attempted")
    ap.add_argument("--gaps-out", metavar="PATH",
                    help="file listing skipped heights, one per line "
                         "(default: <out>.gaps)")
    ap.add_argument("--iso-accept", action="store_true",
                    help="write accepted_at as ISO-8601 instead of epoch")
    ap.add_argument("--accept-offset", type=float, default=0.0,
                    help="seconds added to every accepted_at, to correct a "
                         "server whose timestamps are not UTC "
                         "(default: %(default)s)")
    ap.add_argument("--progress-every", type=int, default=10,
                    help="print progress every N batches (default: "
                         "%(default)s; 0 disables)")
    ap.add_argument("--print-query", action="store_true",
                    help="print the GraphQL for one height and exit, without "
                         "contacting the server")
    ap.add_argument("--timeout", type=float, default=40.0)
    args = ap.parse_args()

    if args.print_query:
        print(build_blocks_query([args.tip or 960000], args.node))
        return 0

    try:
        cutoff = (args.since if args.since is not None
                  else parse_ts(args.uptime))
    except ValueError:
        raise SystemExit(f"--uptime is not an ISO-8601 timestamp: "
                         f"{args.uptime!r}")
    try:
        tip = args.tip if args.tip is not None else fetch_tip(args.endpoint,
                                                              args.timeout)
    except QueryError as e:
        raise SystemExit(f"tip query rejected: {e}\n--- query ---\n{e.query}")

    batch_size = max(1, args.batch)
    max_gap_streak = max(1, args.max_gap_streak)
    max_lag_streak = max(1, args.max_lag_streak)
    retries = max(0, args.retries)
    gaps_path = args.gaps_out or (args.out + ".gaps")
    matcher = like_matcher(args.node)
    done = read_heights(args.out) if args.resume else set()

    print(f"endpoint   {args.endpoint}", file=sys.stderr)
    print(f"tip        {tip}", file=sys.stderr)
    print(f"cutoff     {iso(cutoff)} (a block mined before this ends the walk)",
          file=sys.stderr)
    print(f"node       {args.node!r}", file=sys.stderr)
    print(f"batch      {batch_size}   delay {args.delay:g}s   "
          f"max-lag {args.max_lag:g}s", file=sys.stderr)
    print(f"tolerance  {max_gap_streak} gaps, {max_lag_streak} sync rows, "
          f"{retries} retries", file=sys.stderr)
    if done:
        print(f"resuming   {len(done)} heights already in {args.out}",
              file=sys.stderr)

    def heights():
        h, n = tip, 0
        while h >= 0:
            if args.max_blocks and n >= args.max_blocks:
                return
            n += 1
            if h not in done:
                yield h
            h -= 1

    def classify(heights_in):
        """height -> (status, ts, acc, names); status in ok/gap/lag.

        Retries heights with no usable accept time --retries times, because a
        single null usually means the indexer has not caught up rather than
        that the live window ended. A height whose known timestamp is already
        before the cutoff is not retried: the caller is about to stop there,
        so extra requests would only slow the boundary down.
        """
        out: dict[int, tuple[str, int | None, float | None, list[str]]] = {}
        want = list(heights_in)
        attempt = 0
        while want:
            blocks = fetch_blocks(args.endpoint, want, args.node,
                                  args.timeout)
            by_h: dict[int, dict] = {}
            for b in blocks:
                try:
                    by_h[int(b["height"])] = b
                except (KeyError, TypeError, ValueError):
                    continue

            again: list[int] = []
            for h in want:
                b = by_h.get(h)
                ts: int | None = None
                acc: float | None = None
                names: list[str] = []
                status = "gap"
                if b is not None:
                    try:
                        ts = int(b["timestamp"])
                    except (KeyError, TypeError, ValueError):
                        ts = None
                    if ts is not None:
                        acc, names = inspect_accepted(b, matcher)
                        if acc is not None:
                            acc += args.accept_offset
                            status = ("lag" if acc - ts > args.max_lag
                                      else "ok")
                out[h] = (status, ts, acc, names)
                if status != "ok" and attempt < retries:
                    if ts is None or ts >= cutoff:
                        again.append(h)

            if not again:
                break
            attempt += 1
            print(f"  retrying {len(again)} height(s) in "
                  f"{args.retry_delay:g}s (attempt {attempt}/{retries}): "
                  f"{', '.join(str(h) for h in again[:8])}"
                  f"{' ...' if len(again) > 8 else ''}", file=sys.stderr)
            time.sleep(args.retry_delay)
            want = again
        return out

    append = bool(args.resume and os.path.exists(args.out)
                  and os.path.getsize(args.out) > 0)
    stop_reason: str | None = None
    written = 0
    gap_streak = 0
    lag_streak = 0
    gap_total = 0
    skipped: list[int] = []
    batch_no = 0
    t0 = time.time()

    fh = open(args.out, "a" if append else "w", newline="")
    writer = csv.writer(fh)
    if not append:
        writer.writerow(["height", "timestamp", "accepted_at"])

    try:
        for batch in chunked(heights(), batch_size):
            batch_no += 1
            try:
                res = classify(batch)
            except QueryError as e:
                stop_reason = f"query rejected: {e}"
                print(f"\nquery rejected: {e}\n--- query ---\n{e.query}",
                      file=sys.stderr)
                break

            stop = None
            for h in batch:                     # descending
                status, ts, acc, names = res[h]

                # The intended boundary: the block predates the node, so no
                # live receipt can exist. Not a transient, so it is immediate.
                if ts is not None and ts < cutoff:
                    stop = (f"height {h}: mined {iso(ts)}, before the node "
                            f"came up ({iso(cutoff)})")
                    break

                if status == "ok":
                    gap_streak = lag_streak = 0
                    cell = (
                        datetime.fromtimestamp(acc, timezone.utc).isoformat()
                        if args.iso_accept else f"{acc:.3f}")
                    writer.writerow([h, ts, cell])
                    fh.flush()
                    written += 1
                    continue

                # A hole, or a sync artifact: skip it and keep walking, but
                # only for so long before calling it a boundary.
                skipped.append(h)
                gap_total += 1

                if status == "lag":
                    lag_streak += 1
                    gap_streak = 0
                    if lag_streak >= max_lag_streak:
                        stop = (f"{lag_streak} consecutive heights with lag "
                                f"> {args.max_lag / 60:.1f} min (last {h}): "
                                f"the node is bulk-syncing, live window ended")
                        break
                else:
                    gap_streak += 1
                    lag_streak = 0
                    if gap_streak >= max_gap_streak:
                        seen = sorted(set(names))
                        stop = (f"{gap_streak} consecutive heights with no "
                                f"usable accept time (last {h}; nodes seen: "
                                f"{', '.join(seen) if seen else 'none'}): "
                                f"live window ended")
                        break
                continue

            if stop:
                stop_reason = stop
                break

            if args.progress_every and batch_no % args.progress_every == 0:
                rate = written / max(1e-9, time.time() - t0)
                print(f"  height {batch[0]:>7}   written {written:>6}   "
                      f"gaps {gap_total:>4}   {rate:5.1f} blk/s",
                      file=sys.stderr)
            time.sleep(args.delay)
    except KeyboardInterrupt:
        print("\ninterrupted", file=sys.stderr)
    finally:
        fh.close()

    if stop_reason:
        print(f"\nstopped: {stop_reason}", file=sys.stderr)
    elif written == 0 and not done:
        print("\nnothing written", file=sys.stderr)

    if gap_total:
        print(f"skipped {gap_total} height(s) with no usable receipt; "
              f"listed in {gaps_path}", file=sys.stderr)

    sort_csv(args.out)
    write_gaps(gaps_path, skipped)
    summarize(args.out, args.accept_offset)
    return 0


if __name__ == "__main__":
    sys.exit(main())
