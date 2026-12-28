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
