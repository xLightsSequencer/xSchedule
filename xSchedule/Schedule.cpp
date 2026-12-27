/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "Schedule.h"
#include "ScheduleDialog.h"
#include <wx/xml/xml.h>
#include <wx/tokenzr.h>
#include <algorithm>
#include <cmath>
#include <mutex>
#include <log.h>
#include "City.h"
#include "Holidays.h"
#include "../xlights/src-core/utils/UtilFunctions.h"

int __scheduleid = 0;

namespace {
// The show's location for sun based times. Options change it on the main thread; schedules are checked on the main
// thread too, but plugins can query them from their own threads, so it is copied under a lock.
struct SunLocation {
    bool known = true;
    double latitude = 0;
    double longitude = 0;
};
std::mutex __locationLock;
SunLocation __location = { true, -33.861481, 151.205475 }; // Sydney, the default city

SunLocation GetSunLocation()
{
    std::lock_guard<std::mutex> lock(__locationLock);
    return __location;
}

City::SunEvent SunEventOf(const std::string& timeString)
{
    if (timeString == "sunrise" || timeString == "sunup") return City::SunEvent::Sunrise;
    if (timeString == "dawn") return City::SunEvent::Dawn;
    if (timeString == "dusk") return City::SunEvent::Dusk;
    return City::SunEvent::Sunset;
}

bool IsMorning(City::SunEvent event)
{
    return event == City::SunEvent::Sunrise || event == City::SunEvent::Dawn;
}

// dawn and dusk are saved as sunrise and sunset plus a twilight flag, so older versions read them as sunrise and sunset
std::string LoadTime(wxXmlNode* node, const char* attribute, const char* defaultTime, const char* twilightAttribute, wxDateTime& time)
{
    std::string s = node->GetAttribute(attribute, defaultTime).Lower().ToStdString();
    if (node->GetAttribute(twilightAttribute, "FALSE") == "TRUE") {
        if (s == "sunrise" || s == "sunup") {
            s = "dawn";
        } else if (s == "sunset" || s == "sundown") {
            s = "dusk";
        }
    }
    if (Schedule::IsSunTime(s)) {
        time.ParseTime("0:00");
        return s;
    }
    time.ParseTime(s);
    return "";
}

void SaveTime(wxXmlNode* node, const char* attribute, const char* twilightAttribute, const std::string& sunTime, const wxDateTime& time)
{
    if (sunTime == "dawn" || sunTime == "dusk") {
        node->AddAttribute(attribute, sunTime == "dawn" ? "sunrise" : "sunset");
        node->AddAttribute(twilightAttribute, "TRUE");
    } else if (sunTime != "") {
        node->AddAttribute(attribute, sunTime);
    } else {
        node->AddAttribute(attribute, time.Format("%H:%M:%S"));
    }
}
}

void Schedule::SetLocation(const ShowLocation& location)
{
    SunLocation l;
    l.known = location.Resolve(l.latitude, l.longitude);
    std::lock_guard<std::mutex> lock(__locationLock);
    __location = l;
}

bool Schedule::IsSunTime(const std::string& time)
{
    return time == "sunrise" || time == "sunset" || time == "sunup" || time == "sundown" || time == "dawn" || time == "dusk";
}

bool Schedule::IsValidTime(const std::string& time)
{
    const wxString t = wxString(time).Lower();
    if (IsSunTime(t.ToStdString())) return true;

    // SetStartTime()/SetEndTime() keep the previous time when they can't read the text as a time
    for (const wxString format : { wxString("%H:%M"), wxString("%H:%M:%S") }) {
        wxDateTime dt;
        wxString::const_iterator end;
        if (dt.ParseFormat(t, format, &end) && end == t.end()) return true;
    }
    return false;
}

Schedule::Schedule(wxXmlNode* node)
{
    _lastFired = wxDateTime::Now() - wxTimeSpan(2, 0, 0, 0); // set the last time at least 2 hours ago
    _id = __scheduleid++;
    _changeCount = 0;
    _lastSavedChangeCount = 0;
    Schedule::Load(node);
}

wxDateTime Schedule::GetStartTime() const
{
    wxDateTime res = wxDateTime::Now();
    SetTime(res, _startTime, _startTimeString, _onOffsetMins);
    return res;
}

wxDateTime Schedule::GetNextFireTime(const wxDateTime& now) const
{
    // note if the next fire time is outside the current active window this isnt going to return a valid answer
    wxDateTime start = now;
    SetTime(start, _startTime, _startTimeString, _onOffsetMins);
    wxDateTime res = now;

    // int minute = now.GetMinute();

    res.SetMinute(start.GetMinute());

    if (_fireFrequency == "Fire every 90 minutes") {
        // counted from the start of the window: after midnight in one that runs past it, that was yesterday
        res = GetLastStartTime(now);
        while (res <= now) {
            res.Add(wxTimeSpan(1, 30));
        }
    } else {
        res.Subtract(wxTimeSpan(1));
    }

    if (_fireFrequency == "Fire every hour")
    {
        while (res <= now) {
            res.Add(wxTimeSpan(1));
        }
    }
    else if (_fireFrequency == "Fire every 30 minutes")
    {
        while (res <= now)
        {
            res.Add(wxTimeSpan(0, 30));
        }
    }
    else if (_fireFrequency == "Fire every 20 minutes")
    {
        while (res <= now)
        {
            res.Add(wxTimeSpan(0, 20));
        }
    }
    else if (_fireFrequency == "Fire every 15 minutes")
    {
        while (res <= now)
        {
            res.Add(wxTimeSpan(0, 15));
        }
    }
    else if (_fireFrequency == "Fire every 10 minutes")
    {
        while (res <= now)
        {
            res.Add(wxTimeSpan(0, 10));
        }
    }
    else if (_fireFrequency == "Fire every 5 minutes") {
        while (res <= now) {
            res.Add(wxTimeSpan(0, 5));
        }
    }
    else if (_fireFrequency == "Fire every 2 minutes")
    {
        while (res <= now)
        {
            res.Add(wxTimeSpan(0, 2));
        }
    }

    return res;
}

