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

#include <wx/wx.h>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

class wxWindow;
class wxXmlNode;
struct ShowLocation;

// a ShowLocation worked out to where the sun times are for
struct SunLocation {
    bool known = true;
    double latitude = 0;
    double longitude = 0;
};

class Schedule
{
    wxUint32 _id;
    std::string _name;
    std::string _dow;
    int _lastSavedChangeCount;
    int _changeCount;
	wxDateTime _startDate;
	wxDateTime _endDate;
	wxDateTime _startTime;
    std::string _startTimeString;
	wxDateTime _endTime;
    std::string _endTimeString;
	bool _loop;
	int _loops;
	bool _random;
    bool _everyYear;
    int _priority;
    bool _active = false;
    bool _enabled;
    bool _gracefullyInterrupt;
    int _nthDay;
    int _nthDayOffset;
    std::string _fireFrequency;
    int _onOffsetMins = 0;
    int _offOffsetMins = 0;
    int _addedMins = 0; // by AddMinsToEndTime, already in the off time
    bool _hardStop = false;
    bool _stopAtEndOfLoop = false; // at the off time finish the playlist's current loop rather than its current step
    // nights the schedule does not run (dates only, sorted); month and day only when it repeats every year
    std::vector<wxDateTime> _skipDates;
    // a start/end date can follow a holiday (plus or minus some days) instead of a fixed date; _startDate/_endDate
    // then hold the resolved date (what older versions read)
    std::string _startHoliday;
    int _startHolidayOffset = 0;
    std::string _endHoliday;
    int _endHolidayOffset = 0;
    wxDateTime _lastFired;
    std::optional<SunLocation> _keptLocation; // see KeepLocation

    // set when both times are sun times and the sun stays on one side all day: whether the window is the whole day
    std::optional<bool> SunWindowAllDay(const wxDateTime& date) const;
    void SetTime(wxDateTime& toset, const wxDateTime& time, const std::string& timeString, int offset) const;
    // the latest start time at or before now, whether or not the schedule ran then
    wxDateTime GetLastStartTime(const wxDateTime& now) const;
    // minutes between firings, 0 for Fire once
    int GetFireIntervalMinutes() const;
    // the end of the date range of a schedule that runs all day: with 00:00 the end date is still one of its days
    static void AllDayEnd(wxDateTime& end);
    bool IsOkDOW(const wxDateTime& date) const;
    bool IsOkNthDay(const wxDateTime& date) const;
    bool IsSkipDate(const wxDateTime& night) const;
    // the date range (season) that applies at now; for every year schedules the most recent one to have started
    void GetDateRange(const wxDateTime& now, wxDateTime& start, wxDateTime& end) const;
    // the start or end date in the given year: the holiday plus its offset, or the fixed date moved to that year
    wxDateTime DateFor(bool start, int year) const;
    // the end of the every year season that starts on start in the given year
    wxDateTime SeasonEnd(const wxDateTime& start, int year) const;
    // the year of the holiday a stored date was resolved from (the offset can carry it into another year)
    int HolidayYear(bool start) const;
    // for every year schedules: the season running on today, otherwise the next one
    void GetCurrentOrNextSeason(const wxDateTime& today, wxDateTime& start, wxDateTime& end) const;
    // the next day worth trying after day: skips most days between two seasons of an every year schedule
    wxDateTime GetNextDayToTry(const wxDateTime& day) const;
    // GetNextStartAfter, which also gives how many days it had to try
    wxDateTime FindNextStart(const wxDateTime& from, int maxDays, int& daysTried) const;
    // IsActiveAt that also records the result as the schedule's active state
    bool CheckActiveAt(const wxDateTime& now);
    // IsActiveAt, optionally ignoring whether the schedule is enabled and its skip dates (so a calendar can still
    // show where an inactive or skipped window would be)
    bool ActiveAt(const wxDateTime& now, bool honourEnabledAndSkips) const;

    friend struct ScheduleTestAccess; // tests/unit

    public:

        static int GetMaxSchedulePriority() { return 20; }
        static int GetMaxSchedulePriorityBelowQueued() { return 10; }


