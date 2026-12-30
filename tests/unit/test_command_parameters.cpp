// How a command's parameters are joined and split: a comma or | that is part of a value must survive.

#include <catch2/catch_test_macros.hpp>

#include "CommandManager.h"
#include "CommandParameters.h"
#include "PlayList/PlayListStep.h"

#include <limits>
#include <tuple>

namespace {
wxArrayString Split(const wxString& parameters) {
    return wxSplit(parameters, ','); // as Command::IsValid and the commands do
}
} // namespace

TEST_CASE("Names with a comma stay one parameter", "[command]") {
    CHECK(CommandParameters::Join({ "Main", "Song 1" }) == "Main,Song 1");

    const auto split = Split(CommandParameters::Join({ "Kids, Early", "Joy, Peace and Love" }));
    REQUIRE(split.size() == 2);
    CHECK(split[0] == "Kids, Early");
    CHECK(split[1] == "Joy, Peace and Love");

    CHECK(Split(CommandParameters::Join({ "", "b" })).size() == 2);

    const auto backslash = Split(CommandParameters::Join({ "Kids\\", "Song 1" }));
    REQUIRE(backslash.size() == 2);
    CHECK(backslash[0] == "Kids\\");
    CHECK(backslash[1] == "Song 1");
}

TEST_CASE("A command with one parameter gets it without the escaping", "[command]") {
    CHECK(CommandParameters::Single("Kids\\, Early") == "Kids, Early");
    CHECK(CommandParameters::Single("Main") == "Main");
    CHECK(CommandParameters::Single("C:\\Shows\\2026") == "C:\\Shows\\2026");
    CHECK(CommandParameters::Single("\\\\nas\\shows") == "\\\\nas\\shows"); // Change show folder
    CHECK(CommandParameters::Single("") == "");
}

TEST_CASE("Parameters are counted as they are split", "[command]") {
    for (const std::string p : { "", "a", "a,b", "a,,b", "a,", ",a", ",", "a\\,b", "a\\,b,c", "a\\\\,b", "a\\b,c", "a\\", "a,b\\", "Caf\xC3\xA9, late" }) {
        INFO(p);
        CHECK(CommandParameters::Count(p) == Split(wxString::FromUTF8(p)).size());
    }
}

// issue #270
TEST_CASE("A sign alone or nothing is no number", "[command]") {
    CHECK(CommandParameters::IsWholeNumber("0"));
    CHECK(CommandParameters::IsWholeNumber("80"));
    CHECK(CommandParameters::IsWholeNumber("-5"));
    CHECK(CommandParameters::IsWholeNumber("+5"));
    for (const char* it : { "", "-", "+", " ", "--5", "5-", "1e3", "1.5", "80%" }) {
        INFO("'" << it << "'");
        CHECK_FALSE(CommandParameters::IsWholeNumber(it));
    }
}

TEST_CASE("Event and Run Command parameters with a comma", "[command]") {
    // a playlist with a comma in its name, for a command that takes one
    CHECK(CommandParameters::JoinEntered("Kids, Early", "", "", 1) == "Kids\\, Early");
    CHECK(CommandParameters::JoinEntered("Kids, Early", "Song 1", "", 2) == "Kids\\, Early,Song 1");

    // as typed when that fits the command: several values in one box, or already escaped
    CHECK(CommandParameters::JoinEntered("Main", "Song 1", "", 2) == "Main,Song 1");
    CHECK(CommandParameters::JoinEntered("Main,Song 1", "", "", 2) == "Main,Song 1");
    CHECK(CommandParameters::JoinEntered("Kids\\, Early", "", "", 1) == "Kids\\, Early");
    CHECK(CommandParameters::JoinEntered("Enqueue playlist step", "Main,Song 1", "", std::numeric_limits<size_t>::max()) == "Enqueue playlist step,Main,Song 1");
    CHECK(CommandParameters::JoinEntered("", "", "", 0) == "");

    // no telling what is meant, so the command can say it found three
    CHECK(CommandParameters::JoinEntered("Main,Joy, Peace", "", "", 2) == "Main,Joy, Peace");
}

