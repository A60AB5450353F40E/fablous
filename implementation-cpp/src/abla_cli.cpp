// abla_cli.cpp
#include <iostream>
#include <sstream>
#include <string>
#include <optional>
#include <cstdint>

#include <CLI/CLI.hpp>
#include "abla_ticks.h"
#include "block_ticks.h"

using namespace abla_ticks;

void printHeader() {
    std::cout << "height,size,blocksizelimit,epsilon,beta,intervaltime,"
              << "next_blocksizelimit,next_epsilon,next_beta,next_intervaltime\n";
}

void printState(uint64_t height, const State& state, const Config& config, uint64_t nextIntervalTime) {
    State nextState = state.NextBlockState(config, 0, nextIntervalTime);

    std::cout << height << ","
              << state.GetBlockSize() << ","
              << state.GetBlockSizeLimit(config) << ","
              << state.GetControlBlockSize() << ","
              << state.GetElasticBufferSize() << ","
              << std::get<3>(state.ToTuple()) << ","
              << nextState.GetBlockSizeLimit(config) << ","
              << nextState.GetControlBlockSize() << ","
              << nextState.GetElasticBufferSize() << ","
              << std::get<3>(nextState.ToTuple()) << "\n";
}

struct ParsedInput {
    uint64_t blockSize;
    std::optional<uint64_t> nextBlockIntervalTime;
};

std::optional<ParsedInput> parseLine(const std::string& line) {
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
        result.blockSize = std::stoull(token);
    } catch (...) {
        return std::nullopt;
    }

    if (std::getline(ss, token, ',')) {
        try {
            result.nextBlockIntervalTime = std::stoull(token);
        } catch (...) {
            return std::nullopt;
        }
    }

    return result;
}

