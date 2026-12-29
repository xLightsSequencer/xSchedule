// ScheduleCalendar: the calendar's nights and play-by-play, which must agree with the scheduler's own rules.

#include <catch2/catch_test_macros.hpp>

#include "City.h"
#include "Schedule.h"
#include "ScheduleCalendar.h"

#include <wx/xml/xml.h>

#include <algorithm>
#include <chrono>
#include <memory>
#include <string>
#include <utility>
#include <vector>

using namespace ScheduleCalendar;

namespace {

wxDateTime D(int day, int month, int year, int hour = 0, int minute = 0) {
    return wxDateTime(day, (wxDateTime::Month)(month - 1), year, hour, minute);
}

std::unique_ptr<Schedule> MakeSchedule(std::initializer_list<std::pair<const char*, const char*>> attrs) {
    wxXmlNode n(nullptr, wxXML_ELEMENT_NODE, "Schedule");
    n.AddAttribute("Enabled", "TRUE");
    n.AddAttribute("StartDate", "2026-11-01");
    n.AddAttribute("EndDate", "2027-01-31");
    for (const auto& [k, v] : attrs) {
        if (std::string(k) == "Enabled" || std::string(k) == "StartDate" || std::string(k) == "EndDate") n.DeleteAttribute(k);
        n.AddAttribute(k, v);
    }
    return std::make_unique<Schedule>(&n);
}

// a show built up a schedule at a time; each schedule gets its own playlist unless one is given
struct TestShow {
    std::vector<std::unique_ptr<Schedule>> owned;
    Show show;

    int Playlist(const std::string& name, std::vector<std::pair<std::string, int>> stepsMinutes, bool firstOnce = false, bool lastOnce = false) {
        PlayListInfo p;
        p.name = name;
        p.firstOnce = firstOnce;
        p.lastOnce = lastOnce;
        for (const auto& [n, m] : stepsMinutes) p.steps.push_back({ n, m * 60000LL });
        show.playlists.push_back(p);
        return (int)show.playlists.size() - 1;
    }
    int Add(int playlist, std::initializer_list<std::pair<const char*, const char*>> attrs) {
        owned.push_back(MakeSchedule(attrs));
        show.schedules.push_back({ owned.back().get(), playlist });
        return (int)show.schedules.size() - 1;
    }
};

// every minute in [from, to): is the schedule active by IsActiveAt exactly when it's inside a window the calendar
// gives it (from that night or the one before)?
void CheckAgreesWithIsActiveAt(const Schedule& s, const wxDateTime& from, const wxDateTime& to) {
    Show show;
    show.schedules.push_back({ &s, -1 });
    for (wxDateTime m = from; m < to; m += wxTimeSpan::Minutes(1)) {
        bool inWindow = false;
        for (int back : { 0, 1 }) {
            for (const auto& w : WindowsOn(show, m.GetDateOnly() - wxDateSpan::Days(back), false)) {
                if (w.Competes() && m >= w.start && m < w.end) inWindow = true;
            }
        }
        INFO(m.FormatISOCombined(' ').ToStdString());
        REQUIRE(s.IsActiveAt(m) == inWindow);
    }
}

std::string HM(const wxDateTime& t) {
    return t.Format("%H:%M").ToStdString();
}

} // namespace

TEST_CASE("Calendar windows agree with IsActiveAt", "[calendar]") {
    SECTION("past midnight on Fridays and Saturdays") {
        auto s = MakeSchedule({ { "StartTime", "17:00" }, { "EndTime", "00:30" }, { "DOW", "FriSat" } });
        CheckAgreesWithIsActiveAt(*s, D(3, 12, 2026), D(8, 12, 2026));
    }
    SECTION("all day") {
        auto s = MakeSchedule({ { "StartTime", "18:00" }, { "EndTime", "18:00" }, { "DOW", "MonTueWedThuFriSatSun" }, { "StartDate", "2026-12-24" }, { "EndDate", "2026-12-26" } });
        CHECK(s->IsActiveAt(D(25, 12, 2026, 10, 0)));
        CheckAgreesWithIsActiveAt(*s, D(23, 12, 2026), D(28, 12, 2026));
    }
    SECTION("every other day, with a skip date") {
        auto s = MakeSchedule({ { "StartTime", "19:00" }, { "EndTime", "22:00" }, { "NthDay", "2" }, { "SkipDates", "2026-12-10" } });
        CheckAgreesWithIsActiveAt(*s, D(5, 12, 2026), D(15, 12, 2026));
    }
    SECTION("dusk to dawn, past midnight") {
        ShowLocation london;
        london.city = "London";
        Schedule::SetLocation(london);
        auto s = MakeSchedule({ { "StartTime", "sunset" }, { "StartTwilight", "TRUE" }, { "EndTime", "sunrise" }, { "EndTwilight", "TRUE" } });
        CheckAgreesWithIsActiveAt(*s, D(1, 12, 2026), D(4, 12, 2026));
        Schedule::SetLocation(ShowLocation());
    }
    SECTION("all day from midnight") {
        auto s = MakeSchedule({ { "StartTime", "00:00" }, { "EndTime", "00:00" }, { "StartDate", "2026-12-24" }, { "EndDate", "2026-12-25" } });
        CHECK(s->IsActiveAt(D(25, 12, 2026, 10, 0)));
        CheckAgreesWithIsActiveAt(*s, D(23, 12, 2026), D(28, 12, 2026));
    }
    SECTION("New Year's Eve of a whole year, past midnight") {
        auto s = MakeSchedule({ { "StartTime", "17:00" }, { "EndTime", "01:00" }, { "EveryYear", "TRUE" }, { "StartDate", "2026-01-01" }, { "EndDate", "2026-12-31" } });
        CheckAgreesWithIsActiveAt(*s, D(30, 12, 2026), D(3, 1, 2027));
    }
    SECTION("the season's last night runs past midnight") {
        auto s = MakeSchedule({ { "StartTime", "20:00" }, { "EndTime", "01:00" }, { "EndDate", "2026-12-31" } });
        CheckAgreesWithIsActiveAt(*s, D(30, 12, 2026), D(2, 1, 2027));
    }
}

