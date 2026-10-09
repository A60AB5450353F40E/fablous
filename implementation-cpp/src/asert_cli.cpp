// implementation-cpp/src/asert_cli.cpp
// Copyright (c) 2009-2010 Satoshi Nakamoto
// Copyright (c) 2009-2016 The Bitcoin Core developers
// Copyright (c) 2017-2020 The Bitcoin developers
// Distributed under the MIT software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

// Interactive ASERT tester (ticks variant).
//
// Mirrors abla_cli's shape: a fixed ASERT config (anchor, pow limit, half-life)
// plus an initial tip state, then one CSV row per block read from stdin. Uses
// only asert_ticks.h -- the tick schedule is NOT part of this module. The
// caller supplies, per block, the block's target interval (tau), and we track
// the cumulative tick of the tip ourselves:
//
//   tick(genesis) = 0
//   tick(h)       = tick(h-1) + tau(h)     (tau(h) = interval of block h)
//
// The anchor predates faster blocks, so its tick defaults to spacing * height
// and its interval defaults to spacing; both can be overridden for testing a
// hypothetical non-uniform past.

#include <iomanip>
#include <iostream>
#include <limits>
#include <optional>
#include <sstream>
#include <string>

#include <CLI/CLI.hpp>
#include "asert_ticks.h"

using namespace asert_ticks;

namespace {
// CHIP schedule constraints: 1 <= tau <= 600. The ASERT module itself only
// asserts positive intervals; the ceiling here mirrors the proposal.
constexpr int64_t MIN_TAU = 1;
constexpr int64_t MAX_TAU = 600;
} // namespace

void printHeader() {
    std::cout << "height,time,tick,tau,next_height,next_time,next_tick,next_tau,"
              << "nbits,target,difficulty\n";
}

void printTip(uint64_t height, int64_t time, uint64_t tick, int64_t tau) {
    std::cout << height << "," << time << "," << tick << "," << tau
              << ",,,,,,,\n";
}

void printRow(uint64_t tipHeight, int64_t tipTime, uint64_t tipTick,
              int64_t tipTau, int64_t nextTime, int64_t nextTau,
              uint32_t nbits, const arith_uint256 &target) {
    std::cout << tipHeight << "," << tipTime << "," << tipTick << "," << tipTau
              << "," << (tipHeight + 1) << "," << nextTime << ","
              << (tipTick + uint64_t(nextTau)) << "," << nextTau << ","
              << "0x" << std::hex << std::setw(8) << std::setfill('0') << nbits
              << std::dec << "," << target.GetHex() << ","
              << std::setprecision(16) << GetDifficulty(nbits) << "\n";
}

struct ParsedInput {
    int64_t nextTime{};
    std::optional<int64_t> tau;
};

std::optional<ParsedInput> parseLine(const std::string &line) {
    if (line.empty() || line[0] == '#') {
        return std::nullopt;
    }

    std::stringstream ss(line);
    std::string token;
    ParsedInput result{};

    if (!std::getline(ss, token, ',')) {
        return std::nullopt;
    }
    try {
        result.nextTime = std::stoll(token);
    } catch (...) {
        return std::nullopt;
    }

    if (std::getline(ss, token, ',')) {
        try {
            result.tau = std::stoll(token);
        } catch (...) {
            return std::nullopt;
        }
    }

    return result;
}

