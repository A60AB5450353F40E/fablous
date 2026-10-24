#include <iostream>
#include <limits>
#include <optional>
#include <sstream>
#include <string>
#include <tuple>
#include <cstdint>

#include <CLI/CLI.hpp>
#include "abla_ticks.h"
#include "block_ticks.h"

using namespace abla_ticks;

void printHeader() {
    std::cout << "height,size,blocksizelimit,epsilon,beta,intervaltime,"
              << "next_blocksizelimit,next_epsilon,next_beta,next_intervaltime\n";
}

void printState(uint64_t height, const State& state, const Config& config,
                uint64_t nextIntervalTime, bool disableCap) {
    State nextState = state.NextBlockState(config, 0, nextIntervalTime);

    std::cout << height << ","
              << state.GetBlockSize() << ","
              << state.GetBlockSizeLimit(config, disableCap) << ","
              << state.GetControlBlockSize() << ","
              << state.GetElasticBufferSize() << ","
              << state.GetBlockIntervalTime() << ","
              << nextState.GetBlockSizeLimit(config, disableCap) << ","
              << nextState.GetControlBlockSize() << ","
              << nextState.GetElasticBufferSize() << ","
              << nextState.GetBlockIntervalTime() << "\n";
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

// The schedule constraints of the CHIP: 1 <= tau <= 600 and tau divides 600.
// BlockTicks::validate() enforces the same pair for the whole tree, so a
// tester that skipped the divisor rule could drive the algorithm under a
// schedule every other component would reject.
bool isValidInterval(uint64_t tau) {
    return tau >= MIN_BLOCK_INTERVAL_TIME && tau <= MAX_BLOCK_INTERVAL_TIME &&
           BASE_BLOCK_INTERVAL_TIME % tau == 0;
}

int main(int argc, char** argv) {
    CLI::App app{"ABLA Interactive Tester"};

    // Config options. Use optionals so "not provided" is unambiguous:
    // 0 is a legal value for delta, and a partial config must not zero out
    // rates that SetMax() divides by.
    std::optional<uint64_t> epsilon0Opt;
    std::optional<uint64_t> beta0Opt;
    std::optional<uint64_t> gammaReciprocalOpt;
    std::optional<uint64_t> zetaOpt;
    std::optional<uint64_t> thetaReciprocalOpt;
    std::optional<uint64_t> deltaOpt;
    std::optional<uint64_t> epsilonMaxOpt;
    std::optional<uint64_t> betaMaxOpt;
    std::optional<uint64_t> scalingFactorOpt;
    bool fixedSize = false;
    uint64_t defaultBlockSize = DEFAULT_BLOCK_SIZE;

    auto* configGroup = app.add_option_group("Config", "ABLA configuration parameters");
    configGroup->add_option("--epsilon0", epsilon0Opt, "Floor control block size");
    configGroup->add_option("--beta0", beta0Opt, "Floor elastic buffer size");
    configGroup->add_option("--gamma-reciprocal", gammaReciprocalOpt, "Reciprocal of control function forget factor")
        ->check(CLI::Range(MIN_GAMMA_RECIPROCAL, MAX_GAMMA_RECIPROCAL));
    configGroup->add_option("--zeta", zetaOpt, "Asymmetry factor (multiplied by 128)")
        ->check(CLI::Range(MIN_ZETA_XB7, MAX_ZETA_XB7));
    configGroup->add_option("--theta-reciprocal", thetaReciprocalOpt, "Reciprocal of elastic buffer decay rate")
        ->check(CLI::Range(MIN_THETA_RECIPROCAL, MAX_THETA_RECIPROCAL));
    configGroup->add_option("--delta", deltaOpt, "Elastic buffer gear factor")
        ->check(CLI::Range(MIN_DELTA, MAX_DELTA));
    configGroup->add_option("--epsilon-max", epsilonMaxOpt, "Maximum control block size");
    configGroup->add_option("--beta-max", betaMaxOpt, "Maximum elastic buffer size");
    configGroup->add_option("--scaling-factor", scalingFactorOpt, "Internal state scaling factor")
        ->check(CLI::Range(uint64_t{1},
                           std::numeric_limits<uint64_t>::max() / BASE_BLOCK_INTERVAL_TIME));
    configGroup->add_flag("--fixed-size", fixedSize, "Use fixed size configuration (no growth)");
    configGroup->add_option("--default-block-size", defaultBlockSize, "Default block size for MakeDefault()");

    // Initial state options. Optionals make "provided" explicit: 0 is a
    // meaningful value (an empty block), and --epsilon 0 / --beta 0 should
    // be rejected by IsValid rather than silently replaced with defaults.
    std::optional<uint64_t> heightOpt;
    std::optional<uint64_t> blockSizeOpt;
    std::optional<uint64_t> epsilonOpt;
    std::optional<uint64_t> betaOpt;
    std::optional<uint64_t> intervalTimeOpt;

    auto* stateGroup = app.add_option_group("InitialState", "Initial ABLA state");
    stateGroup->add_option("--height", heightOpt, "Initial block height");
    stateGroup->add_option("--block-size", blockSizeOpt, "Initial block size");
    stateGroup->add_option("--epsilon", epsilonOpt, "Initial control block size state");
    stateGroup->add_option("--beta", betaOpt, "Initial elastic buffer size state");
    stateGroup->add_option("--interval-time", intervalTimeOpt,
                           "Initial block interval time, i.e. the interval of the block this state responds to")
        ->check(CLI::Range(MIN_BLOCK_INTERVAL_TIME, MAX_BLOCK_INTERVAL_TIME));

    // Lookahead mode. `count` is the only required quantity; the interval the
    // bounded blocks will have defaults to the next block's interval, and can
    // be set separately to model a boundary (e.g. a 600-tick tip whose
    // successors are 60-tick blocks).
    std::optional<uint64_t> lookaheadOpt;
    std::optional<uint64_t> lookaheadIntervalOpt;
    bool disableCap = false;
    app.add_option("--lookahead", lookaheadOpt,
                   "Print an upper bound on the block size limit N blocks "
                   "ahead, then exit (O(1) closed form, not the exact drive)")
        ->check(CLI::Range(uint64_t{1}, std::numeric_limits<uint64_t>::max()));
    app.add_option("--lookahead-interval", lookaheadIntervalOpt,
                   "Interval of the blocks being bounded (default: the next "
                   "block's interval). Must divide 600");
    app.add_flag("--disable-2gb-cap", disableCap, "Disable the 2GB block size cap");

    // Output options
    bool noHeader = false;
    app.add_flag("--no-header", noHeader, "Don't print CSV header");

    CLI11_PARSE(app, argc, argv);

    // Validate the intervals up front. t0 must divide 600, matching the
    // schedule constraints the rest of the tree enforces.
    if (intervalTimeOpt && !isValidInterval(*intervalTimeOpt)) {
        std::cerr << "Invalid interval time: " << *intervalTimeOpt
                  << " (must be in [" << MIN_BLOCK_INTERVAL_TIME << ", "
                  << MAX_BLOCK_INTERVAL_TIME
                  << "] and divide " << BASE_BLOCK_INTERVAL_TIME << ")\n";
        return 1;
    }
    if (lookaheadIntervalOpt && !isValidInterval(*lookaheadIntervalOpt)) {
        std::cerr << "Invalid lookahead interval: " << *lookaheadIntervalOpt
                  << " (must be in [" << MIN_BLOCK_INTERVAL_TIME << ", "
                  << MAX_BLOCK_INTERVAL_TIME
                  << "] and divide " << BASE_BLOCK_INTERVAL_TIME << ")\n";
        return 1;
    }

    // Build config: start from a sane base, override only what was provided.
    Config config = Config::MakeDefault(defaultBlockSize, fixedSize);

    bool hasCustom = epsilon0Opt || beta0Opt || gammaReciprocalOpt || zetaOpt ||
                     thetaReciprocalOpt || deltaOpt || epsilonMaxOpt ||
                     betaMaxOpt || scalingFactorOpt;

    if (hasCustom) {
        if (scalingFactorOpt) {
            config.scalingFactor = *scalingFactorOpt;
            // epsilon0/beta0 defaults are expressed in scaled internal units;
            // epsilon0 = 16MB-equivalent * scalingFactor
            // re-derive them unless an explicit value was given.
            if (!epsilon0Opt) config.epsilon0 = (defaultBlockSize / 2u) * config.scalingFactor;
            if (!beta0Opt)  config.beta0  = (defaultBlockSize / 2u) * config.scalingFactor;
        }
        if (epsilon0Opt)         config.epsilon0         = *epsilon0Opt;
        if (beta0Opt)            config.beta0            = *beta0Opt;
        if (gammaReciprocalOpt)  config.gammaReciprocal  = *gammaReciprocalOpt;
        if (zetaOpt)             config.zeta_xB7         = *zetaOpt;
        if (thetaReciprocalOpt)  config.thetaReciprocal  = *thetaReciprocalOpt;
        if (deltaOpt)            config.delta            = *deltaOpt;
        if (epsilonMaxOpt)       config.epsilonMax       = *epsilonMaxOpt;
        if (betaMaxOpt)          config.betaMax          = *betaMaxOpt;

        if (fixedSize) {
            // Fixed-size: maxima track the (possibly overridden) floors.
            config.epsilonMax = config.epsilon0;
            config.betaMax    = config.beta0;
        } else if (!epsilonMaxOpt && !betaMaxOpt &&
                   config.zeta_xB7 >= B7 && config.gammaReciprocal != 0) {
            // No explicit maxima: re-derive from the (possibly overridden)
            // rates. Skip if rates are already invalid; IsValid will reject.
            config.SetMax();
        }
    }

    const char* err = nullptr;
    if (!config.IsValid(&err)) {
        std::cerr << "Invalid configuration: " << err << "\n";
        return 1;
    }

    // Build initial state
    State currentState;
    uint64_t currentHeight = heightOpt.value_or(0);
    uint64_t currentNextIntervalTime = intervalTimeOpt.value_or(BASE_BLOCK_INTERVAL_TIME);

    if (blockSizeOpt || epsilonOpt || betaOpt || intervalTimeOpt || heightOpt) {
        auto tup = std::make_tuple(
            blockSizeOpt.value_or(0),
            epsilonOpt.value_or(config.epsilon0),
            betaOpt.value_or(config.beta0),
            intervalTimeOpt.value_or(BASE_BLOCK_INTERVAL_TIME)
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
    if (lookaheadOpt) {
        // The bound is expressed in the units of the interval the blocks ahead
        // will have, which is the next block's interval unless overridden.
        const uint64_t lookaheadInterval =
            lookaheadIntervalOpt.value_or(currentNextIntervalTime);

        if (*lookaheadOpt > std::numeric_limits<size_t>::max()) {
            std::cerr << "Invalid lookahead: " << *lookaheadOpt
                      << " exceeds this platform's size_t\n";
            return 1;
        }

        if (!noHeader) {
            std::cout << "lookahead_blocks,blocksizelimit\n";
        }
        const uint64_t limit = currentState.CalcLookaheadBlockSizeLimit(
            config, static_cast<size_t>(*lookaheadOpt), lookaheadInterval,
            disableCap);
        std::cout << *lookaheadOpt << "," << limit << "\n";
        return 0;
    }

    // Interactive mode
    if (!noHeader) {
        printHeader();
    }

    // Print initial state
    printState(currentHeight, currentState, config, currentNextIntervalTime, disableCap);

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

        // Validate nextBlockIntervalTime: range and the divisor rule, matching
        // BlockTicks::validate().
        if (!isValidInterval(nextBlockIntervalTime)) {
            std::cerr << "Invalid interval time: " << nextBlockIntervalTime
                      << " (must be in range [" << MIN_BLOCK_INTERVAL_TIME
                      << ", " << MAX_BLOCK_INTERVAL_TIME
                      << "] and divide " << BASE_BLOCK_INTERVAL_TIME << ")\n";
            continue;
        }

        // Advance state. The optional tau field on this line is the interval
        // OF THE BLOCK BEING CREATED (the block whose size is parsed->blockSize),
        // not of the following block. The printed next_* preview assumed the
        // carried-over tau; providing a tau here overrides it for this block.
        currentState = currentState.NextBlockState(config, parsed->blockSize, nextBlockIntervalTime);
        currentHeight++;
        currentNextIntervalTime = nextBlockIntervalTime;

        // Print new state with next state preview
        printState(currentHeight, currentState, config, currentNextIntervalTime, disableCap);
    }

    return 0;
}
