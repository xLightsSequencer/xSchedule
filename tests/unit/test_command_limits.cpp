// The limits on numbers given to commands (issue #112).

#include <catch2/catch_test_macros.hpp>

#include "CommandLimits.h"

TEST_CASE("Frame interval commands stay between 15ms and 10s", "[command]") {
    CHECK(CommandLimits::FrameInterval(50) == 50);
    CHECK(CommandLimits::FrameInterval(0) == 0); // turns the override off
    CHECK(CommandLimits::FrameInterval(5) == 15);
    CHECK(CommandLimits::FrameInterval(-20) == 15); // used to become the 10s maximum
    CHECK(CommandLimits::FrameInterval(20000) == 10000);
}

TEST_CASE("Set step position stays within the step", "[command]") {
    CHECK(CommandLimits::StepPositionMS(0, 180000) == 0);
    CHECK(CommandLimits::StepPositionMS(255, 180000) == 180000);
    CHECK(CommandLimits::StepPositionMS(51, 180000) == 36000);
    CHECK(CommandLimits::StepPositionMS(-1, 180000) == 0);
    CHECK(CommandLimits::StepPositionMS(300, 180000) == 180000);
    CHECK(CommandLimits::StepPositionMS(255, 36000000) == 36000000); // a 10 hour step
}
