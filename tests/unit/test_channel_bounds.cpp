// Clamping a playlist item's start channel and channel count to the frame buffer.

#include <catch2/catch_test_macros.hpp>

#include "Blend.h"

TEST_CASE("ChannelsInBuffer clamps to the buffer", "[blend][bounds]") {
    // fits
    CHECK(ChannelsInBuffer(1, 10, 100) == 10);
    CHECK(ChannelsInBuffer(91, 10, 100) == 10);
    // runs off the end
    CHECK(ChannelsInBuffer(95, 10, 100) == 6);
    CHECK(ChannelsInBuffer(100, 10, 100) == 1);
    // an undecodable start channel (0) or one past the end gives nothing
    CHECK(ChannelsInBuffer(0, 10, 100) == 0);
    CHECK(ChannelsInBuffer(101, 10, 100) == 0);
    CHECK(ChannelsInBuffer(5000, 10, 100) == 0);
    CHECK(ChannelsInBuffer(1, 10, 0) == 0);
}

TEST_CASE("PixelChannelsInBuffer only gives whole pixels", "[blend][bounds]") {
    CHECK(PixelChannelsInBuffer(1, 30, 100) == 30);
    // 2 channels left: not enough for a pixel
    CHECK(PixelChannelsInBuffer(99, 30, 100) == 0);
    // 4 channels left: one pixel
    CHECK(PixelChannelsInBuffer(97, 30, 100) == 3);
    CHECK(PixelChannelsInBuffer(0, 30, 100) == 0);
}