wxDateTime Schedule::GetLastStartTime(const wxDateTime& now) const
{
    wxDateTime start = now;
    SetTime(start, _startTime, _startTimeString, _onOffsetMins);
    if (start > now)
    {
        start = now - wxDateSpan::Day();
        SetTime(start, _startTime, _startTimeString, _onOffsetMins);
    }
    start.SetSecond(0);
    start.SetMillisecond(0);
    return start;
}

int Schedule::GetFireIntervalMinutes() const
{
    static const std::string EVERY = "Fire every ";
    if (_fireFrequency == EVERY + "hour") return 60;
    if (_fireFrequency.compare(0, EVERY.size(), EVERY) != 0) return 0;
    return (int)std::strtol(_fireFrequency.c_str() + EVERY.size(), nullptr, 10);
}

wxTimeSpan Schedule::GetTimeSinceDue(const wxDateTime& now) const
{
    const wxTimeSpan since = now - GetLastStartTime(now);
    const int interval = GetFireIntervalMinutes();
    if (interval <= 0) return since;
    return wxTimeSpan::Seconds(since.GetSeconds() % (interval * 60));
}

void Schedule::Load(wxXmlNode* node)
{
    _changeCount = 0;
    _lastSavedChangeCount = 0;

    _name = node->GetAttribute("Name", "<unnamed>");
    _dow = node->GetAttribute("DOW", "MonTueWedThuFriSatSun");
    _startDate.ParseDate(node->GetAttribute("StartDate", "01/01/2017"));
    _endDate.ParseDate(node->GetAttribute("EndDate", "01/01/2099"));
    _startTimeString = LoadTime(node, "StartTime", "19:00", "StartTwilight", _startTime);
    _endTimeString = LoadTime(node, "EndTime", "22:00", "EndTwilight", _endTime);
    _loop = node->GetAttribute("Loop", "FALSE") == "TRUE";
    _random = node->GetAttribute("Random", "FALSE") == "TRUE";
    _everyYear = node->GetAttribute("EveryYear", "FALSE") == "TRUE";
    _gracefullyInterrupt = node->GetAttribute("GracefullyInterrupt", "FALSE") == "TRUE";
    _enabled = node->GetAttribute("Enabled", "FALSE") == "TRUE";
    _loops = wxAtoi(node->GetAttribute("Loops", "0"));
    _onOffsetMins = wxAtoi(node->GetAttribute("OnOffsetMins", "0"));
    _offOffsetMins = wxAtoi(node->GetAttribute("OffOffsetMins", "0"));
    _hardStop = node->GetAttribute("HardStop", "FALSE") == "TRUE";
    _stopAtEndOfLoop = node->GetAttribute("StopAtEndOfLoop", "FALSE") == "TRUE";
    _priority = wxAtoi(node->GetAttribute("Priority", "0"));
    _nthDay = wxAtoi(node->GetAttribute("NthDay", "1"));
    _nthDayOffset = wxAtoi(node->GetAttribute("NthDayOffset", "0"));
    _fireFrequency = node->GetAttribute("FireFrequency", "Fire once");
    _startHoliday = node->GetAttribute("StartHoliday", "").ToStdString();
    _startHolidayOffset = wxAtoi(node->GetAttribute("StartHolidayOffset", "0"));
    _endHoliday = node->GetAttribute("EndHoliday", "").ToStdString();
    _endHolidayOffset = wxAtoi(node->GetAttribute("EndHolidayOffset", "0"));
    std::vector<wxDateTime> skip;
    ParseSkipDates(node->GetAttribute("SkipDates", "").ToStdString(), skip);
    _skipDates.clear();
    SetSkipDates(skip);
    _changeCount = 0;
}

