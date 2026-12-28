// Finding a saved MIDI device again: its number changes when other devices are plugged in or out (issue #140).

#include <catch2/catch_test_macros.hpp>

#include "MIDIDeviceName.h"

TEST_CASE("A saved MIDI device is found by its name", "[midi]") {
    const std::string saved = "Output USB MIDI [MMSystem] 2";

    SECTION("where it was") {
        CHECK(FindMIDIDevice(saved, { "Output Synth [MMSystem] 1", "Output USB MIDI [MMSystem] 2" }) == 2);
    }
    SECTION("with another number") {
        CHECK(FindMIDIDevice(saved, { "Output Synth [MMSystem] 0", "Output USB MIDI [MMSystem] 1" }) == 1);
        CHECK(FindMIDIDevice(saved, { "Output Synth [MMSystem] 2", "Output USB MIDI [MMSystem] 13" }) == 13);
    }
    SECTION("the one with its number when two have the same name") {
        CHECK(FindMIDIDevice(saved, { "Output USB MIDI [MMSystem] 1", "Output USB MIDI [MMSystem] 2" }) == 2);
        CHECK(FindMIDIDevice(saved, { "Output USB MIDI [MMSystem] 3", "Output USB MIDI [MMSystem] 4" }) == 3);
    }
}

TEST_CASE("Another MIDI device is never used in place of the saved one", "[midi]") {
    const std::string saved = "Output USB MIDI [MMSystem] 2";
    CHECK(FindMIDIDevice(saved, {}) == -1);
    CHECK(FindMIDIDevice(saved, { "Output Synth [MMSystem] 0" }) == -1);
    CHECK(FindMIDIDevice(saved, { "Output Synth [MMSystem] 2" }) == -1);
    // an input device picked for a timecode master
    CHECK(FindMIDIDevice("Input USB MIDI [MMSystem] 0", { "Output USB MIDI [MMSystem] 0" }) == -1);
    // nothing picked
    CHECK(FindMIDIDevice("", { "Output Synth [MMSystem] 0" }) == -1);
}

TEST_CASE("A MIDI device whose accented name was saved as nothing is found by its number", "[midi]") {
    const std::string saved = "Output  [MMSystem] 1";
    CHECK(FindMIDIDevice(saved, { "Output Synth [MMSystem] 0", "Output USB-Audiogerät [MMSystem] 1" }) == 1);
    CHECK(FindMIDIDevice(saved, { "Output Synth [MMSystem] 0" }) == -1);
}

TEST_CASE("The MIDI device to show in a list", "[midi]") {
    const std::string saved = "Output USB MIDI [MMSystem] 2";
    // under its number of now
    CHECK(CurrentMIDIDeviceName(saved, { "Output Synth [MMSystem] 0", "Output USB MIDI [MMSystem] 1" }) == "Output USB MIDI [MMSystem] 1");
    CHECK(CurrentMIDIDeviceName("Output  [MMSystem] 1", { "Output USB-Audio [MMSystem] 1" }) == "Output USB-Audio [MMSystem] 1");
    // not connected: as it was saved, never another one
    CHECK(CurrentMIDIDeviceName(saved, { "Output Synth [MMSystem] 0" }) == saved);
    CHECK(CurrentMIDIDeviceName("", { "Output Synth [MMSystem] 0" }).empty());
}
