// abla_tests.cpp – complete corrected version

#include "abla_ticks.h"
#include "block_ticks.h"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <map>
#include <sstream>
#include <string>
#include <vector>
#include <filesystem>
#include <nlohmann/json.hpp>

// ======================================================================
// SHA-256 (identical to original)
// ======================================================================
namespace {

struct SHA256 {
    uint32_t state[8];
    uint32_t count[2];
    uint8_t  buf[64];
    SHA256() { reset(); }

    void reset() {
        state[0] = 0x6a09e667; state[1] = 0xbb67ae85; state[2] = 0x3c6ef372; state[3] = 0xa54ff53a;
        state[4] = 0x510e527f; state[5] = 0x9b05688c; state[6] = 0x1f83d9ab; state[7] = 0x5be0cd19;
        count[0] = count[1] = 0;
        std::memset(buf, 0, sizeof(buf));
    }

    void update(const uint8_t *input, size_t length) {
        size_t idx = (count[0] >> 3) & 0x3f;
        if ((count[0] += (uint32_t)(length << 3)) < (length << 3))
            ++count[1];
        count[1] += (uint32_t)(length >> 29);
        size_t partLen = 64 - idx;
        size_t i = 0;
        if (length >= partLen) {
            std::memcpy(buf + idx, input, partLen);
            transform(buf);
            for (i = partLen; i + 63 < length; i += 64)
                transform(input + i);
            idx = 0;
        }
        std::memcpy(buf + idx, input + i, length - i);
    }

    void finalize(uint8_t digest[32]) {
        uint8_t bits[8];
        encodeBE32(bits,     count[1]);
        encodeBE32(bits + 4, count[0]);
        size_t idx = (count[0] >> 3) & 0x3f;
        uint8_t pad = 0x80;
        update(&pad, 1);
        while (((count[0] >> 3) & 0x3f) != 56)
            update(reinterpret_cast<const uint8_t*>("\0"), 1);
        update(bits, 8);
        for (int i = 0; i < 8; ++i)
            encodeBE32(digest + 4 * i, state[i]);
    }

private:
    static constexpr uint32_t K[64] = {
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
        0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
        0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
        0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
        0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
        0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
        0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
        0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
    };

    static inline uint32_t ROTR(uint32_t x, unsigned n) { return (x >> n) | (x << (32 - n)); }
    static inline uint32_t Ch(uint32_t x, uint32_t y, uint32_t z) { return (x & y) ^ (~x & z); }
    static inline uint32_t Maj(uint32_t x, uint32_t y, uint32_t z) { return (x & y) ^ (x & z) ^ (y & z); }
    static inline uint32_t SIG0(uint32_t x) { return ROTR(x,2) ^ ROTR(x,13) ^ ROTR(x,22); }
    static inline uint32_t SIG1(uint32_t x) { return ROTR(x,6) ^ ROTR(x,11) ^ ROTR(x,25); }
    static inline uint32_t sig0(uint32_t x) { return ROTR(x,7) ^ ROTR(x,18) ^ (x >> 3); }
    static inline uint32_t sig1(uint32_t x) { return ROTR(x,17) ^ ROTR(x,19) ^ (x >> 10); }

    static void encodeBE32(uint8_t *p, uint32_t v) {
        p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v;
    }
    static uint32_t decodeBE32(const uint8_t *p) {
        return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]);
    }

    void transform(const uint8_t block[64]) {
        uint32_t w[64];
        for (int i = 0; i < 16; ++i)
            w[i] = decodeBE32(block + i * 4);
        for (int i = 16; i < 64; ++i)
            w[i] = sig1(w[i-2]) + w[i-7] + sig0(w[i-15]) + w[i-16];
        uint32_t a = state[0], b = state[1], c = state[2], d = state[3];
        uint32_t e = state[4], f = state[5], g = state[6], h = state[7];
        for (int i = 0; i < 64; ++i) {
            uint32_t t1 = h + SIG1(e) + Ch(e,f,g) + K[i] + w[i];
            uint32_t t2 = SIG0(a) + Maj(a,b,c);
            h = g; g = f; f = e; e = d + t1;
            d = c; c = b; b = a; a = t1 + t2;
        }
        state[0] += a; state[1] += b; state[2] += c; state[3] += d;
        state[4] += e; state[5] += f; state[6] += g; state[7] += h;
    }
};

