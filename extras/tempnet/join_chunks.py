#!/usr/bin/env python3
"""Join pulsehawk chain stats with per-chunk sums on chunk_n.

  ./join_chunks.py                     # chunks.csv + pulsehawk.csv -> stdout
  ./join_chunks.py -c dump_chunks_nomin.csv -p pulsehawk_nomin.csv \
                   -o joined_nomin.csv
  ./join_chunks.py --inner             # drop chunk_n present in only one file
  ./join_chunks.py --outer             # keep everything (any SQLite version)

Column contract
---------------
pulsehawk.csv is the base. Two shapes are accepted:

  A  12 fields: chunk_n,first_height,last_height,start_utc,mean_difficulty,
     mean_block_time_s,median_block_time_s,stale_blocks,stale_events,
     listener_coverage_pct,full_coverage,block_count
  B  11 fields: the same, without block_count.

chunks.csv (dump_chunks.py) is attached, and contributes ONLY the block
size / throughput sums plus the block_count those sums are normalised by:

    sum_blocksize, sum_txcount, block_count

Three shapes are accepted, all carrying block_count:

  A  10 fields: ... median_block_time_s,sum_blocksize,sum_txcount,block_count
  B  12 fields: the same plus stale_blocks,stale_events (legacy layout)
  C  14 fields: the current dump_chunks.py output -- shape A plus
     stale_events,stale_forks,stale_blocks,stale_max_fork_depth, in the
     dumper's column order (headerless input is matched positionally)

Stale data comes from pulsehawk ALONE: chunks.csv's stale columns are loaded
but never selected, so the two sources can never be mixed. block_count comes
from chunks.csv even when pulsehawk carries its own, because the plot divides
sum_blocksize by it: numerator and denominator must describe the same
min-difficulty-filtered population. A disagreement is reported.

Output: pulsehawk's columns in pulsehawk's order, minus its block_count,
then block_count, sum_blocksize, sum_txcount from chunks.csv -- the names
plot_chunks.py reads.

Inputs may or may not have a header row; CRLF, blank lines and ragged rows
are normalised. An unrecognised schema is a hard error listing every
accepted shape. Standard library only.
"""
import argparse
import csv
import sqlite3
import sys

PULSE = {
    "A": ("chunk_n,first_height,last_height,start_utc,mean_difficulty,"
          "mean_block_time_s,median_block_time_s,stale_blocks,stale_events,"
          "listener_coverage_pct,full_coverage,block_count").split(","),
    "B": ("chunk_n,first_height,last_height,start_utc,mean_difficulty,"
          "mean_block_time_s,median_block_time_s,stale_blocks,stale_events,"
          "listener_coverage_pct,full_coverage").split(","),
}
OURS = {
    "A": ("chunk_n,first_height,last_height,start_utc,mean_difficulty,"
          "mean_block_time_s,median_block_time_s,sum_blocksize,sum_txcount,"
          "block_count").split(","),
    "B": ("chunk_n,first_height,last_height,start_utc,mean_difficulty,"
          "mean_block_time_s,median_block_time_s,sum_blocksize,sum_txcount,"
          "block_count,stale_blocks,stale_events").split(","),
    "C": ("chunk_n,first_height,last_height,start_utc,mean_difficulty,"
          "mean_block_time_s,median_block_time_s,sum_blocksize,sum_txcount,"
          "block_count,stale_events,stale_forks,stale_blocks,"
          "stale_max_fork_depth").split(","),
}
INT_COLS = {"chunk_n", "first_height", "last_height", "sum_blocksize",
            "sum_txcount", "block_count", "stale_blocks", "stale_events",
            "stale_forks", "stale_max_fork_depth"}
REAL_COLS = {"mean_difficulty", "mean_block_time_s", "median_block_time_s",
             "listener_coverage_pct"}


def say(msg):
    print(msg, file=sys.stderr)


def load(path, label, shapes):
    """(kind, columns, rows) with values converted; '' becomes None."""
    with open(path, newline="", encoding="utf-8-sig") as f:
        raw = [r for r in csv.reader(f) if any(c.strip() for c in r)]
    if not raw:
        sys.exit(f"error: {label}: empty file")

    def norm(row):
        return [c.strip().lower() for c in row]

    kind, body = None, raw
    if norm(raw[0])[0] == "chunk_n":
        head = norm(raw[0])
        for k, cols in shapes.items():
            if head == cols:
                kind = k
                break
        if kind is None:
            say(f"error: {label}: unrecognised header")
            say(f"  found:    {','.join(head)}")
            for cols in shapes.values():
                say(f"  expected: {','.join(cols)}")
            sys.exit(1)
        body = raw[1:]
    else:
        for k, cols in shapes.items():
            if len(raw[0]) == len(cols):
                kind = k
                break
        if kind is None:
            counts = " or ".join(str(len(c)) for c in shapes.values())
            say(f"error: {label}: {len(raw[0])} fields and no header; "
                f"expected {counts}")
            for k, cols in shapes.items():
                say(f"  {k}: {','.join(cols)}")
            sys.exit(1)

    cols = shapes[kind]
    rows = []
    for i, r in enumerate(body, 1):
        if len(r) != len(cols):
            say(f"warn: {path}: row {i} has {len(r)} fields, "
                f"expected {len(cols)}")
            continue
        row = []
        for col, cell in zip(cols, r):
            cell = cell.strip()
            if not cell:
                row.append(None)
            elif col in INT_COLS:
                row.append(int(float(cell)))
            elif col in REAL_COLS:
                row.append(float(cell))
            else:
                row.append(cell)
        rows.append(tuple(row))
    return kind, cols, rows


