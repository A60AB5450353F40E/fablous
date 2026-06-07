// abla_tests.cpp -- replaces generate.sh, prng.c, bc, awk, jq
// Build: see CMakeLists.txt addition at bottom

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

// ---- Tiny SHA-256 (public domain, adapted from various sources) ----
namespace {
// This is a self-contained SHA-256. It matches the OpenSSL output
// used by the old prng.c byte-for-byte.
struct SHA256 {
    uint32_t state[8];
    uint32_t count[2];      // 64-bit bit count, low word first
    uint8_t  buf[64];
    SHA256() { reset(); }

    void reset() {
        state[0] = 0x6a09e667; state[1] = 0xbb67ae85; state[2] = 0x3c6ef372; state[3] = 0xa54ff53a;
        state[4] = 0x510e527f; state[5] = 0x9b05688c; state[6] = 0x1f83d9ab; state[7] = 0x5be0cd19;
        count[0] = count[1] = 0;
        std::memset(buf, 0, sizeof(buf));
    }

    void update(const uint8_t *input, size_t length) {
        size_t idx = (count[0] >> 3) & 0x3f;   // byte index in buf
        if ((count[0] += (uint32_t)(length << 3)) < (length << 3))
            ++count[1];                        // carry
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

// PRNG matching the old prng.c output on little-endian systems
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
        // little-endian interpretation (first byte is LSB)
        uint64_t v = 0;
        for (int i = 0; i < 8; ++i)
            v |= static_cast<uint64_t>(digest[i]) << (8 * i);
        return v;
    }
};

// ---- Helper: parse hex seed ----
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

// ---- Test input generators (return std::vector<uint64_t>) ----

// test1: read from hypothetical-hybrid-x64.csv
std::vector<uint64_t> test1() {
    std::vector<uint64_t> v;
    std::ifstream in("../testing/hypothetical-hybrid-x64.csv");
    if (!in) throw std::runtime_error("cannot open test1 file");
    std::string line;
    while (std::getline(in, line)) {
        // column 3 (0-indexed)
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

// test2: PRNG with modulo
std::vector<uint64_t> test2_sub(const std::string &hexseed, size_t count, uint64_t mod) {
    auto seed = parseHexSeed(hexseed);
    PRNG prng(seed);
    std::vector<uint64_t> v;
    v.reserve(count);
    for (size_t i = 0; i < count; ++i)
        v.push_back(prng.next() % mod);
    return v;
}
std::vector<uint64_t> test2() {
    // 5 sub-tests with different mod values, total length = 5*420760 = 2103800
    std::vector<uint64_t> res;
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

// test3: plain PRNG (full range), count=2103800
std::vector<uint64_t> test3() {
    auto seed = parseHexSeed("ace8de233d12e0359af31b718a4465a8c475dd71cdd0cd2b0496786f0e550a7c");
    PRNG prng(seed);
    std::vector<uint64_t> v(2103800);
    for (auto &x : v) x = prng.next();
    return v;
}

// test4: UINT64_MAX repeated
std::vector<uint64_t> test4() {
    return std::vector<uint64_t>(3155700, UINT64_MAX);
}

// test5: 8196000000 repeated
std::vector<uint64_t> test5() {
    return std::vector<uint64_t>(2103800, 8196000000ULL);
}

// test6: UINT64_MAX then 0
std::vector<uint64_t> test6() {
    std::vector<uint64_t> v(210380, UINT64_MAX);
    v.resize(210380 + 420760, 0);
    return v;
}
// ---- CSV writer ----
void writeCSV(std::ostream &os,
              const abla_ticks::Config &config,
              uint64_t n0,
              const std::vector<uint64_t> &sizes,
              bool no2GBCap)
{
    using abla_ticks::State;

    State state(config, 0);
    state = State(config, std::min(sizes[0], state.GetBlockSizeLimit(config, no2GBCap)));

    for (size_t i = 1; i < sizes.size(); ++i) {
        State nextState = (i > n0) ? state.NextBlockState(config, 0, BASE_BLOCK_INTERVAL_TIME)
                                   : State(config, 0);

        os << i-1
           << ',' << state.GetBlockSize()
           << ',' << nextState.GetBlockSizeLimit(config, no2GBCap)
           << ',' << nextState.GetElasticBufferSize()
           << ',' << nextState.GetControlBlockSize()
           << '\n';

        uint64_t nextLimit = nextState.GetBlockSizeLimit(config, no2GBCap);
        uint64_t blk = std::min(sizes[i], nextLimit);

        state = (i > n0) ? state.NextBlockState(config, blk, BASE_BLOCK_INTERVAL_TIME)
                         : State(config, blk);
    }

    // --- last row (block height = sizes.size()-1) ---
    const size_t last = sizes.size() - 1;
    State lastNext = (last > n0) ? state.NextBlockState(config, 0, BASE_BLOCK_INTERVAL_TIME)
                                 : State(config, 0);
    os << last
       << ',' << state.GetBlockSize()
       << ',' << lastNext.GetBlockSizeLimit(config, no2GBCap)
       << ',' << lastNext.GetElasticBufferSize()
       << ',' << lastNext.GetControlBlockSize()
       << '\n';
}

// ---- CSV row structure ----
struct Row {
    uint64_t height;
    uint64_t blockSize;
    uint64_t limit;
    uint64_t elastic;
    uint64_t control;
};

Row parseCSVLine(const std::string &line) {
    std::istringstream ss(line);
    std::string tok;
    std::vector<std::string> cols;
    while (std::getline(ss, tok, ','))
        cols.push_back(tok);
    if (cols.size() < 5)
        throw std::runtime_error("malformed CSV line");
    return {
        std::stoull(cols[0]),
        std::stoull(cols[1]),
        std::stoull(cols[2]),
        std::stoull(cols[3]),
        std::stoull(cols[4])
    };
}

// Read a single line by its 1‑based line number
std::optional<Row> readRowAt(const std::string &filename, size_t lineno) {
    std::ifstream in(filename);
    std::string line;
    size_t cur = 0;
    while (std::getline(in, line)) {
        if (++cur == lineno)
            return parseCSVLine(line);
    }
    return std::nullopt;
}

// Read rows [start, end) (lineno‑based), exclusive of `end`
std::vector<Row> readRowsRange(const std::string &filename,
                                size_t start, size_t end) {
    std::ifstream in(filename);
    std::string line;
    std::vector<Row> rows;
    size_t cur = 0;
    while (std::getline(in, line)) {
        ++cur;
        if (cur <= start) continue;
        if (cur >= end) break;
        rows.push_back(parseCSVLine(line));
    }
    return rows;
}


using json = nlohmann::ordered_json;
// Normal test‑vector slice
json makeSliceJSON(const std::string &csvFile, size_t rowInit, size_t rowEnd) {
    auto rows = readRowsRange(csvFile, rowInit, rowEnd);
    std::vector<json> entries;
    for (auto &r : rows) {
        entries.push_back({
            {"blocksize", std::to_string(r.blockSize)},
            {"ABLAStateForNextBlock", {
                {"n", r.height + 1},
                {"epsilon", std::to_string(r.control)},
                {"beta", std::to_string(r.elastic)}
            }},
            {"blocksizeLimitForNextBlock", std::to_string(r.limit)}
        });
    }
    return entries;
}

// Lookahead vector (single element)
json makeLookaheadJSON(const std::string &csvFile,
                        size_t rowInit, size_t rowEnd) {
    auto rowInitRow = readRowAt(csvFile, rowInit);
    auto rowEndRow   = readRowAt(csvFile, rowEnd);
    if (!rowInitRow || !rowEndRow)
        throw std::runtime_error("cannot find lookahead rows");
    size_t lookahead = rowEnd - rowInit;
    return json::array({
        {
            {"lookahead", std::to_string(lookahead)},
            {"ABLAStateForLookaheadBlock", {
                {"n", rowEndRow->height + 1},
                {"epsilon", std::to_string(rowEndRow->control)},
                {"beta", std::to_string(rowEndRow->elastic)}
            }},
            {"blocksizeLimitForLookaheadBlock", std::to_string(rowEndRow->limit)}
        }
    });
}

json makeJSONConfig(const abla_ticks::Config &cfg, uint64_t n0,
                    const std::string &options) {
    return {
        {"epsilon0", std::to_string(cfg.epsilon0)},
        {"beta0", std::to_string(cfg.beta0)},
        {"n0", n0},
        {"zeta", cfg.zeta_xB7},
        {"gammaReciprocal", cfg.gammaReciprocal},
        {"delta", cfg.delta},
        {"thetaReciprocal", cfg.thetaReciprocal},
        {"options", options}
    };
}

struct TestConfig {
    abla_ticks::Config config;
    uint64_t n0;           // activation height
    bool no2GBCap;
    std::string options;   // "-disable2GBLimit" etc.
};

// For JSON we'll craft the object manually
json makeJSONVectorSlice(const std::string &csvFile, size_t rowInit, size_t rowEnd, size_t lookahead = 0) {
    std::ifstream in(csvFile);
    std::string line;
    std::vector<json> entries;
    size_t lineno = 0;
    while (std::getline(in, line)) {
        ++lineno;
        if (lineno < rowInit || lineno > rowEnd) continue;
        // parse line: height,blocksize,limit,elastic,control
        std::istringstream ss(line);
        std::string token;
        std::vector<std::string> cols;
        while (std::getline(ss, token, ','))
            cols.push_back(token);
        if (cols.size() < 5) continue;
        if (lookahead > 0) {
            // this is a lookahead entry; the CSV line was prepared differently
            // Not implemented here yet – we'll handle lookahead separately.
        } else {
            entries.push_back({
                {"blocksize", cols[1]},
                {"ABLAStateForNextBlock", {
                    {"n", std::to_string(std::stoull(cols[0]) + 1)},
                    {"epsilon", cols[4]},
                    {"beta", cols[3]}
                }},
                {"blocksizeLimitForNextBlock", cols[2]}
            });
        }
    }
    return entries;
}

// Lookahead: we'll process directly from algorithm, not from CSV.
json makeLookaheadVector(const abla_ticks::State &initialState,
                         const abla_ticks::Config &config,
                         size_t lookaheadCount, bool no2GBCap) {
    uint64_t nextLimit = initialState.CalcLookaheadBlockSizeLimit(config, lookaheadCount, no2GBCap);
    // Actually, CalcLookaheadBlockSizeLimit returns the limit for the block at height + count,
    // but we also need the state. We can simulate by advancing with max blocks.
    abla_ticks::State cur = initialState;
    for (size_t i = 0; i < lookaheadCount; ++i) {
        uint64_t blk = cur.GetBlockSizeLimit(config, no2GBCap);
        cur = cur.NextBlockState(config, blk, BASE_BLOCK_INTERVAL_TIME);
    }
    return {
        {"lookahead", std::to_string(lookaheadCount)},
        {"ABLAStateForLookaheadBlock", {
            {"n", std::to_string(cur.GetBlockSize() ? 0 : 0)}, // height? we don't store height in State
            // State doesn't keep height. We need to track it externally.
            // We'll just omit n or use externally provided height.
            {"epsilon", std::to_string(cur.GetControlBlockSize())},
            {"beta", std::to_string(cur.GetElasticBufferSize())}
        }},
        {"blocksizeLimitForLookaheadBlock", std::to_string(nextLimit)}
    };
}

} // unnamed namespace

// ---- Main test orchestrator ----
int main() {
    using namespace abla_ticks;

    // ---- Quick SHA-256 sanity check ----
    {
        using ByteArray = std::array<uint8_t, 32>;

        // h("")
        SHA256 sha;
        ByteArray h_empty;
        sha.finalize(h_empty.data());
        const std::string hex_h_empty = "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855";
        auto to_hex = [](const ByteArray &a) {
            std::ostringstream oss;
            for (auto b : a) oss << std::hex << std::setw(2) << std::setfill('0') << (unsigned)b;
            return oss.str();
        };
        assert(to_hex(h_empty) == hex_h_empty);

        // h(h(""))
        SHA256 sha2;
        sha2.update(h_empty.data(), 32);
        ByteArray h_h_empty;
        sha2.finalize(h_h_empty.data());
        const std::string hex_h_h_empty = "5df6e0e2761359d30a8275058e299fcc0381534545f55cf43e41983f5d4c9456";
        assert(to_hex(h_h_empty) == hex_h_h_empty);
        std::cout << "SHA-256 self-test passed\n";
    }

    std::filesystem::create_directories("csv");
    std::filesystem::create_directories("json");

    // --- Define configs (n0 = 100000 for all) ---
    auto makeConfig1 = []() {
        Config c;
        c.scalingFactor = 1;
        c.epsilon0 = 16000000 * c.scalingFactor;
        c.beta0    = 16000000 * c.scalingFactor;
        c.gammaReciprocal = 37938;
        c.zeta_xB7 = 192;
        c.thetaReciprocal = 37938;
        c.delta    = 10;
        c.SetMax();
        return c;
    };
    auto makeConfig2 = []() {
        Config c;
        c.scalingFactor = 1;
        c.epsilon0 = 16000000 * c.scalingFactor;
        c.beta0    = 16000000 * c.scalingFactor;
        c.gammaReciprocal = 9484;
        c.zeta_xB7 = 256;
        c.thetaReciprocal = 151744;
        c.delta    = 32;
        c.SetMax();
        return c;
    };

    struct Run {
        std::string label;
        Config config;
        bool no2GBCap;
        std::string options; // for JSON
    };
    std::vector<Run> runs = {
        {"config1", makeConfig1(), true, "-disable2GBLimit"},
        {"config2", makeConfig2(), true, "-disable2GBLimit"},
        {"config3", makeConfig1(), false, ""},
        {"config4", makeConfig2(), false, ""}
    };

    // For each run, execute tests
    for (const auto &run : runs) {
        std::cout << "Processing " << run.label << "...\n";
        // test1
        auto sizes1 = test1();
        {
            std::ofstream csvFile("csv/" + run.label + "-test1-cpp.csv");
            writeCSV(csvFile, run.config, 100'000, sizes1, run.no2GBCap);
        }
        // test2
        auto sizes2 = test2();
        {
            std::ofstream csvFile("csv/" + run.label + "-test2-cpp.csv");
            writeCSV(csvFile, run.config, 100'000, sizes2, run.no2GBCap);
        }
        // test3
        auto sizes3 = test3();
        {
            std::ofstream csvFile("csv/" + run.label + "-test3-cpp.csv");
            writeCSV(csvFile, run.config, 100'000, sizes3, run.no2GBCap);
        }
        // test4
        auto sizes4 = test4();
        {
            std::ofstream csvFile("csv/" + run.label + "-test4-cpp.csv");
            writeCSV(csvFile, run.config, 100'000, sizes4, run.no2GBCap);
        }
        // test5
        auto sizes5 = test5();
        {
            std::ofstream csvFile("csv/" + run.label + "-test5-cpp.csv");
            writeCSV(csvFile, run.config, 100'000, sizes5, run.no2GBCap);
        }
        // test6
        auto sizes6 = test6();
        {
            std::ofstream csvFile("csv/" + run.label + "-test6-cpp.csv");
            writeCSV(csvFile, run.config, 100'000, sizes6, run.no2GBCap);
        }

        // JSON test vectors – we need to extract slices from the CSV we just wrote.
        // But rather than reading back CSV, we can re-simulate only the required slice.
        // This is more efficient and avoids a complex CSV parser.
        // We'll define a helper that runs the algorithm on a vector, but only emits rows.
    }

    // ---- JSON test vectors for each Run ----
    // (file naming scheme: json/<label>-<basename>.json)

    struct JSONSpec {
        std::string basename;
        std::string description;
        size_t rowInit;   // 1‑based CSV line number for initial state
        size_t rowEnd;    // exclusive upper bound for the slice
        bool isLookahead = false;
    };

    // This map defines which test generates the CSV for a given basename
    std::map<std::string, std::string> csvForJSON = {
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
        std::cout << "  Writing JSON vectors for " << run.label << "...\n";

        // JSON specs per config – adapt the row ranges for config2/3/4 as needed
        std::vector<JSONSpec> specs;

        if (run.label == "config1" || run.label == "config3") {
            specs = {
                {"activation-random32", "Test activation at configured height; using a random sampling in the 0 to 32 MB range; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 99950, 100050},
                {"random32",            "Test against a random sampling in the 0 to 32 MB range; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 420000, 420100},
                {"random128",           "Test against a random sampling in the 0 to 128 MB range; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 840000, 840100},
                {"random512",           "Test against a random sampling in the 0 to 512 MB range; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 1260000, 1260100},
                {"random2000",          "Test against a random sampling in the 0 to 2000 MB range; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 1489600, 1489700},
                {"random8196",          "Test against a random sampling in the 0 to 8196 MB range; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 2100000, 2100100},
                {"randomUINT64MAX",     "Test against a random sampling in the 0 to UINT64MAX MB range; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 2101550, 2101650},
                {"hard-max",            "Test with (elastic buffer size / control blocksize) ratio at maximum stretch and both parameters reaching hard maximum; using a sequence of blocks mined at maximum size; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 2065450, 2065550},
                {"activation-max",      "Test activation at configured height; using a sequence of 100% full blocks; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 99950, 100050},
                {"lookahead-0",         "Test vector for the lookahead function; using a sequence of 100% full blocks; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 1, 101, true},
                {"lookahead-1",         "Test vector for the lookahead function; using a sequence of 100% full blocks; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 99950, 100050, true},
                {"lookahead-2",         "Test vector for the lookahead function; using a sequence of 100% full blocks; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 234000, 234500, true},
                {"lookahead-3",         "Test vector for the lookahead function; using a sequence of 100% full blocks; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 234000, 234001, true},
                {"elastic-buffer-max",  "Test elastic buffer maxing out and decay taking over; using a sequence of blocks mined at flat size; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 625050, 625150},
                {"blocksize-limit-max", "Test blocksize limit maxing out and then reducing due to elastic buffer decay taking over; using a sequence of blocks mined at flat size; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 745250, 745350},
                {"elastic-buffer-floor","Test elastic buffer decaying down to floor value; using a sequence of blocks mined at flat size; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 1276500, 1276600},
                {"control-blocksize-floor-empty", "Test control blocksize reducing down to floor value; using a sequence of empty blocks; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 265450, 265550},
                {"elastic-buffer-floor-empty",    "Test elastic buffer decaying down to floor value; using a sequence of empty blocks; using proposed configuration with the exception of n0 which will be determined from MTP activation.", 310800, 310900},
            };
        } else {
            // config2 and config4 use slightly different row ranges (and descriptions)
            specs = {
                {"activation-random32", "Test activation at configured height; using a random sampling in the 0 to 32 MB range; Using alternative config at the extreme of sanity range of parameters.", 99950, 100050},
                {"random32",            "Test against a random sampling in the 0 to 32 MB range; Using alternative config at the extreme of sanity range of parameters.", 420000, 420100},
                {"random128",           "Test against a random sampling in the 0 to 128 MB range; Using alternative config at the extreme of sanity range of parameters.", 840000, 840100},
                {"random512",           "Test against a random sampling in the 0 to 512 MB range; Using alternative config at the extreme of sanity range of parameters.", 900600, 900700},
                {"random2000",          "Test against a random sampling in the 0 to 2000 MB range; Using alternative config at the extreme of sanity range of parameters.", 1680000, 1680100},
                {"random8196",          "Test against a random sampling in the 0 to 8196 MB range; Using alternative config at the extreme of sanity range of parameters.", 2100000, 2100100},
                {"randomUINT64MAX",     "Test against a random sampling in the 0 to UINT64MAX MB range; Using alternative config at the extreme of sanity range of parameters.", 327115, 327215},
                {"hard-max",            "Test with (elastic buffer size / control blocksize) ratio at maximum stretch and both parameters reaching hard maximum; Using alternative config at the extreme of sanity range of parameters.", 324200, 324300},
            };
        }

        for (const auto &spec : specs) {
            auto it = csvForJSON.find(spec.basename);
            if (it == csvForJSON.end()) continue;
            std::string csvFile = "csv/" + run.label + "-" + it->second + "-cpp.csv";
            std::string jsonFile = "json/" + run.label + "-" + it->second + "-" + spec.basename + ".json";

            json root;
            root["ABLAConfig"] = makeJSONConfig(run.config, 100'000, run.options);
            root["testDescription"] = spec.description;

            // initial state row (line rowInit)
            auto initRow = readRowAt(csvFile, spec.rowInit);
            if (!initRow) {
                std::cerr << "  Missing row " << spec.rowInit << " in " << csvFile << "\n";
                continue;
            }
            root["ABLAStateInitial"] = {
                {"n", initRow->height + 1},
                {"epsilon", std::to_string(initRow->control)},
                {"beta", std::to_string(initRow->elastic)}
            };
            root["blocksizeLimitInitial"] = std::to_string(initRow->limit);
            if (spec.isLookahead) {
                root["testVector"] = makeLookaheadJSON(csvFile, spec.rowInit, spec.rowEnd);
            } else {
                root["testVector"] = makeSliceJSON(csvFile, spec.rowInit, spec.rowEnd);
            }

            std::ofstream of(jsonFile);
            of << root.dump(2) << "\n";
        }
    }

    return 0;
}
