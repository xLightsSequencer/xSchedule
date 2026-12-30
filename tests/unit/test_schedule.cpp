// Schedule: when is a schedule active, and does it survive a save/load.

#include <catch2/catch_test_macros.hpp>

#include "RunningSchedule.h"
#include "Schedule.h"
#include "City.h"

#include <wx/xml/xml.h>

#include <algorithm>
#include <memory>
#include <string>
#include <utility>
#include <vector>

// Friend of Schedule (see Schedule.h) so the date/time logic can be driven with a
// fixed "now" instead of the wall clock.
struct ScheduleTestAccess {
    static bool ActiveAt(Schedule& s, const wxDateTime& now) { return s.CheckActiveAt(now); }
    // when a window that starts on this day would start
    static wxDateTime StartOn(const Schedule& s, const wxDateTime& day) {
        wxDateTime start = day;
        s.SetTime(start, s._startTime, s._startTimeString, s._onOffsetMins);
        start.SetSecond(0);
        start.SetMillisecond(0);
        return start;
    }
    // how many days GetNextStartAfter tries
    static int DaysTried(const Schedule& s, const wxDateTime& from) {
        int tried = -1;
        s.FindNextStart(from, 400, tried);
        return tried;
    }
    static wxDateTime NextDayToTry(const Schedule& s, const wxDateTime& day) { return s.GetNextDayToTry(day); }
    static bool OkDOW(Schedule& s, const wxDateTime& d) { return s.IsOkDOW(d); }
    static bool OkNthDay(Schedule& s, const wxDateTime& d) { return s.IsOkNthDay(d); }
    static void Dates(Schedule& s, const wxDateTime& start, const wxDateTime& end) {
        s._startDate = start;
        s._endDate = end;
    }
    static void Times(Schedule& s, int startHour, int endHour) {
        s._startTime = wxDateTime((wxDateTime::wxDateTime_t)startHour);
        s._endTime = wxDateTime((wxDateTime::wxDateTime_t)endHour);
        s._startTimeString.clear();
        s._endTimeString.clear();
    }
    static void DOW(Schedule& s, const std::string& dow) { s._dow = dow; }
    static void Season(Schedule& s, const wxDateTime& today, wxDateTime& start, wxDateTime& end) { s.GetCurrentOrNextSeason(today, start, end); }
    static wxDateTime LastFired(const Schedule& s) { return s._lastFired; }
    static wxDateTime EffectiveDate(const Schedule& s, bool start, int year) { return s.DateFor(start, year); }
};
using A = ScheduleTestAccess;

namespace {
// wxDateTime months are zero based; take them one based here so the tests read naturally.
wxDateTime D(int day, int month, int year, int hour = 0, int minute = 0) {
    return wxDateTime(day, (wxDateTime::Month)(month - 1), year, hour, minute);
}

std::unique_ptr<wxXmlNode> Node(std::initializer_list<std::pair<const char*, const char*>> attrs) {
    auto n = std::make_unique<wxXmlNode>(nullptr, wxXML_ELEMENT_NODE, "Schedule");
    for (const auto& [k, v] : attrs) {
        n->AddAttribute(k, v);
    }
    return n;
}
} // namespace

TEST_CASE("Day of week filter", "[schedule]") {
    Schedule s;
    A::DOW(s, "MonTue");
    CHECK(A::OkDOW(s, D(9, 1, 2017)));   // Monday
    CHECK(A::OkDOW(s, D(10, 1, 2017)));  // Tuesday
    CHECK_FALSE(A::OkDOW(s, D(11, 1, 2017)));
    CHECK_FALSE(A::OkDOW(s, D(12, 1, 2017)));

    s.SetDOW(false, false, false, false, false, true, true);
    CHECK(s.IsOnDOW("Sat"));
    CHECK(s.IsOnDOW("Sun"));
    CHECK_FALSE(s.IsOnDOW("Mon"));
    CHECK(A::OkDOW(s, D(14, 1, 2017)));  // Saturday
    CHECK_FALSE(A::OkDOW(s, D(13, 1, 2017)));
}

TEST_CASE("Schedule that runs past midnight", "[schedule]") {
    // 22:00 - 02:00, Mon/Tue only, 5 Dec 2016 - 12 Jan 2017
    Schedule s;
    A::Dates(s, D(5, 12, 2016), D(12, 1, 2017));
    A::Times(s, 22, 2);
    A::DOW(s, "MonTue");

    CHECK_FALSE(A::ActiveAt(s, D(5, 12, 2016, 21, 0)));  // before the start time
    CHECK(A::ActiveAt(s, D(5, 12, 2016, 22, 0)));        // at the start time
    CHECK(A::ActiveAt(s, D(6, 12, 2016, 1, 0)));         // after midnight
    CHECK_FALSE(A::ActiveAt(s, D(6, 12, 2016, 3, 0)));   // after the end time
    CHECK_FALSE(A::ActiveAt(s, D(16, 1, 2017, 23, 0)));  // after the end date
}

TEST_CASE("Schedule spanning new year", "[schedule]") {
    // 19:00 - 22:00 every day, 26 Dec 2017 - 1 Jan 2018
    Schedule s;
    A::Dates(s, D(26, 12, 2017), D(1, 1, 2018));
    A::Times(s, 19, 22);

    CHECK(A::OkDOW(s, D(1, 1, 2018)));
    CHECK(A::ActiveAt(s, D(1, 1, 2018, 19, 0)));
    CHECK(A::ActiveAt(s, D(26, 12, 2017, 19, 0)));
    CHECK_FALSE(A::ActiveAt(s, D(25, 12, 2017, 19, 0)));  // day before the start date
    CHECK_FALSE(A::ActiveAt(s, D(2, 1, 2018, 19, 0)));    // day after the end date
    CHECK_FALSE(A::ActiveAt(s, D(1, 1, 2019, 19, 0)));    // a year later
    CHECK_FALSE(A::ActiveAt(s, D(26, 12, 2018, 19, 0)));

    SECTION("every year repeats the date range") {
        s.SetEveryYear(true);
        CHECK(A::ActiveAt(s, D(26, 12, 2019, 19, 0)));
        CHECK(A::ActiveAt(s, D(1, 1, 2019, 19, 0)));
        CHECK_FALSE(A::ActiveAt(s, D(2, 1, 2019, 19, 0)));
        CHECK_FALSE(A::ActiveAt(s, D(25, 12, 2019, 19, 0)));
    }
}

TEST_CASE("Start time equal to end time runs all day", "[schedule]") {
    Schedule s;
    A::Dates(s, D(26, 12, 2017), D(1, 1, 2018));
    A::Times(s, 19, 19);

    CHECK_FALSE(A::ActiveAt(s, D(26, 12, 2017, 16, 0)));  // first day starts at the start time
    CHECK(A::ActiveAt(s, D(26, 12, 2017, 19, 0)));
    CHECK(A::ActiveAt(s, D(27, 12, 2017, 1, 0)));
    CHECK(A::ActiveAt(s, D(1, 1, 2018, 1, 0)));
    CHECK_FALSE(A::ActiveAt(s, D(1, 1, 2018, 20, 0)));    // last day ends at the end time
    CHECK_FALSE(A::ActiveAt(s, D(1, 1, 2019, 1, 0)));
    CHECK_FALSE(A::ActiveAt(s, D(26, 12, 2018, 19, 0)));

    SECTION("every year") {
        s.SetEveryYear(true);
        CHECK(A::ActiveAt(s, D(1, 1, 2019, 1, 0)));
        CHECK(A::ActiveAt(s, D(26, 12, 2019, 19, 0)));
        CHECK_FALSE(A::ActiveAt(s, D(2, 1, 2018, 19, 0)));
    }
}

TEST_CASE("Disabled schedule is never active", "[schedule]") {
    Schedule s;
    A::Dates(s, D(1, 1, 2020), D(31, 12, 2020));
    A::Times(s, 19, 22);
    REQUIRE(A::ActiveAt(s, D(15, 6, 2020, 20, 0)));

    s.SetEnabled(false);
    CHECK_FALSE(A::ActiveAt(s, D(15, 6, 2020, 20, 0)));
    CHECK_FALSE(s.IsActive());
}

TEST_CASE("Every Nth day", "[schedule]") {
    Schedule s;
    A::Dates(s, D(1, 1, 2020), D(31, 12, 2020));
    A::Times(s, 19, 22);
    s.SetNthDay(3);

    // day of year % 3 == offset
    CHECK(A::OkNthDay(s, D(3, 1, 2020)));       // day 3
    CHECK_FALSE(A::OkNthDay(s, D(4, 1, 2020)));
    CHECK_FALSE(A::OkNthDay(s, D(5, 1, 2020)));
    CHECK(A::OkNthDay(s, D(6, 1, 2020)));
    CHECK(A::ActiveAt(s, D(6, 1, 2020, 20, 0)));
    CHECK_FALSE(A::ActiveAt(s, D(7, 1, 2020, 20, 0)));

    s.SetNthDayOffset(1);
    CHECK(A::OkNthDay(s, D(4, 1, 2020)));
    CHECK_FALSE(A::OkNthDay(s, D(3, 1, 2020)));
}

TEST_CASE("Start and end times as strings", "[schedule]") {
    Schedule s;
    CHECK(s.GetStartTimeAsString() == "19:00");
    CHECK(s.GetEndTimeAsString() == "22:00");

    s.ClearDirty();
    s.SetStartTime("18:30");
    CHECK(s.GetStartTimeAsString() == "18:30");
    CHECK(s.IsDirty());

    s.SetEndTime("SunRise");  // sun based times are stored lower case
    CHECK(s.GetEndTimeAsString() == "sunrise");

    s.ClearDirty();
    s.SetStartTime("18:30");  // unchanged value doesn't dirty the schedule
    CHECK_FALSE(s.IsDirty());
}

TEST_CASE("Which On/Off times the schedule dialog accepts", "[schedule]") {
    CHECK(Schedule::IsValidTime("19:00"));
    CHECK(Schedule::IsValidTime("7:05"));
    CHECK(Schedule::IsValidTime("00:00"));
    CHECK(Schedule::IsValidTime("23:59:30"));  // what the On Time field shows after seconds are cleared
    CHECK(Schedule::IsValidTime("sunset"));
    CHECK(Schedule::IsValidTime("Dusk"));

    CHECK_FALSE(Schedule::IsValidTime(""));     // issue #69: an empty field kept the old time
    CHECK_FALSE(Schedule::IsValidTime("1"));    // part way through typing
    CHECK_FALSE(Schedule::IsValidTime("17:"));
    CHECK_FALSE(Schedule::IsValidTime("24:00"));
    CHECK_FALSE(Schedule::IsValidTime("12:60"));
    CHECK_FALSE(Schedule::IsValidTime("7pm"));
    CHECK_FALSE(Schedule::IsValidTime("19:00x"));
}