TEST_CASE("Calendar nights", "[calendar]") {
    TestShow t;
    int pl = t.Playlist("Show", { { "Song", 5 } });
    int main = t.Add(pl, { { "Name", "Main" }, { "StartTime", "18:00" }, { "EndTime", "22:00" }, { "SkipDates", "2026-12-24" } });
    int off = t.Add(pl, { { "Name", "Off" }, { "StartTime", "17:00" }, { "EndTime", "18:00" }, { "Enabled", "FALSE" } });
    int same = t.Add(pl, { { "Name", "Same" }, { "StartTime", "21:00" }, { "EndTime", "23:00" }, { "DOW", "Fri" } });
    int high = t.Add(pl, { { "Name", "High" }, { "StartTime", "20:00" }, { "EndTime", "21:00" }, { "Priority", "5" }, { "DOW", "Fri" } });

    SECTION("windows in start order, inactive only on request") {
        auto n = NightOf(t.show, D(4, 12, 2026), false); // a Friday
        REQUIRE(n.windows.size() == 3);
        CHECK(n.windows[0].entry == main);
        CHECK(n.windows[1].entry == high);
        CHECK(n.windows[2].entry == same);
        CHECK(HM(n.windows[0].start) == "18:00");
        CHECK(HM(n.windows[0].end) == "22:00");

        auto all = NightOf(t.show, D(4, 12, 2026), true);
        REQUIRE(all.windows.size() == 4);
        CHECK(all.windows[0].entry == off);
        CHECK_FALSE(all.windows[0].Competes());
    }
    SECTION("same priority overlaps; a higher priority is not one") {
        auto n = NightOf(t.show, D(4, 12, 2026), false);
        REQUIRE(n.samePriority.size() == 1);
        CHECK(n.windows[n.samePriority[0].first].entry == main);
        CHECK(n.windows[n.samePriority[0].second].entry == same);
        CHECK(NightOf(t.show, D(3, 12, 2026), false).samePriority.empty());
    }
    SECTION("a skip date keeps its window, marked") {
        auto n = NightOf(t.show, D(24, 12, 2026), false);
        REQUIRE(n.windows.size() == 1);
        CHECK(n.windows[0].skipped);
        CHECK_FALSE(n.windows[0].Competes());
        CHECK(PlayByPlay(t.show, D(24, 12, 2026)).empty());
    }
    SECTION("holidays") {
        CHECK(NightOf(t.show, D(25, 12, 2026), false).holidays.find("Christmas Day") != std::string::npos);
        CHECK(NightOf(t.show, D(2, 12, 2026), false).holidays.empty());
        CHECK(NightsFrom(t.show, D(30, 11, 2026), 42, false).size() == 42);
    }
}

TEST_CASE("Counting nights over a clock change", "[calendar]") {
    // issue #166: counted by elapsed time a range with the day the clocks go forward in it was a night short. Every
    // six weeks of a year, so that it is in some of them whatever this computer's time zone.
    for (wxDateTime d = D(1, 1, 2027); d < D(1, 1, 2028); d += wxDateSpan::Day()) {
        INFO(d.FormatISODate().ToStdString());
        REQUIRE(DaysBetween(d, d + wxDateSpan::Days(41)) == 41);
        REQUIRE(DaysBetween(d, d + wxDateSpan::Day()) == 1);
    }
    CHECK(DaysBetween(D(5, 3, 2027), D(5, 3, 2027)) == 0);
    CHECK(DaysBetween(D(5, 3, 2027), D(1, 3, 2027)) == -4);
}

TEST_CASE("Calendar follows a schedule that starts on a holiday", "[calendar]") {
    TestShow t;
    int pl = t.Playlist("Show", { { "Song", 5 } });
    t.Add(pl, { { "StartTime", "18:00" }, { "EndTime", "22:00" }, { "StartHoliday", "thanksgiving_us" }, { "EveryYear", "TRUE" }, { "StartDate", "2026-11-26" }, { "EndDate", "2027-01-01" } });
    CHECK(NightOf(t.show, D(25, 11, 2026), false).windows.empty());
    CHECK(NightOf(t.show, D(26, 11, 2026), false).windows.size() == 1);
    // the next year's season starts on that year's Thanksgiving
    CHECK(NightOf(t.show, D(24, 11, 2027), false).windows.empty());
    CHECK(NightOf(t.show, D(25, 11, 2027), false).windows.size() == 1);
}

