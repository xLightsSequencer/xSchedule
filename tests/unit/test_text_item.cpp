// What a Text item works out before it draws: where moving text is, and the 12 hour clock.

#include <catch2/catch_test_macros.hpp>

#include "PlayList/TextItemMath.h"

#include <string>

TEST_CASE("Text set while an item plays starts to move when it is set", "[text]") {
    bool newlySet = false;
    long setAt = 0;
    CHECK(TextItemMath::GetMovementTime(29950, newlySet, setAt) == 29950);

    newlySet = true;
    CHECK(TextItemMath::GetMovementTime(30000, newlySet, setAt) == 0);
    CHECK_FALSE(newlySet);
    CHECK(TextItemMath::GetMovementTime(31000, newlySet, setAt) == 1000);

    SECTION("the position moves back to before it was set") {
        CHECK(TextItemMath::GetMovementTime(1000, newlySet, setAt) == 1000);
        CHECK(TextItemMath::GetMovementTime(2000, newlySet, setAt) == 2000);
        CHECK(TextItemMath::GetMovementTime(31000, newlySet, setAt) == 31000);
    }
    SECTION("a remote steps back a little to stay in sync") {
        CHECK(TextItemMath::GetMovementTime(29980, newlySet, setAt) == 0); // waits rather than jumping 30 s ahead
        CHECK(TextItemMath::GetMovementTime(30000, newlySet, setAt) == 0);
        CHECK(TextItemMath::GetMovementTime(30020, newlySet, setAt) == 20);
        CHECK(TextItemMath::GetMovementTime(28000, newlySet, setAt) == 0); // the largest jitter setting is 1 s
        CHECK(TextItemMath::GetMovementTime(31000, newlySet, setAt) == 1000);
    }
    SECTION("more than 2 s back is no step to stay in sync") {
        CHECK(TextItemMath::GetMovementTime(27999, newlySet, setAt) == 27999);
        CHECK(TextItemMath::GetMovementTime(31000, newlySet, setAt) == 31000);
    }
    SECTION("a second new text") {
        newlySet = true;
        CHECK(TextItemMath::GetMovementTime(40000, newlySet, setAt) == 0);
        CHECK(TextItemMath::GetMovementTime(40050, newlySet, setAt) == 50);
    }
}

TEST_CASE("Moving text comes round again after its period", "[text]") {
    CHECK(TextItemMath::WrapDistance(-2, 10) == -2); // Left to Right starts a little further out
    CHECK(TextItemMath::WrapDistance(0, 10) == 0);
    CHECK(TextItemMath::WrapDistance(10, 10) == 10);
    CHECK(TextItemMath::WrapDistance(11, 10) == 1);
    CHECK(TextItemMath::WrapDistance(20, 10) == 10);
    CHECK(TextItemMath::WrapDistance(21, 10) == 1);
    CHECK(TextItemMath::WrapDistance(5, 0) == 5); // nothing to draw

    // the same place as taking one period off at a time
    for (int period : { 1, 7, 60 }) {
        for (long long d = -5; d < 500; ++d) {
            long long expected = d;
            while (expected > period) expected -= period;
            CHECK(TextItemMath::WrapDistance(d, period) == expected);
        }
    }
}

TEST_CASE("The 12 hour clock at noon and midnight", "[text]") {
    CHECK(TextItemMath::GetHour12(0) == 12);
    CHECK(TextItemMath::GetHour12(1) == 1);
    CHECK(TextItemMath::GetHour12(11) == 11);
    CHECK(TextItemMath::GetHour12(12) == 12);
    CHECK(TextItemMath::GetHour12(13) == 1);
    CHECK(TextItemMath::GetHour12(23) == 11);
    CHECK(TextItemMath::GetAMPM(0) == std::string("AM"));
    CHECK(TextItemMath::GetAMPM(11) == std::string("AM"));
    CHECK(TextItemMath::GetAMPM(12) == std::string("PM"));
    CHECK(TextItemMath::GetAMPM(23) == std::string("PM"));
}