TEST_CASE("An unreadable time keeps the previous one", "[schedule]") {
    // why the dialog won't let one through: the schedule would quietly keep running at the old time
    Schedule s;
    s.SetStartTime("");
    CHECK(s.GetStartTimeAsString() == "19:00");
    s.SetStartTime("17:00");
    CHECK(s.GetStartTimeAsString() == "17:00");
}

TEST_CASE("Defaults when loading an empty node", "[schedule]") {
    auto n = Node({});
    Schedule s(n.get());
    CHECK(s.GetName() == "<unnamed>");
    CHECK(s.GetStartTimeAsString() == "19:00");
    CHECK(s.GetEndTimeAsString() == "22:00");
    CHECK(s.GetStartDate().Format("%Y-%m-%d") == "2017-01-01");
    CHECK(s.GetEndDate().Format("%Y-%m-%d") == "2099-01-01");
    CHECK(s.GetFireFrequency() == "Fire once");
    CHECK(s.GetNthDay() == 1);
    CHECK(s.GetPriority() == 0);
    CHECK_FALSE(s.GetEnabled());
    CHECK_FALSE(s.GetLoop());
    for (const char* d : { "Mon", "Tue", "Wed", "Thu", "Fri", "Sat", "Sun" }) {
        CHECK(s.IsOnDOW(d));
    }
}

TEST_CASE("Save and load round trip", "[schedule]") {
    auto n = Node({ { "Name", "Christmas" },
                    { "DOW", "FriSat" },
                    { "StartDate", "2024-11-29" },
                    { "EndDate", "2025-01-06" },
                    { "StartTime", "sunset" },
                    { "EndTime", "23:30" },
                    { "Loop", "TRUE" },
                    { "Loops", "3" },
                    { "Random", "TRUE" },
                    { "EveryYear", "TRUE" },
                    { "GracefullyInterrupt", "TRUE" },
                    { "Enabled", "TRUE" },
                    { "OnOffsetMins", "-15" },
                    { "OffOffsetMins", "10" },
                    { "HardStop", "TRUE" },
                    { "Priority", "7" },
                    { "NthDay", "2" },
                    { "NthDayOffset", "1" },
                    { "FireFrequency", "Fire every 30 minutes" } });
    Schedule s(n.get());
    CHECK_FALSE(s.IsDirty());

    std::unique_ptr<wxXmlNode> saved(s.Save());
    Schedule r(saved.get());

    for (Schedule* x : { &s, &r }) {
        CAPTURE(x == &s ? "loaded" : "reloaded");
        CHECK(x->GetName() == "Christmas");
        CHECK(x->IsOnDOW("Fri"));
        CHECK(x->IsOnDOW("Sat"));
        CHECK_FALSE(x->IsOnDOW("Sun"));
        CHECK(x->GetStartDate().Format("%Y-%m-%d") == "2024-11-29");
        CHECK(x->GetEndDate().Format("%Y-%m-%d") == "2025-01-06");
        CHECK(x->GetStartTimeAsString() == "sunset");
        CHECK(x->GetEndTimeAsString() == "23:30");
        CHECK(x->GetLoop());
        CHECK(x->GetLoops() == 3);
        CHECK(x->GetRandom());
        CHECK(x->GetEveryYear());
        CHECK(x->GetGracefullyInterrupt());
        CHECK(x->GetEnabled());
        CHECK(x->GetOnOffsetMins() == -15);
        CHECK(x->GetOffOffsetMins() == 10);
        CHECK(x->IsHardStop());
        CHECK(x->GetPriority() == 7);
        CHECK(x->GetNthDay() == 2);
        CHECK(x->GetNthDayOffset() == 1);
        CHECK(x->GetFireFrequency() == "Fire every 30 minutes");
    }
}

TEST_CASE("Copying a schedule", "[schedule]") {
    Schedule s;
    s.SetName("orig");
    s.SetPriority(9);

    Schedule same(s);
    CHECK(same.GetId() == s.GetId());
    CHECK(same.GetName() == "orig");
    CHECK(same.GetPriority() == 9);

    Schedule fresh(s, true);
    CHECK(fresh.GetId() != s.GetId());
    CHECK(fresh.GetName() == "orig");
}

TEST_CASE("Nth day of zero means every day", "[schedule]") {
    // a 0 in the file used to divide by zero
    Schedule s;
    s.SetNthDay(0);
    CHECK(A::OkNthDay(s, D(3, 1, 2020)));
    CHECK(A::OkNthDay(s, D(4, 1, 2020)));
    CHECK(s.GetNextNthDay(D(3, 1, 2020)) == "2020-01-03");
}

TEST_CASE("Loaded schedule starts inactive", "[schedule]") {
    auto n = Node({ { "Enabled", "TRUE" } });
    Schedule s(n.get());
    CHECK_FALSE(s.IsActive());
}

TEST_CASE("Schedule JSON escapes names", "[schedule]") {
    Schedule s;
    s.SetName("Say \"hi\" \\ bye");
    std::string json = s.GetJSON("ref\"1");
    CHECK(json.find("\"name\":\"Say \\\"hi\\\" \\\\ bye\"") != std::string::npos);
    CHECK(json.find("\"reference\":\"ref\\\"1\"") != std::string::npos);
}

TEST_CASE("Adding minutes to the end time", "[schedule]") {
    SECTION("fixed end time") {
        Schedule s;
        A::Dates(s, D(1, 12, 2026), D(31, 12, 2026));
        A::Times(s, 17, 22);
        CHECK_FALSE(A::ActiveAt(s, D(21, 12, 2026, 22, 15)));
        s.AddMinsToEndTime(30);
        CHECK(A::ActiveAt(s, D(21, 12, 2026, 22, 15)));
        CHECK_FALSE(A::ActiveAt(s, D(21, 12, 2026, 22, 45)));
    }

    SECTION("sunset end time") {
        // a sun based end time is recalculated whenever it is used, so the
        // extension has to go into the offset
        Schedule s;
        A::Dates(s, D(1, 12, 2026), D(31, 12, 2026));
        A::Times(s, 0, 22);
        s.SetStartTime("00:01");
        s.SetEndTime("sunset");
        wxDateTime day = D(21, 12, 2026);
        wxDateTime sunset = City::GetCity("Sydney")->GetSunset(day);
        wxDateTime end = D(21, 12, 2026, sunset.GetHour(), sunset.GetMinute());
        if (end.GetHour() < 1 || end.GetHour() > 22) {
            SKIP("sunset in this time zone is too close to midnight for this test");
        }

        CHECK(A::ActiveAt(s, end - wxTimeSpan(0, 5)));
        CHECK_FALSE(A::ActiveAt(s, end + wxTimeSpan(0, 15)));
        s.AddMinsToEndTime(30);
        CHECK(A::ActiveAt(s, end + wxTimeSpan(0, 15)));
        CHECK_FALSE(A::ActiveAt(s, end + wxTimeSpan(0, 45)));
    }
}

TEST_CASE("Minutes added to a running show after its off time", "[schedule]") {
    // issue #241: its playlist has been told to end by then, which has to be taken back when the show is on again
    Schedule s;
    A::Dates(s, D(1, 12, 2026), D(31, 12, 2026));
    A::Times(s, 17, 22);
    CHECK_FALSE(s.AddMinsToRunning(10, D(21, 12, 2026, 21, 0))); // on all the time
    CHECK_FALSE(s.AddMinsToRunning(5, D(21, 12, 2026, 22, 20))); // not enough, off at 22:15
    CHECK(s.AddMinsToRunning(30, D(21, 12, 2026, 22, 20)));
    CHECK(A::ActiveAt(s, D(21, 12, 2026, 22, 40)));
    CHECK_FALSE(s.AddMinsToRunning(-40, D(21, 12, 2026, 22, 20))); // off again
    s.SetEnabled(false);
    CHECK_FALSE(s.AddMinsToRunning(60, D(21, 12, 2026, 22, 20)));
}

TEST_CASE("Overnight window uses the night it started on", "[schedule]") {
    // Friday and Saturday 17:00 - 00:30. 4 Dec 2026 is a Friday.
    Schedule s;
    A::Dates(s, D(1, 11, 2026), D(31, 1, 2027));
    A::Times(s, 17, 0);
    s.SetEndTime("00:30");
    A::DOW(s, "FriSat");

    CHECK(A::ActiveAt(s, D(4, 12, 2026, 20, 0)));       // Friday evening
    CHECK(A::ActiveAt(s, D(5, 12, 2026, 0, 15)));       // early Saturday: Friday night
    CHECK(A::ActiveAt(s, D(5, 12, 2026, 20, 0)));       // Saturday evening
    CHECK(A::ActiveAt(s, D(6, 12, 2026, 0, 15)));       // early Sunday: Saturday night
    CHECK_FALSE(A::ActiveAt(s, D(4, 12, 2026, 0, 15))); // early Friday: Thursday night
    CHECK_FALSE(A::ActiveAt(s, D(6, 12, 2026, 20, 0))); // Sunday evening
    CHECK_FALSE(A::ActiveAt(s, D(7, 12, 2026, 0, 15))); // early Monday
}

TEST_CASE("Overnight window and every Nth day", "[schedule]") {
    // every 2nd day, 20:00 - 01:00. 3 Jan 2026 is day 3 of the year, 4 Jan day 4.
    Schedule s;
    A::Dates(s, D(1, 1, 2026), D(31, 12, 2026));
    A::Times(s, 20, 1);
    s.SetNthDay(2);

    CHECK(A::ActiveAt(s, D(4, 1, 2026, 21, 0)));
    CHECK(A::ActiveAt(s, D(5, 1, 2026, 0, 30)));        // the night of the 4th
    CHECK_FALSE(A::ActiveAt(s, D(4, 1, 2026, 0, 30)));  // the night of the 3rd
    CHECK_FALSE(A::ActiveAt(s, D(5, 1, 2026, 21, 0)));
}

