// implementation-cpp/src/ftl_test.cpp
//
// Future time limit self-test and JSON vector generator.
//
// Verifies ftl.h against hand-derived golden pins and emits JSON. Each vector
// is one header-validation context: the height of the block being validated
// against an activation height H_a (which selects the arm), the parent's
// median time past and the node's clock. The pins are the bound relative to
// the clock (maxTime - now), the number of timestamps that pass, and a list of
// probe timestamps each pinned valid or invalid, so both the bound and the
// strict lower bound t > mtp_prev are exercised from either side.
//
// Times are given relative to the vector's clock (mtpPrevMinusNow and the
// probes' offsets are the hand-authored values); the JSON carries the absolute
// values as well, which is what a cross-implementation check consumes.
//
// Families:
//
//   - pre-activation: the block at H_a and below, where the bound is
//     now + 7200 whatever the parent's median, including medians that would
//     select the floor after activation.
//   - the limit: H_a + 1 and above with the median at or below now + 719.
//   - the dead second: the median exactly at now + 720, where the bound equals
//     the median and nothing is valid, and the same median one second later.
//   - the transition floor: 721 through 7199 seconds ahead, one valid
//     timestamp each, including the top of the band where mtp_prev + 1 meets
//     the old ceiling.
//   - beyond the old ceiling: 7200 and above, nothing valid.
//   - arm selection: one (mtp_prev, now) evaluated at H_a and at H_a + 1.
//
// The property block sweeps the excess mtp_prev - now second by second across
// both boundaries and checks the bound against the specification's table, the
// count of valid timestamps against a brute-force count, that the
// post-activation bound never exceeds the legacy one, and that the legacy arm
// does not read the median.

#include "ftl.h"

#include <CLI/CLI.hpp>
#include <nlohmann/json.hpp>

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

using json = nlohmann::ordered_json;

