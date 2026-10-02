// abla_equiv.cpp
//
// Time-scaling equivalence runner for the ABLA "ticks" variant.
//
// Takes a pinned base 600s JSON test vector and re-runs it under a target-time
// schedule specified in tick:tau. Produces a paired _eq.json with:
//   - testVector:      raw fine-grained blocks (internal scaled units)
//   - testVector_600:  fine blocks re-bundled into 600-tick chunks for direct
//                      comparison with the original vector
//   - deviation:       percent min/max/mean/meanAbs vs the base vector,
//                      plus chunk-to-chunk delta comparisons
//
// Unit conventions (normative for consumers of the _eq.json):
//   - ABLAConfig.epsilon0/beta0 are INTERNAL SCALED units
//     (base value * scalingFactor), matching Config::epsilon0/beta0 in
//     abla_ticks.h. A 600s legacy value of 16,000,000 with scalingFactor
//     1000 is written as 16000000000.
//   - ABLAStateInitial.epsilon/beta are likewise internal scaled units,
//     so ABLAStateInitial.epsilon == ABLAConfig.epsilon0 whenever the
//     vector starts from the floor state.
//   - testVector[*].ABLAStateForNextBlock.epsilon/beta are internal scaled
//     units (the raw fine-grained series).
//   - testVector_600[*].epsilon/beta are re-expressed in scalingFactor == 1
//     units (internal state divided by scalingFactor). This is the one
//     deliberate "lie": it exists solely so the re-bundled chunks can be
//     diffed 1:1 against the legacy 600s vectors, isolating the deviation
//     caused by (a) finer block granularity and (b) finer internal
//     precision. scalingFactor is the bridge between the two columns.
//   - blocksize and blocksizeLimit* are always plain bytes (output
//     quantities), in every series.
//
// Conventions (all 0-based, matching the old vector's "n"):
//   - cn:   0-based chunk number (== old "n")
//   - bn:   0-based fine block height of the block the state governs
//   - tick: HeightToTick(bn), the tick at which block bn completes
//   - tau:  interval of the block the state governs
//
// Usage:
//   abla_equiv --base-json json/config1-test2-activation-random32.json
//              --tau 300 [--scaling-factor 1000] [--out out.json]
//   abla_equiv --base-json ... --schedule "59970000:150,59970600:300" ...

// Note: Tick values are block *end* ticks, in seconds. ABLA activation height n0 is
// measured in chunks of 600 ticks: when a chunk is split into finer blocks,
// ABLA activates at the last block of chunk n0 — the first block whose end tick
// is at least n0 × 600 — and that block establishes the initial ABLA state.
// Earlier blocks, including earlier pieces of the same chunk, use the
// pre-activation default state.

#include <CLI/CLI.hpp>

#include "abla_ticks.h"
#include "block_ticks.h"

#include <nlohmann/json.hpp>

#include <cassert>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <limits>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using json = nlohmann::ordered_json;
using namespace abla_ticks;

