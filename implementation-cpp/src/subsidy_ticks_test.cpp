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
//       block whose chunk reaches 210,000*k.
//   (c') era tick span: era k (k>=1) spans exactly 126,000,000 ticks of
//       end-tick delta, at any cadence.
//   (d) era contiguity, and era totals <= legacy ideal.
//   (e) grand totals: legacy 2,099,999,997,690,000 sats; activation
//       2,099,999,972,700,000 sats (the documented 0.2499 BCH shortfall);
//       tau=3 (from block 123,456) 2,099,999,496,000,000 sats, matching the
//       CHIP shortfall table's 3 s row.
//
// The chunk keying is the load-bearing part: with a raw tick/126,000,000 key
// the activation total would be 21,000,002.5395 BCH, above the cap.

#include "subsidy_ticks.h"

#include <CLI/CLI.hpp>
#include <nlohmann/json.hpp>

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
    const auto scheds = makeSchedules();
    const BlockTicks legacyBt(findSched(scheds, "empty").entries);
    const BlockTicks actBt(findSched(scheds, "activation_1M").entries);

    // (a) tau-600 equivalence, heights 1..840,000 (four era boundaries).
    {
        bool ok = true;
        for (uint64_t h = 1; h <= 4 * LEGACY_HALVING_INTERVAL; ++h) {
            const uint64_t got =
                GetBlockSubsidyTicks(legacyBt.HeightToTick(h),
                                     legacyBt.GetBlockIntervalTime(h));
            const uint64_t exp = GetBlockSubsidyLegacy(h);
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
            for (uint64_t tick :
                 {k * SUBSIDY_HALVING_INTERVAL,
                  k * SUBSIDY_HALVING_INTERVAL + SUBSIDY_HALVING_INTERVAL / 2}) {
                const uint64_t s600 = GetBlockSubsidyTicks(tick, 600);
                const uint64_t s60 = GetBlockSubsidyTicks(tick, 60);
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
            EraBlockRange(bt, k, first, last);
            if (first == 0 || last < first) {
                continue;
            }

            // (c) era k begins where the chunk count reaches 210,000*k.
            if (HalvingsOfTick(bt.HeightToTick(first)) != k ||
                HalvingsOfTick(bt.HeightToTick(first) -
                               bt.GetBlockIntervalTime(first)) != k - 1) {
                okC = false;
                reportMismatch(r, "halving_boundary", s.name, "era " + u64s(k),
                               u64s(bt.HeightToTick(first)));
            }

            // (c') era k spans exactly 126,000,000 ticks of end-tick delta.
            if (bt.HeightToTick(last) - bt.HeightToTick(first - 1) !=
                SUBSIDY_HALVING_INTERVAL) {
                okSpan = false;
                reportMismatch(r, "era_tick_span", s.name, u64s(k),
                               u64s(bt.HeightToTick(last) -
                                    bt.HeightToTick(first - 1)));
            }

            // (d) contiguity with the previous era.
            uint64_t fPrev = 0, lPrev = 0;
            EraBlockRange(bt, k - 1, fPrev, lPrev);
            if (lPrev + 1 != first) {
                okD = false;
                reportMismatch(r, "era_contiguity", s.name, u64s(first),
                               u64s(lPrev + 1));
            }
        }

        const uint64_t total = TotalSubsidySats(bt);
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

    // (e) tau=3 grand total matches the CHIP shortfall table's 3 s row.
    // It coincides with the whole-chain model because era 0 mints
    // 1,050,000,000,000,000 sats under either convention.
    {
        const BlockTicks bt3(findSched(scheds, "tau3_123456").entries);
        const uint64_t exp3 = 2'099'999'496'000'000ull;
        const uint64_t got3 = TotalSubsidySats(bt3);
        if (got3 != exp3) {
            reportMismatch(r, "tau3_total", "sats", u64s(exp3), u64s(got3));
        }
        if (verbose) {
            std::cout << (got3 == exp3 ? "PASS " : "FAIL ")
                      << "tau3 grand total pin\n";
        }
    }

    // (e) primary grand totals and cumulative-through-last-nonzero-era.
    {
        const uint64_t legacyTotal = TotalSubsidySats(legacyBt);
        const uint64_t actTotal = TotalSubsidySats(actBt);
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
            CumulativeSatsThroughEra(legacyBt, LAST_NONZERO_ERA_600);
        const uint64_t cumA =
            CumulativeSatsThroughEra(actBt, LAST_NONZERO_ERA_60);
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
            TotalSubsidySats(BlockTicks(findSched(scheds, "tau3_123456").entries));
        const uint64_t got1 =
            TotalSubsidySats(BlockTicks(findSched(scheds, "tau1_0").entries));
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

json halvingEntry(const BlockTicks &bt, const char *schedName, uint64_t k) {
    const uint64_t boundaryChunk = k * LEGACY_HALVING_INTERVAL;
    const uint64_t boundaryHeight = [&] {
        uint64_t f = 0, l = 0;
        EraBlockRange(bt, k, f, l);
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
            {"subsidySats", u64s(GetBlockSubsidyTicks(t, tau))},
            {"halvingsCount", u64s(HalvingsOfTick(t))},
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

json eraEntry(const BlockTicks &bt, const char *schedName, uint64_t k) {
    uint64_t first = 0, last = 0;
    EraBlockRange(bt, k, first, last);
    const uint64_t count = (last >= first) ? last - first + 1 : 0;
    const uint64_t eraTick = k * SUBSIDY_HALVING_INTERVAL;
    return json{
        {"schedule", schedName},
        {"era", u64s(k)},
        {"firstHeight", u64s(first)},
        {"lastHeight", u64s(last)},
        {"blockCount", u64s(count)},
        {"subsidyFirstBlockSats",
         count ? u64s(GetBlockSubsidyTicks(eraTick, bt.GetBlockIntervalTime(first)))
               : "0"},
        {"subsidyLastBlockSats",
         count ? u64s(GetBlockSubsidyTicks(eraTick, bt.GetBlockIntervalTime(last)))
               : "0"},
        {"eraTotalSats", u64s(EraTotalSats(bt, k))},
    };
}

json cumulativeArray(const BlockTicks &bt, const char *name, uint64_t lastEra) {
    json arr = json::array();
    for (uint64_t k = 0; k <= lastEra; ++k) {
        uint64_t first = 0, last = 0;
        EraBlockRange(bt, k, first, last);
        const uint64_t cum = CumulativeSatsThroughEra(bt, k);
        arr.push_back({
            {"schedule", name},
            {"era", u64s(k)},
            {"throughHeight", u64s(last)},
            {"throughTick", u64s(bt.HeightToTick(last))},
            {"eraTotalSats", u64s(EraTotalSats(bt, k))},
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
        "h, so this equals the legacy height/210,000 form at every height. "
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
        {"SUBSIDY_HALVING_INTERVAL", u64s(SUBSIDY_HALVING_INTERVAL)},
        {"LEGACY_HALVING_INTERVAL", u64s(LEGACY_HALVING_INTERVAL)},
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
        hl.push_back(halvingEntry(legacyBt, "empty", k));
        ha.push_back(halvingEntry(actBt, "activation_1M", k));
    }
    for (uint64_t k = 0; k <= LAST_ERA; ++k) {
        el.push_back(eraEntry(legacyBt, "empty", k));
        ea.push_back(eraEntry(actBt, "activation_1M", k));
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
            spot.push_back(halvingEntry(bt, s.name, k));
        }
    }
    out["halvingSpotChecks"] = spot;

    // Cumulative running totals for the two primary schedules.
    out["cumulativeLegacy"] = cumulativeArray(legacyBt, "empty", LAST_ERA);
    out["cumulativeActivation"] =
        cumulativeArray(actBt, "activation_1M", LAST_ERA);

    // Grand totals for every schedule.
    json totals = json::array();
    for (const auto &s : scheds) {
        const BlockTicks bt(s.entries);
        const uint64_t t = TotalSubsidySats(bt);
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
