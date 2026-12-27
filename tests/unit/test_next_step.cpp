// Working out which step plays next, so that its song can be loaded while the current step plays.

#include <catch2/catch_test_macros.hpp>

#include "PlayList/PlayList.h"

#include <list>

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
