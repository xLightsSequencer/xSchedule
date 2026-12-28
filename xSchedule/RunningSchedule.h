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

#include <wx/datetime.h>

class Schedule;
class PlayList;

class RunningSchedule
{
    PlayList* _playlist = nullptr;
    Schedule* _schedule = nullptr;
    bool _stop = false;
    wxDateTime _started; // when it was made, or last started again from the beginning

public:
    RunningSchedule(PlayList* playlist, Schedule* schedule);
    virtual ~RunningSchedule();
    bool operator<(const RunningSchedule& rs) const;
    PlayList* GetPlayList() const { return _playlist; }
    Schedule* GetSchedule() const { return _schedule; }
    void Reset();
    // the schedule was edited while it runs: follow its new settings
    void Update(const Schedule& edited);
    void Stop();
    wxDateTime GetStarted() const { return _started; }
    bool IsStopped() const { return _stop; }
    bool ShouldBeRunning() const;
    // false once the playlist has finished or was stopped, until the schedule fires again
    bool IsPlayingOrDue(const wxDateTime& now = wxDateTime::Now()) const;
};