// ======================================================================
// PRNG (unchanged)
// ======================================================================

class PRNG {
    std::array<uint8_t, 32> state_;
public:
    explicit PRNG(const std::array<uint8_t, 32> &seed) : state_(seed) {}
    uint64_t next() {
        SHA256 sha;
        sha.update(state_.data(), 32);
        std::array<uint8_t, 32> digest;
        sha.finalize(digest.data());
        state_ = digest;
        uint64_t v = 0;
        for (int i = 0; i < 8; ++i)
            v |= static_cast<uint64_t>(digest[i]) << (8 * i);
        return v;
    }
};

std::array<uint8_t, 32> parseHexSeed(const std::string &s) {
    if (s.size() != 64) throw std::runtime_error("invalid seed length");
    std::array<uint8_t, 32> arr;
    for (size_t i = 0; i < 64; i += 2) {
        auto nibble = [](char c) -> uint8_t {
            if (c >= 'a' && c <= 'f') return c - 'a' + 10;
            if (c >= '0' && c <= '9') return c - '0';
            throw std::runtime_error("bad hex char");
        };
        arr[i/2] = (nibble(s[i]) << 4) | nibble(s[i+1]);
    }
    return arr;
}

} // unnamed namespace

// ======================================================================
// SimRow and SimRunner
// ======================================================================

namespace abla_test {

struct SimRow {
    uint64_t height;
    uint64_t blockSize;
    uint64_t limit;       // block size limit for the NEXT block (matches original CSV)
    uint64_t elastic;
    uint64_t control;
    uint64_t tau;         // block interval of this block
};

class SimRunner {
public:
    /// @param disable2GBCap  if true, the 2 GB block‑size cap is skipped (default)
    explicit SimRunner(abla_ticks::Config config,
                       BlockTicks schedule = BlockTicks{},
                       uint64_t scalingFactor = 1,
                       bool disable2GBCap = true)
        : config_(std::move(config)),
          schedule_(std::move(schedule)),
          scalingFactor_(scalingFactor),
          disable2GBCap_(disable2GBCap) {
        config_.scalingFactor = scalingFactor_;
    }

    std::vector<SimRow> run(const std::vector<uint64_t> &sizes,
                            uint64_t activationHeight) const {
        std::vector<SimRow> trace;
        size_t N = sizes.size();
        if (N == 0) return trace;
        trace.reserve(N);

        using State = abla_ticks::State;

        // --- initial state ---
        State initState(config_, 0);
        uint64_t initLimit = initState.GetBlockSizeLimit(config_, disable2GBCap_);
        uint64_t firstBlockSize = std::min(sizes[0], initLimit);
        State state(config_, firstBlockSize);

        for (uint64_t h = 0; h < N; ++h) {
            uint64_t tau_cur = schedule_.GetBlockIntervalTime(h);
            uint64_t tau_next = schedule_.GetNextBlockIntervalTime(h);

            // “preview” next state (dummy block size = 0) for limit display
            bool pastActivation = (h >= activationHeight);
            State previewNext;
            if (pastActivation && (h < N)) {
                previewNext = state.NextBlockState(config_, 0, tau_next);
            } else {
                previewNext = State(config_, 0);
            }

            trace.push_back({
                h,
                state.GetBlockSize(),
                previewNext.GetBlockSizeLimit(config_, disable2GBCap_),
                previewNext.GetElasticBufferSize(),
                previewNext.GetControlBlockSize(),
                tau_cur
            });

            // Advance state for the next height
            if (h + 1 < N) {
                uint64_t nextBlkSize = std::min(sizes[h + 1],
                    previewNext.GetBlockSizeLimit(config_, disable2GBCap_));
                if (h + 1 > activationHeight) {
                    state = state.NextBlockState(config_, nextBlkSize, tau_next);
                } else {
                    state = State(config_, nextBlkSize);
                }
            }
        }

        return trace;
    }

private:
    abla_ticks::Config config_;
    BlockTicks schedule_;
    uint64_t scalingFactor_;
    bool disable2GBCap_;
};

} // namespace abla_test