wxXmlNode* Schedule::Save()
{
    wxXmlNode * node = new wxXmlNode(nullptr, wxXML_ELEMENT_NODE, "Schedule");

    node->AddAttribute("Name", _name);
    node->AddAttribute("DOW", _dow);
    // with a holiday these are the resolved dates, so older versions still get roughly the right season
    node->AddAttribute("StartDate", GetEffectiveStartDate().Format("%Y-%m-%d"));
    node->AddAttribute("EndDate", GetEffectiveEndDate().Format("%Y-%m-%d"));
    SaveTime(node, "StartTime", "StartTwilight", _startTimeString, _startTime);
    SaveTime(node, "EndTime", "EndTwilight", _endTimeString, _endTime);
    node->AddAttribute("Priority", wxString::Format(wxT("%i"), _priority));
    node->AddAttribute("NthDay", wxString::Format(wxT("%i"), _nthDay));
    node->AddAttribute("NthDayOffset", wxString::Format(wxT("%i"), _nthDayOffset));
    node->AddAttribute("OnOffsetMins", wxString::Format(wxT("%i"), _onOffsetMins));
    node->AddAttribute("OffOffsetMins", wxString::Format(wxT("%i"), _offOffsetMins));
    if (_hardStop) node->AddAttribute("HardStop", "TRUE");
    if (_stopAtEndOfLoop) node->AddAttribute("StopAtEndOfLoop", "TRUE");
    node->AddAttribute("FireFrequency", _fireFrequency);
    if (_loop)
    {
        node->AddAttribute("Loop", "TRUE");
        node->AddAttribute("Loops", wxString::Format(wxT("%i"), _loops));
    }
    if (_random)
    {
        node->AddAttribute("Random", "TRUE");
    }
    if (_enabled)
    {
        node->AddAttribute("Enabled", "TRUE");
    }
    if (_everyYear)
    {
        node->AddAttribute("EveryYear", "TRUE");
    }
    if (_gracefullyInterrupt)
    {
        node->AddAttribute("GracefullyInterrupt", "TRUE");
    }
    // newer settings are only written when used, so files that do not use them are unchanged
    if (_startHoliday != "") {
        node->AddAttribute("StartHoliday", _startHoliday);
        if (_startHolidayOffset != 0) node->AddAttribute("StartHolidayOffset", wxString::Format(wxT("%i"), _startHolidayOffset));
    }
    if (_endHoliday != "") {
        node->AddAttribute("EndHoliday", _endHoliday);
        if (_endHolidayOffset != 0) node->AddAttribute("EndHolidayOffset", wxString::Format(wxT("%i"), _endHolidayOffset));
    }
    if (!_skipDates.empty()) node->AddAttribute("SkipDates", GetSkipDatesAsString());

    return node;
}

Schedule::Schedule()
{
    _lastFired = wxDateTime::Now() - wxTimeSpan(2, 0, 0, 0); // set the last time at least 2 hours ago
    _active = false;
    _enabled = true;
    _id = __scheduleid++;
    _changeCount = 1;
    _lastSavedChangeCount = 0;
    _loop = true;
    _endDate.ParseDate("2099-01-01");
    _startDate.ParseDate("2017-01-01");
    _startTime.ParseTime("19:00");
    _endTime.ParseTime("22:00");
    _startTimeString = "";
    _endTimeString = "";
    _name = "<unnamed>";
    _random = false;
    _loops = 0;
    _onOffsetMins = 0;
    _offOffsetMins = 0;
    _hardStop = false;
    _everyYear = false;
    _gracefullyInterrupt = false;
    _priority = 5;
    _dow = "MonTueWedThuFriSatSun";
    _nthDay = 1;
    _nthDayOffset = 0;
    _fireFrequency = "Fire once";
}

std::string Schedule::GetJSON(const std::string& reference)
{
    std::string res = "{\"name\":\"" + JSONSafe(_name) +
        "\",\"id\":\"" + wxString::Format(wxT("%i"), _id).ToStdString() +
        "\",\"enabled\":\"" + std::string(_enabled ? "TRUE" : "FALSE") +
        "\",\"active\":\"" + std::string(CheckActive() ? "TRUE" : "FALSE") +
        "\",\"looping\":\"" + std::string(_loop ? "TRUE" : "FALSE") +
        "\",\"loops\":\"" + wxString::Format(wxT("%i"), _loops).ToStdString() +
        "\",\"random\":\"" + std::string(_random ? "TRUE" : "FALSE") +
        "\",\"nextactive\":\"" + GetNextTriggerTime();
 
    if (reference != "")
    {
        res += "\",\"reference\":\"" + JSONSafe(reference);
    }

    res += "\",\"scheduleend\":\"" + (CheckActive() ? GetNextEndTime() : "N/A") +
        "\"}";

    return res;
}

Schedule::Schedule(const Schedule& schedule, bool newid)
{
    _lastFired = schedule._lastFired;
    _active = schedule._active;
    _enabled = schedule._enabled;
    if (newid)
    {
        _id = __scheduleid++;
    }
    else
    {
        _id = schedule._id;
    }
    _changeCount = schedule._changeCount;
    _lastSavedChangeCount = schedule._lastSavedChangeCount;
    _loop = schedule._loop;
    _endDate = schedule._endDate;
    _startDate = schedule._startDate;
    _startTimeString = schedule._startTimeString;
    _startTime = schedule._startTime;
    _endTime = schedule._endTime;
    _endTimeString = schedule._endTimeString;
    _name = schedule._name;
    _random = schedule._random;
    _loops = schedule._loops;
    _onOffsetMins = schedule._onOffsetMins;
    _offOffsetMins = schedule._offOffsetMins;
    _hardStop = schedule._hardStop;
    _everyYear = schedule._everyYear;
    _gracefullyInterrupt = schedule._gracefullyInterrupt;
    _priority = schedule._priority;
    _dow = schedule._dow;
    _nthDay = schedule._nthDay;
    _nthDayOffset = schedule._nthDayOffset;
    _fireFrequency = schedule._fireFrequency;
    _startHoliday = schedule._startHoliday;
    _startHolidayOffset = schedule._startHolidayOffset;
    _endHoliday = schedule._endHoliday;
    _endHolidayOffset = schedule._endHolidayOffset;
    _stopAtEndOfLoop = schedule._stopAtEndOfLoop;
    _skipDates = schedule._skipDates;
}

