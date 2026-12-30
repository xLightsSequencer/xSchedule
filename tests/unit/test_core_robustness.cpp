// Scheduler core: inputs from the web API and the show that must not escape the show folder, wrap around or flip a
// schedule on or off.

#include <catch2/catch_test_macros.hpp>

#include "City.h"
#include "PlayList/PlayListStep.h"
#include "Schedule.h"
#include "StashKey.h"

namespace {
wxDateTime D(int day, int month, int year, int hour = 0, int minute = 0) {
    return wxDateTime(day, (wxDateTime::Month)(month - 1), year, hour, minute);
}
} // namespace

TEST_CASE("Stash keys stay inside the stash folder", "[stash][security]") {
    // keys the web UI and its plugins use
    CHECK(IsValidStashKey("uiSettings"));
    CHECK(IsValidStashKey("GetModels"));
    CHECK(IsValidStashKey("my settings-2.v1"));
    CHECK(IsValidStashKey(wxString::FromUTF8("réglages")));

    CHECK_FALSE(IsValidStashKey(""));
    CHECK_FALSE(IsValidStashKey(".."));
    CHECK_FALSE(IsValidStashKey(".hidden"));
    CHECK_FALSE(IsValidStashKey("../../../../home/user/x"));
    CHECK_FALSE(IsValidStashKey("..\\..\\Startup\\evil.bat"));
    CHECK_FALSE(IsValidStashKey("/etc/passwd"));
    CHECK_FALSE(IsValidStashKey("C:evil"));
    CHECK_FALSE(IsValidStashKey("data:stream"));
    CHECK_FALSE(IsValidStashKey("a*b"));
    CHECK_FALSE(IsValidStashKey("a|b"));
    CHECK_FALSE(IsValidStashKey("trailing."));
    CHECK_FALSE(IsValidStashKey("trailing "));
    CHECK_FALSE(IsValidStashKey("tab\there"));
    CHECK_FALSE(IsValidStashKey(wxString(129, 'a')));

    // a NUL would cut the ".dat" off the file name
    wxString nul("evil.bat");
    nul.append(1, wxUniChar(0));
    nul.append("x");
    CHECK_FALSE(IsValidStashKey(nul));
}

TEST_CASE("A step shorter than a frame still ends", "[playlist][step]") {
    // normal steps end on their last frame
    CHECK_FALSE(PlayListStep::IsLastFrame(0, 1000, 50));
    CHECK_FALSE(PlayListStep::IsLastFrame(900, 1000, 50));
    CHECK(PlayListStep::IsLastFrame(950, 1000, 50));
    CHECK(PlayListStep::IsLastFrame(2000, 1000, 50));

    // lengthMS - frameMS would wrap around to a huge number and the step would never end
    CHECK(PlayListStep::IsLastFrame(0, 20, 50));
    CHECK(PlayListStep::IsLastFrame(0, 50, 50));
    CHECK(PlayListStep::IsLastFrame(0, 0, 50));
}

TEST_CASE("A sequence without sound ends after its last frame", "[playlist][step]") {
    // as the FSEQ items do it: draw the frame at the position, count it, then see whether it is over
    for (const int frames : { 1, 2, 40 }) {
        size_t position = 0;
        int drawn = 0;
        do {
            ++drawn;
            position += 50;
        } while (!PlayListStep::IsSequenceOver(position, frames * 50, 50, false) && drawn < 1000);
        CHECK(drawn == frames);
    }
    // the position in the sound goes on by itself, so there the last frame is the end
    CHECK(PlayListStep::IsSequenceOver(1950, 2000, 50, true));
    CHECK_FALSE(PlayListStep::IsSequenceOver(1949, 2000, 50, true));
    CHECK(PlayListStep::IsSequenceOver(0, 0, 50, false));
}

TEST_CASE("Sun based windows in polar day and night", "[schedule][location]") {
    // Tromso: polar night in December, midnight sun in June
    ShowLocation tromso;
    tromso.custom = true;
    tromso.latitude = 69.65;
    tromso.longitude = 18.96;
    struct Restore {
        ~Restore() { Schedule::SetLocation(ShowLocation()); } // back to Sydney for the other tests
    } restore;
    Schedule::SetLocation(tromso);

    REQUIRE(City::SunStaysAbove(tromso.latitude, tromso.longitude, D(21, 12, 2026).GetDayOfYear(), City::SunEvent::Sunset) == std::optional<bool>(false));
    REQUIRE(City::SunStaysAbove(tromso.latitude, tromso.longitude, D(21, 6, 2026).GetDayOfYear(), City::SunEvent::Sunrise) == std::optional<bool>(true));
    CHECK_FALSE(City::SunStaysAbove(tromso.latitude, tromso.longitude, D(21, 3, 2026).GetDayOfYear(), City::SunEvent::Sunset).has_value());

    Schedule night;
    night.SetStartDate(D(1, 1, 2026));
    night.SetEndDate(D(31, 12, 2027));
    night.SetStartTime("sunset");
    night.SetEndTime("sunrise");

    Schedule day;
    day.SetStartDate(D(1, 1, 2026));
    day.SetEndDate(D(31, 12, 2027));
    day.SetStartTime("sunrise");
    day.SetEndTime("sunset");

    for (int hour : { 0, 6, 11, 12, 18, 23 }) {
        INFO("hour " << hour);
        // polar night: dark all day
        CHECK(night.IsActiveAt(D(21, 12, 2026, hour, 30)));
        CHECK_FALSE(day.IsActiveAt(D(21, 12, 2026, hour, 30)));
        // midnight sun: light all day
        CHECK_FALSE(night.IsActiveAt(D(21, 6, 2026, hour, 30)));
        CHECK(day.IsActiveAt(D(21, 6, 2026, hour, 30)));
    }
}