def main():
    ap = argparse.ArgumentParser(add_help=True)
    ap.add_argument("-c", "--chunks", default="chunks.csv",
                    help="per-chunk sums from dump_chunks.py")
    ap.add_argument("-p", "--pulse", default="pulsehawk.csv",
                    help="pulsehawk chain stats")
    ap.add_argument("-o", "--out", help="write CSV here (default: stdout)")
    mode = ap.add_mutually_exclusive_group()
    mode.add_argument("--inner", action="store_true",
                      help="inner join (default: left join on pulsehawk)")
    mode.add_argument("--outer", action="store_true",
                      help="full outer join")
    ap.add_argument("--keep-db", action="store_true",
                    help="save the sqlite db to join_chunks.db")
    a = ap.parse_args()

    pkind, pcols, prows = load(a.pulse, "pulsehawk", PULSE)
    ckind, ccols, crows = load(a.chunks, "chunks.csv", OURS)

    db = sqlite3.connect(":memory:")

    def create(name, cols, rows):
        types = ["INTEGER" if c in INT_COLS else
                 "REAL" if c in REAL_COLS else "TEXT" for c in cols]
        db.execute(f"CREATE TABLE {name} (" +
                   ",".join(f"{c} {t}" for c, t in zip(cols, types)) + ")")
        db.executemany(f"INSERT INTO {name} VALUES "
                       f"({','.join('?' * len(cols))})", rows)

    create("pulse", pcols, prows)
    create("chunks", ccols, crows)
    one = lambda q: db.execute(q).fetchone()[0]

    # ---- sanity report ----
    np_, nc = one("SELECT count(*) FROM pulse"), one("SELECT count(*) FROM chunks")
    nmatch = one("SELECT count(*) FROM pulse p JOIN chunks c USING (chunk_n)")
    ponly = one("SELECT count(*) FROM pulse p WHERE NOT EXISTS "
                "(SELECT 1 FROM chunks c WHERE c.chunk_n = p.chunk_n)")
    conly = one("SELECT count(*) FROM chunks c WHERE NOT EXISTS "
                "(SELECT 1 FROM pulse p WHERE p.chunk_n = c.chunk_n)")
    say(f"# pulsehawk: {np_} rows (shape {pkind}), chunks.csv: {nc} rows "
        f"(shape {ckind})")
    say(f"# matched: {nmatch}, pulsehawk-only: {ponly}, chunks.csv-only: {conly}")
    say("# stale_blocks/stale_events from: pulsehawk")
    say("# block_count/sum_blocksize/sum_txcount from: chunks.csv")

    if "block_count" in pcols:
        ndiff = one("SELECT count(*) FROM pulse p JOIN chunks c USING (chunk_n) "
                    "WHERE p.block_count <> c.block_count")
        if ndiff:
            say(f"# note: block_count differs for {ndiff} chunk(s) between "
                "pulsehawk and chunks.csv (different min-difficulty filters); "
                "using chunks.csv so it matches the sums it divides")
    if not a.outer and conly:
        say(f"# note: {conly} chunk(s) exist only in chunks.csv and are "
            "dropped by the left join on pulsehawk; use --outer to keep them")
    if a.inner and ponly:
        say(f"# note: --inner drops {ponly} pulsehawk-only chunk(s)")
    if not a.inner and ponly:
        say(f"# note: {ponly} pulsehawk-only chunk(s) will carry empty "
            "sum_blocksize/sum_txcount/block_count, drawn as gaps")
    for t in ("pulse", "chunks"):
        dups = one(f"SELECT group_concat(chunk_n) FROM (SELECT chunk_n "
                   f"FROM {t} GROUP BY chunk_n HAVING count(*) > 1)")
        if dups:
            say(f"warn: duplicate chunk_n in {t}: {dups}")

    # ---- the join ----
    # Only p.* plus the three sums-side fields are selected; chunks' stale
    # columns (shapes B, C) are never read: pulsehawk alone supplies stale.
    pfields = [c for c in pcols if c not in ("chunk_n", "block_count")]
    psel = ", ".join(f"p.{c}" for c in pfields)
    tail = "c.block_count, c.sum_blocksize, c.sum_txcount"
    join = "INNER" if a.inner else "LEFT"
    base = (f"SELECT p.chunk_n, {psel}, {tail} FROM pulse p "
            f"{join} JOIN chunks c USING (chunk_n)")
    if a.outer:
        nulls = ", ".join("NULL" for _ in pfields)
        base += (f" UNION ALL SELECT c.chunk_n, {nulls}, {tail} "
                 "FROM chunks c WHERE NOT EXISTS "
                 "(SELECT 1 FROM pulse p WHERE p.chunk_n = c.chunk_n)")
    rows = db.execute(base + " ORDER BY 1").fetchall()

    header = ["chunk_n"] + pfields + ["block_count", "sum_blocksize",
                                      "sum_txcount"]
    fh = open(a.out, "w", newline="") if a.out else sys.stdout
    w = csv.writer(fh)
    w.writerow(header)
    w.writerows(rows)
    if a.out:
        fh.close()
        say(f"# wrote {a.out}")

    if a.keep_db:
        dest = sqlite3.connect("join_chunks.db")
        db.backup(dest)
        dest.close()
        say("# kept db: join_chunks.db")


if __name__ == "__main__":
    main()