Schedule* Schedule::Configure(wxWindow* parent)
{
    ScheduleDialog dlg(parent, this);

    if (dlg.ShowModal() == wxID_CANCEL)
    {
        return nullptr;
    }

    return this;
}

bool Schedule::IsOnDOW(const std::string& dow) const
{
    return wxString(_dow).Contains(dow);
}

void Schedule::SetDOW(bool mon, bool tue, bool wed, bool thu, bool fri, bool sat, bool sun)
{
    _dow = "";
    if (mon) _dow += "Mon";
    if (tue) _dow += "Tue";
    if (wed) _dow += "Wed";
    if (thu) _dow += "Thu";
    if (fri) _dow += "Fri";
    if (sat) _dow += "Sat";
    if (sun) _dow += "Sun";
}

std::optional<bool> Schedule::SunWindowAllDay(const wxDateTime& date) const
{
    if (!IsSunTime(_startTimeString) || !IsSunTime(_endTimeString))
    {
        return std::nullopt;
    }
    const SunLocation location = GetSunLocation();
    if (!location.known)
    {
        return std::nullopt;
    }
    const City::SunEvent startEvent = SunEventOf(_startTimeString);
    const City::SunEvent endEvent = SunEventOf(_endTimeString);
    if (IsMorning(startEvent) == IsMorning(endEvent))
    {
        return std::nullopt;
    }
    const auto startAbove = City::SunStaysAbove(location.latitude, location.longitude, date.GetDayOfYear(), startEvent);
    const auto endAbove = City::SunStaysAbove(location.latitude, location.longitude, date.GetDayOfYear(), endEvent);
    if (!startAbove.has_value() || !endAbove.has_value() || *startAbove != *endAbove)
    {
        return std::nullopt;
    }
    // a window that starts in the morning is the day, one that starts in the evening is the night
    return IsMorning(startEvent) == *startAbove;
}

void Schedule::SetTime(wxDateTime& toset, const wxDateTime& time, const std::string& timeString, int offset) const
{
    if (IsSunTime(timeString))
    {
        const City::SunEvent event = SunEventOf(timeString);

        const SunLocation location = GetSunLocation();
        if (location.known)
        {
            wxDateTime sun = City::GetSunTime(location.latitude, location.longitude, toset, event);
            sun += wxTimeSpan(0, offset);
            toset.SetHour(sun.GetHour());
            toset.SetMinute(sun.GetMinute());
        }
        else
        {
            const bool morning = event == City::SunEvent::Sunrise || event == City::SunEvent::Dawn;
            toset.SetHour(morning ? 6 : 20);
            toset.SetMinute(0);
        }
    }
    else
    {
        toset.SetHour(time.GetHour());
        toset.SetMinute(time.GetMinute());
    }
}

bool Schedule::IsOkDOW(const wxDateTime& date) const
{
    return (_dow.find(wxDateTime::GetEnglishWeekDayName(date.GetWeekDay(), wxDateTime::Name_Abbr).ToStdString()) != std::string::npos);
}

bool Schedule::CheckActive()
{
    return CheckActiveAt(wxDateTime::Now());
}

bool Schedule::ShouldFire() const
{
    bool fire = ShouldFireAt(wxDateTime::Now(), _lastFired);
    if (fire) {
        spdlog::debug("Schedule {} should fire now.", (const char*)_name.c_str());
    }
    return fire;
}

