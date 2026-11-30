// FrameClock: how far an FSEQ step with no audio advances on each frame timer tick.

#include <catch2/catch_test_macros.hpp>

#include "PlayList/FrameClock.h"

#include <chrono>
#include <vector>

namespace {
using namespace std::chrono_literals;

// Ticks at the given intervals (ms) and returns the total number of frames advanced.
long Play(FrameClock& fc, long msPerFrame, const std::vector<long>& intervals, FrameClock::clock::time_point& t) {
    long frames = 0;
    for (long i : intervals) {
        t += std::chrono::milliseconds(i);
        frames += fc.Tick(msPerFrame, t);
    }
    return frames;
}
} // namespace

TEST_CASE("Frame clock advances one frame per on-time tick", "[frameclock]") {
    FrameClock fc;
    auto t = FrameClock::clock::time_point{} + 1h;
    CHECK(fc.Tick(50, t) == 1);  // first tick after a reset is one frame
    for (int i = 0; i < 100; i++) {
        t += 50ms;
        CHECK(fc.Tick(50, t) == 1);
    }
}

TEST_CASE("Frame clock absorbs jitter of less than a frame", "[frameclock]") {
    FrameClock fc;
    auto t = FrameClock::clock::time_point{} + 1h;
    fc.Tick(50, t);
    for (int i = 0; i < 50; i++) {
        t += (i % 2 == 0) ? 40ms : 60ms;
        CHECK(fc.Tick(50, t) == 1);
    }
}

TEST_CASE("Frame clock catches up when ticks are late or dropped", "[frameclock]") {
    FrameClock fc;
    auto t = FrameClock::clock::time_point{} + 1h;
    fc.Tick(50, t);

    SECTION("a dropped tick") {
        t += 100ms;
        CHECK(fc.Tick(50, t) == 2);
    }
    SECTION("every tick a little late: the sequence keeps to real time") {
        // 100 ticks of 55ms is 5.5s, which is 110 frames of 50ms
        long frames = Play(fc, 50, std::vector<long>(100, 55), t);
        CHECK(frames >= 109);
        CHECK(frames <= 110);
    }
}

TEST_CASE("Frame clock holds back when ticks come early", "[frameclock]") {
    FrameClock fc;
    auto t = FrameClock::clock::time_point{} + 1h;
    fc.Tick(50, t);
    // 100 ticks of 45ms is 4.5s, which is 90 frames
    long frames = Play(fc, 50, std::vector<long>(100, 45), t);
    CHECK(frames >= 90);
    CHECK(frames <= 91);
}

TEST_CASE("Frame clock ignores long gaps", "[frameclock]") {
    FrameClock fc;
    auto t = FrameClock::clock::time_point{} + 1h;
    fc.Tick(50, t);
    t += 10s;  // PC slept or sat in a debugger
    CHECK(fc.Tick(50, t) == 1);
}

TEST_CASE("Frame clock reset forgets the last tick", "[frameclock]") {
    FrameClock fc;
    auto t = FrameClock::clock::time_point{} + 1h;
    fc.Tick(50, t);
    fc.Reset();  // e.g. paused for a while
    t += 1500ms;
    CHECK(fc.Tick(50, t) == 1);
    t += 50ms;
    CHECK(fc.Tick(50, t) == 1);
}

TEST_CASE("Frame clock with no frame length counts ticks", "[frameclock]") {
    FrameClock fc;
    CHECK(fc.Tick(0) == 1);
    CHECK(fc.Tick(-5) == 1);
}
