#include "block_ticks.h"

#include <CLI/CLI.hpp>
#include <nlohmann/json.hpp>

#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

using json = nlohmann::ordered_json;

namespace {

std::string u64s(uint64_t v) { return std::to_string(v); }

// One accessor query. `expected` is a hand-derived golden pin; the self-test
// verifies the reference implementation against it. This table is the single
// source of truth for both the self-test and the JSON generator.
struct QuerySpec {
    const char* op;
    uint64_t arg;
    uint64_t expected;
    const char* note;
};

// A named schedule: its entries, a list of accessor queries with golden
// expected values, and a list of heights for the HeightToTick/TickToHeight
// round-trip identity (expected roundTrip == height by construction).
struct SchedSpec {
    const char* name;
    std::vector<IntervalChange> entries;
    std::vector<QuerySpec> queries;
    std::vector<uint64_t> roundTrips;
    // If non-zero, run the independent brute-force oracle up to this height.
    uint64_t bruteForceMax = 0;
};

// A validation (accept/reject) case. `accept` mirrors the try/catch CHECKs of
// the original test: true means the reference accepts the schedule, false that
// it throws std::invalid_argument. The accept rows other than the height-0
// entry are conforming schedules and are meaningful for any implementation.
// The reject rows record this reference's construction-time checks: the CHIP
// encourages the same checks but does not require them, so an implementation
// that accepts a violating schedule is not in error. They are a regression
// guard for this reference rather than a conformance target, which the
// generated JSON states in `validationNote`.
struct ValSpec {
    const char* name;
    std::vector<IntervalChange> entries;
    bool accept;
};

// Evaluates one accessor query. Returns false if `op` is not a known accessor,
// so a typo in the spec table fails the run instead of aborting the process.
bool execQuery(const BlockTicks& bt, const char* op, uint64_t arg,
               uint64_t& out) {
    if (std::strcmp(op, "GetBlockIntervalTime") == 0) {
        out = bt.GetBlockIntervalTime(arg);
    } else if (std::strcmp(op, "GetNextBlockIntervalTime") == 0) {
        out = bt.GetNextBlockIntervalTime(arg);
    } else if (std::strcmp(op, "HeightToTick") == 0) {
        out = bt.HeightToTick(arg);
    } else if (std::strcmp(op, "TickToHeight") == 0) {
        out = bt.TickToHeight(arg);
    } else {
        return false;
    }
    return true;
}

json scheduleJson(const std::vector<IntervalChange>& s) {
    json arr = json::array();
    for (const auto& e : s) {
        arr.push_back({{"height", u64s(e.height)}, {"tau", u64s(e.tau)}});
    }
    return arr;
}

// Golden spec table. The `expected` values below are hand-derived; they are
// the normative pins. The reference implementation is what gets checked
// against them, not the other way around.
std::vector<SchedSpec> makeSchedSpecs() {
    // HeightToTick(MAX_HEIGHT) under the default schedule, which is MAX_TICK.
    constexpr uint64_t satTick = MAX_TICK;

    return {
        {"empty",
         {},
         {
             {"GetBlockIntervalTime", 0, 600, "genesis has the default 600 interval"},
             {"GetBlockIntervalTime", 1, 600, "first block uses default tau"},
             {"GetBlockIntervalTime", UINT64_MAX, 600,
              "default carries to max height"},
             {"GetNextBlockIntervalTime", UINT64_MAX, 600,
              "no entries: default carries forward"},
             {"HeightToTick", 0, 0, "genesis"},
             {"HeightToTick", 1, 600, ""},
             {"HeightToTick", 10, 6000, ""},
             {"TickToHeight", 0, 0, ""},
             {"TickToHeight", 600, 1, "exact boundary -> 1 block"},
             {"TickToHeight", 599, 0, "rounds down"},
             {"TickToHeight", 6000, 10, ""},
             {"HeightToTick", MAX_HEIGHT, satTick,
              "largest representable height"},
             {"TickToHeight", satTick, MAX_HEIGHT,
              "exact saturation threshold"},
             {"TickToHeight", UINT64_MAX, MAX_HEIGHT,
              "beyond threshold saturates"},
             {"TickToHeight", satTick - BASE_BLOCK_INTERVAL_TIME,
              MAX_HEIGHT - 1u, "one block short of saturation"},
             {"TickToHeight", satTick - 1u, MAX_HEIGHT - 1u,
              "top-edge round down"},
             {"HeightToTick", MAX_HEIGHT + 1u, MAX_TICK,
              "height beyond domain saturates"},
             {"HeightToTick", UINT64_MAX, MAX_TICK,
              "clamp holds for a max-valued height"},
         },
         {},
         512},

        {"chip_activation",
         {{1'003'670, 60}},
         {
             {"HeightToTick", 0, 0, ""},
             {"HeightToTick", 1, 600, ""},
             {"HeightToTick", 1'003'670, 602'202'000,
              "last 600-tick block, unchanged"},
             {"HeightToTick", 1'003'671, 602'202'060,
              "block 1'003'671 adds 60"},
             {"GetBlockIntervalTime", 1'003'670, 600, "still 600"},
             {"GetBlockIntervalTime", 1'003'671, 60, "now 60"},
             {"GetNextBlockIntervalTime", 1'003'669, 600,
              "next is block 1'003'670"},
             {"GetNextBlockIntervalTime", 1'003'670, 60,
              "next is block 1'003'671"},
             {"TickToHeight", 602'202'059, 1'003'670,
              "rounds down across the activation boundary"},
             {"TickToHeight", 602'202'060, 1'003'671,
              "first 60-tick block"},
             {"GetNextBlockIntervalTime", UINT64_MAX, 60,
              "final segment tau"},
         },
         {1'003'669ull, 1'003'670ull, 1'003'671ull},
         1'003'672},

        {"height_zero_entry",
         {{0, 60}},
         {
             {"GetBlockIntervalTime", 0, 600, "genesis"},
             {"GetBlockIntervalTime", 1, 60, "block 1 uses 60"},
             {"GetBlockIntervalTime", 2, 60, ""},
             {"HeightToTick", 0, 0, ""},
             {"HeightToTick", 1, 60, ""},
             {"HeightToTick", 10, 600, ""},
             {"TickToHeight", 60, 1, ""},
             {"TickToHeight", 600, 10, ""},
             {"HeightToTick", MAX_HEIGHT, 1'844'674'407'370'955'100ull,
              "MAX_HEIGHT with tau=60: computed, not clamped"},
             {"HeightToTick", MAX_HEIGHT + 1u, MAX_TICK,
              "clamp is conservative for tau=60"},
             {"GetNextBlockIntervalTime", UINT64_MAX, 60,
              "final segment tau"},
         },
         {},
         512},

        {"multi_entry",
         {
             {50'000, 300},
             {100'000, 600},
             {150'000, 60},
             {200'000, 600},
         },
         {
             // GetBlockIntervalTime
             {"GetBlockIntervalTime", 0, 600, ""},
             {"GetBlockIntervalTime", 1, 600, ""},
             {"GetBlockIntervalTime", 49'999, 600, ""},
             {"GetBlockIntervalTime", 50'000, 600,
              "entry at 50'000 affects blocks > 50'000"},
             {"GetBlockIntervalTime", 50'001, 300, ""},
             {"GetBlockIntervalTime", 50'002, 300, ""},
             {"GetBlockIntervalTime", 100'000, 300, ""},
             {"GetBlockIntervalTime", 100'001, 600, ""},
             {"GetBlockIntervalTime", 101'000, 600, ""},
             {"GetBlockIntervalTime", 150'000, 600, ""},
             {"GetBlockIntervalTime", 150'001, 60, ""},
             {"GetBlockIntervalTime", 200'000, 60, ""},
             {"GetBlockIntervalTime", 200'001, 600, ""},
             {"GetBlockIntervalTime", UINT64_MAX, 600, "final segment tau"},

             // GetNextBlockIntervalTime
             {"GetNextBlockIntervalTime", 0, 600, "next is block 1"},
             {"GetNextBlockIntervalTime", 49'999, 600, ""},
             {"GetNextBlockIntervalTime", 50'000, 300, "block 50'001"},
             {"GetNextBlockIntervalTime", 50'001, 300, "block 50'002"},
             {"GetNextBlockIntervalTime", 100'000, 600, "block 100'001"},
             {"GetNextBlockIntervalTime", 150'000, 60, "block 150'001"},
             {"GetNextBlockIntervalTime", 200'000, 600, "block 200'001"},
             {"GetNextBlockIntervalTime", UINT64_MAX - 1u, 600, ""},
             {"GetNextBlockIntervalTime", UINT64_MAX, 600,
              "final segment carries forward"},

             // HeightToTick
             {"HeightToTick", 0, 0, ""},
             {"HeightToTick", 49'999, 29'999'400, ""},
             {"HeightToTick", 50'000, 30'000'000, ""},
             {"HeightToTick", 50'001, 30'000'300, ""},
             {"HeightToTick", 70'000, 36'000'000, ""},
             {"HeightToTick", 100'000, 45'000'000,
              "end of the 300-tick segment"},
             {"HeightToTick", 140'000, 69'000'000, ""},
             {"HeightToTick", 150'000, 75'000'000,
              "end of the second 600-tick segment"},
             {"HeightToTick", 170'000, 76'200'000, ""},
             {"HeightToTick", 200'000, 78'000'000,
              "end of the 60-tick segment"},
             {"HeightToTick", 250'000, 108'000'000, ""},

             // TickToHeight (including rounding-down edges)
             {"TickToHeight", 0, 0, ""},
             {"TickToHeight", 29'999'400, 49'999, ""},
             {"TickToHeight", 29'999'401, 49'999, "rounds down"},
             {"TickToHeight", 29'999'999, 49'999, "rounds down"},
             {"TickToHeight", 30'000'000, 50'000, ""},
             {"TickToHeight", 30'000'001, 50'000, "rounds down"},
             {"TickToHeight", 30'000'299, 50'000, "rounds down"},
             {"TickToHeight", 30'000'300, 50'001, ""},
             {"TickToHeight", 30'000'301, 50'001, "rounds down"},
             {"TickToHeight", 30'000'599, 50'001, "rounds down"},
             {"TickToHeight", 30'000'600, 50'002, ""},
             {"TickToHeight", 36'000'000, 70'000, ""},
             {"TickToHeight", 69'000'000, 140'000, ""},
             {"TickToHeight", 76'200'000, 170'000, ""},
             {"TickToHeight", 108'000'000, 250'000, ""},
         },
         {
             0ull, 1ull, 49'999ull, 50'000ull, 50'001ull,
             99'999ull, 100'000ull, 100'001ull,
             149'999ull, 150'000ull, 150'001ull,
             199'999ull, 200'000ull, 200'001ull, 250'000ull,
         },
         250'000},
    };
}

std::vector<ValSpec> makeValSpecs() {
    return {
        {"tau_zero_rejected", {{10, 0}}, false},
        {"tau_over_max_rejected", {{10, 601}}, false},
        {"tau_does_not_divide_rejected", {{10, 7}}, false},
        {"duplicate_height_rejected", {{10, 300}, {10, 60}}, false},
        {"descending_rejected", {{20, 300}, {10, 60}}, false},
        {"grid_misalignment_rejected", {{0, 60}, {9, 600}}, false},
        {"height_over_max_rejected", {{MAX_HEIGHT + 1u, 300}}, false},
        {"uint64_max_rejected", {{UINT64_MAX, 300}}, false},
        {"height_zero_entry_accepted", {{0, 60}}, true},
        {"valid_multi_entry_accepted",
         {{100'000, 60}, {100'010, 600}}, true},
        {"tau_one_accepted", {{10, 1}}, true},
        {"tau_300_accepted", {{10, 300}}, true},
        {"tau_base_accepted", {{10, 600}}, true},
        {"entry_at_max_height_accepted", {{MAX_HEIGHT, 300}}, true},
        {"entry_at_max_height_tau_one_accepted", {{MAX_HEIGHT, 1}}, true},
        {"entry_just_past_max_height_rejected", {{MAX_HEIGHT + 1u, 600}}, false},
    };
}

struct VerifyResult {
    size_t failures = 0;
};

void reportMismatch(VerifyResult& r, const char* name, const char* op,
                    uint64_t arg, uint64_t expected, uint64_t got) {
    std::fprintf(stderr,
                 "FAIL %s %s(%llu): expected=%llu got=%llu\n",
                 name, op, (unsigned long long)arg,
                 (unsigned long long)expected, (unsigned long long)got);
    ++r.failures;
}

// Independent oracle. Accumulates ticks one block at a time via
// GetBlockIntervalTime and checks HeightToTick agrees, then checks the inverse
// at every exact block end and one tick below it. Derives the same values by a
// different route than the segment arithmetic under test.
void bruteForceCheck(VerifyResult& r, const BlockTicks& bt, const char* name,
                     uint64_t maxHeight) {
    uint64_t cumulative = 0;
    for (uint64_t h = 1; h <= maxHeight; ++h) {
        cumulative += bt.GetBlockIntervalTime(h);

        const uint64_t mapped = bt.HeightToTick(h);
        if (mapped != cumulative) {
            reportMismatch(r, name, "bruteHeightToTick", h, cumulative, mapped);
            return;
        }
        const uint64_t exact = bt.TickToHeight(cumulative);
        if (exact != h) {
            reportMismatch(r, name, "bruteTickToHeightExact", cumulative, h,
                           exact);
            return;
        }
        const uint64_t below = bt.TickToHeight(cumulative - 1u);
        if (below != h - 1u) {
            reportMismatch(r, name, "bruteTickToHeightBelow", cumulative - 1u,
                           h - 1u, below);
            return;
        }
    }
}

// Verify the reference implementation against the golden table. Returns the
// number of failures. Does not abort, so the generator can refuse to emit.
VerifyResult verifyAll(bool verbose) {
    VerifyResult r;
    const auto scheds = makeSchedSpecs();
    const auto valSpecs = makeValSpecs();

    if (verbose) {
        std::cout << "schedule vectors:\n";
    }
    for (const auto& s : scheds) {
        BlockTicks bt(s.entries);
        bool ok = true;

        // The accessor must expose exactly the input, same order.
        if (scheduleJson(bt.GetSchedule()) != scheduleJson(s.entries)) {
            std::fprintf(stderr,
                         "FAIL %s: GetSchedule() did not preserve input\n",
                         s.name);
            ++r.failures;
            ok = false;
        }

        for (const auto& q : s.queries) {
            uint64_t got = 0;
            if (!execQuery(bt, q.op, q.arg, got)) {
                std::fprintf(stderr, "FAIL %s: unknown op %s\n", s.name, q.op);
                ++r.failures;
                ok = false;
                continue;
            }
            if (got != q.expected) {
                reportMismatch(r, s.name, q.op, q.arg, q.expected, got);
                ok = false;
            }
        }
        for (uint64_t h : s.roundTrips) {
            const uint64_t got = bt.TickToHeight(bt.HeightToTick(h));
            if (got != h) {
                reportMismatch(r, s.name, "roundTrip", h, h, got);
                ok = false;
            }
        }

        if (s.bruteForceMax != 0) {
            const size_t before = r.failures;
            bruteForceCheck(r, bt, s.name, s.bruteForceMax);
            if (r.failures != before) {
                ok = false;
            }
        }

        if (verbose) {
            std::cout << (ok ? "PASS " : "FAIL ") << s.name << "\n";
        }
    }

    if (verbose) {
        std::cout << "validation vectors:\n";
    }
    for (const auto& v : valSpecs) {
        bool accepted = false;
        try {
            BlockTicks bt(v.entries);
            (void)bt;
            accepted = true;
        } catch (const std::invalid_argument&) {
            accepted = false;
        } catch (const std::exception& ex) {
            std::fprintf(stderr,
                         "FAIL validation %s: wrong exception type: %s\n",
                         v.name, ex.what());
            ++r.failures;
            if (verbose) {
                std::cout << "FAIL " << v.name << "\n";
            }
            continue;
        } catch (...) {
            std::fprintf(stderr,
                         "FAIL validation %s: non-std exception\n", v.name);
            ++r.failures;
            if (verbose) {
                std::cout << "FAIL " << v.name << "\n";
            }
            continue;
        }

        if (accepted != v.accept) {
            std::fprintf(stderr,
                         "FAIL validation %s: expected accept=%d got accept=%d\n",
                         v.name, v.accept ? 1 : 0, accepted ? 1 : 0);
            ++r.failures;
            if (verbose) {
                std::cout << "FAIL " << v.name << "\n";
            }
        } else if (verbose) {
            std::cout << "PASS " << v.name << "\n";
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

// Generator mode: verify against the golden table first, and refuse to emit
// unless every pin passes. Then emit JSON built directly from the golden table
// (not from reference-computed values), so the file is a genuine
// cross-implementation target.
int runGenerator(const std::string& outPath) {
    const VerifyResult r = verifyAll(/*verbose=*/false);
    if (r.failures != 0) {
        std::cerr << "refusing to emit: " << r.failures
                  << " golden/identity vectors failed\n";
        return 1;
    }

    const auto scheds = makeSchedSpecs();
    const auto valSpecs = makeValSpecs();

    json out;
    out["description"] =
        "BlockTicks tick-mapper golden vectors. `expected` values are "
        "hand-derived golden pins; the self-test verifies the reference "
        "implementation against them, and the generator refuses to emit "
        "unless every pin passes. Schedule semantics: an entry {height, tau} "
        "sets the interval for blocks > height; genesis itself contributes "
        "0 ticks and always reports the default interval, but an entry at "
        "height 0 is valid and sets block 1's interval. "
        "TickToHeight rounds down and saturates at MAX_HEIGHT. "
        "HeightToTick saturates at MAX_TICK. All "
        "integer values are decimal strings to preserve full 64-bit "
        "precision.";
    out["constants"] = {
        {"BASE_BLOCK_INTERVAL_TIME", u64s(BASE_BLOCK_INTERVAL_TIME)},
        {"MAX_BLOCK_INTERVAL_TIME", u64s(MAX_BLOCK_INTERVAL_TIME)},
        {"MIN_BLOCK_INTERVAL_TIME", u64s(MIN_BLOCK_INTERVAL_TIME)},
        {"MAX_HEIGHT", u64s(MAX_HEIGHT)},
        {"MAX_TICK", u64s(MAX_TICK)},
    };

    json schedArr = json::array();
    for (const auto& s : scheds) {
        json qArr = json::array();
        for (const auto& q : s.queries) {
            qArr.push_back({
                {"op", q.op},
                {"arg", u64s(q.arg)},
                {"expected", u64s(q.expected)},
                {"note", q.note},
            });
        }

        json rtArr = json::array();
        for (uint64_t h : s.roundTrips) {
            rtArr.push_back({
                {"height", u64s(h)},
                {"expectedRoundTrip", u64s(h)},
            });
        }

        schedArr.push_back({
            {"name", s.name},
            {"schedule", scheduleJson(s.entries)},
            {"queries", qArr},
            {"roundTrips", rtArr},
        });
    }
    out["schedules"] = schedArr;

    json valArr = json::array();
    for (const auto& v : valSpecs) {
        valArr.push_back({
            {"name", v.name},
            {"schedule", scheduleJson(v.entries)},
            {"accept", v.accept},
        });
    }
    out["validation"] = valArr;
    out["validationNote"] =
        "Apart from the height-0 entry, every accept row is a conforming "
        "schedule and remains meaningful for any implementation. The reject "
        "rows document the reference implementation's construction-time "
        "checks. The CHIP's schedule constraints bound the schedules for "
        "which the dependent mechanisms are specified; performing the checks "
        "is encouraged, because they are cheap and fail fast, but an "
        "implementation need not do so, and one that accepts a violating "
        "schedule voids the guarantees of the mechanisms depending on it "
        "rather than defining an invalid consensus state. A consumer SHOULD "
        "NOT score a conformant implementation on the reject rows: they are "
        "a regression guard for this reference, not a conformance test.";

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

int main(int argc, char** argv) {
    CLI::App app{"BlockTicks tick-mapper self-test / vector generator"};
    bool generate = false;
    std::string outPath;
    auto* genFlag = app.add_flag(
        "--generate", generate,
        "Emit vectors as JSON (self-test is the default mode)");
    app.add_option("--out", outPath, "Output JSON path (default: stdout)")
        ->needs(genFlag);
    CLI11_PARSE(app, argc, argv);

    if (generate) {
        return runGenerator(outPath);
    }
    return runSelfTest();
}
