// Playlist branch steps: the time of day and loop tests they make.

#include <catch2/catch_test_macros.hpp>

#include "PlayList/BranchCondition.h"

using namespace BranchCondition;

TEST_CASE("Branch times parse as minutes after midnight", "[branch]") {
    CHECK(ParseTimeOfDay("00:00") == 0);
    CHECK(ParseTimeOfDay("9:05") == 9 * 60 + 5);
    CHECK(ParseTimeOfDay("21:00") == 21 * 60);
    CHECK(ParseTimeOfDay(" 23:59 ") == 23 * 60 + 59);

    CHECK(ParseTimeOfDay("") == -1);
    CHECK(ParseTimeOfDay("24:00") == -1);
    CHECK(ParseTimeOfDay("12:60") == -1);
    CHECK(ParseTimeOfDay("12:5") == -1);
    CHECK(ParseTimeOfDay("123:00") == -1);
    CHECK(ParseTimeOfDay("12:00pm") == -1);
    CHECK(ParseTimeOfDay("-1:00") == -1);
    CHECK(ParseTimeOfDay("noon") == -1);

    CHECK(FormatTimeOfDay(0) == "00:00");
    CHECK(FormatTimeOfDay(21 * 60 + 5) == "21:05");
    CHECK(ParseTimeOfDay(FormatTimeOfDay(23 * 60 + 59)) == 23 * 60 + 59);
}

TEST_CASE("A branch time window within a day", "[branch]") {
    int start = 18 * 60, end = 22 * 60;
    CHECK_FALSE(IsInTimeWindow(17 * 60 + 59, start, end));
    CHECK(IsInTimeWindow(18 * 60, start, end));
    CHECK(IsInTimeWindow(21 * 60 + 59, start, end));
    CHECK_FALSE(IsInTimeWindow(22 * 60, start, end)); // the end is not included
    CHECK_FALSE(IsInTimeWindow(0, start, end));
}

TEST_CASE("A branch time window running past midnight", "[branch]") {
    int start = 21 * 60, end = 2 * 60;
    CHECK_FALSE(IsInTimeWindow(20 * 60 + 59, start, end));
    CHECK(IsInTimeWindow(21 * 60, start, end));
    CHECK(IsInTimeWindow(23 * 60 + 59, start, end));
    CHECK(IsInTimeWindow(0, start, end));
    CHECK(IsInTimeWindow(1 * 60 + 59, start, end));
    CHECK_FALSE(IsInTimeWindow(2 * 60, start, end));
    CHECK_FALSE(IsInTimeWindow(12 * 60, start, end));

    // ending at midnight
    CHECK(IsInTimeWindow(23 * 60, 21 * 60, 0));
    CHECK_FALSE(IsInTimeWindow(0, 21 * 60, 0));
}

TEST_CASE("The same start and end time is all day; an invalid time never matches", "[branch]") {
    for (int m : { 0, 1, 12 * 60, 23 * 60 + 59 }) {
        CHECK(IsInTimeWindow(m, 10 * 60, 10 * 60));
    }
    CHECK_FALSE(IsInTimeWindow(12 * 60, -1, 13 * 60));
    CHECK_FALSE(IsInTimeWindow(12 * 60, 11 * 60, -1));
}

TEST_CASE("Every nth loop from loop k", "[branch]") {
    // every 2nd loop starting with loop 2: 2, 4, 6 ...
    CHECK_FALSE(IsNthLoop(1, 2, 2));
    CHECK(IsNthLoop(2, 2, 2));
    CHECK_FALSE(IsNthLoop(3, 2, 2));
    CHECK(IsNthLoop(4, 2, 2));

    // every 3rd loop starting with loop 1: 1, 4, 7 ...
    CHECK(IsNthLoop(1, 3, 1));
    CHECK_FALSE(IsNthLoop(2, 3, 1));
    CHECK_FALSE(IsNthLoop(3, 3, 1));
    CHECK(IsNthLoop(4, 3, 1));
    CHECK(IsNthLoop(7, 3, 1));

    // every loop from loop 5
    CHECK_FALSE(IsNthLoop(4, 1, 5));
    CHECK(IsNthLoop(5, 1, 5));
    CHECK(IsNthLoop(100, 1, 5));

    // nonsense settings are treated as every loop from the first rather than dividing by zero
    CHECK(IsNthLoop(3, 0, 0));
}

TEST_CASE("Branch targets", "[branch]") {
    BranchTarget none;
    CHECK_FALSE(none.IsSet());
    BranchTarget byName{ "Finale", std::nullopt };
    CHECK(byName.IsSet());
    BranchTarget byId{ "", 7u };
    CHECK(byId.IsSet());
    CHECK(byName != byId);
    byId.Clear();
    CHECK(byId == none);
}