// ======================================================================
// Input generators (unchanged)
// ======================================================================

namespace abla_test {

using SizeVector = std::vector<uint64_t>;

SizeVector test1() {
    std::vector<uint64_t> v;
    std::ifstream in("../testing/hypothetical-hybrid-x64.csv");
    if (!in) throw std::runtime_error("cannot open test1 file");
    std::string line;
    while (std::getline(in, line)) {
        size_t comma1 = line.find(',');
        if (comma1 == std::string::npos) continue;
        size_t comma2 = line.find(',', comma1 + 1);
        if (comma2 == std::string::npos) continue;
        size_t comma3 = line.find(',', comma2 + 1);
        if (comma3 == std::string::npos) comma3 = line.size();
        std::string val = line.substr(comma2 + 1, comma3 - (comma2 + 1));
        v.push_back(std::stoull(val));
    }
    return v;
}

SizeVector test2_sub(const std::string &hexseed, size_t count, uint64_t mod) {
    auto seed = parseHexSeed(hexseed);
    PRNG prng(seed);
    SizeVector v;
    v.reserve(count);
    for (size_t i = 0; i < count; ++i)
        v.push_back(prng.next() % mod);
    return v;
}

SizeVector test2() {
    SizeVector res;
    auto a = test2_sub("ace8de233d12e0359af31b718a4465a8c475dd71cdd0cd2b0496786f0e550a7c", 420760, 32000000);
    auto b = test2_sub("ace8de233d12e0359af31b718a4465a8c475dd71cdd0cd2b0496786f0e550a7d", 420760, 128000000);
    auto c = test2_sub("ace8de233d12e0359af31b718a4465a8c475dd71cdd0cd2b0496786f0e550a7e", 420760, 512000000);
    auto d = test2_sub("ace8de233d12e0359af31b718a4465a8c475dd71cdd0cd2b0496786f0e550a7f", 420760, 2000000000);
    auto e = test2_sub("ace8de233d12e0359af31b718a4465a8c475dd71cdd0cd2b0496786f0e550a80", 420760, 8196000000);
    res.insert(res.end(), a.begin(), a.end());
    res.insert(res.end(), b.begin(), b.end());
    res.insert(res.end(), c.begin(), c.end());
    res.insert(res.end(), d.begin(), d.end());
    res.insert(res.end(), e.begin(), e.end());
    return res;
}

SizeVector test3() {
    auto seed = parseHexSeed("ace8de233d12e0359af31b718a4465a8c475dd71cdd0cd2b0496786f0e550a7c");
    PRNG prng(seed);
    SizeVector v(2103800);
    for (auto &x : v) x = prng.next();
    return v;
}

SizeVector test4() {
    return SizeVector(3155700, UINT64_MAX);
}

SizeVector test5() {
    return SizeVector(2103800, 8196000000ULL);
}

SizeVector test6() {
    SizeVector v(210380, UINT64_MAX);
    v.resize(210380 + 420760, 0);
    return v;
}

} // namespace abla_test

// ======================================================================
// CSV writer
// ======================================================================

namespace abla_test {

void writeCSV(std::ostream &os, const std::vector<SimRow> &trace) {
    for (const auto &r : trace) {
        os << r.height << ','
           << r.blockSize << ','
           << r.limit << ','
           << r.elastic << ','
           << r.control << '\n';
    }
}

} // namespace abla_test

// ======================================================================
// JSON helpers (with corrected slice offsets)
// ======================================================================

