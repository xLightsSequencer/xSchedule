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
#include "../ScheduleManager.h"
#include "../Diagnostics.h"
#include <log.h>
#include <wx/wx.h>

#include <chrono>

ListenerBase::ListenerBase(ListenerManager* listenerManager, const std::string& localIP) {
    _listenerManager = listenerManager;
    _stop = false;
    _thread = nullptr;
    _isOk = false;
    _localIP = localIP;
}

ListenerThread::ListenerThread(ListenerBase* listener, const std::string& localIP) :
    wxThread(wxTHREAD_JOINABLE) {

    _listener = listener;
    _stop = false;
    _running = false;
    _localIP = localIP;
    if (Run() != wxTHREAD_NO_ERROR) {
        spdlog::error("Failed to start listener thread for {}", listener->GetType());
    } else {
        spdlog::info("Listener thread for {} created.", listener->GetType());
    }
}

void* ListenerThread::Entry() {

    if (_listener == nullptr) {
        spdlog::info("Listener thread started but listener was null. Exiting.");
        return nullptr;
    }

    Diagnostics::ThreadName threadName("listener " + _listener->GetType());
    _running = true;
    spdlog::info("Listener thread for {} running.", _listener->GetType());

    _listener->StartProcess(_localIP);

    // warn once when the listener is down, not on every retry
    bool reportedDown = false;
    while (!_stop) {
        if (_listener->IsOk() || _listener->PollsWhenNotOk()) {
            _listener->Poll();
            continue;
        }

        if (!reportedDown) {
            spdlog::warn("Listener {} is not running. Trying to start it again every 30 s.", _listener->GetType());
            reportedDown = true;
        }

        // A listener that could not start (an address not up yet at boot, a port in use, a USB adapter unplugged)
        // or that lost its device tries again every 30 seconds instead of staying off until xSchedule restarts.
        auto retryAt = std::chrono::steady_clock::now() + std::chrono::seconds(30);
        while (!_stop && std::chrono::steady_clock::now() < retryAt) {
            wxMilliSleep(ListenerBase::STOP_CHECK_MS);
        }
        if (_stop) {
            break;
        }
        spdlog::debug("Listener {} trying to start again.", _listener->GetType());
        _listener->StopProcess();
        _listener->StartProcess(_localIP);
        if (_listener->IsOk()) {
            spdlog::info("Listener {} started.", _listener->GetType());
            reportedDown = false;
        }
    }

    _listener->StopProcess();
    _running = false;

    return nullptr;
}