TEST_CASE("Play-by-play of a night", "[calendar]") {
    TestShow t;
    const wxDateTime night = D(4, 12, 2026);

    SECTION("a playlist played once ends when it is done") {
        int pl = t.Playlist("Show", { { "One", 10 }, { "Two", 10 }, { "Three", 10 } });
        int s = t.Add(pl, { { "StartTime", "19:00" }, { "EndTime", "20:00" } });
        auto plays = PlayByPlay(t.show, night);
        REQUIRE(plays.size() == 3);
        CHECK(plays[0].entry == s);
        CHECK(plays[0].step == "One");
        CHECK(HM(plays[0].start) == "19:00");
        CHECK(plays[2].step == "Three");
        CHECK(HM(plays[2].end) == "19:30");
    }
    SECTION("a higher priority suspends a lower one, which resumes") {
        int low = t.Add(t.Playlist("Loop", { { "Long", 25 } }), { { "Name", "Low" }, { "StartTime", "18:00" }, { "EndTime", "21:00" }, { "Loop", "TRUE" }, { "HardStop", "TRUE" } });
        int high = t.Add(t.Playlist("Special", { { "A", 10 }, { "B", 10 } }), { { "Name", "High" }, { "StartTime", "19:00" }, { "EndTime", "19:30" }, { "Priority", "5" } });
        auto plays = PlayByPlay(t.show, night);
        // Low: 18:00, 18:25, 18:50 (cut at 19:00), High A 19:00 B 19:10, Low resumes 19:20
        REQUIRE(plays.size() >= 6);
        CHECK(plays[2].entry == low);
        CHECK(HM(plays[2].start) == "18:50");
        CHECK(HM(plays[2].end) == "19:00");
        CHECK(plays[2].note.find("Interrupted by High") != std::string::npos);
        CHECK(plays[3].entry == high);
        CHECK(plays[4].entry == high);
        CHECK(plays[5].entry == low);
        CHECK(HM(plays[5].start) == "19:20");
        CHECK(HM(plays[5].end) == "19:35"); // the 15 minutes left of the step
        CHECK(plays[5].note.find("Resumes") != std::string::npos);
        // hard stopped at 21:00
        CHECK(HM(plays.back().end) == "21:00");
        CHECK(plays.back().note.find("Stopped at the end time") != std::string::npos);
    }
    SECTION("a graceful interruption waits for the step") {
        t.Add(t.Playlist("Loop", { { "Long", 25 } }), { { "Name", "Low" }, { "StartTime", "18:00" }, { "EndTime", "19:30" }, { "Loop", "TRUE" }, { "HardStop", "TRUE" } });
        int high = t.Add(t.Playlist("Special", { { "A", 10 } }), { { "Name", "High" }, { "StartTime", "18:30" }, { "EndTime", "19:30" }, { "Priority", "5" }, { "GracefullyInterrupt", "TRUE" } });
        auto plays = PlayByPlay(t.show, night);
        REQUIRE(plays.size() >= 3);
        CHECK(HM(plays[1].start) == "18:25");
        CHECK(HM(plays[1].end) == "18:50");
        CHECK(plays[2].entry == high);
        CHECK(HM(plays[2].start) == "18:50");
    }
    SECTION("equal priorities: the one that started first plays, the other after it") {
        int first = t.Add(t.Playlist("First", { { "F", 30 } }), { { "Name", "First" }, { "StartTime", "18:00" }, { "EndTime", "20:00" } });
        int second = t.Add(t.Playlist("Second", { { "S", 30 } }), { { "Name", "Second" }, { "StartTime", "18:15" }, { "EndTime", "20:00" } });
        auto plays = PlayByPlay(t.show, night);
        REQUIRE(plays.size() == 2);
        CHECK(plays[0].entry == first);
        CHECK(plays[1].entry == second);
        CHECK(HM(plays[1].start) == "18:30");
    }
    SECTION("stop at the end of the loop, then the last step") {
        int pl = t.Playlist("Show", { { "Intro", 5 }, { "Song", 10 }, { "Goodnight", 5 } }, true, true);
        t.Add(pl, { { "StartTime", "19:00" }, { "EndTime", "19:20" }, { "Loop", "TRUE" }, { "StopAtEndOfLoop", "TRUE" } });
        auto plays = PlayByPlay(t.show, night);
        // Intro 19:00, Song 19:05, Song 19:15 (second pass, no intro) finishes the loop at 19:25, Goodnight to 19:30
        REQUIRE(plays.size() == 4);
        CHECK(plays[0].step == "Intro");
        CHECK(plays[1].step == "Song");
        CHECK(plays[2].step == "Song");
        CHECK(HM(plays[2].start) == "19:15");
        CHECK(plays[3].step == "Goodnight");
        CHECK(HM(plays[3].end) == "19:30");
    }
    SECTION("at the end time the step finishes") {
        t.Add(t.Playlist("Show", { { "Song", 25 } }), { { "StartTime", "19:00" }, { "EndTime", "19:30" }, { "Loop", "TRUE" } });
        auto plays = PlayByPlay(t.show, night);
        REQUIRE(plays.size() == 2);
        CHECK(HM(plays[1].end) == "19:50");
        CHECK(plays[1].note.find("Runs past the end time") != std::string::npos);
    }
    SECTION("fired every hour, dark in between") {
        int s = t.Add(t.Playlist("Show", { { "Song", 10 } }), { { "StartTime", "19:00" }, { "EndTime", "21:00" }, { "FireFrequency", "Fire every hour" } });
        auto plays = PlayByPlay(t.show, night);
        REQUIRE(plays.size() == 3);
        CHECK(plays[0].entry == s);
        CHECK(plays[1].kind == Play::Kind::Dark);
        CHECK(HM(plays[1].start) == "19:10");
        CHECK(HM(plays[1].end) == "20:00");
        CHECK(HM(plays[2].start) == "20:00");
        CHECK(plays[2].note.find("Fires again") != std::string::npos);
    }
    SECTION("firing again plays the schedule's loops, as the first firing does") {
        int s = t.Add(t.Playlist("Show", { { "Song", 10 } }), { { "StartTime", "19:00" }, { "EndTime", "21:00" }, { "FireFrequency", "Fire every hour" }, { "Loop", "TRUE" }, { "Loops", "2" } });
        auto plays = PlayByPlay(t.show, night);
        std::vector<std::string> starts;
        for (const auto& p : plays) {
            if (p.entry == s) starts.push_back(HM(p.start) + "-" + HM(p.end));
        }
        // CheckSchedule starts the playlist with the schedule's Loop/Random/Loops each time it fires
        CHECK(starts == std::vector<std::string>{ "19:00-19:10", "19:10-19:20", "20:00-20:10", "20:10-20:20" });
    }
    SECTION("a repeating higher priority that interrupts gracefully") {
        int low = t.Add(t.Playlist("Loop", { { "Long", 7 } }), { { "Name", "Low" }, { "StartTime", "18:00" }, { "EndTime", "21:00" }, { "Loop", "TRUE" }, { "HardStop", "TRUE" } });
        int high = t.Add(t.Playlist("Countdown", { { "Count", 10 } }), { { "Name", "High" }, { "StartTime", "19:00" }, { "EndTime", "21:00" }, { "Priority", "8" }, { "FireFrequency", "Fire every hour" }, { "GracefullyInterrupt", "TRUE" } });
        auto plays = PlayByPlay(t.show, night);
        std::vector<std::string> highStarts;
        for (const auto& p : plays) {
            if (p.entry == high) highStarts.push_back(HM(p.start));
        }
        // High fires at 19:00 but waits for Low's step to end at 19:03. The next firing is timed from when it
        // fired, not from when it got the lights, so it fires again at 20:00 and plays when Low's step ends at 20:02.
        REQUIRE(highStarts.size() == 2);
        CHECK(highStarts[0] == "19:03");
        CHECK(highStarts[1] == "20:02");
        CHECK(plays.back().entry == low);
        CHECK(HM(plays.back().end) == "21:00");
    }
    SECTION("a repeating schedule held off by a higher priority one still fires on the hour") {
        t.Add(t.Playlist("Early", { { "E", 10 } }), { { "Name", "High" }, { "StartTime", "19:00" }, { "EndTime", "19:30" }, { "Loop", "TRUE" }, { "HardStop", "TRUE" }, { "Priority", "8" } });
        int low = t.Add(t.Playlist("Show", { { "Song", 10 } }), { { "Name", "Low" }, { "StartTime", "19:00" }, { "EndTime", "21:00" }, { "FireFrequency", "Fire every hour" } });
        auto plays = PlayByPlay(t.show, night);
        std::vector<std::string> lowStarts;
        for (const auto& p : plays) {
            if (p.entry == low) lowStarts.push_back(HM(p.start));
        }
        // fired at 19:00 but only got the lights at 19:30: the next firing is still at 20:00
        REQUIRE(lowStarts.size() == 2);
        CHECK(lowStarts[0] == "19:30");
        CHECK(lowStarts[1] == "20:00");
    }
    SECTION("the night before's window past midnight isn't this night's") {
        t.Add(t.Playlist("Show", { { "Song", 30 } }), { { "StartTime", "23:00" }, { "EndTime", "01:00" }, { "Loop", "TRUE" }, { "HardStop", "TRUE" } });
        auto plays = PlayByPlay(t.show, night);
        REQUIRE(plays.size() == 4);
        CHECK(plays.front().start == D(4, 12, 2026, 23, 0));
        CHECK(plays.back().end == D(5, 12, 2026, 1, 0));
    }
    SECTION("bounded") {
        t.Add(t.Playlist("Show", { { "Song", 1 } }), { { "StartTime", "18:00" }, { "EndTime", "18:00" }, { "Loop", "TRUE" } });
        CHECK(PlayByPlay(t.show, night, 100).size() <= 100);
    }
}

