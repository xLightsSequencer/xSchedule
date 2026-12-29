/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "RunningSchedule.h"
#include "Schedule.h"
#include "PlayList/PlayList.h"
#include <log.h>

RunningSchedule::RunningSchedule(PlayList* playlist, Schedule* schedule)
{
    _stop = false;
    _started = wxDateTime::Now();
    _playlist = new PlayList(*playlist);
    _schedule = new Schedule(*schedule);

}

RunningSchedule::~RunningSchedule()
{

    _playlist->Stop();

    delete _playlist;
    _playlist = nullptr;
    delete _schedule;
    _schedule = nullptr;
}

bool RunningSchedule::operator<(const RunningSchedule& rs) const
{
    // this is intentional ... I want them in reverse order
    return _schedule->GetPriority() > rs._schedule->GetPriority();
}

void RunningSchedule::Reset()
{
    _stop = false;
    _started = wxDateTime::Now();
    _nextTime = NextTime();
    _schedule->DidFire(); // so that a repeating schedule due this minute doesn't play a short playlist again
    if (!_playlist->IsRunning())
    {
        _playlist->StartSuspended(_schedule->GetLoop(), _schedule->GetRandom(), _schedule->GetLoops());
    }
    else
    {
        _playlist->Stop();
        _playlist->StartSuspended(_schedule->GetLoop(), _schedule->GetRandom(), _schedule->GetLoops());
    }
}

void RunningSchedule::Update(const Schedule& edited)
{
    _schedule->UpdateFrom(edited);
    // one that is now past its off time isn't started again: the next check of the schedules finishes it
    if (_schedule->CheckActive()) {
        Reset();
    }
}

void RunningSchedule::Stop()
{
    _stop = true;
    _playlist->Stop();
}

bool RunningSchedule::IsLeftOver(const Schedule& schedule, const wxDateTime& now)
{
    const bool begins = schedule.HasBegunAgain(_started, now);
    if (begins) {
        _started = now;
    }
    const bool running = _playlist->IsRunning();
    const bool stopped = _stop || _playlist->IsStoppingAtEndOfCurrentStep();
    return _nextTime.Goes(begins, running && !_playlist->IsPaused() && !_playlist->IsSuspended(), !running && !stopped);
}

bool RunningSchedule::ShouldBeRunning() const
{
    return !_stop && _schedule->CheckActive();
}

bool RunningSchedule::IsPlayingOrDue(const wxDateTime& now) const
{
    return !_stop && (_playlist->IsRunning() || _schedule->ShouldFireAgain(now));
}
