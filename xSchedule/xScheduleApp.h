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

#include "../xlights/common/xlBaseApp.h"

#include <string>


class wxSingleInstanceChecker;
class xScheduleFrame;

class xScheduleApp : public xlBaseApp
{
    wxSingleInstanceChecker* _checker = nullptr;

    public:
        xScheduleApp();

        virtual bool OnInit() override;
        void WipeSettings();
        virtual int OnExit() override;
        xScheduleFrame* GetFrame() { return (xScheduleFrame*)GetTopWindow(); }
};

DECLARE_APP(xScheduleApp)

// Sets the level of every logger from the Options "Log file" setting ("Normal", "Errors" or "Off"). A level
// given in special.options for a logger (xschedule_logger, curl_logger, frame_logger, job_logger) wins.
void ApplyLogLevel(const std::string& setting);

// Writes out everything logged so far (the log is written on a thread of its own). Waits at most a couple of
// seconds; does nothing on the log thread itself.
void FlushLog();
