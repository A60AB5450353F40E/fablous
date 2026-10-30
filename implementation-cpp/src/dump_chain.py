#!/usr/bin/env python3
"""
Dump raw blocks + sidecars for blockchain_test.

  ./dump_chain.py --start 327900 --network chipnet          # to node tip
  ./dump_chain.py --start 327900 --count 116                # fixed range

  -> chain_327900.raw        concatenated wire-format blocks
     chain_327900.hdr.tsv    height hash time mediantime target_time
                             next_target_time ticks bits size
     chain_327900.prev.tsv   pre-checkpoint prevouts:
                             txid vout sats height iscoinbase mtp
     chain_327900.abla.tsv   per-block ABLA state, incl. the checkpoint row
     checkpoint_327900.env   ready-to-source run parameters

Field notes:
  bits is the hex string as emitted by RPC (e.g. "1804dafe"), not an integer.
  ticks is the block's cumulative tick count, inclusive of its own interval.
  target_time is the interval used to mine this block; next_target_time is the
  interval the next block will use. They differ only across a schedule change.
  blocksizelimit already includes the chain floor, since the node applies
  max(floor, stateLimit) before emitting it. The floor can never exceed the
  state limit here (epsilon >= epsilon0, beta >= beta0), so the two agree and
  the column is directly comparable to State::GetBlockSizeLimit().

ABLA activation:
  When the checkpoint carries an ablastate, its row is emitted first so the
  first replayed block's nextblocksizelimit is comparable (it reads the h-1
  row). With --no-abla, the first in-range block that has an ablastate is the
  activation block; the verifier -- not this script -- asserts its state is the
  reset State{size, epsilon0, beta0, tau}.

2027 activation:
  H_a is the last 600-tick block, identified by target_time == 600 and
  next_target_time != 600. The checkpoint itself can be H_a, detected from the
  checkpoint header. A checkpoint that is already post-activation (interval
  60) cannot reveal H_a and requires --activation-height.

MTP:
  BCHN's GetMedianTimePast() indexes the sorted window at size / 2 over however
  many ancestors exist, so genesis returns its own timestamp. mtp_of() matches
  that. The per-block cross-check against RPC mediantime is a real mismatch
  detector, and the seeded checkpoint MTP is asserted outright.

--verbosity 3 supplies prevouts. --verbosity 2 still supplies ablastate (it
comes from blockToJSONCommon, not the prevout path), so an ABLA-agreement run
works on a build without verbosity 3; only prev.tsv is then empty.
"""
import argparse
import json
import shlex
import subprocess
import sys
from collections import deque
from decimal import Decimal
from pathlib import Path

COIN = Decimal(100_000_000)

NET_DEFAULTS = {
    "chipnet":  {"activation_mtp": 1794744000},
    "mainnet":  {"activation_mtp": 1810382400},
    "testnet3": {"activation_mtp": 1810382400},
    "testnet4": {"activation_mtp": 1810382400},
    "scalenet": {"activation_mtp": 1810382400},
    "regtest":  {"activation_mtp": 1810382400},
}


def make_cli(spec):
    return shlex.split(spec)


def rpc_str(cli, *args):
    """For RPCs that print a bare string: getblockhash, getblock <h> 0."""
    p = subprocess.run(cli + [str(a) for a in args],
                       capture_output=True, text=True)
    if p.returncode != 0:
        sys.exit(f"{' '.join(cli)} {' '.join(map(str, args))} failed: "
                 f"{p.stderr.strip()}")
    return p.stdout.strip()


def rpc(cli, *args):
    """For RPCs that print JSON."""
    p = subprocess.run(cli + [str(a) for a in args],
                       capture_output=True, text=True)
    if p.returncode != 0:
        sys.exit(f"{' '.join(cli)} {' '.join(map(str, args))} failed: "
                 f"{p.stderr.strip()}")
    return json.loads(p.stdout, parse_float=Decimal)


def sats(v):
    return int(Decimal(v) * COIN)


