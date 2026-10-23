// implementation-cpp/src/subsidy_ticks_test.cpp
//
// Tick-scaled block subsidy self-test and JSON vector generator, full schedule.
//
// Pins:
//   (a) tau-600 equivalence with the legacy height formula, every height.
//   (b) truncated /10 identity: GetBlockSubsidyTicks(tick, 60) ==
//       GetBlockSubsidyTicks(tick, 600) / 10, every era. Exact by construction:
//       the tick form is (5e9 >> k) * tau / 600, so for tau = 60 it is exactly
//       the tau = 600 value divided by 10 in integer arithmetic. Also holds in
//       the zero tail, where both sides are 0.
//   (c) halving boundary: for each schedule, era k begins at exactly the first
//       block whose chunk reaches chunksPerEra*k.
//   (c') era tick span: era k (k>=1) spans exactly ticksPerEra ticks of
//       end-tick delta, at any cadence.
//   (d) era contiguity, and era totals <= legacy ideal.
//   (e) grand totals: legacy 2,099,999,997,690,000 sats; activation
//       2,099,999,972,700,000 sats (the documented 0.2499 BCH shortfall);
//       tau=3 (from block 123,456) 2,099,999,496,000,000 sats, matching the
//       CHIP shortfall table's 3 s row.
//   (f) regtest's 150-chunk era: era length, halving boundary, era totals, and
//       tau-600 equivalence. The BCH networks all use 210,000 chunks, so this
//       is the only place the parameter is exercised at another value.
//
// The chunk keying is the load-bearing part: with a raw tick/(600*chunksPerEra)
// key the activation total would be 21,000,002.5395 BCH, above the cap.
//
// Every named schedule in this file belongs to a BCH network, which uses
// 210,000 chunks per era, so the tables and totals below are all emitted under
// HalvingSchedule::BCH(). Regtest (150 chunks) is pinned in the self-test only;
// its vectors would need their own tables to be useful to a consumer.

#include "subsidy_ticks.h"

#include <CLI/CLI.hpp>
#include <nlohmann/json.hpp>

#include <array>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

using json = nlohmann::ordered_json;

