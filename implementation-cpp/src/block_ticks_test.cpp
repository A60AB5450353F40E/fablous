#include <cassert>
#include "block_ticks.h"

int main() {
    // Default schedule
    BlockTicks btdef{};
    assert(btdef.GetBlockIntervalTime(0) == 0);
    assert(btdef.GetBlockIntervalTime(1) == 600);
    assert(btdef.GetBlockIntervalTime(UINT64_MAX) == 600);

    // CHIP's example schedule
    BlockTicks btchip(
        std::map<uint64_t, uint64_t>{
        {0, 600},
        {1'003'670, 60}});
    assert(btchip.HeightToTick(0) == 0);
    assert(btchip.HeightToTick(1) == 600);
    assert(btchip.HeightToTick(1'003'670) == 602'202'000);
    assert(btchip.HeightToTick(1'003'671) == 602'202'060);

    // Test schedule
    BlockTicks bt(
        std::map<uint64_t, uint64_t>{
        {0, 600},
        {50'000, 300},
        {100'000, 600},
        {150'000, 60},
        {200'000, 600}});

    // Test GetBlockIntervalTime
    assert(bt.GetBlockIntervalTime(0) == 0);
    assert(bt.GetBlockIntervalTime(1) == 600);
    assert(bt.GetBlockIntervalTime(49'999) == 600);
    assert(bt.GetBlockIntervalTime(50'000) == 600);
    assert(bt.GetBlockIntervalTime(50'001) == 300);
    assert(bt.GetBlockIntervalTime(50'002) == 300);
    assert(bt.GetBlockIntervalTime(100'000) == 300);
    assert(bt.GetBlockIntervalTime(101'000) == 600);
    assert(bt.GetBlockIntervalTime(200'000) == 60);
    assert(bt.GetBlockIntervalTime(200'001) == 600);
    assert(bt.GetBlockIntervalTime(UINT64_MAX) == 600);

    // Test GetNextBlockIntervalTime
    assert(bt.GetNextBlockIntervalTime(0) == 600);
    assert(bt.GetNextBlockIntervalTime(49'999) == 600);
    assert(bt.GetNextBlockIntervalTime(50'000) == 300);
    assert(bt.GetNextBlockIntervalTime(50'001) == 300);
    assert(bt.GetNextBlockIntervalTime(UINT64_MAX - 1) == 600);
    // Current implementation will wrap around, but we never expect height to reach
    // UINT64_MAX so no need to handle it, just exposing the behavior here.
    assert(bt.GetNextBlockIntervalTime(UINT64_MAX) == 0);

    // Test HeightToTick
    assert(bt.HeightToTick(0) == 0);
    assert(bt.HeightToTick(49'999) == 29'999'400);
    assert(bt.HeightToTick(50'000) == 30'000'000);
    assert(bt.HeightToTick(50'001) == 30'000'300);
    assert(bt.HeightToTick(70'000) == 36'000'000);
    assert(bt.HeightToTick(140'000) == 69'000'000);
    assert(bt.HeightToTick(170'000) == 76'200'000);
    assert(bt.HeightToTick(250'000) == 108'000'000);

    // Test the reverse, TickToHeight with same vectors
    assert(bt.TickToHeight(0) == 0);
    assert(bt.TickToHeight(29'999'400) == 49'999);
    assert(bt.TickToHeight(30'000'000) == 50'000);
    assert(bt.TickToHeight(30'000'300) == 50'001);
    assert(bt.TickToHeight(36'000'000) == 70'000);
    assert(bt.TickToHeight(69'000'000) == 140'000);
    assert(bt.TickToHeight(76'200'000) == 170'000);
    assert(bt.TickToHeight(108'000'000) == 250'000);

    // Test TickToHeight rounding down
    assert(bt.TickToHeight(29'999'401) == 49'999);
    assert(bt.TickToHeight(29'999'999) == 49'999);
    assert(bt.TickToHeight(30'000'000) == 50'000);
    assert(bt.TickToHeight(30'000'001) == 50'000);
    assert(bt.TickToHeight(30'000'299) == 50'000);
    assert(bt.TickToHeight(30'000'300) == 50'001);
    assert(bt.TickToHeight(30'000'301) == 50'001);
    assert(bt.TickToHeight(30'000'599) == 50'001);
    assert(bt.TickToHeight(30'000'600) == 50'002);
    return 0;
}
