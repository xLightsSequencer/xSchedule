// What is asked of a playlist while it plays.

#include <catch2/catch_test_macros.hpp>

#include "PlayList/PlayListRequests.h"

#include <list>
#include <string>
#include <utility>

using Commands = std::list<std::pair<std::string, std::string>>;

TEST_CASE("All commands for the end of a step run, in order", "[playlist][requests]") {
    // issue #243: a second one replaced the first
    PlayListRequests requests;
    requests.AddCommand("Set brightness to n%", "40");
    requests.AddCommand("Set volume to", "33");
    requests.AddCommand("Adjust volume by", "10");
    requests.AddCommand("Adjust volume by", "10"); // asked for twice, so it runs twice
    CHECK(requests.TakeCommands() == Commands{ { "Set brightness to n%", "40" }, { "Set volume to", "33" }, { "Adjust volume by", "10" }, { "Adjust volume by", "10" } });
    CHECK(requests.TakeCommands().empty()); // once only

    requests.AddCommand("Stop", ""); // for the next step
    CHECK(requests.TakeCommands() == Commands{ { "Stop", "" } });
}

TEST_CASE("A song requested for the end of a step is noticed among other commands", "[playlist][requests]") {
    // The playlist pauses for the song at the end of its step. A playlist that is put aside before that keeps this in
    // mind only for a song.
    PlayListRequests requests;
    CHECK_FALSE(requests.IsQueuingSong());
    requests.AddCommand("Set volume to", "33");
    CHECK_FALSE(requests.IsQueuingSong());
    requests.AddCommand("Enqueue playlist step", "Songs,One");
    CHECK(requests.IsQueuingSong());
    requests.AddCommand("Set brightness to n%", "40");
    CHECK(requests.IsQueuingSong());
    requests.TakeCommands();
    CHECK_FALSE(requests.IsQueuingSong());
}

TEST_CASE("A playlist that is loaded again carries on with what was asked of it", "[playlist][requests]") {
    // issue #248: "Refresh current playlist" turned one step into the whole playlist
    PlayListRequests before;
    before._stopAtEndOfCurrentStep = true;
    before._jumpToEndStepsAtEndOfCurrentStep = true;
    before._lastLoop = true;
    before._loopStep = true;
    before._suspendAtEndOfStep = true;
    before._forceNextStep = "Finale";
    before.AddCommand("Enqueue playlist step", "Songs,One");

    for (bool sameStep : { true, false }) {
        INFO("the step still exists " << sameStep);
        PlayListRequests after;
        after.CarryOn(before, sameStep);
        CHECK(after._stopAtEndOfCurrentStep);
        CHECK(after._jumpToEndStepsAtEndOfCurrentStep);
        CHECK(after._lastLoop);
        CHECK(after._loopStep == sameStep); // another step isn't repeated in its place
        CHECK(after._suspendAtEndOfStep);
        CHECK(after._forceNextStep == "Finale");
        CHECK(after.IsQueuingSong());
    }

    // and nothing that wasn't asked for
    PlayListRequests nothing;
    before.CarryOn(nothing, true);
    CHECK_FALSE(before._stopAtEndOfCurrentStep);
    CHECK_FALSE(before._lastLoop);
    CHECK_FALSE(before._loopStep);
    CHECK_FALSE(before.IsQueuingSong());
}
