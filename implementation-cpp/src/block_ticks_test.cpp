#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <stdexcept>
#include <utility>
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
    CHECK(btdef.GetBlockIntervalTime(0) == 600);
    CHECK(btdef.GetBlockIntervalTime(1) == 600);
    CHECK(btdef.GetBlockIntervalTime(UINT64_MAX) == 600);
    CHECK(btdef.HeightToTick(0) == 0);
    CHECK(btdef.HeightToTick(1) == 600);
    CHECK(btdef.HeightToTick(10) == 6000);
    CHECK(btdef.TickToHeight(0) == 0);
    CHECK(btdef.TickToHeight(600) == 1);
    CHECK(btdef.TickToHeight(599) == 0);
    CHECK(btdef.TickToHeight(6000) == 10);

    // CHIP's example schedule: blocks 1..1'003'670 use 600, then 60.
    BlockTicks btchip(
        std::vector<std::pair<uint64_t, uint64_t>>{
            {1'003'671, 60}});
    CHECK(btchip.HeightToTick(0) == 0);
    CHECK(btchip.HeightToTick(1) == 600);
    CHECK(btchip.HeightToTick(1'003'670) == 602'202'000);
    CHECK(btchip.HeightToTick(1'003'671) == 602'202'060);

    // Override at the earliest valid height (1)
    BlockTicks bt1(
        std::vector<std::pair<uint64_t, uint64_t>>{{1, 60}});
    CHECK(bt1.GetBlockIntervalTime(0) == 600);   // genesis fixed by convention
    CHECK(bt1.GetBlockIntervalTime(1) == 60);
    CHECK(bt1.GetBlockIntervalTime(2) == 60);
    CHECK(bt1.HeightToTick(0) == 0);
    CHECK(bt1.HeightToTick(1) == 60);
    CHECK(bt1.HeightToTick(10) == 600);
    CHECK(bt1.TickToHeight(60) == 1);
    CHECK(bt1.TickToHeight(600) == 10);

    // Test schedule. Under new semantics, the override at H means
    // "block H is the first to use this tau":
    //   blocks 1..50'000        : 600
    //   blocks 50'001..100'000  : 300
    //   blocks 100'001..150'000 : 600
    //   blocks 150'001..200'000 : 60
    //   blocks 200'001..        : 600
    BlockTicks bt(
        std::vector<std::pair<uint64_t, uint64_t>>{
            {50'001, 300},
            {100'001, 600},
            {150'001, 60},
            {200'001, 600}});

    // GetBlockIntervalTime
    CHECK(bt.GetBlockIntervalTime(0) == 600);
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
    CHECK(bt.GetNextBlockIntervalTime(0) == 600);
    CHECK(bt.GetNextBlockIntervalTime(49'999) == 600);
    CHECK(bt.GetNextBlockIntervalTime(50'000) == 300);
    CHECK(bt.GetNextBlockIntervalTime(50'001) == 300);
    CHECK(bt.GetNextBlockIntervalTime(100'000) == 600);
    CHECK(bt.GetNextBlockIntervalTime(150'000) == 60);
    CHECK(bt.GetNextBlockIntervalTime(200'000) == 600);
    CHECK(bt.GetNextBlockIntervalTime(UINT64_MAX - 1) == 600);
    // Wrap-around: height + 1 overflows to 0, and tauAt(sched, 0) returns
    // BASE since no override can precede height 0. So the wrap is benign.
    CHECK(bt.GetNextBlockIntervalTime(UINT64_MAX) == 600);

    // HeightToTick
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
        BlockTicks bad(
            std::vector<std::pair<uint64_t, uint64_t>>{{10, 0}});
    } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);

    // Validation: tau > BASE rejected
    threw = false;
    try {
        BlockTicks bad(
            std::vector<std::pair<uint64_t, uint64_t>>{{10, 601}});
    } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);

    // Validation: duplicate height rejected
    threw = false;
    try {
        BlockTicks bad(
            std::vector<std::pair<uint64_t, uint64_t>>{
                {10, 300}, {10, 60}});
    } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);

    // Validation: descending heights rejected
    threw = false;
    try {
        BlockTicks bad(
            std::vector<std::pair<uint64_t, uint64_t>>{
                {20, 300}, {10, 60}});
    } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);

    // Validation: height 0 entry rejected
    threw = false;
    try {
        BlockTicks bad(
            std::vector<std::pair<uint64_t, uint64_t>>{{0, 60}});
    } catch (const std::invalid_argument&) { threw = true; }
    CHECK(threw);

    std::printf("All checks passed.\n");
    return 0;
}
