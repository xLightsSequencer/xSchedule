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
    commands.Add("Adjust volume by", "10"); // asked for twice, so it runs twice
    CHECK(commands.Take() == Commands{ { "Set brightness to n%", "40" }, { "Set volume to", "33" }, { "Adjust volume by", "10" }, { "Adjust volume by", "10" } });
    CHECK(commands.Take().empty()); // once only

    commands.Add("Stop", ""); // for the next step
    CHECK(commands.Take() == Commands{ { "Stop", "" } });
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