TEST_CASE("The next time of a schedule begins", "[schedule]") {
    // issue #238: a show that was paused at its off time was still there the next evening, and nothing started
    Schedule s;
    A::Dates(s, D(1, 12, 2026), D(31, 12, 2026));
    const wxDateTime started = D(21, 12, 2026, 17, 0) + wxTimeSpan::Seconds(2);

    SECTION("in the evening") {
        A::Times(s, 17, 22);
        CHECK_FALSE(s.HasBegunAgain(started, D(21, 12, 2026, 21, 59)));
        CHECK_FALSE(s.HasBegunAgain(started, D(21, 12, 2026, 22, 10))); // resuming it is still possible
        CHECK_FALSE(s.HasBegunAgain(started, D(22, 12, 2026, 16, 59)));
        CHECK(s.HasBegunAgain(started, D(22, 12, 2026, 17, 0)));
        CHECK(s.HasBegunAgain(started, D(22, 12, 2026, 21, 0))); // the computer was asleep until then

        // minutes added after the off time are still the same evening
        s.AddMinsToEndTime(30);
        CHECK_FALSE(s.HasBegunAgain(started, D(21, 12, 2026, 22, 10)));
        CHECK(s.HasBegunAgain(started, D(22, 12, 2026, 17, 0)));
    }
    SECTION("not on every day") {
        A::Times(s, 17, 22);
        A::DOW(s, "MonThu"); // the 21st is a Monday
        CHECK_FALSE(s.HasBegunAgain(started, D(22, 12, 2026, 17, 0)));
        CHECK(s.HasBegunAgain(started, D(24, 12, 2026, 17, 0)));
    }
    SECTION("past midnight") {
        A::Times(s, 17, 2);
        CHECK_FALSE(s.HasBegunAgain(started, D(22, 12, 2026, 1, 0)));
        CHECK(s.HasBegunAgain(started, D(22, 12, 2026, 17, 0)));
    }
    SECTION("all day: it is never off") {
        A::Times(s, 17, 17);
        CHECK_FALSE(s.HasBegunAgain(started, D(22, 12, 2026, 17, 0)));
        CHECK_FALSE(s.HasBegunAgain(started, D(23, 12, 2026, 12, 0)));
        A::DOW(s, "MonTueThu"); // but not on Wednesday
        CHECK_FALSE(s.HasBegunAgain(started, D(22, 12, 2026, 17, 0)));
        CHECK_FALSE(s.HasBegunAgain(started, D(23, 12, 2026, 17, 0)));
        const wxDateTime thursday = D(24, 12, 2026); // the days of one that is on all day begin at midnight
        CHECK(s.HasBegunAgain(started, thursday));
        CHECK_FALSE(s.HasBegunAgain(thursday, D(24, 12, 2026, 17, 0)));
    }
}

TEST_CASE("A show that is still there when its next time begins", "[schedule]") {
    // issue #238. What it does at each check of the schedules, as { the next time begins, it plays, it is over }.
    RunningSchedule::NextTime show;
    CHECK_FALSE(show.Goes(false, true, false));
    CHECK_FALSE(show.Goes(false, false, true)); // over long before its off time
    CHECK_FALSE(show.Goes(false, false, false)); // paused

    SECTION("paused or put aside: it goes at once") {
        CHECK(show.Goes(true, false, false));
    }
    SECTION("over") {
        CHECK(show.Goes(true, false, true));
    }
    SECTION("its last song still plays: it goes after that") {
        CHECK_FALSE(show.Goes(true, true, false));
        CHECK_FALSE(show.Goes(false, true, false));
        CHECK_FALSE(show.Goes(false, false, false)); // paused in that song, or stopped by the user
        CHECK(show.Goes(false, false, true));
    }
    SECTION("paused in that song until the evening after") {
        CHECK_FALSE(show.Goes(true, true, false));
        CHECK_FALSE(show.Goes(false, false, false));
        CHECK(show.Goes(true, false, false));
    }
}

TEST_CASE("A paused or waiting show whose schedule is switched off ends at once", "[schedule]") {
    // as { hard stop, switched on, playing, already finishing }. A deleted schedule counts as switched off (issue #264).
    CHECK(RunningSchedule::EndsAtOnce(false, false, false, false)); // it would never finish its song, or come back later
    CHECK(RunningSchedule::EndsAtOnce(false, false, false, true));
    CHECK_FALSE(RunningSchedule::EndsAtOnce(false, false, true, false)); // plays: after its song
    CHECK_FALSE(RunningSchedule::EndsAtOnce(false, true, false, false)); // over its off time: it can go on later
    CHECK(RunningSchedule::EndsAtOnce(true, true, true, false));
    CHECK_FALSE(RunningSchedule::EndsAtOnce(true, true, true, true));
}

TEST_CASE("Next start looks further than a week ahead", "[schedule]") {
    Schedule s;
    A::Dates(s, D(1, 3, 2026), D(31, 3, 2026));
    A::Times(s, 19, 22);

    wxDateTime from = D(15, 1, 2026, 12, 0);
    CHECK(s.GetNextStartAfter(from) == D(1, 3, 2026, 19, 0));
    CHECK(s.GetNextStartAfter(D(1, 3, 2026, 19, 30)) == D(2, 3, 2026, 19, 0));
    CHECK(s.GetNextStartAfter(D(31, 3, 2026, 20, 0)) == wxDateTime((time_t)0)); // range over

    SECTION("only on Sundays") {
        A::DOW(s, "Sun");
        CHECK(s.GetNextStartAfter(from) == D(1, 3, 2026, 19, 0)); // 1 Mar 2026 is a Sunday
        CHECK(s.GetNextStartAfter(D(1, 3, 2026, 20, 0)) == D(8, 3, 2026, 19, 0));
    }

    SECTION("every year, next season most of a year away") {
        s.SetEveryYear(true);
        CHECK(s.GetNextStartAfter(D(1, 4, 2026, 12, 0)) == D(1, 3, 2027, 19, 0));
    }

    SECTION("disabled") {
        s.SetEnabled(false);
        CHECK(s.GetNextStartAfter(from) == wxDateTime((time_t)0));
    }
}

TEST_CASE("Next start of an every year schedule", "[schedule]") {
    const wxDateTime never((time_t)0);
    Schedule s;
    s.SetEveryYear(true);

    SECTION("a season within the year") {
        A::Dates(s, D(1, 10, 2020), D(31, 10, 2020));
        A::Times(s, 18, 22);
        CHECK(s.GetNextStartAfter(D(30, 9, 2026, 12)) == D(1, 10, 2026, 18));
        CHECK(s.GetNextStartAfter(D(1, 10, 2026, 17, 59)) == D(1, 10, 2026, 18));
        CHECK(s.GetNextStartAfter(D(1, 10, 2026, 18)) == D(2, 10, 2026, 18)); // after, not at
        CHECK(s.GetNextStartAfter(D(31, 10, 2026, 12)) == D(31, 10, 2026, 18));
        CHECK(s.GetNextStartAfter(D(31, 10, 2026, 18)) == D(1, 10, 2027, 18));
        CHECK(s.GetNextStartAfter(D(5, 11, 2026, 12)) == D(1, 10, 2027, 18));
        CHECK(s.GetNextStartAfter(D(31, 12, 2026, 23, 59)) == D(1, 10, 2027, 18));
        CHECK(s.GetNextStartAfter(D(1, 1, 2027)) == D(1, 10, 2027, 18));
    }
    SECTION("a season over New Year, past midnight") {
        A::Dates(s, D(28, 11, 2020), D(6, 1, 2021));
        A::Times(s, 20, 2);
        CHECK(s.GetNextStartAfter(D(31, 12, 2026, 23)) == D(1, 1, 2027, 20));
        CHECK(s.GetNextStartAfter(D(1, 1, 2027, 1)) == D(1, 1, 2027, 20));
        CHECK(s.GetNextStartAfter(D(6, 1, 2027, 21)) == D(28, 11, 2027, 20));
        CHECK(s.GetNextStartAfter(D(7, 1, 2027, 1)) == D(28, 11, 2027, 20)); // the last night still runs
        CHECK(s.GetNextStartAfter(D(1, 6, 2027)) == D(28, 11, 2027, 20));
    }
    SECTION("one night, New Year's Eve") {
        A::Dates(s, D(31, 12, 2020), D(31, 12, 2020));
        A::Times(s, 18, 1);
        CHECK(s.GetNextStartAfter(D(1, 1, 2027)) == D(31, 12, 2027, 18));
        CHECK(s.GetNextStartAfter(D(31, 12, 2026, 18)) == D(31, 12, 2027, 18));
    }
    SECTION("days of the week, nth days and skip dates") {
        A::Dates(s, D(1, 12, 2020), D(24, 12, 2020));
        A::Times(s, 17, 22);
        A::DOW(s, "Sun");
        CHECK(s.GetNextStartAfter(D(2, 2, 2026)) == D(6, 12, 2026, 17));
        CHECK(s.GetNextStartAfter(D(21, 12, 2026)) == D(5, 12, 2027, 17));
        A::DOW(s, "MonTueWedThuFriSatSun");
        s.SetSkipDates({ D(1, 12, 2020), D(2, 12, 2020) }); // on every year
        CHECK(s.GetNextStartAfter(D(2, 2, 2026)) == D(3, 12, 2026, 17));
        s.SetSkipDates({});
        s.SetNthDay(10);
        s.SetNthDayOffset(0); // 340th day of the year
        CHECK(s.GetNextStartAfter(D(25, 12, 2026)) == D(6, 12, 2027, 17));
    }
    SECTION("no start within the days looked at") {
        A::Dates(s, D(1, 10, 2020), D(31, 10, 2020));
        A::Times(s, 18, 22);
        CHECK(s.GetNextStartAfter(D(5, 11, 2026, 12), 329) == never); // 330 days away
        CHECK(s.GetNextStartAfter(D(5, 11, 2026, 12), 330) == D(1, 10, 2027, 18));
        s.SetNthDay(1000);
        s.SetNthDayOffset(999);
        CHECK(s.GetNextStartAfter(D(5, 11, 2026, 12)) == never);
        A::DOW(s, "");
        s.SetNthDay(1);
        CHECK(s.GetNextStartAfter(D(5, 11, 2026, 12)) == never);
    }
}

