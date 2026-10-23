// implementation-cpp/src/bip34_test.cpp
//
// Coinbase shape rule self-test and JSON vector generator.
//
// The rule reads four quantities and nothing else: nVersion, nLockTime, the
// summed output value, and whether the block is past H_a. It consults no ticks,
// no script, no inputs, and no timestamps, so this file has no dependency on
// BlockTicks and none on timelock_ticks.
//
// Two vector families, each answering a different question:
//
//   grid   -- exhaustive over the rule's own domain: nVersion {1,2} x
//             nLockTime {0,1} x valueOut {25 BCH - 1 sat, 25 BCH} x
//             height {H_a, H_a + 1}. Sixteen vectors, and nothing outside these
//             four quantities can change a verdict. This is the normative pin:
//             every condition, both sides of every boundary, and the gate.
//
//   census -- real pre-BIP-34 coinbase shapes, each evaluated at the first
//             height at which a duplicate of it becomes possible (its first
//             push), once as found and again with one field flipped so it must
//             pass. These tie the rule to the dataset in extras/bip-34/ without
//             shipping that dataset; exhaustive coverage of the census is
//             census_sweep.sql, which is a single SQL pass over all 192,401
//             collidable rows.
//
// Locktime finality is deliberately not asserted here. A coinbase that leaves
// this shape via nLockTime != 0 must still be final, and a height-derived
// locktime stops being final at the second block after H_a -- but both are
// properties of the locktime predicate, not of this one. Asserting them here
// would require BlockTicks for tick arithmetic that has no bearing on the shape
// verdict, and would duplicate coverage that belongs to timelock_ticks. The
// vectors below pin only what this module owns: that such a coinbase passes
// this rule, which says nothing about whether its block is valid.
//
// Only invalid/valid is pinned. A rejection reason is node-local diagnostic
// text: a conforming implementation may order its tests differently, and a
// coinbase can violate both this rule and the locktime rule at once, so no
// single reason is required by the specification. `Vec::expectInvalid` is the
// only normative field; `CbShapeResult` is still printed in verbose output so a
// failure is readable, but it is never asserted.
//
// Every `expected` value below is a hand-derived pin. The reference is checked
// against the pins, never the other way around, and the generator refuses to
// emit on any mismatch.

#include "bip34.h"

#include <CLI/CLI.hpp>
#include <nlohmann/json.hpp>

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <iostream>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

using json = nlohmann::ordered_json;

namespace {

using namespace bip34;

//! Activation height used by the vectors. The CHIP's mainnet estimate; the rule
//! only ever compares a height against it, so any value works, but using the
//! documented one keeps the vectors recognisable.
constexpr uint64_t HA = 1'003'670;

struct Vec {
    std::string name;
    const char *family; //!< "grid" | "census"
    CbShape cb;
    uint64_t height;
    uint64_t activationHeight = HA;
    bool expectInvalid; //!< the only normative field; reasons are diagnostic
    std::string note;