namespace {

std::vector<Finding> FindingsOf(const Show& show, const wxDateTime& night) {
    std::vector<Finding> findings;
    PlayByPlay(show, night, 2000, &findings);
    return findings;
}

const Finding* FindKind(const std::vector<Finding>& findings, Finding::Kind kind) {
    for (const auto& f : findings) {
        if (f.kind == kind) return &f;
    }
    return nullptr;
}

} // namespace

TEST_CASE("Timing findings in a night", "[calendar]") {
    TestShow t;
    const wxDateTime night = D(4, 12, 2026);

    SECTION("a step that runs past the end time") {
        int s = t.Add(t.Playlist("Show", { { "Song", 25 } }), { { "Name", "Main" }, { "StartTime", "19:00" }, { "EndTime", "19:30" }, { "Loop", "TRUE" } });
        auto findings = FindingsOf(t.show, night);
        const Finding* f = FindKind(findings, Finding::Kind::RunsLate);
        REQUIRE(f != nullptr);
        CHECK(f->entry == s);
        CHECK(HM(f->at) == "19:30");
        CHECK(f->amountMS == 20 * 60000LL);
        CHECK(Describe(t.show, *f) == "Main runs 20:00 past its end time");
        CHECK(FindKind(findings, Finding::Kind::CutOff) == nullptr);
    }
    SECTION("a hard stop that cuts a step") {
        int s = t.Add(t.Playlist("Show", { { "Song", 25 } }), { { "Name", "Main" }, { "StartTime", "19:00" }, { "EndTime", "19:30" }, { "Loop", "TRUE" }, { "HardStop", "TRUE" } });
        auto findings = FindingsOf(t.show, night);
        const Finding* f = FindKind(findings, Finding::Kind::CutOff);
        REQUIRE(f != nullptr);
        CHECK(f->entry == s);
        CHECK(HM(f->at) == "19:30");
        CHECK(f->amountMS == 20 * 60000LL);
        CHECK(FindKind(findings, Finding::Kind::RunsLate) == nullptr);
    }
    SECTION("a graceful interruption that waits for a long step") {
        t.Add(t.Playlist("Loop", { { "Long", 25 } }), { { "Name", "Low" }, { "StartTime", "18:00" }, { "EndTime", "19:30" }, { "Loop", "TRUE" }, { "HardStop", "TRUE" } });
        int high = t.Add(t.Playlist("Special", { { "A", 10 } }), { { "Name", "High" }, { "StartTime", "18:30" }, { "EndTime", "19:30" }, { "Priority", "5" }, { "GracefullyInterrupt", "TRUE" } });
        std::vector<Finding> findings;
        auto plays = PlayByPlay(t.show, night, 2000, &findings);
        const Finding* f = FindKind(findings, Finding::Kind::StartsLate);
        REQUIRE(f != nullptr);
        CHECK(f->entry == high);
        CHECK(HM(f->at) == "18:30");
        CHECK(f->amountMS == 20 * 60000LL);
        // and the row says so
        REQUIRE(plays.size() >= 3);
        CHECK(plays[2].note.find("Waited 20:00") != std::string::npos);
    }
    SECTION("dark while a schedule is on, including after its playlist ends") {
        int s = t.Add(t.Playlist("Show", { { "Song", 10 } }), { { "Name", "Hourly" }, { "StartTime", "19:00" }, { "EndTime", "21:00" }, { "FireFrequency", "Fire every hour" } });
        auto findings = FindingsOf(t.show, night);
        std::vector<std::string> dark;
        for (const auto& f : findings) {
            if (f.kind == Finding::Kind::GoesDark) {
                CHECK(f.entry == s);
                dark.push_back(HM(f.at) + " " + Duration(f.amountMS));
            }
        }
        CHECK(dark == std::vector<std::string>{ "19:10 50:00", "20:10 50:00" });
    }
    SECTION("a gap between two schedules is not dark") {
        t.Add(t.Playlist("Early", { { "E", 30 } }), { { "StartTime", "18:00" }, { "EndTime", "18:30" } });
        t.Add(t.Playlist("Late", { { "L", 30 } }), { { "StartTime", "20:00" }, { "EndTime", "20:30" } });
        CHECK(FindKind(FindingsOf(t.show, night), Finding::Kind::GoesDark) == nullptr);
    }
    SECTION("short delays and gaps are not findings") {
        t.Add(t.Playlist("Show", { { "Song", 29 } }), { { "StartTime", "19:00" }, { "EndTime", "19:30" } });
        CHECK(FindingsOf(t.show, night).empty());
    }
}