TEST_CASE("A comma that is already escaped isn't escaped again", "[command]") {
    const auto split = Split(CommandParameters::JoinEntered("Kids\\, Early", "Joy, Peace", "", 2));
    REQUIRE(split.size() == 2);
    CHECK(split[0] == "Kids, Early");
    CHECK(split[1] == "Joy, Peace");
}

TEST_CASE("The command decides how many parameters were entered", "[command]") {
    const CommandManager commands;
    CHECK(commands.JoinParameters("Play specified playlist", "Kids, Early", "", "") == "Kids\\, Early");
    CHECK(commands.JoinParameters("Play playlist step", "Main,Song 1", "", "") == "Main,Song 1");
    CHECK(commands.JoinParameters("Play playlist step", "Main", "Joy, Peace and Love", "") == "Main,Joy\\, Peace and Love");

    // the command to run at the end of the step counts, not that this command takes any number of parameters
    CHECK(commands.JoinParameters("Run command at end of current step", "Enqueue playlist step", "Songs", "Joy, Peace and Love") ==
          "Enqueue playlist step,Songs,Joy\\, Peace and Love");
    CHECK(commands.JoinParameters("Run command at end of current step", "Enqueue playlist step", "Songs,Song 1", "") == "Enqueue playlist step,Songs,Song 1");
    CHECK(commands.JoinParameters("Run command at end of current step", "Stop all now", "", "") == "Stop all now");
    // with the command and its parameters in one box, as on a button
    CHECK(commands.JoinParameters("Run command at end of current step", "Play specified playlist,Kids, Early", "", "") == "Play specified playlist,Kids\\, Early");
    CHECK(commands.JoinParameters("Run command at end of current step", "Enqueue playlist step,Songs", "Joy, Peace", "") == "Enqueue playlist step,Songs,Joy\\, Peace");
    CHECK(commands.JoinParameters("Run command at end of current step", "Enqueue playlist step,Songs,Song 1", "", "") == "Enqueue playlist step,Songs,Song 1");

    CHECK(commands.JoinParameters("Not a command", "a,b", "c", "") == "a,b,c");
}

TEST_CASE("A command run at the end of a step keeps its parameters as written", "[command]") {
    auto [command, parameters] = CommandParameters::SplitCommand("Enqueue playlist step,Songs,Joy\\, Peace and Love");
    CHECK(command == "Enqueue playlist step");
    CHECK(parameters == "Songs,Joy\\, Peace and Love");

    std::tie(command, parameters) = CommandParameters::SplitCommand("Stop all now");
    CHECK(command == "Stop all now");
    CHECK(parameters == "");

    std::tie(command, parameters) = CommandParameters::SplitAction("Set current text|Sign,Hi,color=red|speed=5");
    CHECK(command == "Set current text");
    CHECK(parameters == "Sign,Hi,color=red|speed=5");

    std::tie(command, parameters) = CommandParameters::SplitAction("Stop all now|");
    CHECK(command == "Stop all now");
    CHECK(parameters == "");
}

TEST_CASE("Nothing is left of a step that runs past its length", "[playlist][step]") {
    CHECK(PlayListStep::GetTimeLeft(1000, 0) == 1000);
    CHECK(PlayListStep::GetTimeLeft(1000, 400) == 600);
    CHECK(PlayListStep::GetTimeLeft(1000, 1000) == 0);
    CHECK(PlayListStep::GetTimeLeft(1000, 5000) == 0); // used to wrap around to a huge number
}

TEST_CASE("A command that arrives after its time is refused", "[command]") {
    const std::string now = "2026-12-24 18:00:10";
    CHECK_FALSE(CommandParameters::IsTooLate("", now)); // no limit
    CHECK_FALSE(CommandParameters::IsTooLate("2026-12-24 18:00:10", now));
    CHECK_FALSE(CommandParameters::IsTooLate("2026-12-25 00:00:01", now));
    CHECK(CommandParameters::IsTooLate("2026-12-24 18:00:09", now));
    CHECK(CommandParameters::IsTooLate("2025-12-31 23:59:59", now));
    // not a time: refused, not carried out without a limit
    CHECK(CommandParameters::IsTooLate("tomorrow", now));
    CHECK(CommandParameters::IsTooLate("2026-12-24T18:00:20", now));
}
