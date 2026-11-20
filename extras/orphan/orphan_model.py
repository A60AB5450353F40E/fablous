#!/usr/bin/env python3
"""Regenerate the propagation- and orphan-rate tables of readme.md and security.md.

Five tables from one model:
  - Impact Assessment, 10 minutes and 1 minute (readme.md)
  - Earth orbit and Moon (readme.md, Viability of Space Mining)
  - Tor announcement (readme.md, Censorship Resistance Risk)

    ./orphan_model.py                 # Markdown, every table
    ./orphan_model.py --csv
    ./orphan_model.py --table tor

`verify()` runs before anything is printed, so a drift in the model fails
loudly instead of emitting a plausible-looking table.
"""
import argparse
import math
from dataclasses import dataclass

LINK_MBPS = 1000.0
PEERS_PER_LINK = 3.0
HOPS = 4
HOP_PING_MS = 80.0
PEER_MBS = LINK_MBPS / PEERS_PER_LINK / 8.0

INTERNAL_CONSTANT_MS = 25.0
HASHING_MBS = 2300.0
INPUT_SPEED_HZ = 192_000.0
UTXO_SPEED_HZ = 1_000_000.0
INPUTS_PER_BYTE = 0.005

TOR_MBPS = 10.0
TOR_MBS = TOR_MBPS / 8.0
TOR_RTT_MS = 500.0
TOR_MISSING = 0.01

FACTORS = (0.0, 0.01, 0.1, 0.2, 0.3, 0.4, 0.5, 0.6, 0.7, 0.8, 0.9, 1.0)


@dataclass(frozen=True)
class Table:
    key: str
    title: str
    block_size_mb: float
    interval_s: float
    space_leg_s: float = 0.0   # one-way, added to every row
    tor: bool = False          # append a 10 Mbit/s hop


TABLES = (
    Table("10min", "Impact Assessment, 10 minutes", 32.0, 600.0),
    Table("1min", "Impact Assessment, 1 minute", 3.2, 60.0),
    Table("geo", "Earth orbit, 1 minute", 3.2, 60.0, space_leg_s=0.12),
    Table("moon", "Moon, 1 minute", 3.2, 60.0, space_leg_s=1.35),
    Table("tor", "Tor announcement, 1 minute", 3.2, 60.0, tor=True),
)


def internal_delay_ms(f, block_size_mb):
    """One relaying node's delay, in ms. A full block pays every term; f == 0
    is the fast path, where no body is fetched and only hashing remains."""
    hashing = block_size_mb * (1.29 * f + 0.88) / HASHING_MBS * 1000.0
    if f == 0.0:
        return INTERNAL_CONSTANT_MS + hashing
    inputs = block_size_mb * f * 1e6 * INPUTS_PER_BYTE / INPUT_SPEED_HZ * 1000.0
    utxo = block_size_mb * 1e6 * INPUTS_PER_BYTE / UTXO_SPEED_HZ * 1000.0
    return INTERNAL_CONSTANT_MS + hashing + inputs + utxo


def latency_s(f, t):
    """Announcement round trip: half of it when the receiver has the block,
    one and a half when it must be requested, plus the one-way space leg."""
    rtt_ms = HOPS * HOP_PING_MS + (TOR_RTT_MS if t.tor else 0.0)
    return (0.5 if f == 0.0 else 1.5) * rtt_ms / 1000.0 + t.space_leg_s


def transfer_s(f, t):
    """Block bytes over every hop's peer bandwidth, plus the Tor hop's own
    body when the announcement travels through it."""
    out = HOPS * t.block_size_mb * (0.03 + 1.02 * f) / PEER_MBS
    if t.tor:
        tor_f = TOR_MISSING if f > 0.0 else 0.0
        out += t.block_size_mb * (0.03 + 1.02 * tor_f) / TOR_MBS
    return out


def propagation_s(f, t):
    relay = (HOPS - 1) * internal_delay_ms(f, t.block_size_mb) / 1000.0
    return latency_s(f, t) + transfer_s(f, t) + relay


def orphan_pct(t_s, interval_s):
    return -math.expm1(-t_s / interval_s) * 100.0


def verify():
    """Pin the rows the prose quotes."""
    def rate(f, t):
        return round(orphan_pct(propagation_s(f, t), t.interval_s), 2)

    t10, t1, geo, moon, tor = TABLES

    assert rate(0.0, t1) == 0.41
    assert rate(1.0, t1) == 1.95
    assert rate(1.0, t10) == 1.14
    assert rate(0.0, geo) == 0.61
    assert rate(1.0, geo) == 2.15
    assert rate(0.0, moon) == 2.63
    assert rate(1.0, moon) == 4.14
    assert rate(0.01, tor) == 2.43
    assert rate(1.0, tor) == 3.34
    assert round(latency_s(1.0, tor), 2) == 1.23


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--csv", action="store_true")
    ap.add_argument("--table", choices=[t.key for t in TABLES],
                    help="emit one table (default: all)")
    args = ap.parse_args()

    verify()

    for t in TABLES:
        if args.table and t.key != args.table:
            continue
        if args.csv:
            print(f"# {t.title}\nf,latency_s,propagation_s,orphan_pct")
            for f in FACTORS:
                p = propagation_s(f, t)
                print(f"{f:.2f},{latency_s(f, t):.4f},{p:.4f},"
                      f"{orphan_pct(p, t.interval_s):.4f}")
            continue
        print(f"\n### {t.title}\n")
        print("Missing Transactions Factor | Cumulative Link Latency, s | "
              "Propagation Time, s | Orphan Rate")
        print("-- | -- | -- | --")
        for f in FACTORS:
            p = propagation_s(f, t)
            print(f"{f:.0%} | {latency_s(f, t):.2f} | {p:.2f} | "
                  f"{orphan_pct(p, t.interval_s):.2f}%")


if __name__ == "__main__":
    main()