int main(int argc, char** argv) {
    CLI::App app{"ABLA Interactive Tester"};

    // Config options
    uint64_t epsilon0 = 0;
    uint64_t beta0 = 0;
    uint64_t gammaReciprocal = 0;
    uint64_t zeta_xB7 = 0;
    uint64_t thetaReciprocal = 0;
    uint64_t delta = 0;
    uint64_t epsilonMax = 0;
    uint64_t betaMax = 0;
    bool fixedSize = false;
    uint64_t defaultBlockSize = DEFAULT_BLOCK_SIZE;

    auto* configGroup = app.add_option_group("Config", "ABLA configuration parameters");
    configGroup->add_option("--epsilon0", epsilon0, "Initial control block size");
    configGroup->add_option("--beta0", beta0, "Initial elastic buffer size");
    configGroup->add_option("--gamma-reciprocal", gammaReciprocal, "Reciprocal of control function forget factor");
    configGroup->add_option("--zeta", zeta_xB7, "Asymmetry factor (multiplied by 128)");
    configGroup->add_option("--theta-reciprocal", thetaReciprocal, "Reciprocal of elastic buffer decay rate");
    configGroup->add_option("--delta", delta, "Elastic buffer gear factor");
    configGroup->add_option("--epsilon-max", epsilonMax, "Maximum control block size");
    configGroup->add_option("--beta-max", betaMax, "Maximum elastic buffer size");
    configGroup->add_flag("--fixed-size", fixedSize, "Use fixed size configuration (no growth)");
    configGroup->add_option("--default-block-size", defaultBlockSize, "Default block size for MakeDefault()");

    // Initial state options
    uint64_t initialHeight = 0;
    uint64_t initialBlockSize = 0;
    uint64_t initialEpsilon = 0;
    uint64_t initialBeta = 0;
    uint64_t initialIntervalTime = BASE_BLOCK_INTERVAL_TIME;

    auto* stateGroup = app.add_option_group("InitialState", "Initial ABLA state");
    stateGroup->add_option("--height", initialHeight, "Initial block height");
    stateGroup->add_option("--block-size", initialBlockSize, "Initial block size");
    stateGroup->add_option("--epsilon", initialEpsilon, "Initial control block size state");
    stateGroup->add_option("--beta", initialBeta, "Initial elastic buffer size state");
    stateGroup->add_option("--interval-time", initialIntervalTime, "Initial block interval time");

    // Lookahead mode
    uint64_t lookahead = 0;
    bool disableCap = false;
    app.add_option("--lookahead", lookahead, "Run lookahead for N blocks and exit");
    app.add_flag("--disable-2gb-cap", disableCap, "Disable the 2GB block size cap");

    // Output options
    bool noHeader = false;
    app.add_flag("--no-header", noHeader, "Don't print CSV header");

    CLI11_PARSE(app, argc, argv);

    // Build config
    Config config;
    bool useCustomConfig = epsilon0 || beta0 || gammaReciprocal || zeta_xB7 ||
                           thetaReciprocal || delta || epsilonMax || betaMax;

    if (useCustomConfig) {
        config.epsilon0 = epsilon0;
        config.beta0 = beta0;
        config.gammaReciprocal = gammaReciprocal;
        config.zeta_xB7 = zeta_xB7;
        config.thetaReciprocal = thetaReciprocal;
        config.delta = delta;
        config.epsilonMax = epsilonMax;
        config.betaMax = betaMax;

        if (epsilonMax == 0 && betaMax == 0 && !fixedSize) {
            config.SetMax();
        }
    } else {
        config = Config::MakeDefault(defaultBlockSize, fixedSize);
    }

    const char* err = nullptr;
    if (!config.IsValid(&err)) {
        std::cerr << "Invalid configuration: " << err << "\n";
        return 1;
    }

    // Build initial state
    State currentState;
    uint64_t currentHeight = initialHeight;
    uint64_t currentNextIntervalTime = initialIntervalTime;

    bool useCustomState = initialEpsilon || initialBeta ||
                          initialIntervalTime != BASE_BLOCK_INTERVAL_TIME ||
                          initialBlockSize || initialHeight;

    if (useCustomState) {
        auto tup = std::make_tuple(
            initialBlockSize,
            initialEpsilon ? initialEpsilon : config.epsilon0,
            initialBeta ? initialBeta : config.beta0,
            initialIntervalTime
        );
        currentState = State::FromTuple(tup);

        if (!currentState.IsValid(config, &err)) {
            std::cerr << "Invalid initial state: " << err << "\n";
            return 1;
        }
    } else {
        currentState = State(config, 0);
    }

    // Lookahead mode
    if (lookahead > 0) {
        if (!noHeader) {
            std::cout << "lookahead_blocks,blocksizelimit\n";
        }
        uint64_t limit = currentState.CalcLookaheadBlockSizeLimit(config, lookahead, disableCap);
        std::cout << lookahead << "," << limit << "\n";
        return 0;
    }

    // Interactive mode
    if (!noHeader) {
        printHeader();
    }

    // Print initial state
    printState(currentHeight, currentState, config, currentNextIntervalTime);

    // Read lines and process
    std::string line;
    while (std::getline(std::cin, line)) {
        // Skip empty lines and comments
        if (line.empty() || line[0] == '#') {
            continue;
        }

        // Check for quit command
        if (line == "q" || line == "quit" || line == "exit") {
            break;
        }

        auto parsed = parseLine(line);
        if (!parsed) {
            std::cerr << "Invalid input: " << line << "\n";
            std::cerr << "Expected format: blockSize[,nextBlockIntervalTime]\n";
            continue;
        }

        // Use provided interval time or keep the previous one
        uint64_t nextBlockIntervalTime = parsed->nextBlockIntervalTime.value_or(currentNextIntervalTime);

        // Validate nextBlockIntervalTime
        if (nextBlockIntervalTime < MIN_BLOCK_INTERVAL_TIME ||
            nextBlockIntervalTime > BASE_BLOCK_INTERVAL_TIME) {
            std::cerr << "Invalid interval time: " << nextBlockIntervalTime
                      << " (must be in range [" << MIN_BLOCK_INTERVAL_TIME
                      << ", " << BASE_BLOCK_INTERVAL_TIME << "])\n";
            continue;
        }

        // Advance state
        currentState = currentState.NextBlockState(config, parsed->blockSize, currentNextIntervalTime);
        currentHeight++;
        currentNextIntervalTime = nextBlockIntervalTime;

        // Print new state with next state preview
        printState(currentHeight, currentState, config, currentNextIntervalTime);
    }

    return 0;
}