namespace {
// Compares GetNextStartAfter with a plain search that tries every single day. Asked over six years around two leap
// years: every 13 days, and on the days around New Year, the end of February and the first and last start of each season.
void CheckNextStarts(const Schedule& s) {
    const wxDateTime first = D(1, 1, 2023);
    const wxDateTime last = D(1, 1, 2029);
    std::vector<wxDateTime> starts;
    for (wxDateTime day = first; day < last + wxDateSpan::Days(400); day += wxDateSpan::Day()) {
        const wxDateTime start = A::StartOn(s, day);
        if (s.IsActiveAt(start)) starts.push_back(start);
    }
    std::vector<wxDateTime> edges;
    auto addEdge = [&](const wxDateTime& start) {
        for (int d = -2; d <= 2; ++d) edges.push_back(start.GetDateOnly() + wxDateSpan::Days(d));
    };
    for (size_t k = 1; k < starts.size(); ++k) {
        if ((starts[k] - starts[k - 1]).GetDays() > 20) {
            addEdge(starts[k - 1]);
            addEdge(starts[k]);
        }
    }

    int wrong = 0;
    auto check = [&](const wxDateTime& from, int maxDays) {
        const wxDateTime got = s.GetNextStartAfter(from, maxDays);
        const auto it = std::upper_bound(starts.begin(), starts.end(), from);
        const bool found = it != starts.end() && it->GetDateOnly() <= from.GetDateOnly() + wxDateSpan::Days(maxDays);
        const wxDateTime want = found ? *it : wxDateTime((time_t)0);
        if (got != want && ++wrong <= 3) {
            FAIL_CHECK("asked " << from.Format("%Y-%m-%d %H:%M").ToStdString() << ", " << maxDays << " days: " << got.Format("%Y-%m-%d %H:%M").ToStdString()
                                << " instead of " << want.Format("%Y-%m-%d %H:%M").ToStdString());
        }
    };
    int i = 0;
    for (wxDateTime day = first; day < last; day += wxDateSpan::Day(), ++i) {
        const int md = (day.GetMonth() + 1) * 100 + day.GetDay();
        const bool edge = md >= 1230 || md <= 102 || (md >= 227 && md <= 301) || std::find(edges.begin(), edges.end(), day) != edges.end();
        if (i % 13 != 0 && !edge) continue;
        check(day + wxTimeSpan::Hours(i % 24), 400);
        if (edge) {
            check(A::StartOn(s, day), 400); // the start itself doesn't count
            check(day + wxTimeSpan::Minutes(23 * 60 + 59), i % 380);
        }
    }
}

struct Season {
    wxDateTime start;
    wxDateTime end;
};
struct Filter {
    const char* dow;
    int nthDay;
    int nthDayOffset;
};

void CheckSeasons(const std::vector<Season>& seasons) {
    const std::vector<std::pair<const char*, const char*>> times = { { "18:00", "22:00" }, { "20:00", "02:00" }, { "19:00", "19:00" }, { "00:00", "00:00" }, { "sunset", "00:30" } };
    const std::vector<Filter> filters = { { "MonTueWedThuFriSatSun", 1, 0 }, { "FriSat", 1, 0 }, { "MonTueWedThuFriSatSun", 2, 0 }, { "MonTueWedThuFriSatSun", 7, 3 }, { "Sun", 3, 1 }, { "MonTueWedThuFriSatSun", 365, 40 } };
    size_t n = 0;
    for (const auto& season : seasons) {
        for (const auto& [on, off] : times) {
            const Filter& f = filters[n++ % filters.size()];
            Schedule s;
            A::Dates(s, season.start, season.end);
            s.SetEveryYear(true);
            s.SetStartTime(on);
            s.SetEndTime(off);
            A::DOW(s, f.dow);
            s.SetNthDay(f.nthDay);
            s.SetNthDayOffset(f.nthDayOffset);
            if (n % 4 == 0) s.SetSkipDates({ season.start, D(1, 1, 2020) });
            INFO(season.start.Format("%d %b").ToStdString() << " to " << season.end.Format("%d %b").ToStdString() << ", " << on << "-" << off << ", " << f.dow
                                                            << ", day " << f.nthDay << "/" << f.nthDayOffset);
            CheckNextStarts(s);
        }
    }
    SUCCEED();
}
} // namespace

TEST_CASE("Next start of an every year schedule is the one a day by day search finds", "[schedule]") {
    SECTION("fixed dates") {
        CheckSeasons({ { D(1, 10, 2020), D(31, 10, 2020) },
                       { D(28, 11, 2020), D(6, 1, 2021) },
                       { D(31, 12, 2020), D(31, 12, 2020) },
                       { D(1, 1, 2020), D(1, 1, 2020) },
                       { D(31, 12, 2020), D(1, 1, 2021) },
                       { D(1, 1, 2020), D(31, 12, 2020) },
                       { D(2, 1, 2020), D(1, 1, 2021) },
                       { D(15, 6, 2020), D(12, 6, 2021) },
                       { D(28, 2, 2021), D(1, 3, 2021) } });
    }
    SECTION("29 February") {
        // wxWidgets objects to that date in other years (issue #146); here only the two answers have to agree
        struct NoAsserts {
            wxAssertHandler_t old = wxSetAssertHandler(nullptr);
            ~NoAsserts() { wxSetAssertHandler(old); }
        } noAsserts;
        CheckSeasons({ { D(29, 2, 2020), D(29, 2, 2020) }, { D(29, 2, 2020), D(31, 3, 2020) }, { D(25, 11, 2019), D(29, 2, 2020) } });
    }
    SECTION("holidays") {
        struct Range {
            const char* start;
            int startOffset;
            const char* end;
            int endOffset;
        };
        for (const Range& r : std::vector<Range>{ { "thanksgiving_us", 1, "epiphany", 0 }, { "newyearsday", -5, "newyearsday", 3 }, { "easter", -2, "easter", 1 }, { "christmas", 10, "valentines", 0 }, { "newyearsday", -300, "newyearsday", -290 } }) {
            for (const auto& [on, off] : std::vector<std::pair<int, int>>{ { 18, 22 }, { 20, 2 } }) {
                Schedule s;
                A::Times(s, on, off);
                s.SetEveryYear(true);
                s.SetStartHoliday(r.start);
                s.SetStartHolidayOffset(r.startOffset);
                s.SetEndHoliday(r.end);
                s.SetEndHolidayOffset(r.endOffset);
                INFO(r.start << " " << r.startOffset << " to " << r.end << " " << r.endOffset << " at " << on);
                CheckNextStarts(s);
            }
        }
        SUCCEED();
    }
}

TEST_CASE("Between two seasons the days are skipped, not tried one by one", "[schedule]") {
    // issue #157: with many schedules, trying hundreds of days for each held up the lights
    Schedule s;
    A::Dates(s, D(1, 10, 2020), D(31, 10, 2020));
    A::Times(s, 18, 22);
    s.SetEveryYear(true);

    CHECK(s.GetNextStartAfter(D(1, 11, 2026)) == D(1, 10, 2027, 18));
    CHECK(A::DaysTried(s, D(1, 11, 2026)) == 3); // the day asked about, New Year's Day and the day it starts
    CHECK(A::DaysTried(s, D(5, 10, 2026)) == 1);
    A::Dates(s, D(28, 11, 2020), D(6, 1, 2021));
    CHECK(A::DaysTried(s, D(7, 1, 2027)) == 2); // over New Year
    A::Dates(s, D(1, 10, 2020), D(31, 10, 2020));

    // no day of a season is left out
    CHECK(A::NextDayToTry(s, D(30, 9, 2027)) == D(1, 10, 2027));
    CHECK(A::NextDayToTry(s, D(1, 10, 2027)) == D(2, 10, 2027));
    CHECK(A::NextDayToTry(s, D(31, 10, 2027)) == D(1, 11, 2027));

    s.SetEveryYear(false); // GetNextStartAfter keeps to the dates of these itself
    CHECK(A::NextDayToTry(s, D(1, 11, 2026)) == D(2, 11, 2026));
}

TEST_CASE("Looking ahead doesn't make the schedule active", "[schedule]") {
    // a season starting next month: it isn't active now
    wxDateTime start = wxDateTime::Today() + wxDateSpan::Days(30);
    Schedule s;
    A::Dates(s, start, start + wxDateSpan::Days(10));
    A::Times(s, 19, 22);

    wxDateTime next = s.GetNextTriggerDateTime();
    CHECK(next == D(start.GetDay(), start.GetMonth() + 1, start.GetYear(), 19, 0));
    CHECK_FALSE(s.IsActive());
}

TEST_CASE("The text for the next run follows from its time", "[schedule]") {
    Schedule s;
    A::Times(s, 19, 22);
    A::ActiveAt(s, D(1, 6, 2026, 12));
    CHECK(s.GetNextTriggerTime(D(1, 6, 2026, 19, 5)) == "2026-06-01 19:05");
    CHECK(s.GetNextTriggerTime(wxDateTime((time_t)0)) == "Never");
    A::ActiveAt(s, D(1, 6, 2026, 20));
    CHECK(s.GetNextTriggerTime(D(1, 6, 2026, 20)) == "NOW!");

    // without a time it works that out itself, also that the schedule is no longer on
    s.SetEnabled(false);
    CHECK(s.GetNextTriggerTime() == "Never");
}

TEST_CASE("One update of the window works the next run of a schedule out once", "[schedule]") {
    // seasons starting next month, so that neither is active now
    const wxDateTime start = wxDateTime::Today() + wxDateSpan::Days(30);
    Schedule a;
    Schedule b;
    for (Schedule* s : { &a, &b }) A::Dates(*s, start, start + wxDateSpan::Days(10));
    A::Times(a, 19, 22);
    A::Times(b, 20, 22);
    const wxDateTime at19 = D(start.GetDay(), start.GetMonth() + 1, start.GetYear(), 19);
    const wxDateTime at20 = D(start.GetDay(), start.GetMonth() + 1, start.GetYear(), 20);

    NextTriggers update;
    CHECK(update.Get(&a) == at19);
    CHECK(update.Get(&b) == at20);

    // the same answer for all of the update, but the next update sees what was edited
    A::Times(a, 21, 22);
    b.SetEnabled(false);
    CHECK(update.Get(&a) == at19);
    CHECK(update.Get(&b) == at20);
    NextTriggers next;
    CHECK(next.Get(&a) == at19 + wxTimeSpan::Hours(2));
    CHECK(next.Get(&b) == wxDateTime((time_t)0)); // none
}

TEST_CASE("Fire every N minutes fires at the start time", "[schedule]") {
    const wxDateTime now = wxDateTime::Now(); // read once, as a new minute can begin during the test
    Schedule s;
    s.SetStartTime(now.Format("%H:%M").ToStdString());
    s.SetFireFrequency("Fire every 30 minutes");
    CHECK(s.ShouldFire(now));

    s.DidFire(now);
    CHECK_FALSE(s.ShouldFire(now)); // not again straight away

    Schedule copy(s); // a running schedule is a copy and must remember when it last fired
    CHECK_FALSE(copy.ShouldFire(now));
}

TEST_CASE("Only a repeating schedule fires again in its time window", "[schedule]") {
    const wxDateTime now = wxDateTime::Now(); // read once, as a new minute can begin during the test
    Schedule s;
    s.SetStartTime(now.Format("%H:%M").ToStdString());

    // "Fire once" always says it should fire: that only counts for a schedule that isn't active yet. One that has
    // finished must not hold back the song queue for the rest of its window.
    s.SetFireFrequency("Fire once");
    CHECK(s.ShouldFire(now));
    CHECK_FALSE(s.ShouldFireAgain(now));

    s.SetFireFrequency("Fire every 30 minutes");
    CHECK(s.ShouldFireAgain(now));
    s.DidFire(now);
    CHECK_FALSE(s.ShouldFireAgain(now)); // it waits for the next half hour
}

TEST_CASE("Repeating schedules keep to their times after a firing", "[schedule]") {
    // The times are counted from the on time. CheckSchedule calls DidFire when the schedule fires and starts its
    // playlist, even if the playlist then has to wait (a graceful interruption letting the playing step finish, or a
    // higher priority schedule playing).
    Schedule s;
    A::Times(s, 19, 21);
    s.SetFireFrequency("Fire every hour");

    // a new schedule's last firing is two hours before the real time, so give it a fixed one: the real one came
    // after 19:00 on 4 Dec 2026 once that day had passed, and the schedule then never fired
    REQUIRE(s.ShouldFireAt(D(4, 12, 2026, 19, 0), D(4, 12, 2026, 17, 0)));
    s.DidFire(D(4, 12, 2026, 19, 0));
    CHECK(A::LastFired(s) == D(4, 12, 2026, 19, 0));
    CHECK_FALSE(s.ShouldFireAt(D(4, 12, 2026, 19, 3), A::LastFired(s)));
    CHECK(s.ShouldFireAt(D(4, 12, 2026, 20, 0), A::LastFired(s)));

    SECTION("every 15 minutes") {
        s.SetFireFrequency("Fire every 15 minutes");
        s.DidFire(D(4, 12, 2026, 19, 15));
        CHECK_FALSE(s.ShouldFireAt(D(4, 12, 2026, 19, 25), A::LastFired(s)));
        CHECK(s.ShouldFireAt(D(4, 12, 2026, 19, 30), A::LastFired(s)));
    }
}