bool Schedule::ShouldFireAt(const wxDateTime& now, const wxDateTime& lastFired) const
{
    bool fire = true;
    wxDateTime start = now;
    SetTime(start, _startTime, _startTimeString, _onOffsetMins);
    wxTimeSpan gap = now - lastFired;
    wxTimeSpan sinceStart = now - start;
    // the first fire is at the start time itself; the interval checks below only cover the later ones
    bool atStart = !sinceStart.IsNegative() && sinceStart < wxTimeSpan(0, 1, 0, 0);

    int minute = now.GetMinute();

    if (_fireFrequency == "Fire every hour") {
        fire = false;
        if (minute == start.GetMinute() &&
            gap.IsLongerThan(wxTimeSpan(0, 59, 59, 0)) &&
            gap.GetMinutes() > 0 && (atStart || sinceStart.IsLongerThan(wxTimeSpan(0,59,59,0)))) {
            fire = true;
        }
    } 
    else if (_fireFrequency == "Fire every 90 minutes") {
        fire = false;
        // only every other half hour is one of its times, so the minute alone isn't enough
        if ((now - GetLastStartTime(now)).GetMinutes() % 90 == 0 &&
            gap.IsLongerThan(wxTimeSpan(0, 89, 59, 0)) &&
            gap.GetMinutes() > 0 && (atStart || sinceStart.IsLongerThan(wxTimeSpan(0, 89, 59, 0)))) {
            fire = true;
        }
    }
    else if (_fireFrequency == "Fire every 30 minutes") {
        fire = false;
        if ((minute == start.GetMinute() || minute == (start.GetMinute() + 30) % 60) &&
            gap.IsLongerThan(wxTimeSpan(0, 29, 59, 0)) &&
            gap.GetMinutes() > 0 && (atStart || sinceStart.IsLongerThan(wxTimeSpan(0, 29, 59, 0)))) {
            fire = true;
        }
    }
    else if (_fireFrequency == "Fire every 20 minutes") {
        fire = false;
        if ((minute == start.GetMinute() || minute == (start.GetMinute() + 20) % 60 ||
            minute == (start.GetMinute() + 40) % 60) &&
            gap.IsLongerThan(wxTimeSpan(0, 19, 59, 0)) &&
            gap.GetMinutes() > 0 && (atStart || sinceStart.IsLongerThan(wxTimeSpan(0, 19, 59, 0)))) {
            fire = true;
        }
    }
    else if (_fireFrequency == "Fire every 15 minutes") {
        fire = false;
        if ((minute == start.GetMinute() || minute == (start.GetMinute() + 15) % 60 ||
            minute == (start.GetMinute() + 30) % 60 || minute == (start.GetMinute() + 45) % 60) &&
            gap.IsLongerThan(wxTimeSpan(0, 14, 59, 0)) &&
            gap.GetMinutes() > 0 && (atStart || sinceStart.IsLongerThan(wxTimeSpan(0, 14, 59, 0)))) {
            fire = true;
        }
    }
    else if (_fireFrequency == "Fire every 10 minutes") {
        fire = false;
        if ((minute == start.GetMinute() || minute == (start.GetMinute() + 10) % 60 ||
            minute == (start.GetMinute() + 20) % 60 || minute == (start.GetMinute() + 30) % 60 ||
            minute == (start.GetMinute() + 40) % 60 || minute == (start.GetMinute() + 50) % 60) &&
            gap.IsLongerThan(wxTimeSpan(0, 9, 59, 0)) &&
            gap.GetMinutes() > 0 && (atStart || sinceStart.IsLongerThan(wxTimeSpan(0, 9, 59, 0)))) {
            fire = true;
        }
    }
    else if (_fireFrequency == "Fire every 5 minutes") {
        fire = false;
        if ((minute == start.GetMinute() || minute == (start.GetMinute() + 5) % 60 ||
            minute == (start.GetMinute() + 10) % 60 || minute == (start.GetMinute() + 15) % 60 ||
            minute == (start.GetMinute() + 20) % 60 || minute == (start.GetMinute() + 25) % 60 ||
            minute == (start.GetMinute() + 30) % 60 || minute == (start.GetMinute() + 35) % 60 ||
            minute == (start.GetMinute() + 40) % 60 || minute == (start.GetMinute() + 45) % 60 ||
            minute == (start.GetMinute() + 50) % 60 || minute == (start.GetMinute() + 55) % 60) &&
            gap.IsLongerThan(wxTimeSpan(0, 4, 59, 0)) &&
            gap.GetMinutes() > 0 && (atStart || sinceStart.IsLongerThan(wxTimeSpan(0, 4, 59, 0)))) {
            fire = true;
        }
    }
    else if (_fireFrequency == "Fire every 2 minutes") {
        fire = false;
        if (gap.GetMinutes() > 0 && (atStart || sinceStart.IsLongerThan(wxTimeSpan(0, 1, 59, 0)))) {
            for (int i = 0; i < 60; i += 2) {
                if (minute == (start.GetMinute() + i) % 60 ||
                    gap.IsLongerThan(wxTimeSpan(0, 1, 59, 0))) {
                    fire = true;
                    break;
                }
            }
        }
    }

    return fire;
}

void Schedule::DidFire(const wxDateTime& now)
{
    spdlog::debug("Schedule {} did fire.", (const char*)_name.c_str());
    _lastFired = now;
}

//#define LOGCALCNEXTTRIGGERTIME

bool Schedule::IsOkNthDay(const wxDateTime& date) const
{
    if (_nthDay < 1) {
        return true; // every day; also guards against a bad value in the file
    }
    // Days are counted from 1 January of the year the season started, so a season that runs past New Year keeps its
    // pattern.
    wxDateTime start;
    wxDateTime end;
    GetDateRange(date, start, end);
    const wxDateTime first(1, wxDateTime::Jan, start.GetYear());
    const long day = std::lround(date.GetDateOnly().GetJDN() - first.GetJDN()) + 1;
    return ((day % _nthDay) + _nthDay) % _nthDay == _nthDayOffset;
}

bool Schedule::IsSkipDate(const wxDateTime& night) const
{
    for (const auto& d : _skipDates)
    {
        if (_everyYear ? (d.GetMonth() == night.GetMonth() && d.GetDay() == night.GetDay()) : d.IsSameDate(night))
        {
            return true;
        }
    }
    return false;
}

void Schedule::SetSkipDates(const std::vector<wxDateTime>& dates)
{
    std::vector<wxDateTime> clean;
    for (const auto& d : dates)
    {
        if (d.IsValid()) clean.push_back(d.GetDateOnly());
    }
    std::sort(clean.begin(), clean.end());
    clean.erase(std::unique(clean.begin(), clean.end()), clean.end());
    if (clean != _skipDates)
    {
        _skipDates = clean;
        _changeCount++;
    }
}