        // where the show is, for sun based times; set on the main thread, read by any
        static void SetLocation(const ShowLocation& location);
        // work the sun times out for where the show is now, whatever SetLocation says later: for a copy that has to
        // stay the same when another show is loaded
        void KeepLocation();
        // sunrise, sunset, dawn or dusk (sunup and sundown are older names for sunrise and sunset)
        static bool IsSunTime(const std::string& time);
        // a time of day as hh:mm (or hh:mm:ss), or a sun time such as sunset
        static bool IsValidTime(const std::string& time);
        wxUint32 GetId() const { return _id; }
        bool operator<(const Schedule& rhs) const { return _priority < rhs._priority; }
        // the order the scheduler ranks active schedules in: a higher priority plays first. Between equal priorities
        // ScheduleManager keeps the order they became active (a stable sort), so the one that started first plays.
        static bool PlaysBefore(const Schedule& a, const Schedule& b) { return a._priority > b._priority; }
        bool operator==(const Schedule& rhs) const { return _id == rhs._id; }
        int GetPriority() const { return _priority; }
        void SetPriority(int priority) { if (_priority != priority) { _priority = priority; _changeCount++; } }
        std::string GetName() const { return _name; }
        // whether name names this schedule: commands match schedule names without regard to case
        bool IsNamed(const std::string& name) const { return !name.empty() && wxString(_name).IsSameAs(wxString(name), false); }
        void SetName(const std::string& name) { if (_name != name) { _name = name; _changeCount++; } }
        std::string GetStartTimeAsString() const { if (_startTimeString == "") return _startTime.Format("%H:%M").ToStdString(); else return _startTimeString; }
        std::string GetEndTimeAsString() const { if (_endTimeString == "") return _endTime.Format("%H:%M").ToStdString(); else return _endTimeString; }
        void SetStartTime(const std::string& start);
        void SetEndTime(const std::string& end);
        void SetLoops(int loops) { if (_loops != loops) { _loops = loops; _changeCount++; } }
        void SetOnOffsetMins(int offsetMins) { if (_onOffsetMins != offsetMins) { _onOffsetMins = offsetMins; _changeCount++; } }
        void SetOffOffsetMins(int offsetMins) { if (_offOffsetMins != offsetMins) { _offOffsetMins = offsetMins; _changeCount++; } }
        int GetLoops() const { return _loops; }
        void SetLoop(bool loop) { if (_loop != loop) { _loop = loop; _changeCount++; } }
        int GetNthDay() const { return _nthDay; }
        void SetNthDay(int nthDay) { if (_nthDay != nthDay) { _nthDay = nthDay; _changeCount++; } }
        bool IsHardStop() const { return _hardStop; }
        void SetHardStop(bool hardStop) { if (_hardStop != hardStop) { _hardStop = hardStop; _changeCount++; } }
        std::string GetStartHoliday() const { return _startHoliday; }
        void SetStartHoliday(const std::string& holiday) { if (_startHoliday != holiday) { _startHoliday = holiday; _changeCount++; } }
        int GetStartHolidayOffset() const { return _startHolidayOffset; }
        void SetStartHolidayOffset(int days) { if (_startHolidayOffset != days) { _startHolidayOffset = days; _changeCount++; } }
        std::string GetEndHoliday() const { return _endHoliday; }
        void SetEndHoliday(const std::string& holiday) { if (_endHoliday != holiday) { _endHoliday = holiday; _changeCount++; } }
        int GetEndHolidayOffset() const { return _endHolidayOffset; }
        void SetEndHolidayOffset(int days) { if (_endHolidayOffset != days) { _endHolidayOffset = days; _changeCount++; } }
        // the start and end dates with any holiday resolved: for one-off schedules in the year the stored date was
        // resolved for, for every year schedules the current or next season
        wxDateTime GetEffectiveStartDate() const;
        wxDateTime GetEffectiveEndDate() const;
        bool IsStopAtEndOfLoop() const { return _stopAtEndOfLoop; }
        void SetStopAtEndOfLoop(bool stop) { if (_stopAtEndOfLoop != stop) { _stopAtEndOfLoop = stop; _changeCount++; } }
        const std::vector<wxDateTime>& GetSkipDates() const { return _skipDates; }
        void SetSkipDates(const std::vector<wxDateTime>& dates);
        // YYYY-MM-DD dates separated by commas, as stored in the show file
        std::string GetSkipDatesAsString() const;
        // adds the YYYY-MM-DD dates in text (separated by commas, semicolons or spaces) to dates; false if any is not a date
        static bool ParseSkipDates(const std::string& text, std::vector<wxDateTime>& dates);
        int GetNthDayOffset() const { return _nthDayOffset; }
        void SetNthDayOffset(int nthDayOffset) { if (_nthDayOffset != nthDayOffset) { _nthDayOffset = nthDayOffset; _changeCount++; } }
        void SetEnabled(bool enabled) { if (_enabled != enabled) { _enabled = enabled; _changeCount++; } }
        bool GetLoop() const { return _loop; }
        int GetOnOffsetMins() const { return _onOffsetMins; }
        int GetOffOffsetMins() const { return _offOffsetMins; }
        bool GetEnabled() const { return _enabled; }
        void SetRandom(bool random) { if (_random != random) { _random = random; _changeCount++; } }
        bool GetRandom() const { return _random; }
        void SetFireFrequency(std::string fireFrequency) { if (_fireFrequency != fireFrequency) { _fireFrequency = fireFrequency; _changeCount++; } }
        std::string GetFireFrequency() const { return _fireFrequency; }
        void SetEveryYear(bool everyYear) { if (_everyYear != everyYear) { _everyYear = everyYear; _changeCount++; } }
        bool GetEveryYear() const { return _everyYear; }
        void SetGracefullyInterrupt(bool gracefullyInterrupt) { if (_gracefullyInterrupt != gracefullyInterrupt) { _gracefullyInterrupt = gracefullyInterrupt; _changeCount++; } }
        bool GetGracefullyInterrupt() const { return _gracefullyInterrupt; }
        bool IsOnDOW(const std::string& dow) const;
        void SetDOW(bool mon, bool tue, bool wed, bool thu, bool fri, bool sat, bool sun);
        wxDateTime GetStartDate() const { return _startDate; }
        wxDateTime GetEndDate() const { return _endDate; }
        wxDateTime GetStartTime() const;
        // when a repeating schedule that is active at now next fires
        wxDateTime GetNextFireTime(const wxDateTime& now = wxDateTime::Now()) const;
        // how long ago the schedule was due to start its playlist: for a repeating one, its latest firing time
        wxTimeSpan GetTimeSinceDue(const wxDateTime& now = wxDateTime::Now()) const;
        void SetStartDate(const wxDateTime& start) { if (_startDate != start) { _startDate = start; _changeCount++; } }
        void SetEndDate(const wxDateTime& end) { if (_endDate != end) { _endDate = end; _changeCount++; } }
        bool IsDirty() const { return _lastSavedChangeCount != _changeCount; }
        void ClearDirty() { _lastSavedChangeCount = _changeCount; }
        std::string GetJSON(const std::string& reference);
        Schedule();
        Schedule(wxXmlNode* node);
        Schedule(const Schedule& schedule, bool newid = false);
        virtual ~Schedule() {}
		void Load(wxXmlNode* node);
		wxXmlNode* Save();
		Schedule* Configure(wxWindow* parent, const std::string& playListName);
        bool IsActive() const { return _active; }
        bool CheckActive();
        // whether the schedule would be active at now; changes nothing
        bool IsActiveAt(const wxDateTime& now) const;
        // the first start time after from, looking up to maxDays ahead; the epoch if there is none
        wxDateTime GetNextStartAfter(const wxDateTime& from, int maxDays = 400) const;
        // whether the schedule is on at now, and has been off since from: that window began after it
        bool HasBegunAgain(const wxDateTime& from, const wxDateTime& now) const;
        // the window (start, end) that starts on the given night, if there is one, worked out by IsActiveAt. An
        // inactive schedule or a skip date still gets its window (skipped is set for a skip date) so a calendar can
        // show it; check GetEnabled() and skipped before treating it as one that runs.
        bool GetWindowStartingOn(const wxDateTime& night, wxDateTime& start, wxDateTime& end, bool& skipped) const;
        std::string GetNextTriggerTime() { return GetNextTriggerTime(GetNextTriggerDateTime()); }
        // the same as text, for what GetNextTriggerDateTime just gave
        std::string GetNextTriggerTime(const wxDateTime& next) const;
        std::string GetNextEndTime(const wxDateTime& now = wxDateTime::Now()) const;
        void AddMinsToEndTime(int mins);
        // the same for a show that runs at now; true if its off time had passed and it is on again
        bool AddMinsToRunning(int mins, const wxDateTime& now = wxDateTime::Now());
        // for the copy a running show keeps: take over the settings of the schedule it was made from, edited since
        void UpdateFrom(const Schedule& edited);
        wxDateTime GetNextTriggerDateTime();
        // the next date, from the given one, that every nth day matches
        std::string GetNextNthDay(const wxDateTime& from = wxDateTime::Now()) const;
        bool ShouldFire(const wxDateTime& now = wxDateTime::Now()) const;
        // whether a schedule that is active at now should (re)start its playlist, given when it last did
        bool ShouldFireAt(const wxDateTime& now, const wxDateTime& lastFired) const;
        // whether a schedule that is active and has already played should play again now; "Fire once" never does
        bool ShouldFireAgain(const wxDateTime& now = wxDateTime::Now()) const { return _fireFrequency != "Fire once" && ShouldFire(now); }
        // the playlist was (re)started at now, so a repeating schedule doesn't fire again in that minute
        void DidFire(const wxDateTime& now = wxDateTime::Now());
};

// When schedules run next, each worked out only once. For one update of the window, which shows it in several places;
// don't keep it any longer, as time goes on and schedules are edited.
class NextTriggers
{
    std::unordered_map<Schedule*, wxDateTime> _next;

    public:

        wxDateTime Get(Schedule* schedule)
        {
            const auto [it, added] = _next.try_emplace(schedule);
            if (added) it->second = schedule->GetNextTriggerDateTime();
            return it->second;
        }
};
