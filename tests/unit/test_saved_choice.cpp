// Lists of devices, ports and matrices: a saved one that isn't there now stays chosen (issue #240).

#include <catch2/catch_test_macros.hpp>

#include "SavedChoice.h"
#include "outputs/SerialOutput.h"
#include "support/TestList.h"

#include <algorithm>

TEST_CASE("A saved device that is not connected stays chosen", "[devices]") {
    TestList list({ "(Default)", "Speakers", "Headphones" });
    SavedChoice::Select(list, "USB FM transmitter");

    CHECK(list.GetStringSelection() == "USB FM transmitter (not connected)");
    CHECK(SavedChoice::IsAbsent(list));
    CHECK(SavedChoice::Get(list) == "USB FM transmitter");

    SECTION("until another one is picked") {
        list.SetSelection(1);
        CHECK_FALSE(SavedChoice::IsAbsent(list));
        CHECK(SavedChoice::Get(list) == "Speakers");
        list.SetSelection(0);
        CHECK(SavedChoice::Get(list) == "(Default)");
        list.SetSelection(3); // and back
        CHECK(SavedChoice::Get(list) == "USB FM transmitter");
    }
}

TEST_CASE("A device that is connected is chosen without a mark", "[devices]") {
    TestList list({ "(Default)", "Speakers", "speakers" });

    SavedChoice::Select(list, "speakers");
    CHECK(list.GetSelection() == 2);
    CHECK(list.GetCount() == 3);
    CHECK_FALSE(SavedChoice::IsAbsent(list));
    CHECK(SavedChoice::Get(list) == "speakers");

    SECTION("also when only the case differs") {
        SavedChoice::Select(list, "SPEAKERS");
        CHECK(list.GetSelection() == 1);
        CHECK(list.GetCount() == 3);
    }
    SECTION("a name that ends like the mark is only a name") {
        TestList odd({ "Line (not connected)" });
        SavedChoice::Select(odd, "Line (not connected)");
        CHECK(odd.GetCount() == 1);
        CHECK(SavedChoice::Get(odd) == "Line (not connected)");
    }
}

TEST_CASE("The default device stays the default device", "[devices]") {
    TestList list({ "(Default)", "Speakers" });
    SavedChoice::Select(list, "");
    CHECK(SavedChoice::Get(list) == "(Default)");
    SavedChoice::Select(list, "(Default)");
    CHECK(SavedChoice::Get(list) == "(Default)");
    CHECK(list.GetCount() == 2);
}

TEST_CASE("A list where nothing is connected or saved", "[devices]") {
    TestList list({});
    SavedChoice::Select(list, "");
    CHECK(list.GetCount() == 0);
    CHECK_FALSE(SavedChoice::IsAbsent(list));
    CHECK(SavedChoice::Get(list).empty());

    SavedChoice::Select(list, "COM30");
    CHECK(SavedChoice::Get(list) == "COM30");
}

TEST_CASE("A saved matrix that no longer exists is called missing", "[devices]") {
    TestList list({ "Roof" });
    SavedChoice::Select(list, "Tree", "missing");
    CHECK(list.GetStringSelection() == "Tree (missing)");
    CHECK(SavedChoice::Get(list) == "Tree");
}

TEST_CASE("The port of a new serial or RDS item is one that is always in the list", "[devices]") {
    TestList list({});
    for (const auto& port : SerialOutput::GetPossibleSerialPorts()) list.Append(port);
    SavedChoice::Select(list, SavedChoice::NewItemPort());
    CHECK_FALSE(SavedChoice::IsAbsent(list));
    CHECK(SavedChoice::Get(list) == SavedChoice::NewItemPort());
}

TEST_CASE("A saved number outside the range of its box is kept", "[devices]") {
    struct TestSpin {
        int min, max, value;
        int GetMin() const { return min; }
        int GetMax() const { return max; }
        void SetRange(int from, int to) { min = from; max = to; }
        void SetValue(int v) { value = std::clamp(v, min, max); }
    };
    TestSpin spin{ 0, 1920, 0 };
    SavedChoice::SetValue(spin, -1500); // a screen to the left of the main one
    CHECK(spin.value == -1500);
    CHECK(spin.max == 1920);
    SavedChoice::SetValue(spin, 2500);
    CHECK(spin.value == 2500);
    CHECK(spin.min == -1500);

    TestSpin usual{ 0, 1920, 0 };
    SavedChoice::SetValue(usual, 100);
    CHECK(usual.value == 100);
    CHECK(usual.max == 1920);

    // a number of channels: more than the network has now, or no network at all (issue #267)
    TestSpin fewer{ 1, 300, 1 };
    SavedChoice::SetCount(fewer, 1500);
    CHECK(fewer.value == 1500);
    TestSpin none{ 1, 0, 0 };
    SavedChoice::SetCount(none, 1500);
    CHECK(none.value == 1500);
    // nothing saved yet: 1, as before
    TestSpin fresh{ 1, 300, 1 };
    SavedChoice::SetCount(fresh, 0);
    CHECK(fresh.value == 1);
    CHECK(fresh.min == 1);
}