std::string Schedule::GetSkipDatesAsString() const
{
    std::string res;
    for (const auto& d : _skipDates)
    {
        if (!res.empty()) res += ",";
        res += d.Format("%Y-%m-%d").ToStdString();
    }
    return res;
}

bool Schedule::ParseSkipDates(const std::string& text, std::vector<wxDateTime>& dates)
{
    bool ok = true;
    wxStringTokenizer tokens(wxString(text), ",; \t", wxTOKEN_STRTOK);
    while (tokens.HasMoreTokens())
    {
        wxString token = tokens.GetNextToken();
        wxDateTime d;
        wxString::const_iterator end;
        if (d.ParseFormat(token, "%Y-%m-%d", &end) && end == token.end())
        {
            dates.push_back(d.GetDateOnly());
        }
        else
        {
            ok = false;
        }
    }
    return ok;
}

void Schedule::SetStartTime(const std::string& start)
{
    wxString s = start;
    s = s.Lower();

    if (s != GetStartTimeAsString())
    {
        if (IsSunTime(s.ToStdString()))
        {
            _startTimeString = s;
        }
        else
        {
            _startTimeString = "";
            //_startTime.ParseTime(s);
            _startTime.ParseFormat(s, "%H:%M");
            _startTime.SetSecond(0);
        }
        _changeCount++;
    }
}

void Schedule::SetEndTime(const std::string& end)
{
    wxString e = end;
    e = e.Lower();

    if (e != GetEndTimeAsString())
    {
        if (IsSunTime(e.ToStdString()))
        {
            _endTimeString = e;
        }
        else
        {
            _endTimeString = "";
            //_endTime.ParseTime(e);
            _endTime.ParseFormat(e, "%H:%M");
            _endTime.SetSecond(0);
        }
        _changeCount++;
    }
}

wxDateTime Schedule::DateFor(bool start, int year) const
{
    const std::string& holiday = start ? _startHoliday : _endHoliday;
    if (!holiday.empty())
    {
        wxDateTime d = Holidays::DateFor(holiday, year);
        if (d.IsValid())
        {
            return d + wxDateSpan::Days(start ? _startHolidayOffset : _endHolidayOffset);
        }
    }
    wxDateTime d = start ? _startDate : _endDate;
    d.SetYear(year);
    return d;
}

int Schedule::HolidayYear(bool start) const
{
    const wxDateTime& stored = start ? _startDate : _endDate;
    return (stored - wxDateSpan::Days(start ? _startHolidayOffset : _endHolidayOffset)).GetYear();
}

void Schedule::GetCurrentOrNextSeason(const wxDateTime& today, wxDateTime& start, wxDateTime& end) const
{
    const wxDateTime day = today.GetDateOnly();
    GetDateRange(day, start, end);
    if (end >= day) return;
    for (int year = day.GetYear(); year <= day.GetYear() + 2; ++year)
    {
        wxDateTime s = DateFor(true, year);
        wxDateTime e = DateFor(false, year);
        if (e < s) e = DateFor(false, year + 1);
        if (s > day)
        {
            start = s;
            end = e;
            return;
        }
    }
}

wxDateTime Schedule::GetEffectiveStartDate() const
{
    if (_startHoliday.empty() && _endHoliday.empty()) return _startDate;
    if (_everyYear)
    {
        wxDateTime start;
        wxDateTime end;
        GetCurrentOrNextSeason(wxDateTime::Today(), start, end);
        return start;
    }
    if (_startHoliday.empty()) return _startDate;
    return DateFor(true, HolidayYear(true));
}

wxDateTime Schedule::GetEffectiveEndDate() const
{
    if (_startHoliday.empty() && _endHoliday.empty()) return _endDate;
    if (_everyYear)
    {
        wxDateTime start;
        wxDateTime end;
        GetCurrentOrNextSeason(wxDateTime::Today(), start, end);
        return end;
    }
    if (_endHoliday.empty()) return _endDate;
    wxDateTime end = DateFor(false, HolidayYear(false));
    // a holiday end that lands before the start belongs to the following year
    if (end < GetEffectiveStartDate()) end = DateFor(false, HolidayYear(false) + 1);
    return end;
}

void Schedule::GetDateRange(const wxDateTime& now, wxDateTime& start, wxDateTime& end) const
{
    if (_everyYear)
    {
        // the most recent season that has started (whether or not it is over: the window
        // check needs it for the hours after midnight of its last night). A holiday offset can put
        // a season's start in the year before its holiday, so look one year either side.
        const wxDateTime n = now.GetDateOnly();
        for (int year : { n.GetYear() + 1, n.GetYear(), n.GetYear() - 1 })
        {
            start = DateFor(true, year);
            end = DateFor(false, year);
            if (end < start) end = DateFor(false, year + 1); // the season runs past New Year
            if (start <= n) break;
        }
    }
    else
    {
        start = GetEffectiveStartDate();
        end = GetEffectiveEndDate();
    }
}

bool Schedule::IsActiveAt(const wxDateTime& now) const
{
    return ActiveAt(now, true);
}