namespace abla_test {

using json = nlohmann::ordered_json;

// Slice for normal test vectors: the array starts from the row AFTER the initial state.
// `startHeight` is the height of the initial state row.
// `count` is the total number of rows in the original slice (including the initial row).
json makeSliceJSON(const std::vector<SimRow> &trace,
                   uint64_t startHeight, uint64_t count) {
    json arr = json::array();
    // The testVector should NOT include the initial state; it starts at the next row.
    uint64_t vecStart = startHeight + 1;
    uint64_t vecCount = count - 1;
    for (uint64_t i = 0; i < vecCount && (vecStart + i) < trace.size(); ++i) {
        const auto &r = trace[vecStart + i];
        arr.push_back({
            {"blocksize", std::to_string(r.blockSize)},
            {"ABLAStateForNextBlock", {
                {"n", r.height + 1},
                {"epsilon", std::to_string(r.control)},
                {"beta", std::to_string(r.elastic)}
            }},
            {"blocksizeLimitForNextBlock", std::to_string(r.limit)}
        });
    }
    return arr;
}

// Lookahead: single entry. `startHeight` is initial height, `count` is number of blocks ahead.
// The final state is the row at height `startHeight + count`.
json makeLookaheadJSON(const std::vector<SimRow> &trace,
                       uint64_t startHeight, uint64_t count) {
    uint64_t finalHeight = startHeight + count;
    if (finalHeight >= trace.size()) throw std::runtime_error("lookahead out of bounds");
    const auto &finalRow = trace[finalHeight];
    return json::array({{
        {"lookahead", std::to_string(count)},
        {"ABLAStateForLookaheadBlock", {
            {"n", finalRow.height + 1},
            {"epsilon", std::to_string(finalRow.control)},
            {"beta", std::to_string(finalRow.elastic)}
        }},
        {"blocksizeLimitForLookaheadBlock", std::to_string(finalRow.limit)}
    }});
}

json makeJSONConfig(const abla_ticks::Config &cfg,
                    const BlockTicks &schedule,
                    uint64_t scalingFactor,
                    uint64_t n0,
                    const std::string &options) {
    json j = {
        {"epsilon0", std::to_string(cfg.epsilon0)},
        {"beta0", std::to_string(cfg.beta0)},
        {"n0", n0},
        {"zeta", cfg.zeta_xB7},
        {"gammaReciprocal", cfg.gammaReciprocal},
        {"delta", cfg.delta},
        {"thetaReciprocal", cfg.thetaReciprocal},
        {"scalingFactor", scalingFactor},
        {"options", options}
    };
    if (!schedule.intervalChangeSchedule.empty()) {
        json sched = json::array();
        for (const auto &p : schedule.intervalChangeSchedule) {
            sched.push_back({{"height", p.first}, {"tau", p.second}});
        }
        j["schedule"] = sched;
    }
    return j;
}

} // namespace abla_test

// ======================================================================
// Main
// ======================================================================