def mtp_of(times):
    """BCHN GetMedianTimePast(): sorted window indexed at size / 2."""
    v = sorted(times)
    return v[len(v) // 2]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--cli", default="./bitcoin-cli")
    ap.add_argument("--start", type=int, default=327900)
    ap.add_argument("--count", type=int, default=0,
                    help="number of blocks (default 0: from --start to the node "
                         "tip; 1 selects exactly one block)")
    ap.add_argument("--network", default="chipnet")
    ap.add_argument("--activation-mtp", type=int)
    ap.add_argument("--activation-height", type=int,
                    help="2027 activation height H_a; required when the "
                         "checkpoint is already post-activation")
    ap.add_argument("--no-abla", action="store_true",
                    help="checkpoint predates ABLA activation; ABLA is absent "
                         "until the in-range activation height")
    ap.add_argument("--abla-activation-height", type=int,
                    help="expected ABLA activation height (cross-check on "
                         "in-range detection)")
    ap.add_argument("--out-prefix")
    ap.add_argument("--verbosity", type=int, default=3,
                    help="3 for prevouts; 2 if your build lacks 3 "
                         "(prevouts absent)")
    ap.add_argument("--quiet", action="store_true")
    a = ap.parse_args()

    if a.start < 1:
        sys.exit(f"--start must be >= 1 (got {a.start}); the checkpoint is start-1")

    cli = make_cli(a.cli)

    # Snapshot the tip once, so the reported range, the .raw file and the env
    # file all describe the same height interval even if blocks arrive while
    # we dump.
    tip_h = int(rpc(cli, "getblockcount"))
    if a.count == 0:
        if a.start > tip_h:
            sys.exit(f"--start {a.start} is above the node tip {tip_h}")
        count = tip_h - a.start + 1
    else:
        if a.count < 1:
            sys.exit(f"--count must be >= 1 (got {a.count}); omit it to dump to "
                     f"the tip")
        count = a.count
        if a.start + count - 1 > tip_h:
            sys.exit(f"range {a.start}..{a.start + count - 1} extends past node "
                     f"tip {tip_h}")
    start = a.start

    prev_h = start - 1
    prefix = a.out_prefix or f"chain_{start}"
    raw_path  = Path(prefix + ".raw")
    hdr_path  = Path(prefix + ".hdr.tsv")
    prev_path = Path(prefix + ".prev.tsv")
    abla_path = Path(prefix + ".abla.tsv")
    env_path  = Path(f"checkpoint_{start}.env")

    # ---- checkpoint ----
    prev_hash = rpc_str(cli, "getblockhash", prev_h)
    prev_hdr  = rpc(cli, "getblockheader", prev_hash)
    prev_time     = int(prev_hdr["time"])
    prev_mtp      = int(prev_hdr["mediantime"])
    prev_tau      = int(prev_hdr["target_time"])
    prev_next_tau = int(prev_hdr["next_target_time"])
    prev_tick     = int(prev_hdr["ticks"])

    # Absence of ablastate is the one legitimate missing-field case: it means
    # the checkpoint predates ABLA activation.
    abla = prev_hdr.get("ablastate")
    if abla is not None and a.no_abla:
        sys.exit(f"checkpoint {prev_h} has an ablastate but --no-abla was given")
    if abla is None and not a.no_abla:
        sys.exit(f"checkpoint {prev_h} has no ablastate; pick a block after ABLA "
                 f"activation or pass --no-abla")
    prev_interval = int(abla["blockinterval"]) if abla else prev_tau

    # MTP seed window: heights prev_h-10 .. prev_h, oldest first. Shorter when
    # the chain is shorter than the window; mtp_of() handles that the same way
    # BCHN does.
    lo = max(0, prev_h - 10)
    window = []
    for h in range(lo, prev_h + 1):
        bh = rpc_str(cli, "getblockhash", h)
        window.append(int(rpc(cli, "getblockheader", bh)["time"]))

    if mtp_of(window) != prev_mtp:
        sys.exit(f"seeded MTP {mtp_of(window)} != RPC {prev_mtp} for checkpoint "
                 f"{prev_h}")

    if not a.quiet:
        print(f"checkpoint {prev_h} {prev_hash} t={prev_time} mtp={prev_mtp} "
              f"tau={prev_tau}->{prev_next_tau} interval={prev_interval} "
              f"abla={'yes' if abla else 'no'}")

    # ---- activation bookkeeping before the loop ----
    act_h = a.activation_height
    if act_h is None and prev_tau == 600 and prev_next_tau != 600:
        act_h = prev_h                      # the checkpoint block itself is H_a
        if not a.quiet:
            print(f"  2027 activation: checkpoint {prev_h} is H_a")
    if act_h is None and prev_tau != 600:
        sys.exit(f"checkpoint {prev_h} is already post-activation (interval "
                 f"{prev_tau}); pass --activation-height=H_a so the tick "
                 f"schedule can be seeded")

    abla_engaged = abla is not None
    abla_act_h   = a.abla_activation_height
    if abla is not None and abla_act_h is not None and not a.quiet:
        print(f"note: --abla-activation-height={abla_act_h} ignored, checkpoint "
              f"already carries ABLA state", file=sys.stderr)
        abla_act_h = None

    # ---- replay ----
    times = deque(window)          # running MTP window
    prevouts = {}                  # (txid, vout) -> dict
    funding_heights = set()
    n_abla_total = 0
    n_abla_replayed = 0

    with open(raw_path, "wb") as fraw, \
         open(hdr_path, "w") as fhdr, \
         open(abla_path, "w") as fabla:
        fhdr.write("height\thash\ttime\tmediantime\ttarget_time\t"
                   "next_target_time\tticks\tbits\tsize\n")
        fabla.write("height\tepsilon\tbeta\tblocksize\tblockinterval\t"
                    "blocksizelimit\tnextblockinterval\tnextblocksizelimit\n")

        # Seed with the checkpoint row so the first replayed block's
        # nextblocksizelimit is comparable (it reads the h-1 row).
        if abla is not None:
            fabla.write(
                f"{prev_h}\t{abla['epsilon']}\t{abla['beta']}\t"
                f"{abla['blocksize']}\t{prev_interval}\t"
                f"{abla['blocksizelimit']}\t{prev_next_tau}\t"
                f"{abla['nextblocksizelimit']}\n")
            n_abla_total += 1

        for i, h in enumerate(range(start, start + count), 1):
            bh  = rpc_str(cli, "getblockhash", h)
            raw = rpc_str(cli, "getblock", bh, 0)          # bare hex
            blk = rpc(cli, "getblock", bh, a.verbosity)    # JSON
            fraw.write(bytes.fromhex(raw))

            t = int(blk["time"])
            times.append(t)
            while len(times) > 11:
                times.popleft()
            mtp = mtp_of(times)
            if mtp != int(blk["mediantime"]):
                print(f"warn: height {h} mtp {mtp} != rpc {blk['mediantime']}",
                      file=sys.stderr)

            tau    = int(blk["target_time"])
            tau_nx = int(blk["next_target_time"])

            fhdr.write(f"{h}\t{bh}\t{t}\t{mtp}\t{tau}\t{tau_nx}"
                       f"\t{blk['ticks']}\t{blk['bits']}\t{blk['size']}\n")

            # H_a is the last 600-tick block: target_time 600, next 60.
            if act_h is None and prev_tau == 600 and tau == 600 and tau_nx != 600:
                act_h = h
                if not a.quiet:
                    print(f"  2027 activation H_a at height {h} "
                          f"(tau {tau} -> {tau_nx})")

            if a.verbosity >= 3:
                for tx in blk["tx"]:
                    for vin in tx.get("vin", []):
                        pv = vin.get("prevout")
                        if not pv:
                            continue                       # coinbase
                        fh = int(pv["height"])
                        if fh >= start:
                            continue                       # funded inside the replay
                        prevouts[(vin["txid"], int(vin["vout"]))] = {
                            "sats": sats(pv["value"]),
                            "height": fh,
                            "coinbase": bool(pv.get("generated", False)),
                        }
                        funding_heights.add(fh)

            st = blk.get("ablastate")
            if st is not None:
                if not abla_engaged:
                    if abla_act_h is None:
                        abla_act_h = h
                        if not a.quiet:
                            print(f"  ABLA activation detected at height {h}")
                    elif abla_act_h != h:
                        print(f"warn: first ablastate at {h} but "
                              f"--abla-activation-height={abla_act_h}",
                              file=sys.stderr)
                    abla_engaged = True
                fabla.write(f"{h}\t{st['epsilon']}\t{st['beta']}\t"
                            f"{st['blocksize']}\t{st['blockinterval']}\t"
                            f"{st['blocksizelimit']}\t{tau_nx}\t"
                            f"{st['nextblocksizelimit']}\n")
                n_abla_total += 1
                n_abla_replayed += 1
            elif abla_engaged:
                sys.exit(f"error: ablastate disappeared at height {h}")

            if not a.quiet and (i % 20 == 0 or i == count):
                print(f"  {i}/{count}  height {h}  {bh}")

    if a.verbosity < 3:
        print("warning: verbosity < 3; no prevouts collected", file=sys.stderr)
    if abla is not None and n_abla_replayed == 0 and not a.quiet:
        print("warning: checkpoint carries ABLA but no per-block rows were "
              "written", file=sys.stderr)

    # ---- MTP for pre-checkpoint funding heights: mediantime(height-1) ----
    mtp_cache = {}

    def mtp_at(h):
        if h not in mtp_cache:
            bh = rpc_str(cli, "getblockhash", h)
            mtp_cache[h] = int(rpc(cli, "getblockheader", bh)["mediantime"])
        return mtp_cache[h]

    with open(prev_path, "w") as fp:
        fp.write("txid\tvout\tsats\theight\tiscoinbase\tmtp\n")
        for (txid, vout), d in sorted(prevouts.items()):
            m = mtp_at(max(0, d["height"] - 1))
            fp.write(f"{txid}\t{vout}\t{d['sats']}\t{d['height']}\t"
                     f"{int(d['coinbase'])}\t{m}\n")

    # ---- env ----
    act_mtp = a.activation_mtp or NET_DEFAULTS.get(a.network, {}).get("activation_mtp")
    with open(env_path, "w") as fe:
        fe.write(f"NETWORK={a.network}\n")
        fe.write(f"START={start}\nCOUNT={count}\nRAW={raw_path}\n")
        fe.write(f"PREV_HEIGHT={prev_h}\nPREV_HASH={prev_hash}\n"
                 f"PREV_TIME={prev_time}\n")
        fe.write(f"PREV_MTP={prev_mtp}\nPREV_TICK={prev_tick}\n"
                 f"PREV_TAU={prev_tau}\nPREV_NEXT_TAU={prev_next_tau}\n")
        fe.write("MTP_WINDOW=" + ",".join(str(x) for x in window) + "\n")
        fe.write(f"HEADERS={hdr_path}\n")
        if prevouts:
            fe.write(f"PREVOUTS={prev_path}\n")
        fe.write(f"ABLA_STATE={abla_path}\n")
        if abla is not None:
            fe.write(f"ABLA_EPSILON={abla['epsilon']}\n"
                     f"ABLA_BETA={abla['beta']}\n")
            fe.write(f"ABLA_PREV_BLOCKSIZE={abla['blocksize']}\n")
            fe.write(f"ABLA_PREV_INTERVAL={prev_interval}\n")
        else:
            fe.write("ABLA_INACTIVE=1\n")
            if abla_act_h is not None:
                fe.write(f"ABLA_ACTIVATION_HEIGHT={abla_act_h}\n")
        if act_h is not None:
            fe.write(f"ACTIVATION_HEIGHT={act_h}\n")
        if act_mtp:
            fe.write(f"ACTIVATION_MTP={act_mtp}\n")

    # ---- summary + run line ----
    wrote = [str(raw_path), str(hdr_path)]
    if prevouts:
        wrote.append(str(prev_path))
    wrote += [str(abla_path), str(env_path)]
    print(f"\nwrote {', '.join(wrote)} "
          f"({raw_path.stat().st_size} bytes of blocks)")
    print(f"tip: height {start + count - 1}, {len(prevouts)} checkpoint "
          f"prevouts, {len(funding_heights)} funding heights, "
          f"{n_abla_total} abla rows, "
          f"2027 activation={'height ' + str(act_h) if act_h else 'not reached'}, "
          f"ABLA activation={'checkpoint' if abla else (str(abla_act_h) if abla_act_h else 'not reached')}")

    argv = [
        "--network=$NETWORK",
        "--chain=$RAW",
        "--prev-height=$PREV_HEIGHT",
        "--prev-hash=$PREV_HASH",
        "--prev-time=$PREV_TIME",
        "--prev-mtp=$PREV_MTP",
        "--prev-tick=$PREV_TICK",
        "--prev-tau=$PREV_TAU",
        "--prev-next-tau=$PREV_NEXT_TAU",
        "--mtp-window=$MTP_WINDOW",
        "--headers=$HEADERS",
        "--abla-state=$ABLA_STATE",
    ]
    if prevouts:
        argv.append("--prevouts=$PREVOUTS")
    if abla is not None:
        argv += [
            "--abla-epsilon=$ABLA_EPSILON",
            "--abla-beta=$ABLA_BETA",
            "--abla-prev-blocksize=$ABLA_PREV_BLOCKSIZE",
            "--abla-prev-interval=$ABLA_PREV_INTERVAL",
        ]
    else:
        argv.append("--abla-inactive")
        if abla_act_h is not None:
            argv.append("--abla-activation-height=$ABLA_ACTIVATION_HEIGHT")
    if act_h is not None:
        argv.append("--activation-height=$ACTIVATION_HEIGHT")
    if act_mtp:
        argv.append("--activation-mtp=$ACTIVATION_MTP")
    argv += ["--report-every=20", "--check-timelocks"]

    print("\nrun:\n  set -a; . ./" + str(env_path) + "; set +a\n"
          "  ./blockchain_test " + " \\\n    ".join(argv))


if __name__ == "__main__":
    main()