bool Schedule::ActiveAt(const wxDateTime& now, bool honourEnabledAndSkips) const
{
#ifdef LOGCALCNEXTTRIGGERTIME
    spdlog::debug("   Checking {}.", (const char *)now.Format("%Y-%m-%d %H:%M").c_str());
#endif

    if (honourEnabledAndSkips && !_enabled)
    {
        return false;
    }

    wxDateTime s = now;
    wxDateTime e = now;

    SetTime(s, _startTime, _startTimeString, _onOffsetMins);
    SetTime(e, _endTime, _endTimeString, _offOffsetMins);

    // In polar day or night the sun times all come out within a few minutes of solar noon or midnight, which would
    // make a sunset to sunrise window almost a whole day or almost nothing depending on rounding. When the sun stays
    // on one side all day the window is the whole day (sunset to sunrise in polar night) or none of it (sunset to
    // sunrise under the midnight sun), so treat it as a 24 hour window that is on or off.
    const std::optional<bool> sunAllDay = SunWindowAllDay(now);
    if (sunAllDay.has_value())
    {
        e = s;
    }

    // a window that runs past midnight belongs to the night it started on, for the day of week too: a Friday and
    // Saturday 17:00-00:30 show runs into early Saturday and early Sunday, not early Friday
    wxDateTime night = now;
    if (e < s && now < e)
    {
        night -= wxDateSpan::Day();
    }

    // a skipped night includes its hours after midnight
    if (!IsOkDOW(night) || !IsOkNthDay(night) || (honourEnabledAndSkips && IsSkipDate(night)))
    {
#ifdef LOGCALCNEXTTRIGGERTIME
        spdlog::debug("       Wrong day of week or a skipped night.");
#endif

        return false;
    }

    wxDateTime start;
    wxDateTime end;
    GetDateRange(now, start, end);

    start.SetHour(s.GetHour());
    start.SetMinute(s.GetMinute());
    end.SetHour(e.GetHour());
    end.SetMinute(e.GetMinute());

#ifdef LOGCALCNEXTTRIGGERTIME
    spdlog::debug("       Now {}. Start {}. End {}", (const char *)now.Format("%Y-%m-%d %H:%M").c_str(), (const char *)start.Format("%Y-%m-%d %H:%M").c_str(), (const char *)end.Format("%Y-%m-%d %H:%M").c_str());
#endif

    if (e < s)
    {
        end.Add(wxDateSpan::Day());
    }

    // handle the 24 hours a day case
    if (s == e)
    {
        bool active = now >= start && now < end;
        if (active && sunAllDay.has_value())
        {
            active = *sunAllDay;
        }

#ifdef LOGCALCNEXTTRIGGERTIME
        if (!active) spdlog::debug("       24 hrs a day but not within dates. {}-{}", (const char *)start.Format("%Y-%m-%d %H:%M").c_str(), (const char *)end.Format("%Y-%m-%d %H:%M").c_str());
#endif

        return active;
    }

    if (now >= start && now <= end)
    {
        // dates are ok ... now check the times
        start.SetYear(now.GetYear());
        start.SetDay(1); // do this to ensure day is valid within month
        start.SetMonth(now.GetMonth());
        start.SetDay(now.GetDay());
        end.SetYear(now.GetYear());
        end.SetDay(1); // do this to ensure day is valid within month
        end.SetMonth(now.GetMonth());
        end.SetDay(now.GetDay());

        if (e < s && now.FormatISOTime() < end.FormatISOTime())
        {
            start -= wxDateSpan::Day();
        }
        else if (e < s)
        {
            end.Add(wxDateSpan::Day());
        }

        bool active = now >= start && now < end;

#ifdef LOGCALCNEXTTRIGGERTIME
        if (!active) spdlog::debug("       Valid dates but not at this time {}-{}.", (const char *)start.Format("%Y-%m-%d %H:%M").c_str(), (const char *)end.Format("%Y-%m-%d %H:%M").c_str());
#endif

        return active;
    }

#ifdef LOGCALCNEXTTRIGGERTIME
    spdlog::debug("       Not valid on this date {}-{}.", (const char *)start.Format("%Y-%m-%d %H:%M").c_str(), (const char *)end.Format("%Y-%m-%d %H:%M").c_str());
#endif
    // outside date range
    return false;
}

bool Schedule::CheckActiveAt(const wxDateTime& now)
{
    _active = IsActiveAt(now);
    return _active;
}

wxDateTime Schedule::GetNextDayToTry(const wxDateTime& day) const
{
    const wxDateTime tomorrow = day + wxDateSpan::Day();
    if (!_everyYear) return tomorrow;

    wxDateTime start;
    wxDateTime end;
    GetDateRange(day, start, end);
    if (!start.IsValid() || !end.IsValid() || (day >= start.GetDateOnly() && day <= end.GetDateOnly())) return tomorrow;

    // day is outside its season, and GetDateRange gives that same season for every day until the next start date. It
    // looks at the years around the one it is asked about, so stop at New Year and look again from there.
    const int year = day.GetYear();
    wxDateTime next(1, wxDateTime::Jan, year + 1);
    for (int y : { year - 1, year, year + 1 })
    {
        const wxDateTime s = DateFor(true, y);
        if (s.IsValid() && s > day && s < next) next = s;
    }
    next = next.GetDateOnly();
    return next > tomorrow ? next : tomorrow;
}

