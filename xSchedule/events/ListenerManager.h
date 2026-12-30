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
#include <wx/wx.h>
#include <atomic>
#include <climits>
#include <functional>
#include <list>
#include <map>
#include <mutex>
#include <set>
#include <string>

wxDECLARE_EVENT(EVT_MIDI, wxCommandEvent);

class ScheduleManager;

class ListenerManager {
protected:
    std::list<ListenerBase*> _listeners;
    int _sync;
    std::atomic<bool> _stop;
    std::atomic<bool> _pause;
    ScheduleManager* _scheduleManager;
    std::atomic<wxWindow*> _notifyScan; // set and used on the main thread; listener threads only test it for null
    long _lastSyncMS = -1;
    std::string _lastSyncStep;
    std::atomic<int> _lastFrameMS = 50;

    // Listener threads (and the pinger) never touch the events, playlists or schedule themselves: what they receive
    // is copied and handed to the main thread, which looks the events up again when it runs, so an event edited or
    // deleted in the meantime is never used. Pending calls are dropped when this handler is destroyed.
    wxEvtHandler _mainThreadHandler;
    void RunOnMainThread(std::function<void()>&& fn);

    // What the events want, so listener threads don't post packets nobody will look at (an Art-Net sync listener sees
    // every DMX packet). Rebuilt on the main thread in StartListeners, which runs whenever the events change.
    mutable std::mutex _eventFilterLock;
    std::set<std::string> _eventSources;
    std::map<std::string, std::set<int>> _eventUniverses; // only for events that check a universe
    void UpdateEventFilter();
    int GetTimecodeMIDIDeviceId() const;
    bool HasNewSettings(ListenerBase* listener, const std::string& localIP) const;
    bool IsWanted(const std::string& source) const;
    bool IsWanted(const std::string& source, int universe) const;

    void DoProcessPacket(const std::string& source, int deviceId, uint8_t status, uint8_t channel, uint8_t data1, uint8_t data2);
    void DoSync(const std::string& filename, long ms, const std::string& type, long stepIndex);

public:
    ListenerManager(ScheduleManager* scheduleManager);
    virtual ~ListenerManager();
    void Pause(bool pause = true);
    void ProcessFrame(uint8_t* buffer, long buffsize);
    void ProcessPacket(const std::string& source, const std::string& state, long buffsize);
    void ProcessPacket(const std::string& source, int universe, uint8_t* buffer, long buffsize);
    void ProcessPacket(const std::string& source, const std::string& commPort, uint8_t* buffer, long buffsize, int subtype);
    void ProcessPacket(const std::string& source, int deviceId, uint8_t status, uint8_t channel, uint8_t data1, uint8_t data2);
    void ProcessPacket(const std::string& source, const std::string& id);
    void ProcessPacket(const std::string& source, const std::string& path, const std::string& p1, const std::string& p2, const std::string& p3);
    // name: of the controller that was pinged, empty when it isn't a controller
    void ProcessPacket(const std::string& source, bool result, const std::string& ip, const std::string& name);
    void ProcessPacket(const std::string& source, const std::string& topic, const std::string& data);
    void Stop();
    void StartListeners(const std::string& localIP);
    ListenerBase* GetSyncListener() const;
    // "E131 ok, MQTT not running", for the health line in the log
    std::string Describe() const;
    void SetRemoteOSC();
    void SetRemoteFPP();
    void SetRemoteCSVFPP();
    void SetRemoteMIDI();
    void SetRemoteSMPTE();
    void SetRemoteNone();
    void SetRemoteArtNet();
    void MidiRedirect(wxWindow* notify, int deviceId);
    static constexpr long NO_STEP = LONG_MIN;
    // Called from listener threads; the sync itself happens on the main thread. stepIndex is from GetStepMMSSIndex:
    // the start time of that step in the running playlist is added to ms.
    int Sync(const std::string& filename, long ms, const std::string& type, long stepIndex = NO_STEP);
    // For OSC, whose master names the step or its timing item, and may send a frame number of that step or how far
    // through it is (0 to 1) instead of a time. When both are negative ms is the position. The main thread works out
    // the step and the position.
    void SyncOSCStep(const std::string& stepName, const std::string& timingName, long ms, int32_t frame, float progress, const std::string& type);
    ScheduleManager* GetScheduleManager() const {
        return _scheduleManager;
    }
    void SetFrameMS(int frameMS);
    // For step/MM:SS timecode: the step number the hours give (NO_STEP if that format is off), and hours set to 0.
    // Pass the result to Sync, which adds that step's start time on the main thread.
    long GetStepMMSSIndex(int& hours) const;
    ListenerBase* GetListener(const std::string listener) const;
};