namespace {

uint64_t parseU64(const std::string& s) { return std::stoull(s); }

struct Spec { uint64_t tick; uint64_t tau; };

std::vector<Spec> parseSpecs(const std::string& s) {
    std::vector<Spec> out;
    std::stringstream ss(s);
    std::string item;
    while (std::getline(ss, item, ',')) {
        if (item.empty()) continue;
        auto colon = item.find(':');
        if (colon == std::string::npos)
            throw std::runtime_error("bad schedule item (expected tick:tau): " + item);
        out.push_back({std::stoull(item.substr(0, colon)),
                       std::stoull(item.substr(colon + 1))});
    }
    return out;
}

// Build a BlockTicks schedule from tick:tau specs.
//   - tau in [MIN_BLOCK_INTERVAL_TIME, MAX_BLOCK_INTERVAL_TIME]
//   - tau must divide 600
//   - tick must be a multiple of 600
//   - ticks must be strictly ascending
// Each spec {T, tau} means "from tick T onwards, blocks get interval tau".
BlockTicks buildSchedule(const std::vector<Spec>& specs) {
    BlockTicks current;
    std::vector<IntervalChange> heights;
    uint64_t prevTick = 0;
    bool first = true;
    for (const auto& s : specs) {
        if (s.tau < MIN_BLOCK_INTERVAL_TIME || s.tau > MAX_BLOCK_INTERVAL_TIME)
            throw std::runtime_error("tau out of range: " + std::to_string(s.tau));
        if (BASE_BLOCK_INTERVAL_TIME % s.tau != 0)
            throw std::runtime_error("tau must divide 600: " + std::to_string(s.tau));
        if (s.tick % BASE_BLOCK_INTERVAL_TIME != 0)
            throw std::runtime_error("tick must be a multiple of 600: " +
                                     std::to_string(s.tick));
        if (!first && s.tick <= prevTick)
            throw std::runtime_error("schedule ticks must be strictly ascending");
        uint64_t h = current.TickToHeight(s.tick);
        if (!heights.empty() && h <= heights.back().height)
            throw std::runtime_error("schedule entries collapse to same height");
        heights.push_back({h, s.tau});
        current = BlockTicks(heights);
        prevTick = s.tick;
        first = false;
    }
    return current;
}

// Split x bytes across blocks with the given taus (sum of taus == 600).
// The pieces sum to x exactly. Note: __uint128_t is GCC/Clang only.
std::vector<uint64_t> expandProportional(uint64_t x,
                                         const std::vector<uint64_t>& taus) {
    std::vector<uint64_t> out(taus.size(), 0);
    uint64_t total = 0;
    for (size_t j = 0; j < taus.size(); ++j) {
        out[j] = static_cast<uint64_t>(
            (static_cast<__uint128_t>(x) * taus[j]) / BASE_BLOCK_INTERVAL_TIME);
        total += out[j];
    }
    // Leftover (from integer truncation) is strictly less than the number of
    // pieces because sum(taus) == 600; distribute one byte per piece.
    assert(x - total < taus.size());
    for (size_t j = 0; total < x; ++j, ++total) ++out[j];
    return out;
}

struct DevStat {
    double min = 0, max = 0, mean = 0, meanAbs = 0;
    uint64_t maxAtCn = 0;
    size_t count = 0;
};

DevStat computeDev(const std::vector<double>& devs,
                   const std::vector<uint64_t>& cns) {
    DevStat st;
    st.count = devs.size();
    if (devs.empty()) return st;
    double sum = 0, sumAbs = 0, maxAbs = -1;
    st.min = devs[0];
    st.max = devs[0];
    for (size_t i = 0; i < devs.size(); ++i) {
        double d = devs[i];
        sum += d;
        sumAbs += std::fabs(d);
        if (d < st.min) st.min = d;
        if (d > st.max) st.max = d;
        if (std::fabs(d) > maxAbs) { maxAbs = std::fabs(d); st.maxAtCn = cns[i]; }
    }
    st.mean = sum / static_cast<double>(devs.size());
    st.meanAbs = sumAbs / static_cast<double>(devs.size());
    return st;
}

json devJSON(const DevStat& st) {
    return json{{"min", st.min}, {"max", st.max}, {"mean", st.mean},
                {"meanAbs", st.meanAbs}, {"maxAtCn", st.maxAtCn},
                {"count", st.count}};
}

} // namespace