namespace {

using namespace subsidy_ticks;

struct NamedSchedule {
    const char *name;
    std::vector<IntervalChange> entries;
    // Nonzero => spot-check schedule: emit halving boundaries only for
    // k = 1, the last nonzero era, and the first zero era. The value is the
    // uniform post-change target time, used to locate the last nonzero era.
    uint64_t spotTau = 0;
};

std::vector<NamedSchedule> makeSchedules() {
    return {
        {"empty", {}},
        {"activation_1M", {{1'000'000, 60}}},
        {"tau3_123456", {{123'456, 3}}, 3},
        {"tau1_0", {{0, 1}}, 1},
    };
}

const NamedSchedule &findSched(const std::vector<NamedSchedule> &s,
                               const char *n) {
    for (const auto &x : s) {
        if (std::strcmp(x.name, n) == 0) {
            return x;
        }
    }
    std::fprintf(stderr, "unknown schedule: %s\n", n);
    std::abort();
}

std::string u64s(uint64_t v) { return std::to_string(v); }

struct VerifyResult {
    size_t failures = 0;
};

void reportMismatch(VerifyResult &r, const char *name, const char *what,
                    const std::string &e, const std::string &g) {
    std::fprintf(stderr, "FAIL %s %s: expected=%s got=%s\n", name, what,
                 e.c_str(), g.c_str());
    ++r.failures;
}

VerifyResult verifyAll(bool verbose) {
    VerifyResult r;
    const auto bch = HalvingSchedule::BCH();
    const auto scheds = makeSchedules();
    const BlockTicks legacyBt(findSched(scheds, "empty").entries);
    const BlockTicks actBt(findSched(scheds, "activation_1M").entries);

    // (a) tau-600 equivalence, heights 1..840,000 (four era boundaries).
    {
        bool ok = true;
        for (uint64_t h = 1; h <= 4 * bch.chunksPerEra; ++h) {
            const uint64_t got =
                GetBlockSubsidyTicks(bch, legacyBt.HeightToTick(h),
                                     legacyBt.GetBlockIntervalTime(h));
            const uint64_t exp = GetBlockSubsidyLegacy(bch, h);
            if (got != exp) {
                ok = false;
                reportMismatch(r, "equivalence_600", "subsidy", u64s(exp),
                               u64s(got));
                break;
            }
        }
        if (verbose) {
            std::cout << (ok ? "PASS " : "FAIL ")
                      << "tau-600 equivalence (840,000 heights)\n";
        }
    }

    // (b) truncated /10 identity, every era.
    {
        bool ok = true;
        for (uint64_t k = 0; k < MAX_HALVINGS; ++k) {
            const uint64_t eraTick = k * bch.ticksPerEra();
            for (uint64_t tick : {eraTick, eraTick + bch.ticksPerEra() / 2}) {
                const uint64_t s600 = GetBlockSubsidyTicks(bch, tick, 600);
                const uint64_t s60 = GetBlockSubsidyTicks(bch, tick, 60);
                if (s60 != s600 / 10) {
                    ok = false;
                    reportMismatch(r, "tenth_identity", "subsidy",
                                   u64s(s600 / 10), u64s(s60));
                }
            }
        }
        if (verbose) {
            std::cout << (ok ? "PASS " : "FAIL ")
                      << "truncated /10 identity (eras 0..63)\n";
        }
    }

    // Per-schedule structure and total bounds.
    for (const auto &s : scheds) {
        const BlockTicks bt(s.entries);
        bool okC = true, okSpan = true, okD = true;

        for (uint64_t k = 1; k <= 33; ++k) {
            uint64_t first = 0, last = 0;
            EraBlockRange(bt, bch, k, first, last);
            if (first == 0 || last < first) {
                continue;
            }

            // (c) era k begins where the chunk count reaches chunksPerEra*k.
            if (HalvingsOfTick(bch, bt.HeightToTick(first)) != k ||
                HalvingsOfTick(bch, bt.HeightToTick(first) -
                                        bt.GetBlockIntervalTime(first)) != k - 1) {
                okC = false;
                reportMismatch(r, "halving_boundary", s.name, "era " + u64s(k),
                               u64s(bt.HeightToTick(first)));
            }

            // (c') era k spans exactly ticksPerEra ticks of end-tick delta.
            if (bt.HeightToTick(last) - bt.HeightToTick(first - 1) !=
                bch.ticksPerEra()) {
                okSpan = false;
                reportMismatch(r, "era_tick_span", s.name, u64s(k),
                               u64s(bt.HeightToTick(last) -
                                    bt.HeightToTick(first - 1)));
            }

            // (d) contiguity with the previous era.
            uint64_t fPrev = 0, lPrev = 0;
            EraBlockRange(bt, bch, k - 1, fPrev, lPrev);
            if (lPrev + 1 != first) {
                okD = false;
                reportMismatch(r, "era_contiguity", s.name, u64s(first),
                               u64s(lPrev + 1));
            }
        }

        const uint64_t total = TotalSubsidySats(bt, bch);
        if (total == 0 || total > 2'099'999'997'690'000ull) {
            reportMismatch(r, "total_bounds", s.name, "<= legacy, > 0",
                           u64s(total));
        }

        if (verbose) {
            std::cout << (okC ? "PASS " : "FAIL ") << "halving boundaries ("
                      << s.name << ")\n";
            std::cout << (okSpan ? "PASS " : "FAIL ") << "era tick span ("
                      << s.name << ")\n";
            std::cout << (okD ? "PASS " : "FAIL ") << "era contiguity ("
                      << s.name << ")\n";
            std::cout << "  " << s.name << " total: " << total << " sats ("
                      << (total / double(COIN)) << " BCH)\n";
        }
    }

    // (e) primary grand totals and cumulative-through-last-nonzero-era.
    {
        const uint64_t legacyTotal = TotalSubsidySats(legacyBt, bch);
        const uint64_t actTotal = TotalSubsidySats(actBt, bch);
        const uint64_t expL = 2'099'999'997'690'000ull;
        const uint64_t expA = 2'099'999'972'700'000ull;
        if (legacyTotal != expL) {
            reportMismatch(r, "legacy_total", "sats", u64s(expL),
                           u64s(legacyTotal));
        }
        if (actTotal != expA) {
            reportMismatch(r, "activation_total", "sats", u64s(expA),
                           u64s(actTotal));
        }
        const uint64_t cumL =
            CumulativeSatsThroughEra(legacyBt, bch, LAST_NONZERO_ERA_600);
        const uint64_t cumA =
            CumulativeSatsThroughEra(actBt, bch, LAST_NONZERO_ERA_60);
        if (cumL != legacyTotal) {
            reportMismatch(r, "cumulative_legacy", "sats", u64s(legacyTotal),
                           u64s(cumL));
        }
        if (cumA != actTotal) {
            reportMismatch(r, "cumulative_activation", "sats", u64s(actTotal),
                           u64s(cumA));
        }
        if (verbose) {
            std::cout << (legacyTotal == expL ? "PASS " : "FAIL ")
                      << "legacy grand total\n";
            std::cout << (actTotal == expA ? "PASS " : "FAIL ")
                      << "activation grand total\n";
            std::cout << (cumL == legacyTotal ? "PASS " : "FAIL ")
                      << "cumulative through last nonzero era (legacy)\n";
            std::cout << (cumA == actTotal ? "PASS " : "FAIL ")
                      << "cumulative through last nonzero era (activation)\n";
        }
    }

    // (e) short-interval grand totals vs the CHIP table.
    //   tau3_123456 -> table 3 s row exactly: era 0 mints the same total either
    //     convention, and 5e9 mod (600/3) == 0.
    //   tau1_0 -> table 1 s row + 200: the table assumes 126,000,000
    //     one-second blocks in era 0; the actual era 0 holds the 600-tick
    //     genesis block plus 125,999,400 one-second blocks, and
    //     5e9 + 125,999,400*8,333,333 differs from 126,000,000*8,333,333 by
    //     5e9 mod 600 == 200 satoshis.
    {
        const uint64_t exp3 = 2'099'999'496'000'000ull; // CHIP table, 3 s row
        const uint64_t exp1 = 2'099'998'404'000'000ull + 200; // 1 s row + genesis
        const uint64_t got3 =
            TotalSubsidySats(BlockTicks(findSched(scheds, "tau3_123456").entries), bch);
        const uint64_t got1 =
            TotalSubsidySats(BlockTicks(findSched(scheds, "tau1_0").entries), bch);
        if (got3 != exp3) {
            reportMismatch(r, "tau3_total", "sats", u64s(exp3), u64s(got3));
        }
        if (got1 != exp1) {
            reportMismatch(r, "tau1_total", "sats", u64s(exp1), u64s(got1));
        }
        if (verbose) {
            std::cout << (got3 == exp3 ? "PASS " : "FAIL ")
                      << "tau3 grand total pin\n";
            std::cout << (got1 == exp1 ? "PASS " : "FAIL ")
                      << "tau1 grand total pin\n";
        }
    }

    // (f) regtest: 150 chunks per era, i.e. a 90,000-tick era, versus the BCH
    // networks' 210,000 chunks / 126,000,000 ticks. On the uniform 600-tick
    // schedule era k is exactly the block range [150k, 150k+149], so the
    // expected values below are hand-checkable without the module.
    {
        const auto reg = HalvingSchedule::Regtest();
        bool ok = true;
        const auto chk = [&](const char *what, uint64_t exp, uint64_t got) {
            if (exp != got) {
                ok = false;
                reportMismatch(r, "regtest_era_length", what, u64s(exp),
                               u64s(got));
            }
        };

        // Era geometry.
        chk("bch_chunksPerEra", 210'000u, bch.chunksPerEra);
        chk("regtest_chunksPerEra", 150u, reg.chunksPerEra);
        chk("bch_ticksPerEra", 126'000'000u, bch.ticksPerEra());
        chk("regtest_ticksPerEra", 90'000u, reg.ticksPerEra());

        const BlockTicks bt{}; // default: uniform 600-tick schedule

        // Halving boundary at tick 89,400 / 90,000 (height 149 / 150).
        chk("regtest_era0_last", 0u, HalvingsOfTick(reg, 89'400));
        chk("regtest_era1_first", 1u, HalvingsOfTick(reg, 90'000));
        // ...and the same ticks are still era 0 under the BCH schedule.
        chk("bch_at_89400", 0u, HalvingsOfTick(bch, 89'400));
        chk("bch_at_90000", 0u, HalvingsOfTick(bch, 90'000));

        // Subsidy either side of the boundary.
        chk("regtest_subsidy_before", 5'000'000'000u,
            GetBlockSubsidyTicks(reg, 89'400, 600));
        chk("regtest_subsidy_at", 2'500'000'000u,
            GetBlockSubsidyTicks(reg, 90'000, 600));

        // Era block ranges and totals: 150 blocks per era, 50 then 25 BCH each.
        uint64_t first = 0, last = 0;
        EraBlockRange(bt, reg, 0, first, last);
        chk("regtest_era0_first", 0u, first);
        chk("regtest_era0_last_height", 149u, last);
        EraBlockRange(bt, reg, 1, first, last);
        chk("regtest_era1_first", 150u, first);
        chk("regtest_era1_last_height", 299u, last);
        chk("regtest_era0_total", 750'000'000'000u, EraTotalSats(bt, reg, 0));
        chk("regtest_era1_total", 375'000'000'000u, EraTotalSats(bt, reg, 1));

        // Each regtest era spans exactly ticksPerEra end ticks, same invariant
        // as (c') for the BCH schedules.
        for (uint64_t k = 1; k <= 4; ++k) {
            uint64_t f = 0, l = 0;
            EraBlockRange(bt, reg, k, f, l);
            chk("regtest_era_span", reg.ticksPerEra(),
                bt.HeightToTick(l) - bt.HeightToTick(f - 1));
        }

        // tau-600 equivalence holds on the short-era schedule too, over four of
        // its eras (600 blocks).
        for (uint64_t h = 1; h <= 4 * reg.chunksPerEra && ok; ++h) {
            chk("regtest_equivalence_600",
                GetBlockSubsidyLegacy(reg, h),
                GetBlockSubsidyTicks(reg, bt.HeightToTick(h),
                                     bt.GetBlockIntervalTime(h)));
        }

        if (verbose) {
            std::cout << (ok ? "PASS " : "FAIL ")
                      << "regtest 150-chunk era (geometry, boundary, totals)\n";
        }
    }

    return r;
}

int runSelfTest() {
    const VerifyResult r = verifyAll(/*verbose=*/true);
    if (r.failures == 0) {
        std::cout << "ALL PASS\n";
        return 0;
    }
    std::cout << "FAILURES: " << r.failures << "\n";
    return 1;
}

json schedJson(const std::vector<IntervalChange> &s) {
    json arr = json::array();
    for (const auto &e : s) {
        arr.push_back({{"height", u64s(e.height)}, {"tau", u64s(e.tau)}});
    }
    return arr;
}

json halvingEntry(const BlockTicks &bt, const HalvingSchedule sched,
                  const char *schedName, uint64_t k) {
    const uint64_t boundaryChunk = k * sched.chunksPerEra;
    const uint64_t boundaryHeight = [&] {
        uint64_t f = 0, l = 0;
        EraBlockRange(bt, sched, k, f, l);
        return f;
    }();
    const uint64_t before = boundaryHeight - 1;

    auto info = [&](uint64_t h) -> json {
        const uint64_t t = bt.HeightToTick(h);
        const uint64_t tau = bt.GetBlockIntervalTime(h);
        return json{
            {"height", u64s(h)},
            {"tick", u64s(t)},
            {"chunk", u64s(ChunkOfTick(t))},
            {"tau", u64s(tau)},
            {"subsidySats", u64s(GetBlockSubsidyTicks(sched, t, tau))},
            {"halvingsCount", u64s(HalvingsOfTick(sched, t))},
        };
    };

    return json{
        {"schedule", schedName},
        {"halving", u64s(k)},
        {"boundaryChunk", u64s(boundaryChunk)},
        {"boundaryTick", u64s(boundaryChunk * BASE_BLOCK_INTERVAL_TIME)},
        {"boundaryHeight", u64s(boundaryHeight)},
        {"before", info(before)},
        {"at", info(boundaryHeight)},
    };
}

json eraEntry(const BlockTicks &bt, const HalvingSchedule sched,
              const char *schedName, uint64_t k) {
    uint64_t first = 0, last = 0;
    EraBlockRange(bt, sched, k, first, last);
    const uint64_t count = (last >= first) ? last - first + 1 : 0;
    const uint64_t eraTick = k * sched.ticksPerEra();
    return json{
        {"schedule", schedName},
        {"era", u64s(k)},
        {"firstHeight", u64s(first)},
        {"lastHeight", u64s(last)},
        {"blockCount", u64s(count)},
        {"subsidyFirstBlockSats",
         count ? u64s(GetBlockSubsidyTicks(sched, eraTick,
                                           bt.GetBlockIntervalTime(first)))
               : "0"},
        {"subsidyLastBlockSats",
         count ? u64s(GetBlockSubsidyTicks(sched, eraTick,
                                           bt.GetBlockIntervalTime(last)))
               : "0"},
        {"eraTotalSats", u64s(EraTotalSats(bt, sched, k))},
    };
}

json cumulativeArray(const BlockTicks &bt, const HalvingSchedule sched,
                     const char *name, uint64_t lastEra) {
    json arr = json::array();
    for (uint64_t k = 0; k <= lastEra; ++k) {
        uint64_t first = 0, last = 0;
        EraBlockRange(bt, sched, k, first, last);
        const uint64_t cum = CumulativeSatsThroughEra(bt, sched, k);
        arr.push_back({
            {"schedule", name},
            {"era", u64s(k)},
            {"throughHeight", u64s(last)},
            {"throughTick", u64s(bt.HeightToTick(last))},
            {"eraTotalSats", u64s(EraTotalSats(bt, sched, k))},
            {"cumulativeSats", u64s(cum)},
            {"cumulativeBCH", std::to_string(cum / double(COIN))},
        });
    }
    return arr;
}

int runGenerator(const std::string &outPath) {
    const VerifyResult r = verifyAll(/*verbose=*/false);
    if (r.failures != 0) {
        std::cerr << "refusing to emit: " << r.failures
                  << " golden/identity vectors failed\n";
        return 1;
    }

    const auto bch = HalvingSchedule::BCH();
    const auto scheds = makeSchedules();
    const BlockTicks legacyBt(findSched(scheds, "empty").entries);
    const BlockTicks actBt(findSched(scheds, "activation_1M").entries);

    constexpr uint64_t LAST_HALVING = 33;
    constexpr uint64_t LAST_ERA = 33;

    json out;
    out["description"] =
        "Tick-scaled block subsidy vectors, full schedule. halvings = "
        "chunk(tick) / chunks_per_era, where chunk(tick) = ceil(tick / 600) is "
        "the 600-tick chunk containing the block's interval and chunks_per_era "
        "is the network's halving interval in chunks (210,000 on the BCH "
        "networks, 150 on regtest); subsidy = ((50e8 >> halvings) * tau) / 600. "
        "On the tau-600 schedule chunk(h) == "
        "h, so this equals the legacy height/chunks_per_era form at every "
        "height. "
        "Keying on the chunk (not the raw end tick) is required: under a "
        "60-tick cadence a chunk holds ten blocks, and only its last has an "
        "end tick on the chunk boundary, so a raw tick key would assign nine "
        "of them the previous era's double subsidy. With the chunk key every "
        "era total equals the legacy ideal up to the per-block truncation, and "
        "the activation grand total is 20,999,999.7270 BCH (the documented "
        "0.2499 BCH shortfall); a raw tick key would give 21,000,002.5395 BCH. "
        "On tau 60 a block's subsidy equals the tau-600 subsidy at the same "
        "tick / 10 with integer truncation, exact for every halving. `chunk` "
        "is tick / 600. Halving ticks are schedule-independent; halving "
        "heights are not. Era tables give per-era block counts and totals. "
        "Every schedule emitted here belongs to a BCH network and so uses "
        "210,000 chunks per era; elapsed era length is chunks_per_era * 600 "
        "ticks, i.e. 126,000,000 ticks on these networks. Regtest's 150-chunk "
        "era is pinned in the self-test only. "
        "Short-interval schedules are spot-checked at the first, last nonzero, "
        "and first zero halving, with grand totals emitted but not fully "
        "tabulated: 3 s changing at block 123,456, and 1 s from block 1. The "
        "3 s total matches the CHIP shortfall table's row exactly. The 1 s "
        "total is 200 satoshis above its row, because the table assumes a "
        "first era of 126,000,000 equal-interval blocks, whereas the actual "
        "first era holds the 600-tick genesis block in place of 600 "
        "one-second blocks (5e9 mod (600/tau), zero for tau 3 and 60, at most "
        "200 satoshis).";
    out["constants"] = {
        {"CHUNKS_PER_ERA_BCH", u64s(CHUNKS_PER_ERA_BCH)},
        {"CHUNKS_PER_ERA_REGTEST", u64s(CHUNKS_PER_ERA_REGTEST)},
        {"TICKS_PER_ERA_BCH", u64s(bch.ticksPerEra())},
        {"TICKS_PER_ERA_REGTEST", u64s(HalvingSchedule::Regtest().ticksPerEra())},
        {"BASE_SUBSIDY_BCH", u64s(BASE_SUBSIDY)},
        {"COIN_SATS", u64s(COIN)},
        {"MAX_HALVINGS", u64s(MAX_HALVINGS)},
        {"LAST_NONZERO_ERA_600", u64s(LAST_NONZERO_ERA_600)},
        {"LAST_NONZERO_ERA_60", u64s(LAST_NONZERO_ERA_60)},
        {"LAST_NONZERO_ERA_TAU3", u64s(LastNonzeroEra(3))},
        {"LAST_NONZERO_ERA_TAU1", u64s(LastNonzeroEra(1))},
    };

    json schedArr = json::array();
    for (const auto &s : scheds) {
        schedArr.push_back({{"name", s.name}, {"schedule", schedJson(s.entries)}});
    }
    out["schedules"] = schedArr;

    // Full halving and era tables for the two primary schedules.
    json hl = json::array(), ha = json::array(), el = json::array(),
         ea = json::array();
    for (uint64_t k = 1; k <= LAST_HALVING; ++k) {
        hl.push_back(halvingEntry(legacyBt, bch, "empty", k));
        ha.push_back(halvingEntry(actBt, bch, "activation_1M", k));
    }
    for (uint64_t k = 0; k <= LAST_ERA; ++k) {
        el.push_back(eraEntry(legacyBt, bch, "empty", k));
        ea.push_back(eraEntry(actBt, bch, "activation_1M", k));
    }
    out["halvingsLegacy"] = hl;
    out["halvingsActivation"] = ha;
    out["erasLegacy"] = el;
    out["erasActivation"] = ea;

    // Spot checks for the short-interval schedules.
    json spot = json::array();
    for (const auto &s : scheds) {
        if (!s.spotTau) {
            continue;
        }
        const BlockTicks bt(s.entries);
        const uint64_t last = LastNonzeroEra(s.spotTau);
        const std::array<uint64_t, 3> ks = {1, last, last + 1};
        for (uint64_t k : ks) {
            spot.push_back(halvingEntry(bt, bch, s.name, k));
        }
    }
    out["halvingSpotChecks"] = spot;

    // Cumulative running totals for the two primary schedules.
    out["cumulativeLegacy"] = cumulativeArray(legacyBt, bch, "empty", LAST_ERA);
    out["cumulativeActivation"] =
        cumulativeArray(actBt, bch, "activation_1M", LAST_ERA);

    // Grand totals for every schedule.
    json totals = json::array();
    for (const auto &s : scheds) {
        const BlockTicks bt(s.entries);
        const uint64_t t = TotalSubsidySats(bt, bch);
        totals.push_back({{"schedule", s.name},
                          {"totalSats", u64s(t)},
                          {"totalBCH", std::to_string(t / double(COIN))}});
    }
    out["totals"] = totals;

    const std::string text = out.dump(2) + "\n";
    if (outPath.empty()) {
        std::cout << text;
    } else {
        std::ofstream of(outPath);
        if (!of) {
            std::cerr << "cannot write " << outPath << "\n";
            return 1;
        }
        of << text;
        std::cout << "wrote: " << outPath << "\n";
    }
    return 0;
}

} // namespace

int main(int argc, char **argv) {
    CLI::App app{"Block subsidy self-test / vector generator"};
    bool generate = false;
    std::string outPath;
    app.add_flag("--generate", generate,
                 "Emit vectors as JSON (self-test is the default mode)");
    app.add_option("--out", outPath, "Output JSON path (default: stdout)");
    CLI11_PARSE(app, argc, argv);

    if (generate) {
        return runGenerator(outPath);
    }
    return runSelfTest();
}
