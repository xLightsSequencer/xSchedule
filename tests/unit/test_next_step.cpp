// Working out which step plays next, so that its song can be loaded while the current step plays.

#include <catch2/catch_test_macros.hpp>

#include "PlayList/PlayList.h"

#include <list>
#include <string>
#include <vector>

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

namespace {
// a playlist of the steps of names; "B>x" is a branch that goes to step x and "B?x" one that does so while condition is
// true, and otherwise carries on
struct Branching {
    struct Item {
        std::string name;
        int id = 0;
        int GetId() const { return id; }
        const Item* GetBranch() const { return name.size() > 1 ? this : nullptr; }
    };
    std::vector<Item> items;
    std::list<Item*> steps;
    PlayList::Order order;
    bool condition = true;
    bool finishing = false;
    bool tooLong = false;
    int loops = 0;

    explicit Branching(const std::vector<std::string>& names, const PlayList::Order& order = {}) : order(order) {
        for (const auto& n : names) items.push_back({ n, (int)items.size() + 1 });
        for (auto& i : items) steps.push_back(&i);
    }
    Item* Find(const std::string& name) {
        for (auto& i : items) {
            if (i.name == name) return &i;
        }
        return name == "B>B" ? &items[1] : nullptr; // a branch that leads to itself
    }
    Item* InOrder(Item* from) {
        if (order.lastOnlyOnce && from == steps.back()) return nullptr;
        bool didloop = false;
        Item* res = PlayList::NextInOrder(steps, from, order, didloop);
        if (didloop) ++loops;
        return res;
    }
    // told to end at the end of its loop, or with the last step after the one that plays
    void Finish(bool atEndOfLoop) {
        finishing = true;
        order.loops = false;
        order.jumpToEndSteps = !atEndOfLoop;
    }
    // the names of what plays after from, up to count steps
    std::string After(const std::string& from, int count = 6) {
        std::string res;
        Item* step = Find(from);
        while (count-- > 0) {
            step = PlayList::ResolveBranches(steps, InOrder(step), finishing ? step : nullptr, order.lastOnlyOnce, [&](Item* branch) {
                const bool goes = branch->name[1] == '>' || condition;
                return goes ? Find(branch->name.substr(2)) : InOrder(branch); }, tooLong);
            if (step == nullptr) break;
            res += step->name;
        }
        return res;
    }
};
} // namespace

TEST_CASE("A playlist that loops with a branch ends when it is told to", "[playlist][next][branch]") {
    // issue #237: the branch took it back to the start, all night
    const PlayList::Order lastOnce{ .loops = true, .lastOnlyOnce = true };
    for (const bool atEndOfLoop : { false, true }) {
        INFO((atEndOfLoop ? "at the end of the loop" : "after the step"));
        Branching once({ "1", "2", "B>1" }, lastOnce);
        CHECK(once.After("1") == "212121"); // as long as it isn't told to end
        once.Finish(atEndOfLoop);
        CHECK(once.After("1") == (atEndOfLoop ? "2" : ""));
        CHECK(once.After("2") == "");

        Branching plain({ "1", "2", "B>1" });
        CHECK(plain.After("1") == "212121");
        plain.Finish(atEndOfLoop);
        CHECK(plain.After("1") == (atEndOfLoop ? "2" : ""));
        CHECK(plain.After("2") == "");

        // the end steps still play
        Branching outro({ "1", "2", "B>1", "E" }, lastOnce);
        CHECK(outro.After("1") == "212121");
        outro.Finish(atEndOfLoop);
        CHECK(outro.After("1") == (atEndOfLoop ? "2E" : "E"));
        CHECK(outro.After("E") == "");
    }
}

TEST_CASE("A branch back is the end of the loop", "[playlist][next][branch]") {
    // to a step in the middle, or through another branch; what comes after it isn't part of the loop
    Branching middle({ "1", "2", "3", "B>2", "4" });
    middle.Finish(true);
    CHECK(middle.After("1") == "23");
    Branching chain({ "1", "B>B>2", "2", "B>2", "B>1", "3" });
    chain.Finish(true);
    CHECK(chain.After("2") == "");

    // two branches that go back, the second one in the last place
    Branching both({ "1", "B>1", "2", "B>2" }, { .lastOnlyOnce = true });
    both.Finish(true);
    CHECK(both.After("1") == "2");
}