int main(int argc, char **argv) {
    CLI::App app{"ASERT Interactive Tester (ticks variant)"};

    // Config options.
    std::string powLimitStr =
        "00000000ffffffffffffffffffffffffffffffffffffffffffffffffffffffff";
    std::string anchorBitsStr = "0x1804dafe";
    int64_t anchorHeight = 661647;
    int64_t anchorPrevTime = 1605447844;
    std::optional<int64_t> anchorTickOpt;
    std::optional<int64_t> anchorIntervalOpt;
    int64_t spacing = 600;
    int64_t halfLife = 172800;
    bool minDifficulty = false;

    auto *configGroup =
        app.add_option_group("Config", "ASERT configuration parameters");
    configGroup->add_option("--pow-limit", powLimitStr,
                            "Proof-of-work limit (256-bit hex)");
    configGroup->add_option("--anchor-height", anchorHeight,
                            "ASERT anchor block height");
    configGroup->add_option("--anchor-bits", anchorBitsStr,
                            "ASERT anchor block nBits (compact, hex ok)");
    configGroup->add_option("--anchor-prev-time", anchorPrevTime,
                            "Timestamp of the anchor block's parent");
    configGroup->add_option("--anchor-tick", anchorTickOpt,
                            "Anchor cumulative tick (default: anchor-height * spacing)");
    configGroup->add_option("--anchor-interval", anchorIntervalOpt,
                            "Anchor block interval, the +1 replacement (default: spacing)");
    configGroup->add_option("--spacing", spacing,
                            "Base interval, used for anchor/tip defaults (600)");
    configGroup->add_option("--half-life", halfLife,
                            "ASERT half-life in seconds");
    configGroup->add_flag("--min-difficulty", minDifficulty,
                          "Allow min-difficulty blocks (testnets)");

    // Initial tip state. The tip must be at or after the anchor (tickDelta >= 0).
    std::optional<int64_t> heightOpt;
    std::optional<int64_t> tickOpt;
    std::optional<int64_t> tauOpt;
    int64_t timeOpt = 0;

    auto *stateGroup =
        app.add_option_group("InitialState", "Initial tip state");
    stateGroup->add_option("--height", heightOpt, "Tip block height");
    stateGroup->add_option("--time", timeOpt, "Tip block timestamp")
        ->required();
    stateGroup->add_option("--tick", tickOpt, "Tip block cumulative tick");
    stateGroup->add_option("--tau", tauOpt, "Tip block interval (ticks)");

    // Output options.
    bool noHeader = false;
    app.add_flag("--no-header", noHeader, "Don't print CSV header");

    CLI11_PARSE(app, argc, argv);

    // ---- validate config ----
    if (spacing <= 0) {
        std::cerr << "Invalid spacing: " << spacing << " (must be > 0)\n";
        return 1;
    }
    if (halfLife == 0) {
        std::cerr << "Invalid half-life: must be non-zero\n";
        return 1;
    }
    if (anchorHeight < 0) {
        std::cerr << "Invalid anchor height: " << anchorHeight << "\n";
        return 1;
    }
    if (anchorHeight > (std::numeric_limits<int64_t>::max() - spacing) / spacing) {
        std::cerr << "anchor-height * spacing overflows int64\n";
        return 1;
    }

    arith_uint256 powLimit(powLimitStr);
    if (powLimit == 0) {
        std::cerr << "Invalid pow-limit: must be non-zero\n";
        return 1;
    }
    // ASERT requires >= 32 leading zero bits in powLimit (see CalculateASERT).
    if ((powLimit >> 224) != 0) {
        std::cerr << "Invalid pow-limit: needs >= 32 leading zero bits\n";
        return 1;
    }

    uint32_t anchorBits = 0;
    try {
        anchorBits = uint32_t(std::stoul(anchorBitsStr, nullptr, 0));
    } catch (...) {
        std::cerr << "Invalid anchor-bits: " << anchorBitsStr << "\n";
        return 1;
    }
    arith_uint256 refTarget;
    refTarget.SetCompact(anchorBits);
    if (refTarget == 0 || refTarget > powLimit) {
        std::cerr << "Invalid anchor-bits: target out of range\n";
        return 1;
    }

    // Anchor tick and interval: derive defaults from the uniform 600-tick
    // pre-activation schedule (the real mainnet case), overridable for
    // hypothetical anchors on a non-uniform past.
    const int64_t anchorTick = anchorTickOpt.value_or(anchorHeight * spacing);
    const int64_t anchorInterval = anchorIntervalOpt.value_or(spacing);

    if (anchorTick < 0) {
        std::cerr << "Invalid anchor tick: " << anchorTick << "\n";
        return 1;
    }
    if (anchorInterval < MIN_TAU || anchorInterval > MAX_TAU) {
        std::cerr << "Invalid anchor interval: " << anchorInterval
                  << " (must be in [" << MIN_TAU << ", " << MAX_TAU << "])\n";
        return 1;
    }

    ASERTParams params;
    params.powLimit = powLimit;
    params.fPowAllowMinDifficultyBlocks = minDifficulty;
    params.nASERTHalfLife = halfLife;
    params.asertAnchorParams = {
        int(anchorHeight), anchorBits, anchorPrevTime, anchorTick,
        anchorInterval};

    // ---- initial tip ----
    uint64_t currentHeight = uint64_t(heightOpt.value_or(anchorHeight));
    int64_t currentTime = timeOpt;
    uint64_t currentTick = uint64_t(tickOpt.value_or(
        heightOpt ? uint64_t(*heightOpt) * uint64_t(spacing)
                  : uint64_t(anchorTick)));
    int64_t currentTau = tauOpt.value_or(spacing);

    if (currentTick < uint64_t(anchorTick)) {
        std::cerr << "Invalid initial state: tip tick before anchor tick ("
                  << anchorTick << ")\n";
        return 1;
    }
    if (currentTau < MIN_TAU || currentTau > MAX_TAU) {
        std::cerr << "Invalid initial tau: " << currentTau
                  << " (must be in [" << MIN_TAU << ", " << MAX_TAU << "])\n";
        return 1;
    }

    if (!noHeader) {
        printHeader();
    }
    printTip(currentHeight, currentTime, currentTick, currentTau);

    // ---- read blocks ----
    std::string line;
    while (std::getline(std::cin, line)) {
        if (line.empty() || line[0] == '#') {
            continue;
        }
        if (line == "q" || line == "quit" || line == "exit") {
            break;
        }

        auto parsed = parseLine(line);
        if (!parsed) {
            std::cerr << "Invalid input: " << line << "\n";
            std::cerr << "Expected format: nextTime[,tau]\n";
            continue;
        }

        const int64_t nextTau = parsed->tau.value_or(currentTau);
        if (nextTau < MIN_TAU || nextTau > MAX_TAU) {
            std::cerr << "Invalid tau: " << nextTau << " (must be in [" << MIN_TAU
                      << ", " << MAX_TAU << "])\n";
            continue;
        }
        if (anchorInterval % nextTau != 0) {
            std::cerr << "Invalid (anchor-interval, tau) pair: " << anchorInterval
                      << " is not a whole multiple of " << nextTau << "\n";
            continue;
        }

        // nTimeDiff and tickDelta as consumed by CalculateASERT. Pre-check the
        // module's assert so debug builds give a friendly error instead of
        // aborting, and so wildly out-of-range inputs can't hit the exponent
        // multiplication's int64 range.
        const int64_t nTimeDiff = currentTime - anchorPrevTime;
        const int64_t tickDelta = int64_t(currentTick) - anchorTick;
        const __int128_t dev = (__int128_t)nTimeDiff - (__int128_t)tickDelta;
        if (dev >= (__int128_t(1) << 47) || dev <= -(__int128_t(1) << 47)) {
            std::cerr << "timestamp/tick deviation too large for ASERT\n";
            continue;
        }

        const uint32_t nbits = GetNextASERTWorkRequired(
            currentTime, parsed->nextTime, int64_t(currentTick), nextTau,
            params);
        arith_uint256 target;
        target.SetCompact(nbits);

        printRow(currentHeight, currentTime, currentTick, currentTau,
                 parsed->nextTime, nextTau, nbits, target);

        // Advance the tip.
        currentHeight++;
        currentTime = parsed->nextTime;
        currentTick += uint64_t(nextTau);
        currentTau = nextTau;
    }

    return 0;
}
