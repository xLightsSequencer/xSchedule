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
public:
    // What becomes of a show that is still there from the last time of its schedule when the next time begins. It has to
    // go for the show to start afresh: at once when it doesn't play, else when its last song has ended.
    struct NextTime {
        bool waiting = false; // the next time has begun, but the last song still plays

        // playing: not paused or put aside. over: it came to its end, nobody stopped it. True if it has to go now.
        bool Goes(bool begins, bool playing, bool over)
        {
            if (begins) {
                waiting = playing;
                return !playing;
            }
            return waiting && over;
        }
    };

    // Does a show whose time is over end at once, rather than after its song or loop? One whose schedule was switched
    // off or deleted does when it doesn't play: paused, it would never get to the end of its song, and put aside, it
    // would come back later.
    static bool EndsAtOnce(bool hardStop, bool enabled, bool playing, bool finishing)
    {
        return (hardStop && !finishing) || (!enabled && !playing);
    }

private:
    PlayList* _playlist = nullptr;
    Schedule* _schedule = nullptr;
    bool _stop = false;
    NextTime _nextTime;
    wxDateTime _started; // when it was made or last started again from the beginning, or when its next time began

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
    // true if it is left from the last time of its schedule and has to go now, so that the show starts afresh
    bool IsLeftOver(const Schedule& schedule, const wxDateTime& now);
    bool IsStopped() const { return _stop; }
    bool ShouldBeRunning() const;
    // false once the playlist has finished or was stopped, until the schedule fires again
    bool IsPlayingOrDue(const wxDateTime& now = wxDateTime::Now()) const;
};