TEST_CASE("Other branches are followed while a playlist ends", "[playlist][next][branch]") {
    // forward, also over the end steps, or through another branch
    Branching forward({ "1", "B>3", "2", "3", "4" });
    CHECK(forward.After("1") == "34");
    forward.Finish(true);
    CHECK(forward.After("1") == "34");
    Branching chain({ "1", "B>B?3", "2", "B?3", "3" });
    chain.Finish(true);
    CHECK(chain.After("1") == "3");

    // the last step picks how the show ends
    Branching finale({ "1", "2", "3", "B>3" }, { .loops = true, .lastOnlyOnce = true });
    finale.Finish(false);
    CHECK(finale.After("1") == "3");

    // a condition that doesn't hold (any more) carries on
    Branching conditional({ "1", "2", "B?1", "3" });
    conditional.Finish(true);
    CHECK(conditional.After("1") == "2");
    conditional.condition = false;
    CHECK(conditional.After("1") == "23");
}

TEST_CASE("Branches don't change the loops of a playlist", "[playlist][next][branch]") {
    Branching branch({ "1", "B?1", "2" }, { .loops = true });
    CHECK(branch.After("1", 6) == "111111");
    CHECK(branch.loops == 0); // going back isn't starting the playlist again
    branch.condition = false;
    CHECK(branch.After("1", 6) == "212121");
    CHECK(branch.loops == 3);

    // branches that only lead to each other end the playlist
    Branching endless({ "1", "B>B>B", "2" });
    CHECK(endless.After("1") == "");
    CHECK(endless.tooLong);
}

struct PlayListTestAccess {
    using UpNext = PlayList::UpNext;
    using Ending = PlayList::Ending;
};

TEST_CASE("A song chosen while a step plays is looked at once", "[playlist][next]") {
    // issue #158: the next step was worked out on the first frame of a step only
    Step a{ 1 }, b{ 2 }, c{ 3 }, d{ 4 };
    std::list<Step*> steps{ &a };
    PlayList::Order order;
    std::string forced;
    bool ending = false;
    PlayListTestAccess::UpNext upNext;
    int loads = 0;
    auto frames = [&] {
        for (int i = 0; i < 40; ++i) {
            if (upNext.Update(Next(steps, &a, order), forced, ending)) ++loads;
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
    ending = true; // the off time: a branch that goes back isn't followed any more
    CHECK(frames() == 9);
    ending = false; // minutes were added
    CHECK(frames() == 10);
}

TEST_CASE("A playlist goes on when its end is taken back", "[playlist][next]") {
    // issue #241: minutes added during the last song moved the off time, but the playlist still ended after that song
    Step a{ 1 }, b{ 2 }, outro{ 3 };
    const std::list<Step*> steps{ &a, &b, &outro };
    PlayListTestAccess::Ending ending;
    bool didloop = false;
    // what plays next in a playlist that loops, with a last step that plays only once
    auto next = [&](Step* from) -> Step* {
        if (const auto s = PlayList::JumpOrEnd<std::list<Step*>>(steps, from, nullptr, !ending.goOnAfterLastStep)) return *s;
        return PlayList::NextInOrder(steps, from, { .loops = !ending.lastLoop, .lastOnlyOnce = true, .jumpToEndSteps = ending.jumpToEndSteps }, didloop);
    };
    CHECK(next(&a) == &b);
    CHECK(next(&b) == &a);
    CHECK_FALSE(ending.IsEnding());

    ending.AfterThisStep();
    CHECK(ending.IsEnding());
    CHECK(next(&a) == &outro);
    ending.TakeBack();
    CHECK_FALSE(ending.IsEnding());
    CHECK(next(&a) == &b);

    ending.AfterThisLoop();
    CHECK(ending.IsEnding());
    CHECK(next(&b) == &outro);
    ending.TakeBack();
    CHECK(next(&b) == &a);

    // the last step had started already: the playlist loops after it, and counts that
    ending.AfterThisStep();
    CHECK(next(&outro) == nullptr);
    ending.TakeBack();
    CHECK(next(&outro) == &a);
    CHECK(didloop);

    // a jump forgets the end of the loop, but not that the playlist was told to finish after its step
    ending.AfterThisLoop();
    ending.Jumped();
    CHECK_FALSE(ending.IsEnding());
    ending.AfterThisStep();
    ending.Jumped();
    CHECK(ending.IsEnding()); // so a shuffled one ends too
    CHECK(next(&a) == &outro);
    CHECK(next(&outro) == nullptr);
    ending.TakeBack();

    // and it can be told to end again
    ending.AfterThisLoop();
    CHECK(next(&outro) == nullptr);
    ending.TakeBack();
    ending.AfterThisStep();
    CHECK(next(&outro) == nullptr);
}
