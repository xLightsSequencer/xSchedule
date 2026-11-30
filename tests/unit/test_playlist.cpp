// Playlists: step start times.

#include <catch2/catch_test_macros.hpp>

#include "PlayList/PlayList.h"

#include <vector>

namespace {

struct FakeStep {
    size_t length;
    bool every;
    size_t GetLengthMS() const { return length; }
    bool GetEveryStep() const { return every; }
};

} // namespace

TEST_CASE("Step start times skip every step steps", "[playlist]") {
    // while a playlist is being edited its "every step" steps sit amongst the normal ones
    std::vector<const FakeStep*> steps;
    FakeStep a{ 1000, false }, every{ 500, true }, b{ 2000, false }, c{ 4000, false }, everyLast{ 300, true };
    steps = { &a, &every, &b, &c, &everyLast };

    CHECK(PlayList::StepStartTimeMS(steps, 0) == 0);
    CHECK(PlayList::StepStartTimeMS(steps, 1) == 1000);
    CHECK(PlayList::StepStartTimeMS(steps, 2) == 3000);
    CHECK(PlayList::StepStartTimeMS(steps, 3) == 7000);
    // past the last step: all of them, without running off the end of the list
    CHECK(PlayList::StepStartTimeMS(steps, 4) == 7000);
    CHECK(PlayList::StepStartTimeMS(steps, 100) == 7000);

    std::vector<const FakeStep*> onlyEvery = { &every, &everyLast };
    CHECK(PlayList::StepStartTimeMS(onlyEvery, 1) == 0);

    std::vector<const FakeStep*> empty;
    CHECK(PlayList::StepStartTimeMS(empty, 3) == 0);
}
