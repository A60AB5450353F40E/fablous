#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <vector>
#include "block_ticks.h"

#define CHECK(cond) do { \
    if (!(cond)) { \
        std::fprintf(stderr, "CHECK failed: %s at %s:%d\n", \
                     #cond, __FILE__, __LINE__); \
        std::abort(); \
    } \
} while (0)

int main() {
    // Default schedule (empty)
    BlockTicks btdef{};
    CHECK(btdef.GetBlockIntervalTime(0) == 0);          // genesis
    CHECK(btdef.GetBlockIntervalTime(1) == 600);
    CHECK(btdef.GetBlockIntervalTime(UINT64_MAX) == 600);
    CHECK(btdef.GetNextBlockIntervalTime(UINT64_MAX) == 600);  // no entries: default carries forward
    CHECK(btdef.HeightToTick(0) == 0);
    CHECK(btdef.HeightToTick(1) == 600);
    CHECK(btdef.HeightToTick(10) == 6000);
    CHECK(btdef.TickToHeight(0) == 0);
    CHECK(btdef.TickToHeight(600) == 1);
    CHECK(btdef.TickToHeight(599) == 0);
    CHECK(btdef.TickToHeight(6000) == 10);

    // TickToHeight saturation at/beyond MAX_TICK_HEIGHT
    CHECK(btdef.HeightToTick(MAX_TICK_HEIGHT) == MAX_TICK_HEIGHT * 600u);
    CHECK(btdef.TickToHeight(btdef.HeightToTick(MAX_TICK_HEIGHT)) == MAX_TICK_HEIGHT);
    CHECK(btdef.TickToHeight(UINT64_MAX) == MAX_TICK_HEIGHT);
    // Just below the saturation threshold: still one block short
    CHECK(btdef.TickToHeight(btdef.HeightToTick(MAX_TICK_HEIGHT) - 600u) == MAX_TICK_HEIGHT - 1u);

    // CHIP's example schedule: after block 1'003'670, next block gets 60 ticks.
    // So entry at {1'003'670, 60}
    BlockTicks btchip(std::vector<IntervalChange>{{1'003'670, 60}});
    CHECK(btchip.HeightToTick(0) == 0);
    CHECK(btchip.HeightToTick(1) == 600);
    CHECK(btchip.HeightToTick(1'003'670) == 602'202'000);   // unchanged
    CHECK(btchip.HeightToTick(1'003'671) == 602'202'060);   // block 1'003'671 adds 60
    CHECK(btchip.GetBlockIntervalTime(1'003'670) == 600);
    CHECK(btchip.GetBlockIntervalTime(1'003'671) == 60);
    CHECK(btchip.GetNextBlockIntervalTime(1'003'669) == 600);
    CHECK(btchip.GetNextBlockIntervalTime(1'003'670) == 60);
    CHECK(btchip.GetNextBlockIntervalTime(UINT64_MAX) == 60);  // final segment tau

    // Override at height 0 => block 1 uses 60
    BlockTicks bt0(std::vector<IntervalChange>{{0, 60}});
    CHECK(bt0.GetBlockIntervalTime(0) == 0);
    CHECK(bt0.GetBlockIntervalTime(1) == 60);
    CHECK(bt0.GetBlockIntervalTime(2) == 60);
    CHECK(bt0.HeightToTick(0) == 0);
    CHECK(bt0.HeightToTick(1) == 60);
    CHECK(bt0.HeightToTick(10) == 600);
    CHECK(bt0.TickToHeight(60) == 1);
    CHECK(bt0.TickToHeight(600) == 10);
    CHECK(bt0.GetNextBlockIntervalTime(UINT64_MAX) == 60);  // final segment tau

    // Schedule that used to set override at heights {50'001,300}, etc.
    // New version: shift all by -1.
    //   blocks 1..50'000        : 600 (no override before block 1)
    //   blocks 50'001..100'000  : 300 (override at n=50'000)
    //   blocks 100'001..150'000 : 600 (override at n=100'000)
    //   blocks 150'001..200'000 : 60  (override at n=150'000)
    //   blocks 200'001..        : 600 (override at n=200'000)
    BlockTicks bt(
        std::vector<IntervalChange>{
            {50'000, 300},
            {100'000, 600},
            {150'000, 60},
            {200'000, 600}});

    // GetBlockIntervalTime
    CHECK(bt.GetBlockIntervalTime(0) == 0);
    CHECK(bt.GetBlockIntervalTime(1) == 600);
    CHECK(bt.GetBlockIntervalTime(49'999) == 600);
    CHECK(bt.GetBlockIntervalTime(50'000) == 600);
    CHECK(bt.GetBlockIntervalTime(50'001) == 300);
    CHECK(bt.GetBlockIntervalTime(50'002) == 300);
    CHECK(bt.GetBlockIntervalTime(100'000) == 300);
    CHECK(bt.GetBlockIntervalTime(100'001) == 600);
    CHECK(bt.GetBlockIntervalTime(101'000) == 600);
    CHECK(bt.GetBlockIntervalTime(150'000) == 600);
    CHECK(bt.GetBlockIntervalTime(150'001) == 60);
    CHECK(bt.GetBlockIntervalTime(200'000) == 60);
    CHECK(bt.GetBlockIntervalTime(200'001) == 600);
    CHECK(bt.GetBlockIntervalTime(UINT64_MAX) == 600);

    // GetNextBlockIntervalTime
    CHECK(bt.GetNextBlockIntervalTime(0) == 600);       // next is block 1
    CHECK(bt.GetNextBlockIntervalTime(49'999) == 600);
    CHECK(bt.GetNextBlockIntervalTime(50'000) == 300);  // block 50'001
    CHECK(bt.GetNextBlockIntervalTime(50'001) == 300);  // block 50'002
    CHECK(bt.GetNextBlockIntervalTime(100'000) == 600); // block 100'001
    CHECK(bt.GetNextBlockIntervalTime(150'000) == 60);  // block 150'001
    CHECK(bt.GetNextBlockIntervalTime(200'000) == 600); // block 200'001
    CHECK(bt.GetNextBlockIntervalTime(UINT64_MAX - 1) == 600);
    // Final segment carries forward past the last representable block.
    CHECK(bt.GetNextBlockIntervalTime(UINT64_MAX) == 600);

    // HeightToTick - same numerical results as before but with shifted schedule
    CHECK(bt.HeightToTick(0) == 0);
    CHECK(bt.HeightToTick(49'999) == 29'999'400);
    CHECK(bt.HeightToTick(50'000) == 30'000'000);
    CHECK(bt.HeightToTick(50'001) == 30'000'300);
    CHECK(bt.HeightToTick(70'000) == 36'000'000);
    CHECK(bt.HeightToTick(140'000) == 69'000'000);
    CHECK(bt.HeightToTick(170'000) == 76'200'000);
    CHECK(bt.HeightToTick(250'000) == 108'000'000);

    // TickToHeight
    CHECK(bt.TickToHeight(0) == 0);
    CHECK(bt.TickToHeight(29'999'400) == 49'999);
    CHECK(bt.TickToHeight(30'000'000) == 50'000);
    CHECK(bt.TickToHeight(30'000'300) == 50'001);
    CHECK(bt.TickToHeight(36'000'000) == 70'000);
    CHECK(bt.TickToHeight(69'000'000) == 140'000);
    CHECK(bt.TickToHeight(76'200'000) == 170'000);
    CHECK(bt.TickToHeight(108'000'000) == 250'000);

    // TickToHeight rounding down
    CHECK(bt.TickToHeight(29'999'401) == 49'999);
    CHECK(bt.TickToHeight(29'999'999) == 49'999);
    CHECK(bt.TickToHeight(30'000'000) == 50'000);
    CHECK(bt.TickToHeight(30'000'001) == 50'000);
    CHECK(bt.TickToHeight(30'000'299) == 50'000);
    CHECK(bt.TickToHeight(30'000'300) == 50'001);
    CHECK(bt.TickToHeight(30'000'301) == 50'001);
    CHECK(bt.TickToHeight(30'000'599) == 50'001);
    CHECK(bt.TickToHeight(30'000'600) == 50'002);

    // Round-trip sanity
    for (uint64_t h : {0ull, 1ull, 49'999ull, 50'000ull, 50'001ull,
                       99'999ull, 100'000ull, 100'001ull,
                       149'999ull, 150'000ull, 150'001ull,
                       199'999ull, 200'000ull, 200'001ull, 250'000ull}) {
        CHECK(bt.TickToHeight(bt.HeightToTick(h)) == h);
    }

    // Validation: tau == 0 rejected
    bool threw = false;
    try {
        BlockTicks bad(std::vector<IntervalChange>{{10, 0}});
    } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);

    // Validation: tau > MAX rejected
    threw = false;
    try {
        BlockTicks bad(std::vector<IntervalChange>{{10, 601}});
    } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);

    // Validation: tau not dividing BASE rejected
    threw = false;
    try {
        BlockTicks bad(std::vector<IntervalChange>{{10, 7}});
    } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);

    // Validation: duplicate height rejected
    threw = false;
    try {
        BlockTicks bad(std::vector<IntervalChange>{{10, 300}, {10, 60}});
    } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);

    // Validation: descending heights rejected
    threw = false;
    try {
        BlockTicks bad(std::vector<IntervalChange>{{20, 300}, {10, 60}});
    } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);

    // Validation: grid misalignment rejected.
    // {0,60} is aligned (tick 0). {9,600} has tick(9) = 9*60 = 540,
    // which is not a multiple of 600.
    threw = false;
    try {
        BlockTicks bad(std::vector<IntervalChange>{{0, 60}, {9, 600}});
    } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);

    // Validation: entry height above MAX_TICK_HEIGHT rejected
    threw = false;
    try {
        BlockTicks bad(std::vector<IntervalChange>{{MAX_TICK_HEIGHT + 1, 300}});
    } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);

    // Validation: UINT64_MAX entry rejected (would name block UINT64_MAX+1)
    threw = false;
    try {
        BlockTicks bad(std::vector<IntervalChange>{{UINT64_MAX, 300}});
    } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);

    // Validation: height 0 is allowed -- no throw
    threw = false;
    try {
        BlockTicks ok(std::vector<IntervalChange>{{0, 60}});
    } catch (const std::invalid_argument&) { threw = true; }
    CHECK(!threw);

    // Validation: valid multi-entry schedule with dividing tau accepted
    threw = false;
    try {
        BlockTicks ok(std::vector<IntervalChange>{
            {100'000, 60},
            {100'010, 600}});
    } catch (const std::invalid_argument&) { threw = true; }
    CHECK(!threw);

    std::printf("All checks passed.\n");
    return 0;
}
