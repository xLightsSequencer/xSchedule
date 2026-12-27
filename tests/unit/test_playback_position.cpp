// Where a step is and how long it lasts: step length, moving the position, audio delay, pause and suspend.

#include <catch2/catch_test_macros.hpp>

#include "PlayList/PlayListStep.h"

#include <list>
#include <memory>
#include <vector>

namespace {

struct FakeItem {
    size_t duration;
    bool restOfStep = false;
    size_t durationFromFrames = 0; // as an ESEQ item: only known once the frame time is
    bool GetRestOfStep() const { return restOfStep; }
    size_t GetDurationMS() const { return duration; }
    size_t GetDurationMS(size_t) const { return durationFromFrames != 0 ? durationFromFrames : duration; }
};

size_t Length(const std::vector<FakeItem>& items) {
    std::list<const FakeItem*> list;
    for (const auto& it : items) list.push_back(&it);
    return PlayListStep::LongestItem(list, 50);
}

} // namespace

TEST_CASE("A step is as long as its longest item", "[playlist][length]") {
    CHECK(Length({ { 1000 }, { 4000 }, { 0 } }) == 4000);
    CHECK(Length({}) == 50);
    CHECK(Length({ { 0 } }) == 50);
    CHECK(Length({ { 0, false, 7000 } }) == 7000);
}

TEST_CASE("An item for the rest of the step doesn't set the step's length", "[playlist][length]") {
    // the fade still has the length the step had when the text took 4 s
    CHECK(Length({ { 1000 }, { 4000, true } }) == 1000);
    CHECK(Length({ { 4000, true } }) == 50);
    CHECK(Length({ { 0, false, 7000 }, { 4000, true } }) == 7000);
}

TEST_CASE("A step far from where it should be jumps, forward as well as back", "[playlist][sync]") {
    CHECK(PlayListStep::IsFarOut(50000, 20));
    CHECK(PlayListStep::IsFarOut(-50000, 20));
    CHECK_FALSE(PlayListStep::IsFarOut(30, 20));
    CHECK_FALSE(PlayListStep::IsFarOut(-30, 20));
    // no jitter allowed, as for "Set step position ms": any difference is a jump
    CHECK(PlayListStep::IsFarOut(-1, 0));
}