wxDateTime Schedule::GetNextStartAfter(const wxDateTime& from, int maxDays) const
{
    int daysTried = 0;
    return FindNextStart(from, maxDays, daysTried);
}

wxDateTime Schedule::FindNextStart(const wxDateTime& from, int maxDays, int& daysTried) const
{
    const wxDateTime never((time_t)0);
    daysTried = 0;
    if (!_enabled || _dow.empty())
    {
        return never;
    }

    wxDateTime day = from.GetDateOnly();
    wxDateTime last = day + wxDateSpan::Days(maxDays);
    if (!_everyYear)
    {
        wxDateTime first = GetEffectiveStartDate().GetDateOnly();
        if (first > day) day = first;
        wxDateTime rangeEnd = GetEffectiveEndDate().GetDateOnly();
        if (rangeEnd < last) last = rangeEnd;
    }

    for (; day <= last; day = GetNextDayToTry(day))
    {
        ++daysTried;
        wxDateTime start = day;
        SetTime(start, _startTime, _startTimeString, _onOffsetMins);
        start.SetSecond(0);
        start.SetMillisecond(0);
        if (start > from && IsActiveAt(start))
        {
            return start;
        }
    }

    return never;
}

bool Schedule::GetWindowStartingOn(const wxDateTime& night, wxDateTime& start, wxDateTime& end, bool& skipped) const
{
    if (_dow.empty()) return false;

    const wxDateTime day = night.GetDateOnly();
    start = day;
    SetTime(start, _startTime, _startTimeString, _onOffsetMins);
    start.SetSecond(0);
    start.SetMillisecond(0);
    // the same test GetNextStartAfter (and so the scheduler) uses for "does it start here"
    if (!ActiveAt(start, false)) return false;

    // IsActiveAt works the end time out on the date it is asked about, so a window that runs past midnight ends at
    // the next day's time (which matters for sun based times); the same start and end time means all day
    end = day;
    SetTime(end, _endTime, _endTimeString, _offOffsetMins);
    end.SetSecond(0);
    end.SetMillisecond(0);
    if (end == start) {
        end = start + wxDateSpan::Day();
    } else if (end < start) {
        end = day + wxDateSpan::Day();
        SetTime(end, _endTime, _endTimeString, _offOffsetMins);
        end.SetSecond(0);
        end.SetMillisecond(0);
        if (end <= start) end = start + wxDateSpan::Day();
    }
    skipped = IsSkipDate(day);
    return true;
}

wxDateTime Schedule::GetNextTriggerDateTime()
{
    wxDateTime now = wxDateTime::Now();
    if (CheckActive()) return now;

    // looking ahead must not change whether the schedule is active now
    return GetNextStartAfter(now);
}

std::string Schedule::GetNextNthDay(const wxDateTime& from) const
{
    // the days are counted by season, so before one starts look from its first day
    wxDateTime day = from.GetDateOnly();
    wxDateTime start;
    wxDateTime end;
    if (_everyYear)
    {
        GetCurrentOrNextSeason(day, start, end);
    }
    else
    {
        GetDateRange(day, start, end);
    }
    if (start.GetDateOnly() > day) day = start.GetDateOnly();

    for (int i = 0; i < 31; i++)
    {
        if (IsOkNthDay(day))
        {
            return day.FormatISODate().ToStdString();
        }
        day += wxDateSpan::Day();
    }

    return "Unknown";
}

std::string Schedule::GetNextTriggerTime()
{
    if (CheckActive())
    {
        if (GetFireFrequency() == "Fire once")
        {
            return "NOW!";
        }
        else
        {
            wxDateTime nextFire = GetNextFireTime();
            if (!IsActiveAt(nextFire))
            {
                return "Done";
            }
            return nextFire.Format("%Y-%m-%d %H:%M").ToStdString();
        }
    }

    wxDateTime next = GetNextStartAfter(wxDateTime::Now());
    if (next == wxDateTime((time_t)0))
    {
        return "Never";
    }
    return next.Format("%Y-%m-%d %H:%M").ToStdString();
}

void Schedule::AddMinsToEndTime(int mins)
{
    // a sun based end time is worked out again each time it is used, so its offset is what has to move
    if (_endTimeString != "")
    {
        _offOffsetMins += mins;
    }
    else
    {
        _endTime += wxTimeSpan(0, mins);
    }
}

std::string Schedule::GetNextEndTime(const wxDateTime& now) const
{
    if (!_active) return "N/A";

    wxDateTime start = now;
    SetTime(start, _startTime, _startTimeString, _onOffsetMins);
    wxDateTime end = now;
    SetTime(end, _endTime, _endTimeString, _offOffsetMins);

    // when end and start are the same we play 24 hours a day
    if (start == end)
    {
        GetDateRange(now, start, end);
        SetTime(end, _endTime, _endTimeString, _offOffsetMins);
    }
    else if (end < start && now >= end)
    {
        // it ends tomorrow, unless this is already the part of the night after midnight
        end += wxDateSpan::Day();
        SetTime(end, _endTime, _endTimeString, _offOffsetMins);
    }
    end.SetSecond(0);

    return end.Format("%Y-%m-%d %H:%M").ToStdString();
}
