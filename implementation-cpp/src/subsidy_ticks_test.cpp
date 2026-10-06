// implementation-cpp/src/subsidy_ticks_test.cpp
//
// Tick-scaled block subsidy self-test and JSON vector generator, full schedule.
//
// Pins:
//   (a) tau-600 equivalence with the legacy height formula, every height.
//   (b) truncated /10 identity: GetBlockSubsidyTicks(tick, 60) ==
//       GetBlockSubsidyTicks(tick, 600) / 10, every era (exact, incl. the zero
//       tail, since 5e9>>k < 10 implies both are 0).
//   (c) halving boundary: for each schedule, the first block of era k is
//       exactly the first block whose chunk reaches 210,000*k.
//   (d) era contiguity, and era totals equal the legacy ideal for every era
//       k <= 8 (no per-block truncation yet).
//   (e) grand totals: legacy 2,099,999,997,690,000 sats; activation
//       2,099,999,972,700,000 sats (the documented 0.2499 BCH shortfall).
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
};

std::vector<NamedSchedule> makeSchedules() {
    return {
        {"empty", {}},
        {"activation_1M", {{1'000'000, 60}}},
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

    // (a) tau-600 equivalence, heights 1..840,000.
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

    // (c)+(d) per-schedule structure.
    for (const auto &s : scheds) {
        const BlockTicks bt(s.entries);
        bool okC = true, okD = true, okE = true;

        for (uint64_t k = 1; k <= 33; ++k) {
            uint64_t first = 0, last = 0;
            EraBlockRange(bt, k, first, last);

            // (c) first block of era k is the first whose chunk reaches the era.
            if (HalvingsOfTick(bt.HeightToTick(first)) != k ||
                HalvingsOfTick(bt.HeightToTick(first) -
                               bt.GetBlockIntervalTime(first)) != k - 1) {
                okC = false;
                reportMismatch(r, "halving_boundary", s.name,
                               "era " + u64s(k) + " starts at " + u64s(first),
                               "tick " + u64s(bt.HeightToTick(first)));
            }
            // (d) contiguity.
            uint64_t fPrev = 0, lPrev = 0;
            EraBlockRange(bt, k - 1, fPrev, lPrev);
            if (lPrev + 1 != first) {
                okD = false;
                reportMismatch(r, "era_contiguity", s.name, u64s(first),
                               u64s(lPrev + 1));
            }
            // (d) era totals equal the legacy ideal while truncation is exact.
            if (k <= 8) {
                const uint64_t ideal =
                    210'000ull * ((5'000'000'000ull) >> k);
                const uint64_t got = EraTotalSats(bt, k);
                if (got != ideal) {
                    okE = false;
                    reportMismatch(r, "era_total_ideal", s.name,
                                   u64s(ideal), u64s(got));
                }
            }
        }
        if (verbose) {
            std::cout << (okC ? "PASS " : "FAIL ") << "halving boundaries ("
                      << s.name << ")\n";
            std::cout << (okD ? "PASS " : "FAIL ") << "era contiguity ("
                      << s.name << ")\n";
            std::cout << (okE ? "PASS " : "FAIL ") << "era totals = ideal, k<=8 ("
                      << s.name << ")\n";
        }
    }

    // (e) grand totals.
    {
        const uint64_t gotL = TotalSubsidySats(legacyBt);
        const uint64_t expL = 2'099'999'997'690'000ull;
        if (gotL != expL) {
            reportMismatch(r, "legacy_total", "sats", u64s(expL), u64s(gotL));
        }
        const uint64_t gotA = TotalSubsidySats(actBt);
        const uint64_t expA = 2'099'999'972'700'000ull;
        if (gotA != expA) {
            reportMismatch(r, "activation_total", "sats", u64s(expA),
                           u64s(gotA));
        }
        if (verbose) {
            std::cout << "legacy total     : " << gotL << " sats\n";
            std::cout << "activation total : " << gotA << " sats\n";
        }
        // Cumulative through the last nonzero era must equal the grand total
        // (eras 33+ mint zero, so the sums are unchanged past these).
        const uint64_t cumL32 = CumulativeSatsThroughEra(legacyBt, 32);
        if (cumL32 != gotL) {
            reportMismatch(r, "cumulative_legacy_32", "sats", u64s(gotL),
                           u64s(cumL32));
        }
        const uint64_t cumA28 = CumulativeSatsThroughEra(actBt, 28);
        if (cumA28 != gotA) {
            reportMismatch(r, "cumulative_activation_28", "sats", u64s(gotA),
                           u64s(cumA28));
        }
        if (verbose) {
            std::cout << (cumL32 == gotL ? "PASS " : "FAIL ")
                      << "cumulative through last nonzero era (legacy)\n";
            std::cout << (cumA28 == gotA ? "PASS " : "FAIL ")
                      << "cumulative through last nonzero era (activation)\n";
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

// First block of era k (its chunk reaches 210,000*k).
uint64_t eraFirstHeight(const BlockTicks &bt, uint64_t k) {
    uint64_t first = 0, last = 0;
    EraBlockRange(bt, k, first, last);
    return first;
}

json halvingEntry(const BlockTicks &bt, const char *schedName, uint64_t k) {
    const uint64_t boundaryTick = k * SUBSIDY_HALVING_INTERVAL;
    const uint64_t boundaryHeight = eraFirstHeight(bt, k);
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
        {"boundaryTick", u64s(boundaryTick)},
        {"boundaryChunk", u64s(boundaryTick / BASE_BLOCK_INTERVAL_TIME)},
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
         count ? u64s(GetBlockSubsidyTicks(eraTick, bt.GetBlockIntervalTime(first))) : "0"},
        {"subsidyLastBlockSats",
         count ? u64s(GetBlockSubsidyTicks(eraTick, bt.GetBlockIntervalTime(last))) : "0"},
        {"eraTotalSats", u64s(EraTotalSats(bt, k))},
    };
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
        "chunk(tick) / 210,000 where chunk(tick) = ceil(tick / 600) is the "
        "600-tick chunk containing the block's interval; subsidy = "
        "((50e8 * tau / 600)) >> halvings. On the tau-600 schedule chunk(h) == "
        "h, so this equals the legacy height/210,000 form at every height. "
        "Keying on the chunk (not the raw end tick) is required: under a "
        "60-tick cadence a chunk holds ten blocks, and only its last has an end "
        "tick on the chunk boundary, so a raw tick key would assign nine of "
        "them the previous era's double subsidy. With the chunk key every era "
        "total equals the legacy ideal up to the per-block truncation, and the "
        "activation grand total is 20,999,999.7270 BCH (the documented 0.2499 "
        "BCH shortfall); a raw tick key would give 21,000,002.5395 BCH. On "
        "tau 60 a block's subsidy equals the tau-600 subsidy at the same tick "
        "/ 10 with integer truncation, exact for every halving. `chunk` is "
        "tick / 600. Halving ticks are schedule-independent; halving heights "
        "are not. Era tables give per-era block counts and totals. Cumulative "
        "totals count the unspendable genesis subsidy so they match the "
        "conventional supply figure.";
    out["constants"] = {
        {"SUBSIDY_HALVING_INTERVAL", u64s(SUBSIDY_HALVING_INTERVAL)},
        {"LEGACY_HALVING_INTERVAL", u64s(LEGACY_HALVING_INTERVAL)},
        {"BASE_SUBSIDY_BCH", u64s(BASE_SUBSIDY)},
        {"COIN_SATS", u64s(COIN)},
        {"MAX_HALVINGS", u64s(MAX_HALVINGS)},
        {"LAST_NONZERO_ERA_600", u64s(LAST_NONZERO_ERA_600)},
        {"LAST_NONZERO_ERA_60", u64s(LAST_NONZERO_ERA_60)},
    };

    json schedArr = json::array();
    for (const auto &s : scheds) {
        schedArr.push_back({{"name", s.name}, {"schedule", schedJson(s.entries)}});
    }
    out["schedules"] = schedArr;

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

    auto cumulativeArray = [&](const BlockTicks &bt, const char *name) {
        json arr = json::array();
        for (uint64_t k = 0; k <= LAST_ERA; ++k) {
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
    };
    out["cumulativeLegacy"] = cumulativeArray(legacyBt, "empty");
    out["cumulativeActivation"] = cumulativeArray(actBt, "activation_1M");

    auto totalEntry = [&](const BlockTicks &bt, const char *name) {
        const uint64_t t = TotalSubsidySats(bt);
        return json{{"schedule", name},
                    {"totalSats", u64s(t)},
                    {"totalBCH", std::to_string(t / double(COIN))}};
    };
    out["totals"] = json::array({totalEntry(legacyBt, "empty"),
                                 totalEntry(actBt, "activation_1M")});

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