namespace {
std::string Ymd(const wxDateTime& d) {
    return d.Format("%Y-%m-%d").ToStdString();
}

std::string Attr(wxXmlNode* n, const char* name) {
    return n->GetAttribute(name, "(none)").ToStdString();
}
} // namespace

TEST_CASE("One off season from the day after Thanksgiving to Epiphany", "[schedule][holidays]") {
    auto n = Node({ { "Enabled", "TRUE" },
                    { "StartDate", "2026-11-27" },
                    { "EndDate", "2027-01-06" },
                    { "StartHoliday", "thanksgiving_us" },
                    { "StartHolidayOffset", "1" },
                    { "EndHoliday", "epiphany" },
                    { "StartTime", "19:00" },
                    { "EndTime", "22:00" } });
    Schedule s(n.get());
    CHECK(s.GetStartHoliday() == "thanksgiving_us");
    CHECK(s.GetStartHolidayOffset() == 1);
    CHECK(s.GetEndHoliday() == "epiphany");
    CHECK(s.GetEndHolidayOffset() == 0);
    CHECK(Ymd(s.GetEffectiveStartDate()) == "2026-11-27");
    CHECK(Ymd(s.GetEffectiveEndDate()) == "2027-01-06");

    CHECK_FALSE(A::ActiveAt(s, D(26, 11, 2026, 20, 0))); // Thanksgiving itself
    CHECK(A::ActiveAt(s, D(27, 11, 2026, 20, 0)));
    CHECK(A::ActiveAt(s, D(6, 1, 2027, 20, 0)));
    CHECK_FALSE(A::ActiveAt(s, D(7, 1, 2027, 20, 0)));
    CHECK_FALSE(A::ActiveAt(s, D(27, 11, 2027, 20, 0))); // one off: not next year
    CHECK(s.GetNextStartAfter(D(1, 11, 2026)) == D(27, 11, 2026, 19, 0));

    SECTION("an end holiday stored before the start belongs to the next year") {
        auto n2 = Node({ { "StartDate", "2026-11-27" }, { "EndDate", "2026-01-06" },
                         { "StartHoliday", "thanksgiving_us" }, { "StartHolidayOffset", "1" }, { "EndHoliday", "epiphany" } });
        Schedule s2(n2.get());
        CHECK(Ymd(s2.GetEffectiveEndDate()) == "2027-01-06");
    }

    SECTION("an unknown holiday falls back to the stored date") {
        s.SetStartHoliday("nosuchday");
        CHECK(Ymd(s.GetEffectiveStartDate()) == "2026-11-27");
    }
}

TEST_CASE("Holiday offset across New Year is stable over saves", "[schedule][holidays]") {
    SECTION("forwards: Christmas + 10 days") {
        auto n = Node({ { "StartDate", "2027-01-04" }, { "EndDate", "2027-01-31" },
                        { "StartHoliday", "christmas" }, { "StartHolidayOffset", "10" } });
        auto s = std::make_unique<Schedule>(n.get());
        for (int i = 0; i < 3; ++i) {
            CAPTURE(i);
            CHECK(Ymd(s->GetEffectiveStartDate()) == "2027-01-04");
            std::unique_ptr<wxXmlNode> saved(s->Save());
            CHECK(Attr(saved.get(), "StartDate") == "2027-01-04");
            s = std::make_unique<Schedule>(saved.get());
        }
    }

    SECTION("backwards: New Year's Day - 5 days") {
        auto n = Node({ { "StartDate", "2026-12-27" }, { "EndDate", "2027-01-31" },
                        { "StartHoliday", "newyearsday" }, { "StartHolidayOffset", "-5" } });
        auto s = std::make_unique<Schedule>(n.get());
        for (int i = 0; i < 3; ++i) {
            CAPTURE(i);
            CHECK(Ymd(s->GetEffectiveStartDate()) == "2026-12-27");
            std::unique_ptr<wxXmlNode> saved(s->Save());
            CHECK(Attr(saved.get(), "StartDate") == "2026-12-27");
            s = std::make_unique<Schedule>(saved.get());
        }
    }
}

TEST_CASE("Every year season spanning the year end follows the holidays", "[schedule][holidays]") {
    Schedule s;
    A::Times(s, 19, 22);
    s.SetEveryYear(true);
    s.SetStartHoliday("thanksgiving_us");
    s.SetStartHolidayOffset(1);
    s.SetEndHoliday("epiphany");

    CHECK(A::ActiveAt(s, D(27, 11, 2026, 20, 0)));       // Black Friday 2026
    CHECK(A::ActiveAt(s, D(3, 1, 2027, 20, 0)));         // into the new year
    CHECK(A::ActiveAt(s, D(6, 1, 2027, 20, 0)));
    CHECK_FALSE(A::ActiveAt(s, D(7, 1, 2027, 20, 0)));
    CHECK_FALSE(A::ActiveAt(s, D(25, 11, 2027, 20, 0))); // Thanksgiving 2027
    CHECK(A::ActiveAt(s, D(26, 11, 2027, 20, 0)));       // the day after moves with it
    CHECK(A::ActiveAt(s, D(3, 1, 2028, 20, 0)));
    CHECK_FALSE(A::ActiveAt(s, D(26, 11, 2026, 20, 0)));

    CHECK(s.GetNextStartAfter(D(1, 6, 2027)) == D(26, 11, 2027, 19, 0));

    wxDateTime start;
    wxDateTime end;
    A::Season(s, D(2, 1, 2027), start, end); // in a season: that season
    CHECK(Ymd(start) == "2026-11-27");
    CHECK(Ymd(end) == "2027-01-06");
    A::Season(s, D(1, 6, 2027), start, end); // between seasons: the next one
    CHECK(Ymd(start) == "2027-11-26");
    CHECK(Ymd(end) == "2028-01-06");
}

TEST_CASE("Every year season whose offset starts it the year before its holiday", "[schedule][holidays]") {
    // 27 Dec - 4 Jan, both relative to New Year's Day: the season for 2027 starts in December 2026
    Schedule s;
    A::Times(s, 19, 22);
    s.SetEveryYear(true);
    s.SetStartHoliday("newyearsday");
    s.SetStartHolidayOffset(-5);
    s.SetEndHoliday("newyearsday");
    s.SetEndHolidayOffset(3);

    CHECK_FALSE(A::ActiveAt(s, D(26, 12, 2026, 20, 0)));
    CHECK(A::ActiveAt(s, D(27, 12, 2026, 20, 0)));
    CHECK(A::ActiveAt(s, D(31, 12, 2026, 20, 0)));
    CHECK(A::ActiveAt(s, D(4, 1, 2027, 20, 0)));
    CHECK_FALSE(A::ActiveAt(s, D(5, 1, 2027, 20, 0)));
    CHECK(s.GetNextStartAfter(D(1, 12, 2026)) == D(27, 12, 2026, 19, 0));
}

TEST_CASE("Holiday settings round trip and old files are unchanged", "[schedule][holidays]") {
    SECTION("a file without holidays writes no holiday attributes") {
        auto n = Node({ { "StartDate", "2024-11-29" }, { "EndDate", "2025-01-06" }, { "EveryYear", "TRUE" } });
        Schedule s(n.get());
        std::unique_ptr<wxXmlNode> saved(s.Save());
        CHECK(Attr(saved.get(), "StartDate") == "2024-11-29");
        CHECK(Attr(saved.get(), "EndDate") == "2025-01-06");
        for (const char* a : { "StartHoliday", "StartHolidayOffset", "EndHoliday", "EndHolidayOffset" }) {
            CAPTURE(a);
            CHECK(Attr(saved.get(), a) == "(none)");
        }
    }

    SECTION("holiday settings survive a save") {
        Schedule s;
        A::Dates(s, D(27, 11, 2026), D(6, 1, 2027));
        s.SetStartHoliday("thanksgiving_us");
        s.SetStartHolidayOffset(1);
        s.SetEndHoliday("epiphany");
        std::unique_ptr<wxXmlNode> saved(s.Save());
        CHECK(Attr(saved.get(), "StartHoliday") == "thanksgiving_us");
        CHECK(Attr(saved.get(), "StartHolidayOffset") == "1");
        CHECK(Attr(saved.get(), "EndHoliday") == "epiphany");
        CHECK(Attr(saved.get(), "EndHolidayOffset") == "(none)"); // 0 isn't written
        // the resolved dates, for versions that don't know about holidays
        CHECK(Attr(saved.get(), "StartDate") == "2026-11-27");
        CHECK(Attr(saved.get(), "EndDate") == "2027-01-06");

        Schedule r(saved.get());
        CHECK(r.GetStartHoliday() == "thanksgiving_us");
        CHECK(r.GetStartHolidayOffset() == 1);
        CHECK(r.GetEndHoliday() == "epiphany");

        Schedule copy(r);
        CHECK(copy.GetStartHoliday() == "thanksgiving_us");
        CHECK(copy.GetStartHolidayOffset() == 1);
        CHECK(copy.GetEndHoliday() == "epiphany");
    }
}

TEST_CASE("Skip dates", "[schedule]") {
    // 17:00 - 00:30 every night in December 2026
    Schedule s;
    A::Dates(s, D(1, 12, 2026), D(31, 12, 2026));
    A::Times(s, 17, 0);
    s.SetEndTime("00:30");
    s.SetSkipDates({ D(24, 12, 2026), D(10, 12, 2026, 13, 45) });
    REQUIRE(s.GetSkipDates().size() == 2);
    CHECK(s.GetSkipDates()[0] == D(10, 12, 2026)); // dates only, sorted

    CHECK(A::ActiveAt(s, D(23, 12, 2026, 20, 0)));
    CHECK(A::ActiveAt(s, D(24, 12, 2026, 0, 15)));       // the 23rd's night, after midnight
    CHECK_FALSE(A::ActiveAt(s, D(24, 12, 2026, 20, 0))); // skipped
    CHECK_FALSE(A::ActiveAt(s, D(25, 12, 2026, 0, 15))); // the skipped night after midnight
    CHECK(A::ActiveAt(s, D(25, 12, 2026, 20, 0)));
    CHECK_FALSE(A::ActiveAt(s, D(10, 12, 2026, 20, 0)));

    CHECK(s.GetNextStartAfter(D(24, 12, 2026, 12, 0)) == D(25, 12, 2026, 17, 0));

    SECTION("every year uses only the month and day") {
        s.SetEveryYear(true);
        CHECK_FALSE(A::ActiveAt(s, D(24, 12, 2027, 20, 0)));
        CHECK_FALSE(A::ActiveAt(s, D(25, 12, 2027, 0, 15)));
        CHECK(A::ActiveAt(s, D(23, 12, 2027, 20, 0)));
    }

    SECTION("one off skip dates only apply to that year") {
        A::Dates(s, D(1, 12, 2026), D(31, 12, 2027));
        CHECK(A::ActiveAt(s, D(24, 12, 2027, 20, 0)));
    }
}