TEST_CASE("Checking a season", "[calendar]") {
    TestShow t;
    int a = t.Add(t.Playlist("A", { { "Song", 25 } }), { { "Name", "A" }, { "StartTime", "19:00" }, { "EndTime", "19:30" }, { "Loop", "TRUE" },
                                                         { "StartDate", "2026-12-01" }, { "EndDate", "2026-12-10" }, { "SkipDates", "2026-12-03" } });
    int b = t.Add(t.Playlist("B", { { "Song", 5 } }), { { "Name", "B" }, { "StartTime", "19:15" }, { "EndTime", "19:20" },
                                                        { "StartDate", "2026-12-05" }, { "EndDate", "2026-12-05" } });
    t.Add(t.Playlist("C", { { "Song", 5 } }), { { "Name", "C" }, { "StartTime", "19:00" }, { "EndTime", "19:05" },
                                                { "StartDate", "2026-12-20" }, { "EndDate", "2026-12-20" } });

    auto check = CheckSeason(t.show, D(28, 11, 2026), 30);

    // the 3rd is skipped; 11th to 19th have nothing; before the 1st and after the 20th are out of season
    REQUIRE(check.skipped.size() == 1);
    CHECK(check.skipped[0].night.IsSameDate(D(3, 12, 2026)));
    CHECK(check.skipped[0].entry == a);
    std::vector<std::string> noShow;
    for (const auto& n : check.noShow) noShow.push_back(n.Format("%d").ToStdString());
    CHECK(noShow == std::vector<std::string>{ "03", "11", "12", "13", "14", "15", "16", "17", "18", "19" });

    REQUIRE(check.clashes.size() == 1);
    CHECK(check.clashes[0].night.IsSameDate(D(5, 12, 2026)));
    CHECK(((check.clashes[0].a == a && check.clashes[0].b == b) || (check.clashes[0].a == b && check.clashes[0].b == a)));

    // A runs 20 minutes late each of its 9 nights
    const SeasonCheck::Timing* late = nullptr;
    for (const auto& tm : check.timing) {
        if (tm.entry == a && tm.kind == Finding::Kind::RunsLate) late = &tm;
    }
    REQUIRE(late != nullptr);
    CHECK(late->nights == 9);
    CHECK(late->worstMS == 20 * 60000LL);
}

namespace {

// the whole result as text, in the order it is listed
std::vector<std::string> Listed(const SeasonCheck& check) {
    std::vector<std::string> res;
    auto date = [](const wxDateTime& d) { return d.IsValid() ? d.FormatISODate().ToStdString() : std::string("none"); };
    for (const auto& n : check.noShow) res.push_back("no show " + date(n));
    for (const auto& c : check.clashes) res.push_back("clash " + date(c.night) + " " + std::to_string(c.a) + "+" + std::to_string(c.b));
    for (const auto& s : check.skipped) res.push_back("skipped " + date(s.night) + " " + std::to_string(s.entry));
    for (const auto& t : check.timing) {
        res.push_back("timing " + std::to_string(t.entry) + " kind " + std::to_string((int)t.kind) + " nights " + std::to_string(t.nights) + " worst " + Duration(t.worstMS) +
                      " on " + date(t.worstNight) + " last " + date(t.lastNight));
    }
    return res;
}

// what checking a season should come to, from what the calendar shows for each of its nights by itself
SeasonCheck NightByNight(const Show& show, const wxDateTime& first, int count) {
    SeasonCheck res;
    std::vector<wxDateTime> dark;
    bool shown = false;
    for (const auto& n : NightsFrom(show, first, count, false)) {
        bool any = false;
        for (const auto& w : n.windows) {
            if (w.skipped) res.skipped.push_back({ n.date, w.entry });
            any = any || w.Competes();
        }
        for (const auto& [a, b] : n.samePriority) res.clashes.push_back({ n.date, n.windows[a].entry, n.windows[b].entry });
        if (!any) {
            if (shown) dark.push_back(n.date);
            continue;
        }
        shown = true;
        res.noShow.insert(res.noShow.end(), dark.begin(), dark.end());
        dark.clear();
        std::vector<Finding> findings;
        PlayByPlay(show, n.date, 2000, &findings);
        for (int entry = -1; entry < (int)show.schedules.size(); ++entry) {
            for (int kind = 0; kind <= (int)Finding::Kind::GoesDark; ++kind) {
                long long worst = -1;
                for (const auto& f : findings) {
                    if (f.entry == entry && (int)f.kind == kind) worst = std::max(worst, f.amountMS);
                }
                if (worst < 0) continue;
                auto it = std::find_if(res.timing.begin(), res.timing.end(), [&](const SeasonCheck::Timing& t) { return t.entry == entry && (int)t.kind == kind; });
                if (it == res.timing.end()) {
                    res.timing.push_back({ entry, (Finding::Kind)kind, 0, 0, wxDateTime(), wxDateTime() });
                    it = res.timing.end() - 1;
                }
                ++it->nights;
                it->lastNight = n.date;
                if (worst > it->worstMS) {
                    it->worstMS = worst;
                    it->worstNight = n.date;
                }
            }
        }
    }
    std::sort(res.timing.begin(), res.timing.end(), [](const SeasonCheck::Timing& a, const SeasonCheck::Timing& b) { return std::pair(a.entry, a.kind) < std::pair(b.entry, b.kind); });
    return res;
}

// a bit of everything: windows past midnight and all day, sun times, repeating and random ones, graceful
// interruptions, hard stops, skip dates, gaps in the season, branches and an inactive schedule
void AddBusyShow(TestShow& t) {
    t.Add(t.Playlist("Main", { { "Intro", 2 }, { "One", 4 }, { "Two", 11 }, { "Outro", 1 } }, true, true),
          { { "Name", "Main" }, { "StartTime", "17:30" }, { "EndTime", "22:00" }, { "Loop", "TRUE" }, { "Priority", "3" }, { "StartDate", "2026-11-20" }, { "EndDate", "2027-01-06" }, { "SkipDates", "2026-12-07,2026-12-08" } });
    t.Add(t.Playlist("Late", { { "Long", 50 } }),
          { { "Name", "Late" }, { "StartTime", "21:00" }, { "EndTime", "01:15" }, { "Loop", "TRUE" }, { "Priority", "3" }, { "DOW", "FriSat" }, { "HardStop", "TRUE" } });
    t.Add(t.Playlist("Sun", { { "Dusk", 7 }, { "Night", 9 } }),
          { { "Name", "Sun" }, { "StartTime", "sunset" }, { "EndTime", "23:00" }, { "Priority", "1" }, { "NthDay", "3" }, { "Loop", "TRUE" }, { "Random", "TRUE" } });
    t.Add(t.Playlist("Hourly", { { "Bells", 6 } }),
          { { "Name", "Hourly" }, { "StartTime", "18:00" }, { "EndTime", "22:00" }, { "Priority", "5" }, { "FireFrequency", "Fire every hour" }, { "GracefullyInterrupt", "TRUE" }, { "StartDate", "2026-12-01" }, { "EndDate", "2026-12-24" } });
    t.Add(t.Playlist("Day", { { "Slow", 45 } }),
          { { "Name", "Day" }, { "StartTime", "12:00" }, { "EndTime", "12:00" }, { "Priority", "2" }, { "Loop", "TRUE" }, { "StartDate", "2026-12-24" }, { "EndDate", "2026-12-26" } });
    t.Add(0, { { "Name", "Off" }, { "StartTime", "17:00" }, { "EndTime", "23:00" }, { "Priority", "3" }, { "Enabled", "FALSE" } });
    int branch = t.Playlist("Branch", { { "A", 3 }, { "Every other loop", 0 }, { "B", 5 }, { "C", 14 } });
    t.show.playlists[branch].steps[1].branch = Branch{ Branch::Condition::Loop, 0, 0, 2, 1, 3, -1, -1 };
    t.Add(branch, { { "Name", "Spring" }, { "StartTime", "19:00" }, { "EndTime", "20:00" }, { "Loop", "TRUE" }, { "DOW", "TueThu" }, { "EveryYear", "TRUE" }, { "StartDate", "2027-02-10" }, { "EndDate", "2027-04-20" } });
}

} // namespace