int main() {
    using namespace abla_test;

    // SHA-256 self‑test
    {
        using ByteArray = std::array<uint8_t, 32>;
        SHA256 sha;
        ByteArray h_empty;
        sha.finalize(h_empty.data());
        const std::string hex_h_empty = "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855";
        auto to_hex = [](const ByteArray &a) {
            std::ostringstream oss;
            for (auto b : a) oss << std::hex << std::setw(2) << std::setfill('0') << (unsigned)b;
            return oss.str();
        };
        if (to_hex(h_empty) != hex_h_empty) {
            std::cerr << "SHA-256 self-test failed\n";
            return 1;
        }
    }

    std::filesystem::create_directories("csv");
    std::filesystem::create_directories("json");

    // --- Configurations ---
    auto makeConfig1 = []() {
        abla_ticks::Config c;
        c.scalingFactor = 1;
        c.epsilon0 = 16000000;
        c.beta0    = 16000000;
        c.gammaReciprocal = 37938;
        c.zeta_xB7 = 192;
        c.thetaReciprocal = 37938;
        c.delta    = 10;
        c.SetMax();
        return c;
    };
    auto makeConfig2 = []() {
        abla_ticks::Config c;
        c.scalingFactor = 1;
        c.epsilon0 = 16000000;
        c.beta0    = 16000000;
        c.gammaReciprocal = 9484;
        c.zeta_xB7 = 256;
        c.thetaReciprocal = 151744;
        c.delta    = 32;
        c.SetMax();
        return c;
    };

    struct RunDef {
        std::string label;
        abla_ticks::Config config;
        std::string options;
        bool disable2GBCap;   // true for config1/config2, false for config3/config4
    };

    std::vector<RunDef> runs = {
        {"config1", makeConfig1(), "-disable2GBLimit", true},
        {"config2", makeConfig2(), "-disable2GBLimit", true},
        {"config3", makeConfig1(), "", false},
        {"config4", makeConfig2(), "", false}
    };

    // --- Simulate all CSVs and store traces ---
    constexpr uint64_t ACTIVATION_HEIGHT = 100'000;
    struct TraceInfo {
        std::vector<SimRow> trace;
        abla_ticks::Config config;
        std::string options;
    };
    std::map<std::string, TraceInfo> csvTraces;  // "config1-test2-cpp" etc.

    for (const auto &run : runs) {
        SimRunner runner(run.config, BlockTicks{}, 1, run.disable2GBCap);

        auto run_and_store = [&](const std::string &testName,
                                 const std::function<SizeVector()> &gen) {
            auto sizes = gen();
            std::string key = run.label + "-" + testName + "-cpp";
            auto trace = runner.run(sizes, ACTIVATION_HEIGHT);
            std::ofstream csvFile("csv/" + key + ".csv");
            writeCSV(csvFile, trace);
            csvTraces[key] = {std::move(trace), run.config, run.options};
        };

        run_and_store("test1", test1);
        run_and_store("test2", test2);
        run_and_store("test3", test3);
        run_and_store("test4", test4);
        run_and_store("test5", test5);
        run_and_store("test6", test6);
    }

    // --- JSON test vectors ---
    struct SliceSpec {
        std::string basename;
        std::string description;
        uint64_t startHeight;   // height of the initial‑state row
        uint64_t count;         // total rows in the slice (including initial)
        bool isLookahead;
    };

    auto getSlicesFor = [](const std::string &label) -> std::vector<SliceSpec> {
        if (label == "config1" || label == "config3") {
            return {
                {"activation-random32", "Test activation at configured height; using a random sampling in the 0 to 32 MB range; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 99949, 100, false},
                {"random32",            "Test against a random sampling in the 0 to 32 MB range; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 419999, 100, false},
                {"random128",           "Test against a random sampling in the 0 to 128 MB range; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 839999, 100, false},
                {"random512",           "Test against a random sampling in the 0 to 512 MB range; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 1259999, 100, false},
                {"random2000",          "Test against a random sampling in the 0 to 2000 MB range; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 1489599, 100, false},
                {"random8196",          "Test against a random sampling in the 0 to 8196 MB range; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 2099999, 100, false},
                {"randomUINT64MAX",     "Test against a random sampling in the 0 to UINT64MAX MB range; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 2101549, 100, false},
                {"hard-max",            "Test with (elastic buffer size / control blocksize) ratio at maximum stretch and both parameters reaching hard maximum; using a sequence of blocks mined at maximum size; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 2065449, 100, false},
                {"activation-max",      "Test activation at configured height; using a sequence of 100% full blocks; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 99949, 100, false},
                {"lookahead-0",         "Test vector for the lookahead function; using a sequence of 100% full blocks; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 0, 100, true},
                {"lookahead-1",         "Test vector for the lookahead function; using a sequence of 100% full blocks; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 99949, 100, true},
                {"lookahead-2",         "Test vector for the lookahead function; using a sequence of 100% full blocks; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 233999, 500, true},
                {"lookahead-3",         "Test vector for the lookahead function; using a sequence of 100% full blocks; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 233999, 1, true},
                {"elastic-buffer-max",  "Test elastic buffer maxing out and decay taking over; using a sequence of blocks mined at flat size; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 625049, 100, false},
                {"blocksize-limit-max", "Test blocksize limit maxing out and then reducing due to elastic buffer decay taking over; using a sequence of blocks mined at flat size; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 745249, 100, false},
                {"elastic-buffer-floor","Test elastic buffer decaying down to floor value; using a sequence of blocks mined at flat size; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 1276499, 100, false},
                {"control-blocksize-floor-empty", "Test control blocksize reducing down to floor value; using a sequence of empty blocks; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 265449, 100, false},
                {"elastic-buffer-floor-empty",    "Test elastic buffer decaying down to floor value; using a sequence of empty blocks; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 310799, 100, false},
            };
        } else {
            // config2 / config4
            return {
                {"activation-random32", "Test activation at configured height; using a random sampling in the 0 to 32 MB range; Using alternative config at the extreme of sanity range of parameters.", 99949, 100, false},
                {"random32",            "Test against a random sampling in the 0 to 32 MB range; Using alternative config at the extreme of sanity range of parameters.", 419999, 100, false},
                {"random128",           "Test against a random sampling in the 0 to 128 MB range; Using alternative config at the extreme of sanity range of parameters.", 839999, 100, false},
                {"random512",           "Test against a random sampling in the 0 to 512 MB range; Using alternative config at the extreme of sanity range of parameters.", 900599, 100, false},
                {"random2000",          "Test against a random sampling in the 0 to 2000 MB range; Using alternative config at the extreme of sanity range of parameters.", 1679999, 100, false},
                {"random8196",          "Test against a random sampling in the 0 to 8196 MB range; Using alternative config at the extreme of sanity range of parameters.", 2099999, 100, false},
                {"randomUINT64MAX",     "Test against a random sampling in the 0 to UINT64MAX MB range; Using alternative config at the extreme of sanity range of parameters.", 327114, 100, false},
                {"hard-max",            "Test with (elastic buffer size / control blocksize) ratio at maximum stretch and both parameters reaching hard maximum; Using alternative config at the extreme of sanity range of parameters.", 324199, 100, false},
            };
        }
    };

    std::map<std::string, std::string> basenameToCsvTest = {
        {"activation-random32",     "test2"},
        {"random32",                "test2"},
        {"random128",               "test2"},
        {"random512",               "test2"},
        {"random2000",              "test2"},
        {"random8196",              "test2"},
        {"randomUINT64MAX",         "test3"},
        {"hard-max",                "test4"},
        {"activation-max",          "test4"},
        {"elastic-buffer-max",      "test5"},
        {"blocksize-limit-max",     "test5"},
        {"elastic-buffer-floor",    "test5"},
        {"control-blocksize-floor-empty", "test6"},
        {"elastic-buffer-floor-empty",    "test6"},
        {"lookahead-0",             "test4"},
        {"lookahead-1",             "test4"},
        {"lookahead-2",             "test4"},
        {"lookahead-3",             "test4"},
    };

    for (const auto &run : runs) {
        auto slices = getSlicesFor(run.label);
        for (const auto &slice : slices) {
            auto it = basenameToCsvTest.find(slice.basename);
            if (it == basenameToCsvTest.end()) continue;
            std::string csvKey = run.label + "-" + it->second + "-cpp";
            auto traceIt = csvTraces.find(csvKey);
            if (traceIt == csvTraces.end()) {
                std::cerr << "Missing trace for " << csvKey << "\n";
                continue;
            }
            const auto &info = traceIt->second;

            // Build JSON object
            json root;
            root["ABLAConfig"] = makeJSONConfig(info.config, BlockTicks{},
                                                 1, ACTIVATION_HEIGHT, info.options);
            root["testDescription"] = slice.description;

            // Initial state row
            if (slice.startHeight >= info.trace.size()) continue;
            const auto &initRow = info.trace[slice.startHeight];
            root["ABLAStateInitial"] = {
                {"n", initRow.height + 1},
                {"epsilon", std::to_string(initRow.control)},
                {"beta", std::to_string(initRow.elastic)}
            };
            root["blocksizeLimitInitial"] = std::to_string(initRow.limit);

            // Test vector (corrected offsets)
            if (slice.isLookahead) {
                root["testVector"] = makeLookaheadJSON(info.trace,
                                                       slice.startHeight, slice.count);
            } else {
                root["testVector"] = makeSliceJSON(info.trace,
                                                   slice.startHeight, slice.count);
            }

            std::string jsonFile = "json/" + run.label + "-" + it->second + "-"
                                 + slice.basename + ".json";
            std::ofstream of(jsonFile);
            of << root.dump(2) << "\n";
        }
    }

    return 0;
}