TEST_CASE("Parsing skip dates", "[schedule]") {
    std::vector<wxDateTime> dates;
    CHECK(Schedule::ParseSkipDates("2026-12-24, 2026-12-31;2027-01-01", dates));
    REQUIRE(dates.size() == 3);
    CHECK(Ymd(dates[2]) == "2027-01-01");

    dates.clear();
    CHECK_FALSE(Schedule::ParseSkipDates("2026-12-24,christmas,2026-13-01", dates));
    CHECK(dates.size() == 1); // the good one is kept

    dates.clear();
    CHECK(Schedule::ParseSkipDates("", dates));
    CHECK(dates.empty());
}

TEST_CASE("Skip dates and stop at end of loop round trip", "[schedule]") {
    auto n = Node({ { "StartDate", "2026-12-01" }, { "EndDate", "2026-12-31" },
                    { "SkipDates", "2026-12-31, 2026-12-24" }, { "StopAtEndOfLoop", "TRUE" } });
    Schedule s(n.get());
    CHECK_FALSE(s.IsDirty());
    CHECK(s.IsStopAtEndOfLoop());
    CHECK_FALSE(s.IsHardStop());
    CHECK(s.GetSkipDatesAsString() == "2026-12-24,2026-12-31");

    std::unique_ptr<wxXmlNode> saved(s.Save());
    CHECK(Attr(saved.get(), "StopAtEndOfLoop") == "TRUE");
    CHECK(Attr(saved.get(), "SkipDates") == "2026-12-24,2026-12-31");
    CHECK(Attr(saved.get(), "HardStop") == "(none)");

    Schedule r(saved.get());
    CHECK(r.IsStopAtEndOfLoop());
    CHECK(r.GetSkipDates() == s.GetSkipDates());

    Schedule copy(r);
    CHECK(copy.IsStopAtEndOfLoop());
    CHECK(copy.GetSkipDates() == s.GetSkipDates());

    r.ClearDirty();
    r.SetSkipDates({ D(31, 12, 2026), D(24, 12, 2026) }); // same dates, other order
    CHECK_FALSE(r.IsDirty());
    r.SetStopAtEndOfLoop(false);
    CHECK(r.IsDirty());
}

TEST_CASE("Old files keep their hard stop and gain no new attributes", "[schedule]") {
    auto n = Node({ { "StartDate", "2026-12-01" }, { "EndDate", "2026-12-31" }, { "HardStop", "TRUE" } });
    Schedule s(n.get());
    CHECK(s.IsHardStop());
    CHECK_FALSE(s.IsStopAtEndOfLoop());
    CHECK(s.GetSkipDates().empty());

    std::unique_ptr<wxXmlNode> saved(s.Save());
    CHECK(Attr(saved.get(), "HardStop") == "TRUE");
    for (const char* a : { "StopAtEndOfLoop", "SkipDates" }) {
        CAPTURE(a);
        CHECK(Attr(saved.get(), a) == "(none)");
    }
}

TEST_CASE("Dawn and dusk save as sunrise and sunset with a twilight flag", "[schedule][location]") {
    SECTION("round trip") {
        auto n = Node({ { "StartTime", "sunrise" }, { "StartTwilight", "TRUE" }, { "EndTime", "SUNSET" }, { "EndTwilight", "TRUE" } });
        Schedule s(n.get());
        CHECK(s.GetStartTimeAsString() == "dawn");
        CHECK(s.GetEndTimeAsString() == "dusk");

        std::unique_ptr<wxXmlNode> saved(s.Save());
        // what an older version reads: sunrise and sunset
        CHECK(Attr(saved.get(), "StartTime") == "sunrise");
        CHECK(Attr(saved.get(), "EndTime") == "sunset");
        CHECK(Attr(saved.get(), "StartTwilight") == "TRUE");
        CHECK(Attr(saved.get(), "EndTwilight") == "TRUE");

        Schedule back(saved.get());
        CHECK(back.GetStartTimeAsString() == "dawn");
        CHECK(back.GetEndTimeAsString() == "dusk");
    }
    SECTION("old files and sunrise/sunset gain no flag") {
        auto n = Node({ { "StartTime", "sunset" }, { "EndTime", "sunup" } });
        Schedule s(n.get());
        CHECK(s.GetStartTimeAsString() == "sunset");
        CHECK(s.GetEndTimeAsString() == "sunup");
        std::unique_ptr<wxXmlNode> saved(s.Save());
        CHECK(Attr(saved.get(), "StartTwilight") == "(none)");
        CHECK(Attr(saved.get(), "EndTwilight") == "(none)");
    }
    SECTION("the flag means nothing on a clock time") {
        auto n = Node({ { "StartTime", "18:30" }, { "StartTwilight", "TRUE" } });
        Schedule s(n.get());
        CHECK(s.GetStartTimeAsString() == "18:30");
        std::unique_ptr<wxXmlNode> saved(s.Save());
        CHECK(Attr(saved.get(), "StartTwilight") == "(none)");
    }
    SECTION("typed in") {
        Schedule s;
        s.SetStartTime("Dusk");
        s.SetEndTime("DAWN");
        CHECK(s.GetStartTimeAsString() == "dusk");
        CHECK(s.GetEndTimeAsString() == "dawn");
        CHECK(Schedule::IsSunTime("dusk"));
        CHECK_FALSE(Schedule::IsSunTime("19:00"));
    }
}

TEST_CASE("Dusk at a custom location", "[schedule][location]") {
    // Reykjavik: the nearest listed city is far away, so this only works with the custom location
    ShowLocation reykjavik;
    reykjavik.custom = true;
    reykjavik.latitude = 64.1466;
    reykjavik.longitude = -21.9426;
    struct Restore {
        ~Restore() { Schedule::SetLocation(ShowLocation()); } // back to Sydney for the other tests
    } restore;
    Schedule::SetLocation(reykjavik);

    const wxDateTime day = D(21, 12, 2026);
    const wxDateTime dusk = City::GetSunTime(reykjavik.latitude, reykjavik.longitude, day, City::SunEvent::Dusk);
    const wxDateTime sunset = City::GetSunTime(reykjavik.latitude, reykjavik.longitude, day, City::SunEvent::Sunset);
    // the times are in this computer's time zone
    if (dusk.GetHour() < 4 || dusk.GetHour() > 21 || sunset > dusk) {
        SKIP("dusk in this time zone is too close to midnight for this test");
    }
    const wxDateTime sydneySunset = City::GetCity("Sydney")->GetSunset(day);
    CHECK_FALSE(sydneySunset.IsEqualUpTo(dusk, wxTimeSpan(0, 30)));

    Schedule s;
    A::Dates(s, D(1, 11, 2026), D(31, 1, 2027));
    s.SetStartTime("dusk");
    s.SetEndTime("23:30");
    CHECK_FALSE(A::ActiveAt(s, sunset));
    CHECK_FALSE(A::ActiveAt(s, dusk - wxTimeSpan(0, 2)));
    CHECK(A::ActiveAt(s, dusk + wxTimeSpan(0, 1)));

    // "add n minutes" moves a sun based off time by its offset, dusk included
    s.SetStartTime((dusk - wxTimeSpan(3, 0)).Format("%H:%M").ToStdString());
    s.SetEndTime("dusk");
    CHECK(A::ActiveAt(s, dusk - wxTimeSpan(0, 5)));
    CHECK_FALSE(A::ActiveAt(s, dusk + wxTimeSpan(0, 15)));
    s.AddMinsToEndTime(30);
    CHECK(A::ActiveAt(s, dusk + wxTimeSpan(0, 15)));
    CHECK_FALSE(A::ActiveAt(s, dusk + wxTimeSpan(0, 45)));
}

TEST_CASE("Commands match a schedule's name without regard to case", "[schedule]") {
    // issue #110: Activate/Deactivate specified schedule matched case-sensitively, unlike Restart named schedule
    Schedule s;
    s.SetName("Evening Show");
    CHECK(s.IsNamed("Evening Show"));
    CHECK(s.IsNamed("evening show"));
    CHECK(s.IsNamed("EVENING SHOW"));
    CHECK_FALSE(s.IsNamed("Evening"));
    CHECK_FALSE(s.IsNamed(""));
    // "id:<id>" is decoded to the name before it gets here
    CHECK_FALSE(s.IsNamed("id:" + std::to_string(s.GetId())));
}

TEST_CASE("Next fire time every 90 minutes past midnight", "[schedule]") {
    // issue #93: after midnight it was counted from the coming night's start
    Schedule s;
    A::Times(s, 23, 3);
    s.SetFireFrequency("Fire every 90 minutes");
    CHECK(s.GetNextFireTime(D(4, 12, 2026, 23, 0)) == D(5, 12, 2026, 0, 30));
    CHECK(s.GetNextFireTime(D(5, 12, 2026, 0, 10)) == D(5, 12, 2026, 0, 30));
    CHECK(s.GetNextFireTime(D(5, 12, 2026, 0, 30)) == D(5, 12, 2026, 2, 0));
    CHECK(s.GetNextFireTime(D(5, 12, 2026, 2, 15)) == D(5, 12, 2026, 3, 30)); // past the end: shown as Done

    // a window within the day, and other frequencies, are as they were
    A::Times(s, 18, 22);
    CHECK(s.GetNextFireTime(D(4, 12, 2026, 20, 0)) == D(4, 12, 2026, 21, 0));
    A::Times(s, 23, 3);
    s.SetFireFrequency("Fire every 30 minutes");
    CHECK(s.GetNextFireTime(D(5, 12, 2026, 0, 10)) == D(5, 12, 2026, 0, 30));
}

TEST_CASE("Every Nth day keeps its pattern over New Year", "[schedule]") {
    // issue #92: the count restarted on 1 January
    for (bool everyYear : { true, false }) {
        for (int offset : { 0, 1 }) {
            Schedule s;
            A::Dates(s, D(20, 11, 2025), D(15, 1, 2026));
            A::Times(s, 19, 1);
            s.SetEveryYear(everyYear);
            s.SetNthDay(2);
            s.SetNthDayOffset(offset);
            INFO("every year " << everyYear << " offset " << offset);
            // up to New Year the nights are the ones they always were (day of the year % n)
            CHECK(A::OkNthDay(s, D(20, 11, 2025)) == (D(20, 11, 2025).GetDayOfYear() % 2 == offset));
            for (wxDateTime d = D(20, 11, 2025); d < D(15, 1, 2026); d += wxDateSpan::Day()) {
                INFO(d.FormatISODate().ToStdString());
                CHECK(A::OkNthDay(s, d) != A::OkNthDay(s, d + wxDateSpan::Day()));
                CHECK(A::ActiveAt(s, d + wxTimeSpan(20)) == A::OkNthDay(s, d));
            }
        }
    }

    // the date the dialog shows: before the season, its first matching night
    Schedule s;
    A::Dates(s, D(20, 11, 2025), D(15, 1, 2026));
    s.SetEveryYear(true);
    s.SetNthDay(2);
    CHECK(s.GetNextNthDay(D(1, 9, 2025, 15, 0)) == "2025-11-20"); // day 324
    CHECK(s.GetNextNthDay(D(31, 12, 2025, 15, 0)) == "2026-01-01");
    s.SetNthDay(1);
    CHECK(s.GetNextNthDay(D(31, 12, 2025, 15, 0)) == "2025-12-31");
}