int main(int argc, char** argv) {
    CLI::App app{"ABLA time-scaling equivalence runner"};

    std::string baseJsonPath;
    std::string scheduleStr;
    std::string outPath;
    std::optional<uint64_t> tauOpt;
    uint64_t scalingFactor = 1;

    app.add_option("--base-json", baseJsonPath,
                   "Base 600s JSON test vector (pinned)")
        ->required();
    auto* tauArg = app.add_option("--tau", tauOpt,
        "Target block interval in ticks (must divide 600). "
        "Mode 1: constant schedule.");
    auto* schedArg = app.add_option("--schedule", scheduleStr,
        "tick:tau pairs, comma-separated (ticks must be multiples of 600). "
        "Mode 2: explicit schedule.");
    app.add_option("--scaling-factor", scalingFactor,
        "Internal scaling factor for epsilon/beta (default 1)")
        ->check(CLI::Range(uint64_t{1},
                           std::numeric_limits<uint64_t>::max() / BASE_BLOCK_INTERVAL_TIME));
    app.add_option("--out", outPath,
        "Output JSON path (default: <base-json>-eq.json)");

    tauArg->excludes(schedArg);

    CLI11_PARSE(app, argc, argv);

    try {
        std::vector<Spec> specs;
        if (tauOpt) {
            if (BASE_BLOCK_INTERVAL_TIME % *tauOpt != 0)
                throw std::runtime_error("--tau must divide 600");
            specs = {{0, *tauOpt}};   // mode 1: minimal schedule
        } else if (!scheduleStr.empty()) {
            specs = parseSpecs(scheduleStr);
        } else {
            throw std::runtime_error("provide --tau or --schedule");
        }
        BlockTicks schedule = buildSchedule(specs);

        std::ifstream in(baseJsonPath);
        if (!in) throw std::runtime_error("cannot open " + baseJsonPath);
        json base;
        in >> base;

        const json& bcfg = base["ABLAConfig"];
        uint64_t eps0 = parseU64(bcfg["epsilon0"].get<std::string>());
        uint64_t beta0 = parseU64(bcfg["beta0"].get<std::string>());
        uint64_t n0   = bcfg["n0"].get<uint64_t>();   // activation height (0-based)

        if (n0 > std::numeric_limits<uint64_t>::max() / BASE_BLOCK_INTERVAL_TIME)
            throw std::runtime_error("n0 * 600 overflows uint64");

        if (eps0 > std::numeric_limits<uint64_t>::max() / scalingFactor)
            throw std::runtime_error("epsilon0 * scalingFactor overflows uint64");
        if (beta0 > std::numeric_limits<uint64_t>::max() / scalingFactor)
            throw std::runtime_error("beta0 * scalingFactor overflows uint64");

        Config cfg;
        cfg.epsilon0 = eps0 * scalingFactor;
        cfg.beta0    = beta0 * scalingFactor;
        cfg.gammaReciprocal = bcfg["gammaReciprocal"].get<uint64_t>();
        cfg.zeta_xB7        = bcfg["zeta"].get<uint64_t>();
        cfg.thetaReciprocal = bcfg["thetaReciprocal"].get<uint64_t>();
        cfg.delta           = bcfg["delta"].get<uint64_t>();
        cfg.scalingFactor   = scalingFactor;

        // SetMax() divides by gammaReciprocal and assumes zeta_xB7 >= B7.
        // The base JSON is untrusted, so reject malformed rates here rather
        // than let SetMax() assert (debug) or underflow / divide by zero
        // (release) before IsValid() gets a chance to reject them.
        if (cfg.gammaReciprocal < MIN_GAMMA_RECIPROCAL ||
            cfg.gammaReciprocal > MAX_GAMMA_RECIPROCAL)
            throw std::runtime_error("config invalid: gammaReciprocal out of range");
        if (cfg.zeta_xB7 < MIN_ZETA_XB7 || cfg.zeta_xB7 > MAX_ZETA_XB7)
            throw std::runtime_error("config invalid: zeta out of range");
        if (cfg.thetaReciprocal < MIN_THETA_RECIPROCAL ||
            cfg.thetaReciprocal > MAX_THETA_RECIPROCAL)
            throw std::runtime_error("config invalid: thetaReciprocal out of range");
        if (cfg.delta > MAX_DELTA)
            throw std::runtime_error("config invalid: delta out of range");

        cfg.SetMax();
        const char* cerr = nullptr;
        if (!cfg.IsValid(&cerr))
            throw std::runtime_error(std::string("config invalid: ") + cerr);

        // Old vector's "n" is 0-based; cn uses the same numbering.
        uint64_t N0 = base["ABLAStateInitial"]["n"].get<uint64_t>();
        if (N0 == 0)
            throw std::runtime_error("initial n must be > 0");
        if (N0 > std::numeric_limits<uint64_t>::max() / BASE_BLOCK_INTERVAL_TIME)
            throw std::runtime_error("N0 * 600 overflows uint64");

        uint64_t initEps = parseU64(base["ABLAStateInitial"]["epsilon"].get<std::string>());
        uint64_t initBeta = parseU64(base["ABLAStateInitial"]["beta"].get<std::string>());
        if (initEps > std::numeric_limits<uint64_t>::max() / scalingFactor)
            throw std::runtime_error("initial epsilon * scalingFactor overflows uint64");
        if (initBeta > std::numeric_limits<uint64_t>::max() / scalingFactor)
            throw std::runtime_error("initial beta * scalingFactor overflows uint64");
        initEps *= scalingFactor;
        initBeta *= scalingFactor;

        const json& tv = base["testVector"];
        size_t T = tv.size();
        std::vector<uint64_t> x(T);
        for (size_t i = 0; i < T; ++i)
            x[i] = parseU64(tv[i]["blocksize"].get<std::string>());

        // ---- chunk pre-pass ----
        // chunk i (0-based) = base block N0+i, size x[i],
        // spanning ticks (600*(N0+i-1), 600*(N0+i)].
        std::vector<std::vector<uint64_t>> chunkTaus(T), chunkSizes(T);
        for (size_t i = 0; i < T; ++i) {
            uint64_t a = schedule.TickToHeight(600 * (N0 + i - 1)) + 1;
            uint64_t b = schedule.TickToHeight(600 * (N0 + i));
            for (uint64_t m = a; m <= b; ++m)
                chunkTaus[i].push_back(schedule.GetBlockIntervalTime(m));
            chunkSizes[i] = expandProportional(x[i], chunkTaus[i]);
        }

        // ---- initial state ----
        // Last fine block of chunk 0; its blockSize is the last piece.
        uint64_t bn0 = schedule.TickToHeight(600 * N0);
        uint64_t tau0 = schedule.GetBlockIntervalTime(bn0);
        uint64_t initLimit;
        {
            State tmp = State::FromTuple({0, initEps, initBeta, tau0});
            initLimit = tmp.GetBlockSizeLimit(cfg, true);
        }
        State state = State::FromTuple({chunkSizes[0].back(), initEps, initBeta, tau0});

        // State for fine block m is dynamic iff m > Mact.
        uint64_t Mact = schedule.TickToHeight(600 * n0);

        auto frozen = [&](uint64_t bs, uint64_t tau) {
            return State::FromTuple({bs, cfg.epsilon0, cfg.beta0, tau});
        };

        // ---- initial-state & activation handling ----
        // `state` is the state of fine block bn0 (the last fine block of the
        // window's first 600-tick chunk), read from the vector's
        // ABLAStateInitial. `initEps`/`initBeta` may already be evolved, so
        // windows starting after activation (N0 > n0) need no special casing.
        //
        // Whether a fine block is governed by the dynamic ABLA state or the
        // frozen pre-activation state is decided per-block by
        // `active = m >= Mact` in the loop, where
        // Mact = TickToHeight(600 * n0) is the fine block whose end tick first
        // reaches n0 * 600. This is uniform for N0 < n0, N0 == n0, and N0 > n0.
        //
        // `jStart = k - 1` for chunk 0 only skips fine blocks that complete
        // before the window's first fine block (the block `state` already
        // represents); it is an initial-state simplification, not an
        // activation special case. On mainnet the N0 == n0 edge cannot occur
        // (ABLA activates before faster blocks); when it is exercised here,
        // the frozen last fine block of chunk n0 feeds the first dynamic step
        // at its own partial rate, which slightly increases chunk-0 deviation
        // when re-bundling — accepted.

        struct RawEntry {
            uint64_t blocksize, cn, bn, tick, tau, epsilon, beta, limit;
        };
        struct ChunkEntry {
            uint64_t cn, blocksize, epsilon, beta, limit;
        };

        std::vector<RawEntry> raw;
        std::vector<ChunkEntry> chunks;
        chunks.reserve(T);

        uint64_t m = bn0;   // current block whose state we hold
        for (size_t i = 0; i < T; ++i) {
            const size_t k = chunkTaus[i].size();
            // Chunk 0: only its last fine block remains (the initial state);
            // earlier fine blocks are before the test window.
            size_t jStart = (i == 0) ? k - 1 : 0;
            for (size_t j = jStart; j < k; ++j) {
                uint64_t tau_next = schedule.GetNextBlockIntervalTime(m);
                bool active = (m >= Mact);   // state for block m+1 dynamic?

                State preview = active ? state.NextBlockState(cfg, 0, tau_next)
                                       : frozen(0, tau_next);

                RawEntry re;
                re.blocksize = state.GetBlockSize();   // size of block m
                re.bn        = m + 1;
                re.tick      = schedule.HeightToTick(m + 1);
                re.cn        = (re.tick + 599) / 600;  // chunk of block m+1
                re.tau       = tau_next;
                re.epsilon   = preview.GetControlBlockSize();
                re.beta      = preview.GetElasticBufferSize();
                re.limit     = preview.GetBlockSizeLimit(cfg, true);
                raw.push_back(re);

                if (j == k - 1) {
                    // Chunk i complete; state after chunk i = preview.
                    ChunkEntry ce;
                    ce.cn        = re.cn;              // == N0 + i + 1
                    ce.blocksize = x[i];               // full chunk, == old blocksize
                    ce.epsilon   = preview.GetControlBlockSize() / scalingFactor;
                    ce.beta      = preview.GetElasticBufferSize() / scalingFactor;
                    ce.limit     = ce.epsilon + ce.beta;
                    chunks.push_back(ce);
                }

                if (i + 1 < T || j + 1 < k) {
                    uint64_t rawNext = (j + 1 < k) ? chunkSizes[i][j + 1]
                                                   : chunkSizes[i + 1][0];
                    uint64_t nextSize = std::min(rawNext,
                                                 preview.GetBlockSizeLimit(cfg, true));
                    state = active ? state.NextBlockState(cfg, nextSize, tau_next)
                                   : frozen(nextSize, tau_next);
                }
                ++m;
            }
        }

        // ---- state-value deviations ----
        struct Series { std::vector<double> dev; std::vector<uint64_t> cn; };
        Series sCtrl, sElas, sLimit, sSize;
        for (size_t i = 0; i < T; ++i) {
            uint64_t beps = parseU64(tv[i]["ABLAStateForNextBlock"]["epsilon"].get<std::string>());
            uint64_t bbeta = parseU64(tv[i]["ABLAStateForNextBlock"]["beta"].get<std::string>());
            uint64_t blim = parseU64(tv[i]["blocksizeLimitForNextBlock"].get<std::string>());
            uint64_t cn = chunks[i].cn;
            if (beps)  { sCtrl.dev.push_back(100.0*(double(chunks[i].epsilon)-double(beps))/double(beps)); sCtrl.cn.push_back(cn); }
            if (bbeta) { sElas.dev.push_back(100.0*(double(chunks[i].beta)-double(bbeta))/double(bbeta)); sElas.cn.push_back(cn); }
            if (blim)  { sLimit.dev.push_back(100.0*(double(chunks[i].limit)-double(blim))/double(blim)); sLimit.cn.push_back(cn); }
            if (x[i])  { sSize.dev.push_back(100.0*(double(chunks[i].blocksize)-double(x[i]))/double(x[i])); sSize.cn.push_back(cn); }
        }

        DevStat sc = computeDev(sCtrl.dev, sCtrl.cn);
        DevStat se = computeDev(sElas.dev, sElas.cn);
        DevStat sl = computeDev(sLimit.dev, sLimit.cn);
        DevStat ss = computeDev(sSize.dev, sSize.cn);

        // ---- delta deviations (chunk-to-chunk) ----
        struct DeltaSeries { Series bytes, pct; };

        auto deltaOf = [](uint64_t a, uint64_t b) -> __int128_t {
            // __int128_t: GCC/Clang only.
            return static_cast<__int128_t>(b) - static_cast<__int128_t>(a);
        };

        DeltaSeries dCtrl, dElas, dLimit, dSize;
        for (size_t i = 1; i < T; ++i) {
            uint64_t beps0 = parseU64(tv[i - 1]["ABLAStateForNextBlock"]["epsilon"].get<std::string>());
            uint64_t beps1 = parseU64(tv[i]["ABLAStateForNextBlock"]["epsilon"].get<std::string>());
            uint64_t bbeta0 = parseU64(tv[i - 1]["ABLAStateForNextBlock"]["beta"].get<std::string>());
            uint64_t bbeta1 = parseU64(tv[i]["ABLAStateForNextBlock"]["beta"].get<std::string>());
            uint64_t blim0 = parseU64(tv[i - 1]["blocksizeLimitForNextBlock"].get<std::string>());
            uint64_t blim1 = parseU64(tv[i]["blocksizeLimitForNextBlock"].get<std::string>());

            uint64_t cn = chunks[i].cn;

            auto push = [&](DeltaSeries& ds, uint64_t eqPrev, uint64_t eqCur,
                            uint64_t basePrev, uint64_t baseCur, uint64_t denom) {
                double diff = static_cast<double>(
                    deltaOf(eqPrev, eqCur) - deltaOf(basePrev, baseCur));
                ds.bytes.dev.push_back(diff);
                ds.bytes.cn.push_back(cn);
                if (denom) {
                    ds.pct.dev.push_back(100.0 * diff / static_cast<double>(denom));
                    ds.pct.cn.push_back(cn);
                }
            };

            push(dCtrl, chunks[i - 1].epsilon, chunks[i].epsilon, beps0, beps1, beps1);
            push(dElas, chunks[i - 1].beta, chunks[i].beta, bbeta0, bbeta1, bbeta1);
            push(dLimit, chunks[i - 1].limit, chunks[i].limit, blim0, blim1, blim1);
            push(dSize, chunks[i - 1].blocksize, chunks[i].blocksize, x[i - 1], x[i], x[i]);
        }

        DevStat dcB = computeDev(dCtrl.bytes.dev, dCtrl.bytes.cn);
        DevStat dcP = computeDev(dCtrl.pct.dev, dCtrl.pct.cn);
        DevStat deB = computeDev(dElas.bytes.dev, dElas.bytes.cn);
        DevStat deP = computeDev(dElas.pct.dev, dElas.pct.cn);
        DevStat dlB = computeDev(dLimit.bytes.dev, dLimit.bytes.cn);
        DevStat dlP = computeDev(dLimit.pct.dev, dLimit.pct.cn);
        DevStat dsB = computeDev(dSize.bytes.dev, dSize.bytes.cn);
        DevStat dsP = computeDev(dSize.pct.dev, dSize.pct.cn);

        // ---- output ----
        // epsilon0/beta0 are emitted in INTERNAL SCALED units (matching
        // Config::epsilon0/beta0 and ABLAStateInitial), not in the base
        // vector's raw values. scalingFactor is the bridge back to the
        // legacy 600s units used in testVector_600.
        json cfgJson = {
            {"epsilon0", std::to_string(eps0 * scalingFactor)},
            {"beta0", std::to_string(beta0 * scalingFactor)},
            {"n0", n0},
            {"zeta", cfg.zeta_xB7},
            {"gammaReciprocal", cfg.gammaReciprocal},
            {"delta", cfg.delta},
            {"thetaReciprocal", cfg.thetaReciprocal},
            {"scalingFactor", scalingFactor},
            {"options", bcfg.value("options", "")}
        };
        json schedJson = json::array();
        for (const auto& p : schedule.GetSchedule())
            schedJson.push_back({{"tick", schedule.HeightToTick(p.height)},
                                 {"tau", p.tau}});
        cfgJson["schedule"] = schedJson;

        json out;
        out["ABLAConfig"] = cfgJson;
        out["testDescription"] = base.value("testDescription", "");
        // Initial state in internal scaled units, so
        // ABLAStateInitial.epsilon == ABLAConfig.epsilon0 for floor-state
        // vectors. blocksizeLimitInitial is plain bytes.
        out["ABLAStateInitial"] = {
            {"cn", N0},
            {"bn", bn0},
            {"tick", schedule.HeightToTick(bn0)},
            {"epsilon", std::to_string(initEps)},
            {"beta", std::to_string(initBeta)},
            {"tau", tau0}
        };
        out["blocksizeLimitInitial"] = std::to_string(initLimit);

        json rawArr = json::array();
        for (const auto& re : raw) {
            rawArr.push_back({
                {"blocksize", std::to_string(re.blocksize)},
                {"ABLAStateForNextBlock", {
                    {"cn", re.cn}, {"bn", re.bn}, {"tick", re.tick},
                    {"epsilon", std::to_string(re.epsilon)},
                    {"beta", std::to_string(re.beta)},
                    {"tau", re.tau}
                }},
                {"blocksizeLimitForNextBlock", std::to_string(re.limit)}
            });
        }
        out["testVector"] = rawArr;

        // testVector_600 is the only deliberately s=1 "lie": epsilon/beta
        // are re-expressed in scalingFactor == 1 units (internal state divided
        // by scalingFactor) so the re-bundled chunks diff 1:1 against the
        // legacy 600s vectors. blocksize and blocksizeLimit stay plain bytes.
        json chunkArr = json::array();
        for (const auto& ce : chunks) {
            chunkArr.push_back({
                {"blocksize", std::to_string(ce.blocksize)},
                {"ABLAStateForNextBlock", {
                    {"cn", ce.cn},
                    {"epsilon", std::to_string(ce.epsilon)},
                    {"beta", std::to_string(ce.beta)}
                }},
                {"blocksizeLimitForNextBlock", std::to_string(ce.limit)}
            });
        }
        out["testVector_600"] = chunkArr;

        out["deviation"] = {
            {"control", devJSON(sc)},
            {"elastic", devJSON(se)},
            {"limit", devJSON(sl)},
            {"size", devJSON(ss)},
            {"delta", {
                {"control", {{"bytes", devJSON(dcB)}, {"pct", devJSON(dcP)}}},
                {"elastic", {{"bytes", devJSON(deB)}, {"pct", devJSON(deP)}}},
                {"limit",   {{"bytes", devJSON(dlB)}, {"pct", devJSON(dlP)}}},
                {"size",    {{"bytes", devJSON(dsB)}, {"pct", devJSON(dsP)}}}
            }}
        };

        if (outPath.empty()) {
            outPath = baseJsonPath;
            auto dot = outPath.rfind(".json");
            if (dot != std::string::npos) outPath = outPath.substr(0, dot);
            outPath += "-eq.json";
        }
        std::ofstream of(outPath);
        if (!of) throw std::runtime_error("cannot write " + outPath);
        of << out.dump(2) << "\n";

        // ---- report ----
        std::cout << "=== abla_equiv ===\n";
        std::cout << "base: " << baseJsonPath << "\n";
        std::cout << "schedule: " << schedJson.dump() << "\n";
        std::cout << "scalingFactor: " << scalingFactor << "\n";
        std::cout << "chunks: " << chunks.size()
                  << " (raw fine blocks: " << raw.size() << ")\n";
        std::cout << "deviation (% vs 600s base):\n";
        auto printMetric = [&](const char* name, const DevStat& st) {
            std::cout << "  " << name << ": min=" << st.min << " max=" << st.max
                      << " mean=" << st.mean << " meanAbs=" << st.meanAbs
                      << " maxAtCn=" << st.maxAtCn << "\n";
        };
        printMetric("control", sc);
        printMetric("elastic", se);
        printMetric("limit  ", sl);
        printMetric("size   ", ss);
        std::cout << "delta deviation (bytes vs 600s base):\n";
        printMetric("control", dcB);
        printMetric("elastic", deB);
        printMetric("limit  ", dlB);
        printMetric("size   ", dsB);
        std::cout << "delta deviation (% of base state):\n";
        printMetric("control", dcP);
        printMetric("elastic", deP);
        printMetric("limit  ", dlP);
        printMetric("size   ", dsP);
        std::cout << "wrote: " << outPath << "\n";
    } catch (const std::exception& e) {
        std::cerr << "error: " << e.what() << "\n";
        return 1;
    }
    return 0;
}