TEST_CASE("A season comes to the same as its nights one by one", "[calendar][season]") {
    ShowLocation london;
    london.city = "London";
    Schedule::SetLocation(london);
    TestShow t;
    AddBusyShow(t);

    // the ranges start and end between, before and in the middle of runs of nights, and one crosses both clock changes
    struct Range {
        wxDateTime first;
        int count;
    };
    for (const Range& r : { Range{ D(1, 11, 2026), 100 }, Range{ D(12, 12, 2026), 1 }, Range{ D(13, 12, 2026), 14 }, Range{ D(7, 12, 2026), 3 }, Range{ D(10, 10, 2026), 200 }, Range{ D(20, 4, 2027), 366 } }) {
        INFO(r.first.FormatISODate().ToStdString() << ", " << r.count << " nights");
        CHECK(Listed(CheckSeason(t.show, r.first, r.count)) == Listed(NightByNight(t.show, r.first, r.count)));
    }

    // and it finds something of everything
    const auto check = CheckSeason(t.show, D(1, 11, 2026), 200);
    CHECK_FALSE(check.noShow.empty());
    CHECK_FALSE(check.clashes.empty());
    CHECK(check.skipped.size() == 2);
    std::vector<int> kinds;
    for (const auto& tm : check.timing) kinds.push_back((int)tm.kind);
    std::sort(kinds.begin(), kinds.end());
    kinds.erase(std::unique(kinds.begin(), kinds.end()), kinds.end());
    CHECK(kinds.size() == 4);
    Schedule::SetLocation(ShowLocation());
}

TEST_CASE("The findings of a season are listed by night, and song timing by schedule", "[calendar][season]") {
    TestShow t;
    int late = t.Add(t.Playlist("Late", { { "Song", 25 } }), { { "Name", "Late" }, { "StartTime", "20:00" }, { "EndTime", "20:30" }, { "Loop", "TRUE" }, { "StartDate", "2026-12-03" }, { "EndDate", "2026-12-04" } });
    int early = t.Add(t.Playlist("Early", { { "Song", 50 } }), { { "Name", "Early" }, { "StartTime", "19:30" }, { "EndTime", "20:10" }, { "StartDate", "2026-12-01" }, { "EndDate", "2026-12-04" }, { "SkipDates", "2026-12-01,2026-12-02" } });
    CHECK(late < early);
    // the skipped nights are before the first one with a show, so they are not nights without one
    CHECK(Listed(CheckSeason(t.show, D(1, 12, 2026), 10)) == std::vector<std::string>{
                                                                  "clash 2026-12-03 1+0",
                                                                  "clash 2026-12-04 1+0",
                                                                  "skipped 2026-12-01 1",
                                                                  "skipped 2026-12-02 1",
                                                                  "timing 0 kind 0 nights 2 worst 15:00 on 2026-12-03 last 2026-12-04",
                                                                  "timing 1 kind 0 nights 2 worst 10:00 on 2026-12-03 last 2026-12-04",
                                                              });
}