namespace {

//! Illustrative activation height. The block at HA is the last one validated
//! under the legacy bound; HA + 1 is the first under the new one.
constexpr uint64_t HA = 1000;

//! The node's clock in most vectors: 2027-05-15 12:00:00 UTC.
constexpr int64_t NOW = 1'810'382'400;

struct Probe {
    int64_t offset; // t - now
    bool valid;
};

// Designated initialisers throughout, so a dropped or reordered field is a
// compile error rather than a silently shifted pin.
struct FtlVec {
    const char *name;
    uint64_t height;         // block being validated; parent is height - 1
    bool active;             // hand-derived: height >= HA + 1
    int64_t now;
    int64_t mtpPrevMinusNow; // parent's median relative to the clock
    int64_t maxTimeMinusNow; // pinned bound relative to the clock
    int64_t validCount;      // pinned size of (mtp_prev, maxTime]
    std::vector<Probe> probes;
    const char *note;
};

std::vector<FtlVec> makeVectors() {
    return {
        // ---- pre-activation: H_a and below, bound now + 7200 ----
        {.name = "pre_typical", .height = 500, .active = false, .now = NOW,
         .mtpPrevMinusNow = -3000, .maxTimeMinusNow = 7200, .validCount = 10200,
         .probes = {{-3000, false}, {-2999, true}, {0, true}, {720, true},
                    {721, true}, {7200, true}, {7201, false}},
         .note = "well before activation, median 50 minutes behind the clock: "
                 "the bound is now + 7200. t == mtp_prev is refused (the lower "
                 "bound is strict), now + 721 is still fine here"},
        {.name = "pre_activation_block", .height = 1000, .active = false,
         .now = NOW, .mtpPrevMinusNow = -3000, .maxTimeMinusNow = 7200,
         .validCount = 10200,
         .probes = {{720, true}, {721, true}, {7200, true}, {7201, false}},
         .note = "the block at H_a itself: its parent is H_a - 1, the rules "
                 "are not yet active on the parent, so the legacy bound "
                 "applies. H_a is the last block under now + 7200"},
        {.name = "pre_mtp_ahead_721", .height = 1000, .active = false,
         .now = NOW, .mtpPrevMinusNow = 721, .maxTimeMinusNow = 7200,
         .validCount = 6479,
         .probes = {{721, false}, {722, true}, {723, true}, {7200, true},
                    {7201, false}},
         .note = "median 721 seconds ahead before activation: no floor, the "
                 "bound stays now + 7200 and 6,479 timestamps pass, where the "
                 "same inputs after activation admit exactly one"},
        {.name = "pre_mtp_ahead_7199", .height = 1000, .active = false,
         .now = NOW, .mtpPrevMinusNow = 7199, .maxTimeMinusNow = 7200,
         .validCount = 1,
         .probes = {{7199, false}, {7200, true}, {7201, false}},
         .note = "median one second under the legacy ceiling: one timestamp "
                 "passes, now + 7200"},
        {.name = "pre_mtp_ahead_7200", .height = 1000, .active = false,
         .now = NOW, .mtpPrevMinusNow = 7200, .maxTimeMinusNow = 7200,
         .validCount = 0,
         .probes = {{7199, false}, {7200, false}, {7201, false}},
         .note = "median on the legacy ceiling: nothing passes until the clock "
                 "advances. now + 7200 fails the lower bound, now + 7201 the "
                 "upper"},

        // ---- the limit: H_a + 1 and above, median at or below now + 719 ----
        {.name = "post_first_block_typical", .height = 1001, .active = true,
         .now = NOW, .mtpPrevMinusNow = -3000, .maxTimeMinusNow = 720,
         .validCount = 3720,
         .probes = {{-3000, false}, {-2999, true}, {0, true}, {719, true},
                    {720, true}, {721, false}, {7200, false}},
         .note = "the block at H_a + 1, the first under the new bound: "
                 "now + 720 passes and now + 721 does not"},
        {.name = "post_later_block_typical", .height = 5000, .active = true,
         .now = NOW, .mtpPrevMinusNow = -300, .maxTimeMinusNow = 720,
         .validCount = 1020,
         .probes = {{-300, false}, {-299, true}, {720, true}, {721, false}},
         .note = "steady state at one-minute blocks, median five minutes "
                 "behind the clock"},
        {.name = "post_mtp_equals_now", .height = 1001, .active = true,
         .now = NOW, .mtpPrevMinusNow = 0, .maxTimeMinusNow = 720,
         .validCount = 720,
         .probes = {{0, false}, {1, true}, {720, true}, {721, false}},
         .note = "median equal to the clock: 720 timestamps pass, "
                 "now + 1 through now + 720"},
        {.name = "post_mtp_ahead_719", .height = 1001, .active = true,
         .now = NOW, .mtpPrevMinusNow = 719, .maxTimeMinusNow = 720,
         .validCount = 1,
         .probes = {{719, false}, {720, true}, {721, false}},
         .note = "median 719 seconds ahead: still the limit arm, bound "
                 "now + 720, and exactly one timestamp passes, now + 720"},

        // ---- the dead second: median exactly at now + 720 ----
        {.name = "post_mtp_ahead_720_dead_second", .height = 1001,
         .active = true, .now = NOW, .mtpPrevMinusNow = 720,
         .maxTimeMinusNow = 720, .validCount = 0,
         .probes = {{719, false}, {720, false}, {721, false}, {722, false}},
         .note = "median exactly 720 seconds ahead: mtp_prev > now + 720 is "
                 "false, so the bound is now + 720, which equals the median. "
                 "now + 720 fails the strict lower bound and now + 721 fails "
                 "the upper: nothing is valid at this clock reading"},
        {.name = "post_mtp_ahead_720_one_second_later", .height = 1001,
         .active = true, .now = NOW + 1, .mtpPrevMinusNow = 719,
         .maxTimeMinusNow = 720, .validCount = 1,
         .probes = {{719, false}, {720, true}, {721, false}},
         .note = "the same parent median one second later (now is one "
                 "greater, so the excess is 719): one timestamp passes again, "
                 "mtp_prev + 1. The halt lasts one second"},

        // ---- the transition floor: 721 through 7199 seconds ahead ----
        {.name = "post_mtp_ahead_721", .height = 1001, .active = true,
         .now = NOW, .mtpPrevMinusNow = 721, .maxTimeMinusNow = 722,
         .validCount = 1,
         .probes = {{720, false}, {721, false}, {722, true}, {723, false},
                    {7200, false}},
         .note = "median 721 seconds ahead: the floor arm, bound "
                 "mtp_prev + 1 = now + 722, the only timestamp that passes. "
                 "now + 720, inside the ordinary limit, fails the lower bound"},
        {.name = "post_mtp_ahead_3600", .height = 1001, .active = true,
         .now = NOW, .mtpPrevMinusNow = 3600, .maxTimeMinusNow = 3601,
         .validCount = 1,
         .probes = {{720, false}, {3600, false}, {3601, true}, {3602, false},
                    {7200, false}},
         .note = "median an hour ahead, as a pre-activation lead can leave "
                 "it: one timestamp, mtp_prev + 1"},
        {.name = "post_mtp_ahead_7198", .height = 1001, .active = true,
         .now = NOW, .mtpPrevMinusNow = 7198, .maxTimeMinusNow = 7199,
         .validCount = 1,
         .probes = {{7198, false}, {7199, true}, {7200, false}},
         .note = "bound mtp_prev + 1 = now + 7199, one below the old ceiling, "
                 "which therefore does not bind yet: now + 7200 is refused "
                 "here although the legacy bound allowed it"},
        {.name = "post_mtp_ahead_7199", .height = 1001, .active = true,
         .now = NOW, .mtpPrevMinusNow = 7199, .maxTimeMinusNow = 7200,
         .validCount = 1,
         .probes = {{7199, false}, {7200, true}, {7201, false}},
         .note = "the top of the floor band: mtp_prev + 1 equals now + 7200, "
                 "so both arguments of the min agree and one timestamp passes"},

        // ---- at and beyond the old ceiling: nothing valid ----
        {.name = "post_mtp_ahead_7200", .height = 1001, .active = true,
         .now = NOW, .mtpPrevMinusNow = 7200, .maxTimeMinusNow = 7200,
         .validCount = 0,
         .probes = {{7199, false}, {7200, false}, {7201, false}},
         .note = "median on the old ceiling: min(now + 7200, mtp_prev + 1) = "
                 "now + 7200 = mtp_prev, so nothing passes; mtp_prev + 1 = "
                 "now + 7201 is cut off by the min"},
        {.name = "post_mtp_ahead_7201", .height = 1001, .active = true,
         .now = NOW, .mtpPrevMinusNow = 7201, .maxTimeMinusNow = 7200,
         .validCount = 0,
         .probes = {{7200, false}, {7201, false}, {7202, false}},
         .note = "median past the old ceiling: the bound now + 7200 is below "
                 "the median, nothing passes, and the count is zero rather "
                 "than negative"},
        {.name = "post_mtp_far_ahead", .height = 1001, .active = true,
         .now = NOW, .mtpPrevMinusNow = 100000, .maxTimeMinusNow = 7200,
         .validCount = 0,
         .probes = {{7200, false}, {100000, false}, {100001, false}},
         .note = "median more than a day ahead, e.g. a clock that stepped far "
                 "backwards: the bound stays now + 7200 and nothing passes"},

        // ---- arm selection: the same (mtp_prev, now) either side of H_a ----
        {.name = "seam_block_Ha_legacy", .height = 1000, .active = false,
         .now = NOW, .mtpPrevMinusNow = 1800, .maxTimeMinusNow = 7200,
         .validCount = 5400,
         .probes = {{1800, false}, {1801, true}, {1802, true}, {7200, true},
                    {7201, false}},
         .note = "block H_a with the median 30 minutes ahead: legacy arm, "
                 "5,400 timestamps pass. Same median and clock as "
                 "seam_block_Ha_plus_1_floor"},
        {.name = "seam_block_Ha_plus_1_floor", .height = 1001, .active = true,
         .now = NOW, .mtpPrevMinusNow = 1800, .maxTimeMinusNow = 1801,
         .validCount = 1,
         .probes = {{1800, false}, {1801, true}, {1802, false}, {7200, false}},
         .note = "block H_a + 1 with the same median and clock: floor arm, "
                 "one timestamp passes. Only the height changed, so this "
                 "pair pins that the boundary falls between H_a and H_a + 1"},
    };
}

struct VerifyResult {
    size_t failures = 0;
};

void reportMismatch(VerifyResult &r, const char *name, const char *what,
                    const std::string &expected, const std::string &got) {
    std::fprintf(stderr, "FAIL %s %s: expected=%s got=%s\n", name, what,
                 expected.c_str(), got.c_str());
    ++r.failures;
}

void expectTrue(VerifyResult &r, const char *name, const char *what,
                bool cond) {
    if (!cond) {
        std::fprintf(stderr, "FAIL %s %s\n", name, what);
        ++r.failures;
    }
}

// The specification's table, written out independently of ftl::MaxTime: the
// bound as a function of the excess x = mtp_prev - now after activation.
int64_t tableBoundMinusNow(int64_t excess) {
    if (excess <= 720) {
        return 720;
    }
    if (excess <= 7199) {
        return excess + 1;
    }
    return 7200;
}

void verifyProperties(VerifyResult &r) {
    bool tableOk = true;
    bool countOk = true;
    bool neverLooser = true;
    bool legacyIgnoresMtp = true;
    bool bandsOk = true;
    for (int64_t x = -9000; x <= 9000; ++x) {
        const int64_t mtp = NOW + x;
        const int64_t bound = ftl::MaxTime(true, mtp, NOW);
        if (bound - NOW != tableBoundMinusNow(x)) {
            tableOk = false;
        }
        // Brute-force count of passing timestamps over a window that covers
        // every candidate: nothing at or below mtp passes, nothing above
        // now + 7200 passes.
        int64_t brute = 0;
        const int64_t lo = (mtp < NOW ? mtp : NOW) - 2;
        for (int64_t t = lo; t <= NOW + 7300; ++t) {
            if (ftl::TimestampAcceptable(true, mtp, NOW, t)) {
                ++brute;
            }
        }
        if (brute != ftl::ValidTimestampCount(true, mtp, NOW)) {
            countOk = false;
        }
        // 720 - x below the dead second, none at it, one across the floor
        // band, none from the old ceiling up.
        const int64_t expectedCount =
            x <= 719 ? 720 - x : (x == 720 ? 0 : (x <= 7199 ? 1 : 0));
        if (brute != expectedCount) {
            bandsOk = false;
        }
        const int64_t legacyBound = ftl::MaxTime(false, mtp, NOW);
        if (bound > legacyBound) {
            neverLooser = false;
        }
        if (legacyBound != NOW + 7200) {
            legacyIgnoresMtp = false;
        }
    }
    expectTrue(r, "prop_matches_table",
               "post-activation bound matches the specification's table for "
               "every excess in [-9000, 9000]",
               tableOk);
    expectTrue(r, "prop_count_matches_brute_force",
               "ValidTimestampCount equals a brute-force count", countOk);
    expectTrue(r, "prop_valid_count_bands",
               "720 - x timestamps for x <= 719, none at 720, one for "
               "721..7199, none from 7200",
               bandsOk);
    expectTrue(r, "prop_never_looser_than_legacy",
               "the post-activation bound never exceeds now + 7200",
               neverLooser);
    expectTrue(r, "prop_legacy_ignores_mtp",
               "the pre-activation bound is now + 7200 whatever the median",
               legacyIgnoresMtp);

    // The activation predicate reads the parent: active from H_a + 1.
    expectTrue(r, "prop_activation_boundary",
               "rules are active on the parent for H_a + 1 and above only",
               !ftl::RulesActiveOnParent(0, HA) &&
                   !ftl::RulesActiveOnParent(1, HA) &&
                   !ftl::RulesActiveOnParent(HA - 1, HA) &&
                   !ftl::RulesActiveOnParent(HA, HA) &&
                   ftl::RulesActiveOnParent(HA + 1, HA) &&
                   ftl::RulesActiveOnParent(HA + 2, HA));

    // The bound moves with the clock one for one on the limit arm and is
    // pinned to the median on the floor arm.
    expectTrue(r, "prop_clock_dependence",
               "limit arm follows the clock; floor arm follows the median",
               ftl::MaxTime(true, NOW - 100, NOW + 5) ==
                       ftl::MaxTime(true, NOW - 100, NOW) + 5 &&
                   ftl::MaxTime(true, NOW + 3000, NOW + 5) ==
                       ftl::MaxTime(true, NOW + 3000, NOW));
}

struct Derived {
    bool active = false;
    int64_t mtpPrev = 0;
    int64_t maxTime = 0;
    int64_t validCount = 0;
};

Derived compute(const FtlVec &v) {
    Derived derived;
    derived.active = ftl::RulesActiveOnParent(v.height, HA);
    derived.mtpPrev = v.now + v.mtpPrevMinusNow;
    derived.maxTime = ftl::MaxTime(derived.active, derived.mtpPrev, v.now);
    derived.validCount =
        ftl::ValidTimestampCount(derived.active, derived.mtpPrev, v.now);
    return derived;
}

VerifyResult verifyAll(bool verbose) {
    VerifyResult r;

    if (verbose) {
        std::cout << "properties:\n";
    }
    verifyProperties(r);
    if (verbose) {
        std::cout << (r.failures == 0 ? "PASS" : "FAIL")
                  << " property block\n";
        std::cout << "future time limit vectors:\n";
    }

    for (const auto &v : makeVectors()) {
        const Derived derived = compute(v);
        bool ok = true;

        if (derived.active != v.active) {
            reportMismatch(r, v.name, "active", v.active ? "true" : "false",
                           derived.active ? "true" : "false");
            ok = false;
        }
        if (derived.maxTime - v.now != v.maxTimeMinusNow) {
            reportMismatch(r, v.name, "maxTime - now",
                           std::to_string(v.maxTimeMinusNow),
                           std::to_string(derived.maxTime - v.now));
            ok = false;
        }
        if (derived.validCount != v.validCount) {
            reportMismatch(r, v.name, "validCount",
                           std::to_string(v.validCount),
                           std::to_string(derived.validCount));
            ok = false;
        }
        for (const auto &p : v.probes) {
            const bool got = ftl::TimestampAcceptable(
                derived.active, derived.mtpPrev, v.now, v.now + p.offset);
            if (got != p.valid) {
                reportMismatch(r, v.name,
                               ("probe now" + std::string(p.offset < 0 ? "" : "+") +
                                std::to_string(p.offset))
                                   .c_str(),
                               p.valid ? "valid" : "invalid",
                               got ? "valid" : "invalid");
                ok = false;
            }
        }
        if (verbose) {
            std::cout << (ok ? "PASS " : "FAIL ") << v.name << "\n";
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

int runGenerator(const std::string &outPath) {
    const VerifyResult r = verifyAll(/*verbose=*/false);
    if (r.failures != 0) {
        std::cerr << "refusing to emit: " << r.failures
                  << " golden/identity vectors failed\n";
        return 1;
    }

    json out;
    out["description"] =
        "Future time limit vectors. A header's timestamp t is accepted iff "
        "t > mtpPrev and t <= maxTime, where mtpPrev is the median time past "
        "of the parent of the block being validated and maxTime = "
        "MaxTime(mtpPrev, now): now + 7200 if the 2027 rules are not yet "
        "active on the parent; otherwise min(now + 7200, mtpPrev + 1) if "
        "mtpPrev > now + 720; otherwise now + 720. `now` is the validating "
        "node's own clock in Unix seconds, never adjusted by peer reports; "
        "it is an input here. `height` is the block being validated and "
        "`activationHeight` is H_a: the rules are active on the parent, and "
        "the last two arms apply, iff height >= H_a + 1 "
        "(`rulesActiveOnParent`). `mtpPrevMinusNow` and `maxTimeMinusNow` "
        "restate mtpPrev and maxTime relative to the clock. "
        "`validTimestamps` is the number of timestamps that pass, the size of "
        "(mtpPrev, maxTime], zero when the chain cannot be extended at this "
        "clock reading. Each entry of `probes` is one timestamp `time` (with "
        "`timeMinusNow`) and whether a header carrying it is `valid`. Times "
        "in the vectors are JSON integers in seconds; heights and constants "
        "are decimal strings.";
    out["constants"] = {
        {"LEGACY_MAX_FUTURE_BLOCK_TIME",
         std::to_string(ftl::LEGACY_MAX_FUTURE_BLOCK_TIME)},
        {"MAX_FUTURE_BLOCK_TIME", std::to_string(ftl::MAX_FUTURE_BLOCK_TIME)},
        {"ACTIVATION_HEIGHT", std::to_string(HA)},
    };

    json arr = json::array();
    for (const auto &v : makeVectors()) {
        const Derived derived = compute(v);
        json probes = json::array();
        for (const auto &p : v.probes) {
            probes.push_back(
                {{"time", v.now + p.offset},
                 {"timeMinusNow", p.offset},
                 {"valid", ftl::TimestampAcceptable(derived.active,
                                                    derived.mtpPrev, v.now,
                                                    v.now + p.offset)}});
        }
        arr.push_back({
            {"name", v.name},
            {"height", std::to_string(v.height)},
            {"activationHeight", std::to_string(HA)},
            {"rulesActiveOnParent", derived.active},
            {"now", v.now},
            {"mtpPrev", derived.mtpPrev},
            {"mtpPrevMinusNow", v.mtpPrevMinusNow},
            {"maxTime", derived.maxTime},
            {"maxTimeMinusNow", derived.maxTime - v.now},
            {"validTimestamps", derived.validCount},
            {"probes", probes},
            {"note", v.note},
        });
    }
    out["vectors"] = arr;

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
    CLI::App app{"Future time limit self-test / vector generator"};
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
