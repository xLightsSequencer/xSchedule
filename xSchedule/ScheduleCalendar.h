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

#include <string>
#include <vector>

class Schedule;

namespace ScheduleCalendar {

struct Step {
    std::string name;
    long long lengthMS = 0;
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

// The night played out step by step from the step lengths: who has the lights is decided as CheckSchedule decides
// it (the highest ranked active schedule whose playlist is running, or that should fire again), a higher priority
// suspends a lower one (at the end of the step when it interrupts gracefully) which later resumes, and at a window's
// end the playlist is hard stopped, finishes its loop or finishes its step and plays its last step. It is an
// estimate: random orders are taken in order and the minute the scheduler checks on is not modelled.
// Bounded: at most maxPlays rows, and nothing more than two days after the night.
std::vector<Play> PlayByPlay(const Show& show, const wxDateTime& night, size_t maxPlays = 2000);

} // namespace ScheduleCalendar