TEST_CASE("A season is at most a year long", "[calendar][season]") {
    TestShow t;
    t.Add(t.Playlist("Show", { { "Song", 25 } }), { { "Name", "Show" }, { "StartTime", "19:00" }, { "EndTime", "19:30" }, { "Loop", "TRUE" }, { "EndDate", "2029-12-31" } });
    CHECK(Listed(CheckSeason(t.show, D(4, 12, 2026), 0)).empty());
    CHECK(Listed(CheckSeason(t.show, D(4, 12, 2026), -3)).empty());
    const auto year = CheckSeason(t.show, D(4, 12, 2026), 1000);
    REQUIRE(year.timing.size() == 1);
    CHECK(year.timing[0].nights == 366);
    CHECK(Listed(CheckSeason(Show(), D(4, 12, 2026), 30)).empty());
}

TEST_CASE("A season checked a few nights at a time", "[calendar][season]") {
    // issue #165: checked in one go it held up the light frames
    TestShow t;
    AddBusyShow(t);
    const wxDateTime first = D(1, 11, 2026);
    const int count = 200;
    const auto whole = Listed(CheckSeason(t.show, first, count));
    REQUIRE(whole.size() > 50);

    SECTION("does one night a turn when there is no time for more, and finds the same") {
        SeasonChecker checker(t.show, first, count);
        CHECK(checker.GetCount() == count);
        for (int i = 0; i < count; ++i) {
            REQUIRE(checker.GetChecked() == i);
            REQUIRE_FALSE(checker.IsDone());
            REQUIRE(checker.CheckFor(std::chrono::microseconds(0)) == (i == count - 1));
        }
        CHECK(checker.IsDone());
        CHECK(Listed(checker.GetResult()) == whole);
        // nothing is added after that
        CHECK(checker.CheckFor(std::chrono::hours(1)));
        CHECK(checker.GetChecked() == count);
        CHECK(Listed(checker.GetResult()) == whole);
    }
    SECTION("does them all in one turn when there is time") {
        SeasonChecker checker(t.show, first, count);
        CHECK(checker.CheckFor(std::chrono::hours(1)));
        CHECK(checker.GetChecked() == count);
        CHECK(Listed(checker.GetResult()) == whole);
    }
    SECTION("keeps to the show it started with when schedules are edited or deleted meanwhile") {
        SeasonChecker checker(t.show, first, count);
        for (int i = 0; i < 40; ++i) checker.CheckFor(std::chrono::microseconds(0));
        t.owned[0]->SetName("Renamed");
        t.owned[0]->SetPriority(9);
        t.owned[1]->SetEnabled(false);
        for (int i = 0; i < 40; ++i) checker.CheckFor(std::chrono::microseconds(0));
        t.owned.clear();
        t.show = Show();
        CHECK(checker.CheckFor(std::chrono::hours(1)));
        CHECK(Listed(checker.GetResult()) == whole);
        CHECK(checker.GetShow().schedules[0].schedule->GetName() == "Main");
    }
    SECTION("keeps to the location it started with when another show is loaded meanwhile") {
        // a show brings its own location, and sunset with it
        struct Restore {
            ~Restore() { Schedule::SetLocation(ShowLocation()); } // back to Sydney for the other tests
        } restore;
        ShowLocation london, tromso;
        london.city = "London";
        tromso.custom = true;
        tromso.latitude = 69.6492; // no sunset at all in December
        tromso.longitude = 18.9553;
        t.Add(t.Playlist("Dark", { { "Song", 30 } }), { { "Name", "Dark" }, { "StartTime", "sunset" }, { "EndTime", "sunrise" }, { "Loop", "TRUE" } });
        Schedule::SetLocation(london);
        const auto inLondon = Listed(CheckSeason(t.show, first, count));
        for (const auto& other : { ShowLocation(), tromso }) {
            Schedule::SetLocation(other);
            REQUIRE(Listed(CheckSeason(t.show, first, count)) != inLondon);
            Schedule::SetLocation(london);
            SeasonChecker checker(t.show, first, count);
            for (int i = 0; i < 40; ++i) checker.CheckFor(std::chrono::microseconds(0));
            Schedule::SetLocation(other);
            CHECK(checker.CheckFor(std::chrono::hours(1)));
            CHECK(Listed(checker.GetResult()) == inLondon);
        }
    }
    SECTION("nothing to check is done at once") {
        SeasonChecker checker(t.show, first, 0);
        CHECK(checker.IsDone());
        CHECK(checker.CheckFor(std::chrono::microseconds(0)));
        CHECK(checker.GetChecked() == 0);
    }
}

namespace {

Branch LoopBranch(int every, int from, int trueStep, int falseStep = -1) {
    Branch b;
    b.condition = Branch::Condition::Loop;
    b.loopEvery = every;
    b.loopFrom = from;
    b.trueStep = trueStep;
    b.falseStep = falseStep;
    return b;
}

// "19:00 A" for each step that plays
std::vector<std::string> StepsOf(const std::vector<Play>& plays) {
    std::vector<std::string> res;
    for (const auto& p : plays) {
        if (p.kind == Play::Kind::Step) res.push_back(HM(p.start) + " " + p.step);
    }
    return res;
}

using Steps = std::vector<std::string>;

} // namespace

