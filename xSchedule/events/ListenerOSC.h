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

#include "ListenerBase.h"
#include "../ScheduleOptions.h"
#include <wx/wx.h>
#include <string>

class wxDatagramSocket;

class ListenerOSC : public ListenerBase {
    wxDatagramSocket* _socket;
    // A copy: the main thread changes the program's own while this thread reads packets. ListenerManager makes a new
    // listener when they have changed.
    const OSCOptions _options;
    bool _warnedKindOfNumber = false; // only used on the listener thread

public:
    ListenerOSC(ListenerManager* _listenerManager, const std::string& localIP, const OSCOptions& options);
    virtual ~ListenerOSC() {
    }
    virtual void Start() override;
    virtual void Stop() override;
    virtual std::string GetType() const override {
        return "OSC";
    }
    virtual void StartProcess(const std::string& localIP) override;
    virtual void StopProcess() override;
    virtual void Poll() override;
    const OSCOptions& GetOptions() const {
        return _options;
    }
};
