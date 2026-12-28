#pragma once

/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

// What the scheduler will do, night by night, for the calendar. Nothing here has its own idea of when a schedule
// runs: windows come from Schedule::GetWindowStartingOn (IsActiveAt), restarts from Schedule::ShouldFireAt and the
// ranking of active schedules from Schedule::PlaysBefore, the same calls ScheduleManager::CheckSchedule makes.
//
// It works on a snapshot of the show (Show) rather than on PlayList objects, so it needs no windows, no media and no
// locks, and can be unit tested.

#include <wx/datetime.h>

#include <chrono>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>

class Schedule;

namespace ScheduleCalendar {

// What a branch step does (see PlayListItemBranch): it never plays, but picks the step that does
struct Branch {
    enum class Condition { TimeOfDay, Loop, Always };
    Condition condition = Condition::Always;
    int startTime = 0; // minutes after midnight
    int endTime = 0;
    int loopEvery = 1;
    int loopFrom = 1;
    // indexes into PlayListInfo::steps; -1 carries on with the step after the branch
    int trueStep = -1;
    int falseStep = -1;
    int truePlayList = -1; // index into Show::playlists: when true, play this and then carry on
};

struct Step {
    std::string name;
    long long lengthMS = 0;
    std::optional<Branch> branch;
};

struct PlayListInfo {
    std::string name;
    std::vector<Step> steps; // in order, without "every step" steps (which play alongside the others)
    bool firstOnce = false;  // the first step only plays on the first pass
    bool lastOnce = false;   // the last step only plays when the playlist ends
};

struct Entry {
    const Schedule* schedule = nullptr;
    int playlist = -1; // index into Show::playlists
};

// the show, with its schedules in the order the scheduler checks them: playlist order, then schedule order
struct Show {
    std::vector<PlayListInfo> playlists;
    std::vector<Entry> schedules;
};

// a schedule's window on one night
struct Window {
    int entry = -1; // index into Show::schedules
    wxDateTime start;
    wxDateTime end;
    bool enabled = true;
    bool skipped = false; // a skip date

    bool Competes() const { return enabled && !skipped; }
};

struct Night {
    wxDateTime date;
    std::string holidays;        // the holidays on this date, comma separated
    std::vector<Window> windows; // the schedules starting this night, by start time then the scheduler's order
    // pairs of windows (indexes into windows) that run at the same time with the same priority: the one that
    // started first (then the one checked first) plays, the other waits
    std::vector<std::pair<int, int>> samePriority;
};

// the windows starting on a night; inactive schedules only when includeInactive
std::vector<Window> WindowsOn(const Show& show, const wxDateTime& night, bool includeInactive);
Night NightOf(const Show& show, const wxDateTime& date, bool includeInactive);
// the dates from one night to another, whatever the clocks do in between
int DaysBetween(const wxDateTime& from, const wxDateTime& to);
std::vector<Night> NightsFrom(const Show& show, const wxDateTime& first, int count, bool includeInactive);
// the names of the holidays (those Holidays::IsShown offers) on a date, comma separated
std::string HolidaysOn(const wxDateTime& date);

// one row of a night's play-by-play
struct Play {
    enum class Kind {
        Step,    // a step plays
        Dark     // nothing plays between two windows of the night
    };
    Kind kind = Kind::Step;
    int entry = -1; // the schedule playing (index into Show::schedules); -1 when dark
    std::string step;
    wxDateTime start;
    wxDateTime end;
    std::string note; // why it starts or ends where it does, when that's not just the step's length
};

// Something in a night's play-by-play worth a look
struct Finding {
    enum class Kind {
        RunsLate,   // the schedule's last step runs past its end time
        StartsLate, // the schedule waited for another's step to finish (it interrupts gracefully)
        CutOff,     // a hard stop at the end time cut a step short
        GoesDark    // nothing plays while a schedule is on
    };
    static constexpr long long LATE_MS = 60000;  // shorter delays are not findings
    static constexpr long long DARK_MS = 120000; // nor are shorter gaps

    Kind kind = Kind::RunsLate;
    int entry = -1; // the schedule (index into Show::schedules); for GoesDark the highest ranked one on, or -1
    wxDateTime at;  // when it happens
    long long amountMS = 0; // how late, how much of the step was left, or how long it was dark
};

// "4:39", or "1:02:03"
std::string Duration(long long ms);
// "Christmas runs 3:20 past its end time"
std::string Describe(const Show& show, const Finding& finding);

// The night played out step by step from the step lengths: who has the lights is decided as CheckSchedule decides
// it (the highest ranked active schedule whose playlist is running, or that should fire again), a higher priority
// suspends a lower one (at the end of the step when it interrupts gracefully) which later resumes, and at a window's
// end the playlist is hard stopped, finishes its loop or finishes its step and plays its last step. It is an
// estimate: random orders are taken in order, a playlist played by a branch is taken in order as part of the
// playlist that called it, and the minute the scheduler checks on is not modelled.
// Bounded: at most maxPlays rows, and nothing more than two days after the night.
// The findings, by time, go in findings when it is given.
std::vector<Play> PlayByPlay(const Show& show, const wxDateTime& night, size_t maxPlays = 2000, std::vector<Finding>* findings = nullptr);

// A range of nights checked at once
struct SeasonCheck {
    struct Clash {
        wxDateTime night;
        int a = -1; // schedules (indexes into Show::schedules) on at the same time with the same priority
        int b = -1;
    };
    struct Skipped {
        wxDateTime night;
        int entry = -1;
    };
    // a kind of finding for one schedule, over the nights it happened on
    struct Timing {
        int entry = -1;
        Finding::Kind kind = Finding::Kind::RunsLate;
        int nights = 0;
        long long worstMS = 0;
        wxDateTime worstNight;
        wxDateTime lastNight; // the last night it happened on
    };

    std::vector<wxDateTime> noShow; // nights with nothing on, between the first and the last night with a show
    std::vector<Clash> clashes;
    std::vector<Skipped> skipped;
    std::vector<Timing> timing; // by schedule, then kind
};

// Checks count nights (at most a year) from first, all in one go. Inactive schedules are left out.
SeasonCheck CheckSeason(const Show& show, const wxDateTime& first, int count);

// CheckSeason a few nights at a time, so that a long check does not hold up the main thread (which makes the light
// frames). It works on its own copies of the schedules, which keep the show's location: they can be edited or deleted,
// or another show loaded, before it is done.
class SeasonChecker {
public:
    SeasonChecker(const Show& show, const wxDateTime& first, int count);

    // checks nights until the budget is used up, but always at least one; true when all are checked
    bool CheckFor(std::chrono::microseconds budget);
    bool IsDone() const { return _checked == _count; }
    int GetCount() const { return _count; }
    int GetChecked() const { return _checked; }
    // the show as it was at the start: what the result's entries refer to
    const Show& GetShow() const { return _show; }
    const SeasonCheck& GetResult() const { return _result; } // complete once IsDone()

private:
    void CheckNight();
    const std::vector<Window>& WindowsOf(const wxDateTime& night);

    Show _show;
    std::vector<std::shared_ptr<const Schedule>> _schedules; // what _show points to
    int _count = 0;
    int _checked = 0;
    wxDateTime _next;
    SeasonCheck _result;
    bool _shown = false;            // a night with a show has been seen
    std::vector<wxDateTime> _empty; // the nights without one since the last
    // a night's play-by-play also needs the windows of the nights either side, so each is kept until it's not needed
    std::map<wxDateTime, std::vector<Window>> _windows;
};

} // namespace ScheduleCalendar