TEST_CASE("Play-by-play follows branch steps", "[calendar][branch]") {
    // issue #95: branch steps were shown as steps of their own and never followed
    TestShow t;
    const wxDateTime night = D(4, 12, 2026);
    auto steps = [&t](int pl) -> std::vector<Step>& { return t.show.playlists[pl].steps; };

    SECTION("carrying on") {
        int pl = t.Playlist("Show", { { "A", 10 }, { "Branch", 0 }, { "B", 10 } });
        steps(pl)[1].branch = LoopBranch(2, 2, 0);
        t.Add(pl, { { "StartTime", "19:00" }, { "EndTime", "20:00" } });
        CHECK(StepsOf(PlayByPlay(t.show, night)) == Steps{ "19:00 A", "19:10 B" });
    }
    SECTION("by loop, counting the pass about to start") {
        int pl = t.Playlist("Show", { { "Branch", 0 }, { "A", 10 }, { "B", 10 } });
        steps(pl)[0].branch = LoopBranch(2, 2, 2); // every second pass goes straight to B
        t.Add(pl, { { "StartTime", "19:00" }, { "EndTime", "20:00" }, { "Loop", "TRUE" }, { "HardStop", "TRUE" } });
        CHECK(StepsOf(PlayByPlay(t.show, night)) == Steps{ "19:00 A", "19:10 B", "19:20 B", "19:30 A", "19:40 B", "19:50 B" });
    }
    SECTION("by time of day, at the time the branch is reached") {
        int pl = t.Playlist("Show", { { "A", 10 }, { "Branch", 0 }, { "Early", 10 }, { "Late", 10 } });
        Branch b;
        b.condition = Branch::Condition::TimeOfDay;
        b.startTime = 19 * 60 + 30;
        b.endTime = 23 * 60;
        b.trueStep = 3;
        steps(pl)[1].branch = b;
        t.Add(pl, { { "StartTime", "19:00" }, { "EndTime", "20:00" }, { "Loop", "TRUE" }, { "HardStop", "TRUE" } });
        CHECK(StepsOf(PlayByPlay(t.show, night)) == Steps{ "19:00 A", "19:10 Early", "19:20 Late", "19:30 A", "19:40 Late", "19:50 A" });
    }
    SECTION("playing a playlist, then carrying on") {
        int other = t.Playlist("Other", { { "X", 5 }, { "Y", 5 } });
        int pl = t.Playlist("Show", { { "A", 10 }, { "Branch", 0 }, { "B", 10 } });
        steps(pl)[1].branch = Branch{};
        steps(pl)[1].branch->truePlayList = other;
        t.Add(pl, { { "StartTime", "19:00" }, { "EndTime", "20:00" } });
        auto plays = PlayByPlay(t.show, night);
        CHECK(StepsOf(plays) == Steps{ "19:00 A", "19:10 X", "19:15 Y", "19:20 B" });
        REQUIRE(plays.size() == 4);
        CHECK(plays[1].note.find("from playlist Other") != std::string::npos);
        CHECK(plays[3].note.empty());
    }
    SECTION("playing a playlist as the last thing") {
        int other = t.Playlist("Other", { { "X", 5 } });
        int pl = t.Playlist("Show", { { "A", 10 }, { "Branch", 0 } });
        steps(pl)[1].branch = Branch{};
        steps(pl)[1].branch->truePlayList = other;
        t.Add(pl, { { "StartTime", "19:00" }, { "EndTime", "20:00" } });
        CHECK(StepsOf(PlayByPlay(t.show, night)) == Steps{ "19:00 A", "19:10 X" });
    }
    SECTION("to a first or last step that only plays once") {
        int pl = t.Playlist("Show", { { "Intro", 5 }, { "A", 10 }, { "Branch", 0 }, { "B", 10 }, { "End", 5 } }, true, true);
        SECTION("the last ends the playlist") {
            steps(pl)[2].branch = LoopBranch(1, 1, 4);
            t.Add(pl, { { "StartTime", "19:00" }, { "EndTime", "20:00" }, { "Loop", "TRUE" } });
            CHECK(StepsOf(PlayByPlay(t.show, night)) == Steps{ "19:00 Intro", "19:05 A", "19:15 End" });
        }
        SECTION("the first plays again") {
            steps(pl)[2].branch = LoopBranch(100, 2, 0);
            t.Add(pl, { { "StartTime", "19:00" }, { "EndTime", "19:45" }, { "Loop", "TRUE" }, { "HardStop", "TRUE" } });
            CHECK(StepsOf(PlayByPlay(t.show, night)) == Steps{ "19:00 Intro", "19:05 A", "19:15 B", "19:25 A", "19:35 Intro", "19:40 A" });
        }
    }
    SECTION("back to the start, until the end time") {
        // issue #237: the scheduler followed the branch all night, and so did this
        for (const bool lastOnce : { false, true }) {
            for (const char* finishLoop : { "FALSE", "TRUE" }) {
                TestShow o;
                INFO("last step once " << lastOnce << ", stop at end of loop " << finishLoop);
                int pl = o.Playlist("Show", { { "A", 10 }, { "B", 10 }, { "Branch", 0 } }, false, lastOnce);
                o.show.playlists[pl].steps[2].branch = LoopBranch(1, 1, 0);
                o.Add(pl, { { "StartTime", "19:00" }, { "EndTime", "19:25" }, { "Loop", "TRUE" }, { "StopAtEndOfLoop", finishLoop } });
                Steps expected{ "19:00 A", "19:10 B", "19:20 A" };
                if (std::string(finishLoop) == "TRUE") expected.push_back("19:30 B");
                CHECK(StepsOf(PlayByPlay(o.show, night)) == expected);
            }
        }
        // the end steps play
        int pl = t.Playlist("Show", { { "A", 10 }, { "Branch", 0 }, { "B", 10 }, { "End", 5 } }, false, true);
        steps(pl)[1].branch = LoopBranch(1, 1, 0);
        t.Add(pl, { { "StartTime", "19:00" }, { "EndTime", "19:15" }, { "Loop", "TRUE" }, { "StopAtEndOfLoop", "TRUE" } });
        CHECK(StepsOf(PlayByPlay(t.show, night)) == Steps{ "19:00 A", "19:10 A", "19:20 End" });
    }
    SECTION("branches that only lead to each other end the playlist") {
        int pl = t.Playlist("Show", { { "One", 0 }, { "Two", 0 } });
        steps(pl)[0].branch = LoopBranch(1, 1, 1);
        steps(pl)[1].branch = LoopBranch(1, 1, 0);
        t.Add(pl, { { "StartTime", "19:00" }, { "EndTime", "20:00" }, { "Loop", "TRUE" } });
        CHECK(StepsOf(PlayByPlay(t.show, night)).empty());
    }
    SECTION("shuffling passes over them") {
        int pl = t.Playlist("Show", { { "A", 10 }, { "Branch", 0 }, { "B", 10 } });
        steps(pl)[1].branch = LoopBranch(1, 1, 0);
        t.Add(pl, { { "StartTime", "19:00" }, { "EndTime", "20:00" }, { "Random", "TRUE" } });
        CHECK(StepsOf(PlayByPlay(t.show, night)) == Steps{ "19:00 A", "19:10 B" });
    }
}
