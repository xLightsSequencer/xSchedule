// What is asked of a playlist while it plays.

#include <catch2/catch_test_macros.hpp>

#include "PlayList/PlayListRequests.h"

#include <list>
#include <string>
#include <utility>

using Commands = std::list<std::pair<std::string, std::string>>;

TEST_CASE("All commands for the end of a step run, in order", "[playlist][requests]") {
    // issue #243: a second one replaced the first
    StepEndCommands commands;
    commands.Add("Set brightness to n%", "40");
    commands.Add("Set volume to", "33");
    commands.Add("Adjust volume by", "10");
    CHECK(commands.Take() == Commands{ { "Set brightness to n%", "40" }, { "Set volume to", "33" }, { "Adjust volume by", "10" } });
    CHECK(commands.Take().empty()); // once only

    commands.Add("Stop", ""); // for the next step
    CHECK(commands.Take() == Commands{ { "Stop", "" } });
}

TEST_CASE("A command that is asked for again while it waits runs once", "[playlist][requests]") {
    // an event can ask for it in every frame
    StepEndCommands commands;
    for (int frame = 0; frame < 1000; ++frame) {
        commands.Add("Adjust volume by", "-1");
        commands.Add("Adjust volume by", "-2"); // other parameters: another command
    }
    CHECK(commands.Take() == Commands{ { "Adjust volume by", "-1" }, { "Adjust volume by", "-2" } });

    // the last one asked for is the last to run
    commands.Add("Set brightness to n%", "40");
    commands.Add("Set brightness to n%", "100");
    commands.Add("Set brightness to n%", "40");
    CHECK(commands.Take() == Commands{ { "Set brightness to n%", "100" }, { "Set brightness to n%", "40" } });
}

TEST_CASE("A song requested for the end of a step is noticed among other commands", "[playlist][requests]") {
    // The playlist pauses for the song at the end of its step. A playlist that is put aside before that keeps this in
    // mind only for a song.
    StepEndCommands commands;
    CHECK_FALSE(commands.IsQueuingSong());
    commands.Add("Set volume to", "33");
    CHECK_FALSE(commands.IsQueuingSong());
    commands.Add("Enqueue playlist step", "Songs,One");
    CHECK(commands.IsQueuingSong());
    commands.Add("Set brightness to n%", "40");
    CHECK(commands.IsQueuingSong());
    commands.Take();
    CHECK_FALSE(commands.IsQueuingSong());
}

namespace {
// keeps what it is told, with the same side effect as PlayList
struct FakePlayList {
    bool stop = false, ending = false, lastLoop = false, loopStep = false, suspend = false, goOn = false;
    std::string next;
    StepEndCommands commands;

    bool IsStoppingAtEndOfCurrentStep() const { return stop; }
    bool IsFinishingUp() const { return ending; }
    bool IsStoppingAtEndOfThisLoop() const { return lastLoop; }
    bool IsStepLooping() const { return loopStep; }
    bool IsSuspendingAtEndOfCurrentStep() const { return suspend; }
    bool IsGoingOnAfterLastStep() const { return goOn; }
    const std::string& GetStepAtEndOfCurrentStep() const { return next; }
    const StepEndCommands& GetCommandsAtEndOfCurrentStep() const { return commands; }

    void StopAtEndOfCurrentStep() { stop = true; }
    void JumpToEndStepsAtEndOfCurrentStep() {
        next.clear();
        ending = lastLoop = true;
        loopStep = false;
    }
    void StopAtEndOfThisLoop() { lastLoop = true; }
    void SetStepLooping(bool loop) { loopStep = loop; }
    void SetSuspendAtEndOfCurrentStep() { suspend = true; }
    void GoOnAfterLastStep() { goOn = true; }
    void JumpToStepAtEndOfCurrentStep(const std::string& step) { next = step; }
    void SetCommandsAtEndOfCurrentStep(const StepEndCommands& c) { commands = c; }
};
} // namespace

TEST_CASE("A playlist that is loaded again carries on with what was asked of it", "[playlist][requests]") {
    // issue #248: "Refresh current playlist" turned one step into the whole playlist
    auto refresh = [](FakePlayList before, bool sameStep = true) {
        FakePlayList after;
        PlayListRequests::Of(before).ApplyTo(after, sameStep);
        return after;
    };
    auto is = [](const FakePlayList& p, bool stop, bool ending, bool lastLoop, bool loopStep, bool suspend, const std::string& next) {
        return p.stop == stop && p.ending == ending && p.lastLoop == lastLoop && p.loopStep == loopStep && p.suspend == suspend && p.next == next;
    };

    CHECK(is(refresh({}), false, false, false, false, false, ""));
    CHECK(is(refresh({ .stop = true }), true, false, false, false, false, ""));
    CHECK(is(refresh({ .ending = true, .lastLoop = true }), false, true, true, false, false, ""));
    CHECK(is(refresh({ .lastLoop = true }), false, false, true, false, false, ""));
    CHECK(is(refresh({ .loopStep = true }), false, false, false, true, false, ""));
    // the step that repeats was deleted: another step isn't repeated in its place
    CHECK(is(refresh({ .loopStep = true }, false), false, false, false, false, false, ""));
    CHECK(is(refresh({ .suspend = true, .next = "Finale" }), false, false, false, false, true, "Finale"));
    // a jump and a looping step asked for after the playlist was told to finish
    CHECK(is(refresh({ .ending = true, .lastLoop = true, .loopStep = true, .next = "Finale" }), false, true, true, true, false, "Finale"));

    // the schedule came on again during the step that plays once at the end: the show still goes on after it
    CHECK(refresh({ .goOn = true }).goOn);
    CHECK_FALSE(refresh({ .goOn = true }, false).goOn);
    CHECK_FALSE(refresh({}).goOn);

    FakePlayList before;
    before.commands.Add("Set volume to", "33");
    before.commands.Add("Enqueue playlist step", "Songs,One");
    auto after = refresh(before);
    CHECK(after.commands.IsQueuingSong());
    CHECK(after.commands.Take() == Commands{ { "Set volume to", "33" }, { "Enqueue playlist step", "Songs,One" } });
}
