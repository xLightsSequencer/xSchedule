// The modes of the command "Set mode" (issue #270).

#include <catch2/catch_test_macros.hpp>

#include "CommandModes.h"

#include <string>

TEST_CASE("Set mode takes one remote mode and several master modes", "[command]") {
    std::string unknown;

    auto modes = CommandModes::Parse("Master_FPPUnicast|master_osc | Test", unknown);
    REQUIRE(modes.has_value());
    CHECK(modes->mode == ((int)SYNCMODE::FPPUNICASTMASTER | (int)SYNCMODE::OSCMASTER));
    CHECK(modes->remote == REMOTEMODE::DISABLED);
    CHECK(modes->test);

    // the last remote mode wins
    modes = CommandModes::Parse("Remote_Artnet|Remote_FPPBroadcast", unknown);
    REQUIRE(modes.has_value());
    CHECK(modes->mode == (int)SYNCMODE::STANDALONE);
    CHECK(modes->remote == REMOTEMODE::FPPSLAVE);
    CHECK_FALSE(modes->test);

    modes = CommandModes::Parse("Standalone", unknown);
    REQUIRE(modes.has_value());
    CHECK(modes->mode == (int)SYNCMODE::STANDALONE);
    CHECK(modes->remote == REMOTEMODE::DISABLED);
    CHECK(unknown.empty());
}

TEST_CASE("Set mode with a mode that doesn't exist gives no mode at all", "[command]") {
    std::string unknown;
    CHECK_FALSE(CommandModes::Parse("Master_FPPUnicst", unknown).has_value());
    CHECK(unknown == "master_fppunicst");
    CHECK_FALSE(CommandModes::Parse("Master_OSC|Tset", unknown).has_value());
    CHECK(unknown == "tset");
    // it can only be set in the window
    CHECK_FALSE(CommandModes::Parse("Master_FPPMulticast", unknown).has_value());
    CHECK(unknown == "master_fppmulticast");
}
