// Working out which step plays next, so that its song can be loaded while the current step plays.

#include <catch2/catch_test_macros.hpp>

#include "PlayList/PlayList.h"

#include <list>
#include <string>

namespace {
struct Step {
    int id;
    int GetId() const { return id; }
};

Step* Next(const std::list<Step*>& steps, Step* from, const PlayList::Order& order = {}) {
    bool didloop = false;
    return PlayList::NextInOrder(steps, from, order, didloop);
}
} // namespace

TEST_CASE("The next step in the playlist's order", "[playlist][next]") {
    Step a{ 1 }, b{ 2 }, c{ 3 }, other{ 4 };
    const std::list<Step*> steps{ &a, &b, &c };

    CHECK(Next(steps, &a) == &b);
    CHECK(Next(steps, &b, { .loops = true }) == &c);
    // the end of the playlist
    CHECK(Next(steps, &c) == nullptr);
    CHECK(Next(steps, &c, { .loops = true }) == &a);

    // a step that was taken out of the playlist while it plays, as in the song queue
    CHECK(Next(steps, &other, { .loops = true }) == nullptr);
    CHECK(Next({}, &a, { .loops = true }) == nullptr);

    // one step that repeats is followed by itself
    CHECK(Next({ &a }, &a, { .loops = true }) == &a);
}

TEST_CASE("The first and last step can play only once while the playlist loops", "[playlist][next]") {
    Step intro{ 1 }, a{ 2 }, b{ 3 }, outro{ 4 };
    const std::list<Step*> steps{ &intro, &a, &b, &outro };
    const PlayList::Order once{ .firstOnlyOnce = true, .lastOnlyOnce = true };
    PlayList::Order looping = once;
    looping.loops = true;

    // the outro is passed over until the playlist ends, and the intro isn't played again
    CHECK(Next(steps, &b, looping) == &a);
    CHECK(Next(steps, &b, once) == &outro);
    CHECK(Next(steps, &intro, looping) == &a);
    CHECK(Next(steps, &b, { .loops = true, .lastOnlyOnce = true }) == &intro);
    CHECK(Next(steps, &outro, { .loops = true, .firstOnlyOnce = true }) == &a);

    // only starting again counts as a loop
    bool didloop = false;
    PlayList::NextInOrder(steps, &b, looping, didloop);
    CHECK(didloop);
    PlayList::NextInOrder(steps, &a, looping, didloop);
    CHECK_FALSE(didloop);

    // nothing is left to repeat
    CHECK(Next({ &intro }, &intro, { .loops = true, .firstOnlyOnce = true }) == nullptr);
}

TEST_CASE("Jumping to the end steps leaves only a last step that plays once", "[playlist][next]") {
    Step a{ 1 }, b{ 2 }, c{ 3 }, outro{ 4 };
    const std::list<Step*> steps{ &a, &b, &c, &outro };

    CHECK(Next(steps, &a, { .lastOnlyOnce = true, .jumpToEndSteps = true }) == &outro);
    CHECK(Next(steps, &a, { .loops = true, .lastOnlyOnce = true, .jumpToEndSteps = true }) == &outro);
    CHECK(Next(steps, &a, { .jumpToEndSteps = true }) == nullptr);
    CHECK(Next({ &a }, &a, { .lastOnlyOnce = true, .jumpToEndSteps = true }) == nullptr);
}

TEST_CASE("A jump asked for during a last step that plays once is made", "[playlist][next]") {
    // issue #249: the playlist ended instead
    Step a{ 1 }, b{ 2 }, outro{ 3 };
    const std::list<Step*> steps{ &a, &b, &outro };
    Step inOrder{ 0 }; // stands for: go on with the next step in the playlist's order
    auto next = [&](Step* from, Step* jump, bool lastStepEnds) { return PlayList::JumpOrEnd(steps, from, jump, lastStepEnds).value_or(&inOrder); };

    CHECK(next(&outro, &a, true) == &a);
    CHECK(next(&outro, &outro, true) == &outro); // once more
    CHECK(next(&b, &a, true) == &a);
    CHECK(next(&outro, &a, false) == &a);

    // without a jump only the last step ends the playlist
    CHECK(next(&outro, nullptr, true) == nullptr);
    CHECK(next(&b, nullptr, true) == &inOrder);
    CHECK(next(&outro, nullptr, false) == &inOrder);
}

struct PlayListTestAccess {
    using UpNext = PlayList::UpNext;
};

TEST_CASE("A song chosen while a step plays is looked at once", "[playlist][next]") {
    // issue #158: the next step was worked out on the first frame of a step only
    Step a{ 1 }, b{ 2 }, c{ 3 }, d{ 4 };
    std::list<Step*> steps{ &a };
    PlayList::Order order;
    std::string forced;
    PlayListTestAccess::UpNext upNext;
    int loads = 0;
    auto frames = [&] {
        for (int i = 0; i < 40; ++i) {
            if (upNext.Update(Next(steps, &a, order), forced)) ++loads;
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
    order.loops = true;
    CHECK(frames() == 8);
}
