// Working out which step plays next, so that its song can be loaded while the current step plays.

#include <catch2/catch_test_macros.hpp>

#include "PlayList/PlayList.h"

#include <list>
#include <string>

namespace {
struct Step {};
} // namespace

TEST_CASE("The next step in the playlist's order", "[playlist][next]") {
    Step a, b, c, other;
    const std::list<Step*> steps{ &a, &b, &c };

    CHECK(PlayList::NextInOrder(steps, &a, false) == &b);
    CHECK(PlayList::NextInOrder(steps, &b, true) == &c);
    // the end of the playlist
    CHECK(PlayList::NextInOrder(steps, &c, false) == nullptr);
    CHECK(PlayList::NextInOrder(steps, &c, true) == &a);

    // a step that was taken out of the playlist while it plays, as in the song queue
    CHECK(PlayList::NextInOrder(steps, &other, true) == nullptr);
    CHECK(PlayList::NextInOrder(std::list<Step*>{}, &a, true) == nullptr);

    // one step that repeats is followed by itself
    CHECK(PlayList::NextInOrder(std::list<Step*>{ &a }, &a, true) == &a);
}

struct PlayListTestAccess {
    using UpNext = PlayList::UpNext;
};

TEST_CASE("A song chosen while a step plays is looked at once", "[playlist][next]") {
    // issue #158: the next step was worked out on the first frame of a step only
    Step a, b, c, d;
    std::list<Step*> steps{ &a };
    bool repeats = false;
    std::string forced;
    PlayListTestAccess::UpNext upNext;
    int loads = 0;
    auto frames = [&] {
        for (int i = 0; i < 40; ++i) {
            if (upNext.Update(PlayList::NextInOrder(steps, &a, repeats), forced)) ++loads;
        }
        return loads;
    };

    CHECK(frames() == 0); // nothing after the only step
    steps.push_back(&b);  // queued
    CHECK(frames() == 1);
    steps.push_back(&c); // queued behind it: b still plays next
    CHECK(frames() == 1);
    forced = "c"; // a jump at the end of the step
    CHECK(frames() == 2);
    forced = "b"; // and another one
    CHECK(frames() == 3);
    forced.clear(); // the step was started again, which forgets the jump
    CHECK(frames() == 4);
    steps.remove(&b);
    CHECK(frames() == 5);
    steps = { &a, &d };
    CHECK(frames() == 6);
    steps = { &d, &a };
    CHECK(frames() == 7);
    repeats = true;
    CHECK(frames() == 8);
}