    //! Set on vectors that exist to document the locktime escape. The shape
    //! verdict alone does not decide them; the note records why.
    bool locktimeEscape = false;
};

// ---------------------------------------------------------------------------
// grid: 16 combinations, hand-derived
// ---------------------------------------------------------------------------

std::vector<Vec> makeGridVectors() {
    constexpr uint64_t LO = MIN_FORBIDDEN_VALUE - 1; // 2,499,999,999
    constexpr uint64_t HI = MIN_FORBIDDEN_VALUE;     // 2,500,000,000

    // At height H_a the gate fires for every shape: nothing is forbidden there.
    // At H_a + 1 every condition matters, and each escape is exercised with the
    // value on both sides of the bound so that neither arm can pass by
    // accident.
    const struct Row {
        int32_t version;
        uint32_t locktime;
        uint64_t valueOut;
        uint64_t height;
        bool expectInvalid;
        const char *note;
    } rows[] = {
        // --- block H_a: exempt, for every shape ---------------------------
        {1, 0, LO, HA, false, "H_a is exempt; the shape rule's own gate"},
        {1, 0, HI, HA, false,
         "H_a is exempt even for the exact forbidden shape"},
        {1, 1, LO, HA, false, "H_a exempt"},
        {1, 1, HI, HA, false, "H_a exempt"},
        {2, 0, LO, HA, false, "H_a exempt"},
        {2, 0, HI, HA, false, "H_a exempt"},
        {2, 1, LO, HA, false, "H_a exempt"},
        {2, 1, HI, HA, false, "H_a exempt"},

        // --- block H_a + 1: governed --------------------------------------
        {1, 0, LO, HA + 1, false,
         "one satoshi below 25 BCH escapes; the bound is >=, not >"},
        {1, 0, HI, HA + 1, true,
         "exactly 25 BCH is forbidden; the first governed block"},
        {1, 1, LO, HA + 1, false,
         "non-zero locktime leaves the shape, whatever the value"},
        {1, 1, HI, HA + 1, false,
         "non-zero locktime leaves the shape; still must be final"},
        {2, 0, LO, HA + 1, false,
         "version 2 leaves the shape, whatever the value"},
        {2, 0, HI, HA + 1, false,
         "version 2 leaves the shape, unconditionally"},
        {2, 1, LO, HA + 1, false, "both escapes present"},
        {2, 1, HI, HA + 1, false, "both escapes present"},
    };

    std::vector<Vec> out;
    out.reserve(std::size(rows));
    for (const auto &row : rows) {
        Vec v;
        v.cb = CbShape{row.version, row.locktime, row.valueOut};
        v.height = row.height;
        v.expectInvalid = row.expectInvalid;
        v.family = "grid";
        v.note = row.note;
        // Derived from the fields, not from a verdict reason: a reason is
        // diagnostic and must not drive a normative-looking output flag.
        // Requires a governed block: at H_a the gate decides, so the locktime
        // is not what takes these coinbases out of the rule.
        v.locktimeEscape = row.height > v.activationHeight &&
                           row.version == FORBIDDEN_VERSION &&
                           row.locktime != FORBIDDEN_LOCKTIME;
        v.name = "grid_v" + std::to_string(row.version) + "_lt" +
                 std::to_string(row.locktime) + "_val" +
                 (row.valueOut == HI ? "min" : "min-1") + "_h" +
                 (row.height == HA ? "Ha" : "Ha+1");
        out.push_back(std::move(v));
    }
    return out;
}

// ---------------------------------------------------------------------------
// census: real pre-BIP-34 shapes, evaluated where a duplicate first becomes
// possible
// ---------------------------------------------------------------------------

// Provenance for the sampled rows, from extras/bip-34/. The script and the
// original height are carried for traceability only: the rule does not read
// them, and a vector consumer must not either.
struct CensusRow {
    const char *originalHeight;
    const char *script;
    uint64_t firstCollidableHeight; //!< the row's parsed first push
    uint64_t valueOut;
    const char *note;
};

std::vector<CensusRow> censusRows() {
    return {
        {"164384", "03d6441e014b0136", 1'983'702, 17'001'300'000,
         "170.013 BCH; its first push is the CHIP's first remaining collision "
         "opportunity, height 1,983,702"},
        {"169895", "031395380280070136", 3'708'179, 5'002'000'010,
         "50.02000010 BCH, seven-byte first push"},
        {"171896", "03dea73802180e0107", 3'712'990, 5'005'370'306,
         "50.05370306 BCH, seven-byte first push"},
    };
}

std::vector<Vec> makeCensusVectors() {
    std::vector<Vec> out;
    const auto rows = censusRows();
    for (size_t i = 0; i < rows.size(); ++i) {
        const auto &row = rows[i];
        const std::string p = "census_" + std::string(row.originalHeight);

        // As found: v1, locktime 0, above 25 BCH. Forbidden.
        {
            Vec v;
            v.name = p + "_as_found";
            v.family = "census";
            v.cb = CbShape{1, 0, row.valueOut};
            v.height = row.firstCollidableHeight;
            v.expectInvalid = true;
            v.note = std::string("block ") + row.originalHeight + ", script " +
                     row.script + ": " + row.note +
                     ". Evaluated at its own first-push height, the earliest "
                     "block in which a duplicate is possible.";
            out.push_back(std::move(v));
        }

        // Version flip: the unconditional escape.
        {
            Vec v;
            v.name = p + "_v2";
            v.family = "census";
            v.cb = CbShape{2, 0, row.valueOut};
            v.height = row.firstCollidableHeight;
            v.expectInvalid = false;
            v.note = "same shape at nVersion=2: leaves the rule with no "
                     "conditions attached. Two real pre-BIP-34 coinbases "
                     "(heights 209,920 and 226,837) already took this escape.";
            out.push_back(std::move(v));
        }

        // Locktime flip and value flip on the first row only; the rule treats
        // all rows identically, so the remaining rows add no coverage.
        if (i == 0) {
            {
                Vec v;
                v.name = p + "_lt1";
                v.family = "census";
                v.cb = CbShape{1, 1, row.valueOut};
                v.height = row.firstCollidableHeight;
                v.expectInvalid = false;
                v.locktimeEscape = true;
                v.note = "same shape at nLockTime=1: leaves this rule, but the "
                         "block must still be final. Finality is a separate "
                         "predicate and is not asserted here.";
                out.push_back(std::move(v));
            }
            {
                Vec v;
                v.name = p + "_val_min-1";
                v.family = "census";
                v.cb = CbShape{1, 0, MIN_FORBIDDEN_VALUE - 1};
                v.height = row.firstCollidableHeight;
                v.expectInvalid = false;
                v.note = "outputs trimmed to one satoshi below 25 BCH";
                out.push_back(std::move(v));
            }
        }
    }

    // Synthetic boundary row: the audit records the collidable set's minimum
    // output as exactly 25 BCH, so the >= bound is load-bearing with no
    // margin. No single historical height is named for it here, so it is
    // labelled synthetic rather than attributed to a block.
    {
        Vec v;
        v.name = "census_synthetic_exact_25bch";
        v.family = "census";
        v.cb = CbShape{1, 0, MIN_FORBIDDEN_VALUE};
        v.height = HA + 1;
        v.expectInvalid = true;
        v.note = "synthetic: exactly 25 BCH, the collidable set's minimum. "
                 "Semantically identical to grid_v1_lt0_valmin_hHa+1; kept in "
                 "this family so the census minimum is labelled beside the "
                 "sampled rows, and so a drifted MIN_FORBIDDEN_VALUE shows up "
                 "in both families rather than only one.";
        out.push_back(std::move(v));
    }

    return out;
}

// ---------------------------------------------------------------------------

std::vector<Vec> makeAllVectors() {
    std::vector<Vec> out;
    for (auto *make : {&makeGridVectors, &makeCensusVectors}) {
        auto vecs = make();
        for (auto &v : vecs) {
            out.push_back(std::move(v));
        }
    }
    return out;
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
    const auto vecs = makeAllVectors();

    size_t nGrid = 0, nCensus = 0;
    for (const auto &v : vecs) {
        const CbShapeResult got =
            EvaluateCbShape(v.cb, v.height, v.activationHeight);

        // Only the invalid/valid outcome is pinned. A reason would impose a
        // test ordering the specification does not require.
        const bool gotInvalid = got == CbShapeResult::InvalidShape;
        const bool ok = gotInvalid == v.expectInvalid;
        if (!ok) {
            reportMismatch(r, v.name.c_str(), "invalid",
                           v.expectInvalid ? "true" : "false",
                           gotInvalid ? "true" : "false");
        }

        // Cross-check the convenience predicate against the verdict.
        if (IsCbShapeInvalid(v.cb, v.height, v.activationHeight) !=
            v.expectInvalid) {
            reportMismatch(r, v.name.c_str(), "invalid_predicate",
                           v.expectInvalid ? "true" : "false",
                           IsCbShapeInvalid(v.cb, v.height, v.activationHeight)
                               ? "true"
                               : "false");
        }

        if (std::string(v.family) == "grid") {
            ++nGrid;
        } else {
            ++nCensus;
        }

        if (verbose) {
            // The reason is printed for readability and never asserted.
            std::cout << (ok ? "PASS " : "FAIL ") << v.name << "  ("
                      << CbShapeResultName(got) << ")\n";
        }
    }

    // The grid must be complete: 2 x 2 x 2 x 2. There is no fifth input, so a
    // smaller count means a dropped row rather than reduced coverage.
    if (nGrid != 16) {
        reportMismatch(r, "grid_size", "count", "16", u64s(nGrid));
    }
    // 3 rows x (as_found, v2) + 2 flips on row 0 + 1 synthetic.
    if (nCensus != 9) {
        reportMismatch(r, "census_size", "count", "9", u64s(nCensus));
    }

    if (verbose) {
        std::cout << "  families: grid=" << nGrid << " census=" << nCensus
                  << "\n";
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

// ---------------------------------------------------------------------------
// JSON generation
// ---------------------------------------------------------------------------

json vecJson(const Vec &v) {
    json j;
    j["name"] = v.name;
    j["family"] = v.family;
    j["coinbase"] = {
        // Signed: nVersion is int32_t and a negative value must not be
        // serialized as its two's-complement uint64 form.
        {"version", std::to_string(v.cb.version)},
        {"locktime", u64s(v.cb.locktime)},
        {"valueOut", u64s(v.cb.valueOut)},
    };
    j["block"] = {
        {"height", u64s(v.height)},
        {"activationHeight", u64s(v.activationHeight)},
    };
    j["expected"] = {
        {"invalid", v.expectInvalid},
    };
    if (v.locktimeEscape) {
        j["expected"]["locktimeEscape"] = true;
    }
    j["note"] = v.note;
    return j;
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
        "Coinbase shape rule vectors (CHIP-2025-03, BIP-34 collision "
        "mitigation). The rule: from the block built on the activation block "
        "H_a, a coinbase transaction is invalid if nVersion == 1 AND "
        "nLockTime == 0 AND the sum of its outputs is at least 25 BCH "
        "(2,500,000,000 satoshis). It reads only those three transaction "
        "fields plus the block height's position relative to H_a; it does not "
        "read the coinbase script, the inputs, the output count, the block's "
        "tick, or the block's timestamp, so it is independent of the target "
        "block time and of the tick schedule. `coinbase.version` is the "
        "coinbase *transaction* version, not the block version: BIP-34 itself "
        "concerns block version 2, which is unrelated to this rule. "
        "`block.height` is the real height of the block containing the "
        "coinbase and `block.activationHeight` is H_a; the rule governs blocks "
        "at height >= activationHeight + 1, and H_a itself is exempt because "
        "it is still built under pre-activation rules. `expected.invalid` is "
        "the only normative field: it states whether the coinbase is invalid "
        "under the rule. A rejection *reason* — which condition was checked "
        "first, which reject string a node emits — is diagnostic and is "
        "deliberately not pinned, because a conforming implementation may "
        "order its tests differently and a coinbase may violate more than one "
        "predicate at once. Families: `grid` is exhaustive over the rule's "
        "domain (nVersion {1,2} x nLockTime {0,1} x valueOut {25 BCH - 1 sat, "
        "25 BCH} x height {H_a, H_a + 1}) and nothing outside those four "
        "quantities can change a verdict; `census` samples real pre-BIP-34 "
        "coinbase shapes at the first height where a duplicate is possible, "
        "plus field flips that must pass. "
        "Locktime finality is NOT asserted by these vectors. A coinbase that "
        "leaves this shape via nLockTime != 0 must still be final, and a "
        "height-derived locktime stops being final at the second block after "
        "H_a, but both are properties of the locktime predicate evaluated "
        "against ticks; they belong to the timelock vectors and are marked "
        "here only via `expected.locktimeEscape`, so a consumer does not read "
        "`invalid: false` as 'this block is valid'. Which of the two "
        "predicates a node reports first is local validation order and is not "
        "specified. "
        "This set is a necessary condition superset, deliberately: a "
        "byte-identical TXID collision additionally requires the historical "
        "first push to be the minimal script-number encoding of the future "
        "height, which no vector here asserts. Exhaustive coverage of the "
        "collidable census lives in extras/bip-34/census_sweep.sql, not here: "
        "the rule does not read the coinbase script, so one vector per census "
        "row would assert the same boolean 192,401 times while varying a field "
        "the rule ignores. That sweep also measures the rule's over-coverage: "
        "227,834 of 227,836 pre-BIP-34 coinbases match the forbidden shape, "
        "192,401 of them collidable and 35,433 not, which is the margin the "
        "rule gains by not consulting the committed height. All integer values "
        "are decimal strings.";

    out["constants"] = {
        {"MIN_FORBIDDEN_VALUE_SATS", u64s(MIN_FORBIDDEN_VALUE)},
        {"FORBIDDEN_VERSION", std::to_string(FORBIDDEN_VERSION)},
        {"FORBIDDEN_LOCKTIME", u64s(FORBIDDEN_LOCKTIME)},
        {"COIN_SATS", u64s(COIN)},
        {"ACTIVATION_HEIGHT_ILLUSTRATION", u64s(HA)},
    };

    json arr = json::array();
    for (const auto &v : makeAllVectors()) {
        arr.push_back(vecJson(v));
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
    CLI::App app{"Coinbase shape rule self-test / vector generator"};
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