TEST_CASE("End time shown for a window past midnight", "[schedule]") {
    // issue #91: after midnight it was a day late
    Schedule s;
    A::Dates(s, D(1, 12, 2026), D(31, 12, 2026));
    A::Times(s, 19, 1);
    REQUIRE(A::ActiveAt(s, D(5, 12, 2026, 20, 0)));
    CHECK(s.GetNextEndTime(D(5, 12, 2026, 20, 0)) == "2026-12-06 01:00");
    REQUIRE(A::ActiveAt(s, D(6, 12, 2026, 0, 30)));
    CHECK(s.GetNextEndTime(D(6, 12, 2026, 0, 30)) == "2026-12-06 01:00");
    A::Times(s, 18, 22);
    REQUIRE(A::ActiveAt(s, D(5, 12, 2026, 20, 0)));
    CHECK(s.GetNextEndTime(D(5, 12, 2026, 20, 0)) == "2026-12-05 22:00");
    A::Times(s, 18, 18); // all day
    REQUIRE(A::ActiveAt(s, D(5, 12, 2026, 20, 0)));
    CHECK(s.GetNextEndTime(D(5, 12, 2026, 20, 0)) == "2026-12-31 18:00");
}

TEST_CASE("How late a schedule starts its playlist", "[schedule]") {
    // issue #90: repeating schedules were timed from the start of the window
    Schedule s;
    A::Times(s, 19, 23);
    auto late = [&s](const wxDateTime& now) { return s.GetTimeSinceDue(now).GetSeconds().ToLong(); };
    s.SetFireFrequency("Fire once");
    CHECK(late(D(4, 12, 2026, 21, 20)) == 140 * 60);
    s.SetFireFrequency("Fire every hour");
    CHECK(late(D(4, 12, 2026, 22, 0)) == 0);
    CHECK(late(D(4, 12, 2026, 22, 0) + wxTimeSpan::Seconds(20)) == 20);
    s.SetFireFrequency("Fire every 90 minutes");
    CHECK(late(D(4, 12, 2026, 22, 0)) == 0);
    s.SetFireFrequency("Fire every 15 minutes");
    CHECK(late(D(4, 12, 2026, 20, 45)) == 0);
    A::Times(s, 23, 3);
    s.SetFireFrequency("Fire every 90 minutes");
    CHECK(late(D(5, 12, 2026, 2, 0)) == 0);
}

TEST_CASE("Every 90 minutes fires only at its own times when started late", "[schedule]") {
    Schedule s;
    A::Times(s, 19, 23);
    s.SetFireFrequency("Fire every 90 minutes");
    const wxDateTime before = D(4, 12, 2026, 12, 0);
    CHECK(s.ShouldFireAt(D(4, 12, 2026, 19, 0), before));
    CHECK(s.ShouldFireAt(D(4, 12, 2026, 20, 30), before));
    CHECK_FALSE(s.ShouldFireAt(D(4, 12, 2026, 21, 30), before));
    CHECK(s.ShouldFireAt(D(4, 12, 2026, 22, 0), before));
    A::Times(s, 23, 3);
    CHECK(s.ShouldFireAt(D(5, 12, 2026, 0, 30), before));
    CHECK_FALSE(s.ShouldFireAt(D(5, 12, 2026, 1, 30), before));
}

TEST_CASE("A firing recorded some seconds late doesn't cost the next one", "[schedule]") {
    // issue #135: the first song took a moment to open, or xSchedule was started some seconds into the minute
    Schedule s;
    A::Times(s, 19, 23);
    for (const auto& [frequency, minutes] : std::vector<std::pair<std::string, int>>{
             { "Fire every 5 minutes", 5 }, { "Fire every 10 minutes", 10 }, { "Fire every 15 minutes", 15 }, { "Fire every 20 minutes", 20 },
             { "Fire every 30 minutes", 30 }, { "Fire every hour", 60 }, { "Fire every 90 minutes", 90 } }) {
        s.SetFireFrequency(frequency);
        const wxDateTime slot = D(4, 12, 2026, 19, 0);
        const wxDateTime next = slot + wxTimeSpan::Minutes(minutes);
        for (int late : { 0, 1, 20, 59 }) {
            INFO(frequency << ", fired " << late << " s into the minute");
            const wxDateTime fired = slot + wxTimeSpan::Seconds(late);
            CHECK(s.ShouldFireAt(fired, D(4, 12, 2026, 12, 0)));
            CHECK_FALSE(s.ShouldFireAt(slot + wxTimeSpan::Seconds(59), fired)); // once a slot
            CHECK_FALSE(s.ShouldFireAt(slot + wxTimeSpan::Minutes(1), fired));
            CHECK_FALSE(s.ShouldFireAt(next - wxTimeSpan::Seconds(1), fired));
            CHECK(s.ShouldFireAt(next, fired));
            CHECK(s.ShouldFireAt(next + wxTimeSpan::Seconds(30), fired));
            CHECK_FALSE(s.ShouldFireAt(next + wxTimeSpan::Minutes(1), fired));
        }
    }
}

TEST_CASE("Repeating schedules fire once for each of their times", "[schedule]") {
    // checked every 20 seconds through every night with a clock change in this computer's time zone, and one without
    Schedule s;
    A::Times(s, 19, 5);
    for (wxDateTime day = D(1, 1, 2027); day < D(1, 1, 2028); day += wxDateSpan::Day()) {
        const bool changedToday = day + wxTimeSpan::Hours(19) != D(day.GetDay(), day.GetMonth() + 1, 2027, 19, 0);
        const wxDateTime tomorrow = day + wxDateSpan::Day();
        const bool changeTonight = tomorrow + wxTimeSpan::Hours(5) != D(tomorrow.GetDay(), tomorrow.GetMonth() + 1, tomorrow.GetYear(), 5, 0);
        if (changedToday || (!changeTonight && day != D(1, 6, 2027))) continue;
        for (const auto& [frequency, minutes] : std::vector<std::pair<std::string, int>>{ { "Fire every 5 minutes", 5 }, { "Fire every hour", 60 }, { "Fire every 90 minutes", 90 } }) {
            s.SetFireFrequency(frequency);
            INFO(frequency << ", night of " << day.FormatISODate().ToStdString());
            const wxDateTime start = day + wxTimeSpan::Hours(19);
            const wxDateTime end = D(tomorrow.GetDay(), tomorrow.GetMonth() + 1, tomorrow.GetYear(), 5, 0);
            wxDateTime last = day;
            int fired = 0;
            for (wxDateTime t = start + wxTimeSpan::Seconds(5); t < end; t += wxTimeSpan::Seconds(20)) {
                if (!s.ShouldFireAt(t, last)) continue;
                if (t != start + wxTimeSpan::Minutes(fired * minutes) + wxTimeSpan::Seconds(5)) FAIL_CHECK("at " << t.FormatISOCombined(' ').ToStdString());
                last = t;
                ++fired;
            }
            CHECK(fired == ((end - start).GetMinutes() + minutes - 1) / minutes);
        }
    }
}

TEST_CASE("A repeating schedule from sunset keeps its times after midnight", "[schedule][location]") {
    // issue #148: after midnight the times were counted from the coming evening's sunset
    struct Restore {
        ~Restore() { Schedule::SetLocation(ShowLocation()); }
    } restore;
    // a place where the sun sets in the evening of this computer's time zone
    ShowLocation place;
    place.custom = true;
    place.latitude = 40.7;
    place.longitude = (D(15, 11, 2026).FromTimezone(wxDateTime::UTC) - D(15, 11, 2026)).GetMinutes() / 4.0;
    Schedule::SetLocation(place);

    Schedule s;
    s.SetStartTime("sunset");
    s.SetEndTime("02:00");
    int moved = 0;
    for (const auto& [frequency, minutes] : std::vector<std::pair<std::string, int>>{ { "Fire every 15 minutes", 15 }, { "Fire every 30 minutes", 30 }, { "Fire every hour", 60 } }) {
        s.SetFireFrequency(frequency);
        for (wxDateTime day = D(10, 11, 2026); day < D(1, 12, 2026); day += wxDateSpan::Day()) {
            wxDateTime start;
            wxDateTime end;
            bool skipped = false;
            REQUIRE(s.GetWindowStartingOn(day, start, end, skipped));
            REQUIRE(start.GetHour() >= 15);
            wxDateTime tomorrow = day + wxDateSpan::Day();
            wxDateTime nextStart;
            wxDateTime nextEnd;
            REQUIRE(s.GetWindowStartingOn(tomorrow, nextStart, nextEnd, skipped));
            if (nextStart.GetMinute() != start.GetMinute()) ++moved;

            INFO(frequency << ", night of " << day.FormatISODate().ToStdString());
            wxDateTime due = start;
            wxDateTime last = day;
            for (wxDateTime t = start; t < end; t += wxTimeSpan::Minute()) {
                const bool fire = s.ShouldFireAt(t, last);
                if (fire != (t == due)) FAIL_CHECK("at " << t.Format("%H:%M").ToStdString());
                if (!fire) continue;
                last = t;
                due += wxTimeSpan::Minutes(minutes);
                // and the next time shown is the next one it fires at
                if (s.GetNextFireTime(t + wxTimeSpan::Seconds(20)) != due) FAIL_CHECK("next after " << t.Format("%H:%M").ToStdString());
            }
        }
    }
    CHECK(moved > 0);
}

TEST_CASE("Changing the days of the week is a change to save", "[schedule]") {
    // issue #136
    Schedule s;
    s.ClearDirty();
    s.SetDOW(true, true, true, true, true, true, true);
    CHECK_FALSE(s.IsDirty()); // Ok without a change
    s.SetDOW(false, true, true, true, true, true, true);
    CHECK(s.IsDirty());
    CHECK_FALSE(s.IsOnDOW("Mon"));
    CHECK(s.IsOnDOW("Sun"));
}

TEST_CASE("A season's last night runs past midnight into the next season", "[schedule]") {
    // issue #145: at midnight on New Year's Eve the new year's season applied, which starts that evening
    Schedule s;
    A::Dates(s, D(1, 1, 2026), D(31, 12, 2026));
    A::Times(s, 17, 1);
    s.SetEveryYear(true);
    CHECK(A::ActiveAt(s, D(31, 12, 2026, 23, 59)));
    CHECK(A::ActiveAt(s, D(1, 1, 2027, 0, 0)));
    CHECK(A::ActiveAt(s, D(1, 1, 2027, 0, 30)));
    CHECK_FALSE(A::ActiveAt(s, D(1, 1, 2027, 1, 0)));
    CHECK_FALSE(A::ActiveAt(s, D(1, 1, 2027, 16, 59)));
    CHECK(A::ActiveAt(s, D(1, 1, 2027, 17, 0)));

    SECTION("a season with a gap after it") {
        A::Dates(s, D(1, 12, 2026), D(5, 1, 2027));
        CHECK_FALSE(A::ActiveAt(s, D(1, 12, 2026, 0, 30))); // the night of 30 November
        CHECK(A::ActiveAt(s, D(2, 12, 2026, 0, 30)));
        CHECK(A::ActiveAt(s, D(1, 1, 2027, 0, 30)));
        CHECK(A::ActiveAt(s, D(6, 1, 2027, 0, 30)));
        CHECK_FALSE(A::ActiveAt(s, D(7, 1, 2027, 0, 30)));
    }
    SECTION("not every year") {
        s.SetEveryYear(false);
        CHECK_FALSE(A::ActiveAt(s, D(1, 1, 2026, 0, 30)));
        CHECK(A::ActiveAt(s, D(1, 1, 2027, 0, 30)));
        CHECK_FALSE(A::ActiveAt(s, D(1, 1, 2027, 17, 0)));
    }
}

TEST_CASE("Schedules that start or end on 29 February", "[schedule]") {
    // issue #146: in a year without that day the date became invalid
    Schedule s;
    A::Times(s, 17, 22);

    SECTION("ends on it") {
        A::Dates(s, D(25, 11, 2027), D(29, 2, 2028));
        CHECK(A::ActiveAt(s, D(1, 12, 2027, 20, 0)));
        CHECK_FALSE(A::ActiveAt(s, D(1, 12, 2027, 23, 0)));
        CHECK(A::ActiveAt(s, D(29, 2, 2028, 20, 0)));
        CHECK_FALSE(A::ActiveAt(s, D(1, 3, 2028, 20, 0)));
    }
    SECTION("starts on it") {
        A::Dates(s, D(29, 2, 2028), D(31, 12, 2030));
        CHECK_FALSE(A::ActiveAt(s, D(28, 2, 2028, 20, 0)));
        CHECK(A::ActiveAt(s, D(29, 2, 2028, 20, 0)));
        CHECK(A::ActiveAt(s, D(1, 6, 2029, 20, 0)));
        CHECK_FALSE(A::ActiveAt(s, D(1, 6, 2029, 10, 0)));
        CHECK_FALSE(A::ActiveAt(s, D(1, 6, 2029, 23, 0)));
    }
    SECTION("ends on it every year") {
        A::Dates(s, D(25, 11, 2027), D(29, 2, 2028));
        s.SetEveryYear(true);
        CHECK(A::ActiveAt(s, D(29, 2, 2028, 20, 0)));
        CHECK_FALSE(A::ActiveAt(s, D(1, 3, 2028, 20, 0)));
        CHECK(A::ActiveAt(s, D(28, 2, 2029, 20, 0)));
        CHECK_FALSE(A::ActiveAt(s, D(1, 3, 2029, 20, 0)));
        CHECK_FALSE(A::ActiveAt(s, D(1, 6, 2029, 20, 0)));
        CHECK(A::ActiveAt(s, D(25, 11, 2029, 20, 0)));
    }
    SECTION("starts on it every year") {
        A::Dates(s, D(29, 2, 2028), D(31, 3, 2028));
        s.SetEveryYear(true);
        CHECK(A::EffectiveDate(s, true, 2028) == D(29, 2, 2028));
        CHECK(A::EffectiveDate(s, true, 2029) == D(28, 2, 2029));
        CHECK_FALSE(A::ActiveAt(s, D(27, 2, 2029, 20, 0)));
        CHECK(A::ActiveAt(s, D(28, 2, 2029, 20, 0)));
        CHECK(A::ActiveAt(s, D(31, 3, 2029, 20, 0)));
        CHECK_FALSE(A::ActiveAt(s, D(1, 4, 2029, 20, 0)));
    }
    SECTION("from it to a holiday on 28 February, every year") {
        // Easter 2027 is 28 March: that season is one day, not the year up to the next one's end
        A::Dates(s, D(29, 2, 2028), D(28, 2, 2029));
        s.SetEveryYear(true);
        s.SetEndHoliday("easter");
        s.SetEndHolidayOffset(-28);
        CHECK(A::ActiveAt(s, D(28, 2, 2027, 20, 0)));
        CHECK_FALSE(A::ActiveAt(s, D(1, 3, 2027, 20, 0)));
    }
    SECTION("from it to 28 February, every year") {
        A::Dates(s, D(29, 2, 2028), D(28, 2, 2029));
        s.SetEveryYear(true);
        for (wxDateTime d = D(1, 1, 2027); d < D(1, 1, 2030); d += wxDateSpan::Day()) {
            INFO(d.FormatISODate().ToStdString());
            REQUIRE(A::ActiveAt(s, d + wxTimeSpan::Hours(20)));
        }
    }
}

TEST_CASE("All day from 00:00 to 00:00 includes the end date", "[schedule]") {
    // issue #149
    Schedule s;
    A::Times(s, 0, 0);
    A::Dates(s, D(1, 12, 2026), D(25, 12, 2026));
    CHECK_FALSE(A::ActiveAt(s, D(30, 11, 2026, 23, 59)));
    CHECK(A::ActiveAt(s, D(1, 12, 2026, 0, 0)));
    CHECK(A::ActiveAt(s, D(25, 12, 2026, 0, 0)));
    CHECK(A::ActiveAt(s, D(25, 12, 2026, 23, 59)));
    CHECK(s.GetNextEndTime(D(25, 12, 2026, 18, 0)) == "2026-12-26 00:00");
    CHECK_FALSE(A::ActiveAt(s, D(26, 12, 2026, 0, 0)));

    SECTION("one day") {
        A::Dates(s, D(24, 12, 2026), D(24, 12, 2026));
        CHECK_FALSE(A::ActiveAt(s, D(23, 12, 2026, 18, 0)));
        CHECK(A::ActiveAt(s, D(24, 12, 2026, 18, 0)));
        CHECK_FALSE(A::ActiveAt(s, D(25, 12, 2026, 0, 0)));
        CHECK(s.GetNextStartAfter(D(20, 12, 2026)) == D(24, 12, 2026));
        wxDateTime start;
        wxDateTime end;
        bool skipped = false;
        REQUIRE(s.GetWindowStartingOn(D(24, 12, 2026), start, end, skipped)); // the calendar
        CHECK(start == D(24, 12, 2026));
        CHECK(end == D(25, 12, 2026));
        CHECK_FALSE(s.GetWindowStartingOn(D(25, 12, 2026), start, end, skipped));
    }
    SECTION("the whole of every year") {
        A::Dates(s, D(1, 1, 2026), D(31, 12, 2026));
        s.SetEveryYear(true);
        CHECK(A::ActiveAt(s, D(31, 12, 2026, 18, 0)));
        CHECK(A::ActiveAt(s, D(1, 1, 2027, 0, 0)));
    }
}

TEST_CASE("A running schedule follows an edit", "[schedule]") {
    // issue #147: a running show keeps its own copy of the schedule
    Schedule schedule;
    A::Dates(schedule, D(1, 12, 2026), D(31, 12, 2026));
    A::Times(schedule, 17, 23);
    Schedule running(schedule);
    running.DidFire(D(4, 12, 2026, 17, 0));

    SECTION("off time, days and enabled") {
        schedule.SetEndTime("21:00");
        running.UpdateFrom(schedule);
        CHECK(running.GetId() == schedule.GetId());
        CHECK(running.GetEndTimeAsString() == "21:00");
        CHECK(A::LastFired(running) == D(4, 12, 2026, 17, 0));
        CHECK_FALSE(running.IsActiveAt(D(4, 12, 2026, 21, 30)));
        schedule.SetEnabled(false);
        running.UpdateFrom(schedule);
        CHECK_FALSE(running.IsActiveAt(D(4, 12, 2026, 20, 0)));
    }
    SECTION("the times of a repeating schedule") {
        // the next firing is the next time by the new settings, however soon after the last one that is
        schedule.SetStartTime("19:00");
        schedule.SetFireFrequency("Fire every 15 minutes");
        running.UpdateFrom(schedule);
        running.DidFire(D(4, 12, 2026, 19, 45));
        schedule.SetFireFrequency("Fire every hour");
        running.UpdateFrom(schedule);
        CHECK(running.GetNextFireTime(D(4, 12, 2026, 19, 50)) == D(4, 12, 2026, 20, 0));
        CHECK_FALSE(running.ShouldFireAt(D(4, 12, 2026, 19, 59), A::LastFired(running)));
        CHECK(running.ShouldFireAt(D(4, 12, 2026, 20, 0), A::LastFired(running)));

        running.DidFire(D(4, 12, 2026, 20, 0));
        schedule.SetStartTime("18:30"); // at 20:05
        running.UpdateFrom(schedule);
        CHECK(running.ShouldFireAt(D(4, 12, 2026, 20, 30), A::LastFired(running)));
        running.DidFire(D(4, 12, 2026, 20, 30));
        CHECK_FALSE(running.ShouldFireAt(D(4, 12, 2026, 20, 30) + wxTimeSpan::Seconds(40), A::LastFired(running)));
        CHECK_FALSE(running.ShouldFireAt(D(4, 12, 2026, 21, 0), A::LastFired(running)));
        CHECK(running.ShouldFireAt(D(4, 12, 2026, 21, 30), A::LastFired(running)));
    }
    SECTION("minutes added to the running show") {
        running.AddMinsToEndTime(20);
        running.AddMinsToEndTime(10);
        schedule.SetPriority(9);
        running.UpdateFrom(schedule);
        CHECK(running.GetPriority() == 9);
        CHECK(running.GetEndTimeAsString() == "23:30"); // kept
        schedule.SetEndTime("22:00");
        running.UpdateFrom(schedule);
        CHECK(running.GetEndTimeAsString() == "22:00"); // a new off time wins
        schedule.SetPriority(8);
        running.UpdateFrom(schedule);
        CHECK(running.GetEndTimeAsString() == "22:00");
    }
    SECTION("minutes added to a sun based off time") {
        schedule.SetEndTime("sunrise");
        schedule.SetOffOffsetMins(5);
        running.UpdateFrom(schedule);
        running.AddMinsToEndTime(30);
        CHECK(running.GetOffOffsetMins() == 35);
        running.UpdateFrom(schedule);
        CHECK(running.GetOffOffsetMins() == 35);
        schedule.SetOffOffsetMins(-10);
        running.UpdateFrom(schedule);
        CHECK(running.GetOffOffsetMins() == -10);
    }
}
