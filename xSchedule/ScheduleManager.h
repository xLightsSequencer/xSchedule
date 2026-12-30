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

#include "Blend.h"
#include "PlayList/BranchCondition.h"
#include "CommandManager.h"
#include "LocalIPOverride.h"
#include "Schedule.h"
#include "ScheduleCalendar.h"
#include "ShowFileStamp.h"
#include "SyncManager.h"
#include "UnknownXmlNodes.h"
#include "wxMIDI/src/wxMidi.h"
#include <wx/socket.h>
#include <wx/thread.h>
#include <wx/wx.h>
#include <chrono>
#include <list>
#include <mutex>
#include <optional>
#include <string>

class PlayListItemText;
class ScheduleOptions;
class PlayList;
struct PlayListRequests;
class OutputManager;
class RunningSchedule;
class PlayListStep;
class OutputProcess;
class XyzzyBase;
class PlayListItem;
class xScheduleFrame;
class Pinger;
class ListenerManager;

class PixelData {
    size_t _startChannel;
    size_t _size;
    uint8_t* _data;
    APPLYMETHOD _blendMode;

    void ExtractData(const wxString& data);

public:
    PixelData(size_t startChannel, const wxString& data, APPLYMETHOD blendMode);
    PixelData(size_t startChannel, size_t channels, const wxColor& c, APPLYMETHOD blendMode);
    virtual ~PixelData();
    void Set(uint8_t* buffer, size_t size);
    void SetColor(const wxColor& c, APPLYMETHOD blendMode);
    void SetData(const wxString& data, APPLYMETHOD blendMode);
    size_t GetSize() const {
        return _size;
    }
    size_t GetStartChannel() const {
        return _startChannel;
    }
};

class ActionMessageData {
public:
    ActionMessageData(wxString command, wxString parameters, wxString data) {
        _command = command;
        _parameters = parameters;
        _data = data;
    }
    std::string _command;
    std::string _parameters;
    std::string _data;
    // who sent the command (see Diagnostics::CommandSource)
    std::string _source;
    bool _fromRunCommandItem = false; // see RunCommandTrigger
};

// Where the running playlist is, for threads that must not touch playlists (see GetPlaybackSnapshot)
struct PlaybackState {
    bool playing = false; // not while it is paused or suspended
    size_t playlistMS = 0;
    size_t stepMS = 0;
    uint32_t stepNo = 0;
    int baseTimeCodeSecs = -1;
};

class ScheduleManager {
    int _mode = (int)SYNCMODE::STANDALONE;
    REMOTEMODE _remoteMode = REMOTEMODE::DISABLED;
    bool _testMode = false;
    int _manualOTL = 0;
    std::string _showDir;
    bool _showFileUnreadable = false; // the show file exists but didn't load, so an empty show is open
    std::string _loadNotice;          // something in the show file the user must look at
    ShowFileStamp _showFileStamp;     // the show file as this show was loaded from or last saved to it
    int _buttonPresses = 0; // PressButton commands being run, one inside another
    int _lastSavedChangeCount = 0;
    int _changeCount = 0;
    std::list<PlayList*> _playLists;
    ScheduleOptions* _scheduleOptions;
    OutputManager* _outputManager;
    LocalIPOverride _localIPOverride;
    uint8_t* _buffer = nullptr;
    int64_t _startTime = 0; // steady clock ms
    PlayList* _immediatePlay = nullptr;
    // manual playlists put aside by "play now then resume", most recent last; each resumes when the one that
    // interrupted it ends
    std::list<PlayList*> _interruptedPlays;
    // the playlist "play next" starts once the running playlist finishes its step; held by id and looked up, as the
    // playlist can be deleted while it waits
    std::optional<wxUint32> _playNext;
    PlayList* _backgroundPlayList = nullptr;
    std::list<PlayList*> _eventPlayLists;
    int _overrideMS = 0;
    std::list<PixelData*> _overlayData;
    CommandManager _commandManager;
    PlayList* _queuedSongs = nullptr;
    std::list<RunningSchedule*> _activeSchedules;
    wxThreadIdType _mainThread;
    int _brightness = 0;
    int _lastBrightness = 0;
    uint8_t _brightnessArray[256];
    wxMidiOutDevice* _midiMaster = nullptr;
    wxDatagramSocket* _fppSyncMaster = nullptr;
    wxDatagramSocket* _artNetSyncMaster = nullptr;
    wxDatagramSocket* _fppSyncMasterUnicast = nullptr;
    std::list<OutputProcess*> _outputProcessing;
    UnknownXmlNodes _unknownNodes; // show file entries of a type this version doesn't know, saved as they were
    ListenerManager* _listenerManager = nullptr;
    XyzzyBase* _xyzzy = nullptr;
    wxDateTime _lastXyzzyCommand;
    int _timerAdjustment = 0;
    bool _webRequestToggle = false;
    Pinger* _pinger = nullptr;
    std::unique_ptr<SyncManager> _syncManager = nullptr;

    // the step last reported to Diagnostics::SetPlaying
    PlayListStep* _diagnosticsStep = nullptr;
    void DisableRemoteOutputs();
    bool StartOutputToLights();
    std::string GetPingStatus();
    std::string FormatTime(size_t timems);
    void CreateBrightnessArray();
    void MakeShowXml(wxXmlDocument& doc);
    void ManageBackground();
    bool DoText(PlayListItemText* pliText, const wxString& text, const wxString& properties);
    void StartStep(const std::string stepName);
    PlayListItem* FindRunProcessNamed(const std::string& item) const;
    void TestFrame(uint8_t* buffer, long totalChannels, long msec);

    // taken on the main thread every frame for the timecode master threads
    mutable std::mutex _playbackSnapshotLock;
    PlaybackState _playbackSnapshot;
    std::chrono::steady_clock::time_point _playbackSnapshotTaken;
    void UpdatePlaybackSnapshot();

public:
    // true while output to lights is starting; the core's error boxes are only logged then
    static bool IsStartingOutputToLights();
    void SetPinger(Pinger* pinger) {
        _pinger = pinger;
    }
    void SetMode(int mode, REMOTEMODE remote);
    void GetMode(int& mode, REMOTEMODE& remote) const {
        mode = _mode;
        remote = _remoteMode;
    }
    void ToggleMute();
    void ToggleBrightness();
    void SetVolume(int volume);
    void AdjustVolumeBy(int volume);
    int GetVolume() const;
    void AllOff();
    ListenerManager* GetListenerManager() const {
        return _listenerManager;
    }
    int GetManualOutputToLights() const {
        return _manualOTL;
    }
    void ManualOutputToLightsClick(xScheduleFrame* frame);
    bool IsScheduleActive(Schedule* schedue);
    std::list<RunningSchedule*> GetRunningSchedules() const {
        return _activeSchedules;
    }
    const SyncManager* GetSyncManager() const {
        return _syncManager.get();
    }
    int GetTimerAdjustment() const {
        return _timerAdjustment;
    }
    std::string GetOurIP() const;
    void SetForceLocalIP(const std::string& forceLocalIP);
    std::string GetForceLocalIP() const;
    void SetTimerAdjustment(int timerAdjustment) {
        _timerAdjustment = timerAdjustment;
    }
    PlayList* GetPlayList(int id) const;
    PlayList* GetBackgroundPlayList() const {
        return _backgroundPlayList;
    }
    std::list<PlayList*> GetEventPlayLists() const {
        return _eventPlayLists;
    }
    void SetBackgroundPlayList(PlayList* playlist);
    OutputManager* GetOutputManager() const {
        return _outputManager;
    }
    int GetNonStoppedCount() const;
    void GetNextScheduledPlayList(PlayList** p, Schedule** s, NextTriggers& nextTriggers);
    RunningSchedule* GetRunningSchedule() const;
    RunningSchedule* GetRunningSchedule(const std::string& schedulename) const;
    RunningSchedule* GetRunningSchedule(Schedule* schedule) const;
    // activates or deactivates a schedule, ending its show if it is running
    void SetScheduleEnabled(Schedule* schedule, bool enabled);
    ScheduleOptions* GetOptions() const {
        return _scheduleOptions;
    }
    std::list<OutputProcess*>* GetOutputProcessing() {
        return &_outputProcessing;
    }
    void WebRequestReceived() {
        _webRequestToggle = !_webRequestToggle;
    }
    std::list<PlayListItem*> GetPlayListIps() const;
    bool GetWebRequestToggle();
    bool IsDirty();
    // true until the show is saved over the file: ask before doing that
    bool IsShowFileUnreadable() const {
        return _showFileUnreadable;
    }
    // stays in the status bar until the show is saved
    const std::string& GetLoadNotice() const {
        return _loadNotice;
    }
    // true if something other than this show has written to the show file since
    bool IsShowFileChangedOutside() const {
        return _showFileStamp.ChangedSince();
    }
    // keeps the show as it is now, unsaved changes included, as a backup and leaves the show file alone
    bool SaveToBackups(std::string& error);
    void SetDirty();
    void ClearDirty();
    size_t GetTotalChannels() const;
    bool IsXyzzy() const {
        return _xyzzy != nullptr;
    }
    ScheduleManager(xScheduleFrame* frame, const std::string& showDir);
    virtual ~ScheduleManager();
    std::string GetStatus() const;
    static std::string GetScheduleFile() {
        return "xlights.xschedule";
    }
    bool Save();
    void StopAll(bool sustain = false);
    void AddPlayList(PlayList* playlist);
    bool IsQueuedPlaylistRunning() const;
    void RemovePlayList(PlayList* playlist);
    void PlayListEdited(PlayList* playlist);
    PlayList* GetRunningPlayList() const;
    // The running playlist's position, safe to call from any thread. The Art-Net and MIDI timecode master threads
    // use it instead of GetRunningPlayList(): the main thread stops and deletes playlists while they run. Taken
    // every frame and moved on by the time since.
    PlaybackState GetPlaybackSnapshot() const;
    PlayList* GetRunningPlayList(int id) const;
    bool HasSchedule(wxUint32 id) const;
    // true while a copy of it plays, or is paused or put aside: started by hand, by a schedule or as an event
    bool IsPlaying(const PlayList* playlist) const;
    std::list<PlayList*> GetPlayLists();
    // a snapshot of the playlists and schedules for ScheduleCalendar; main thread
    ScheduleCalendar::Show GetCalendarShow();
    std::optional<ScheduleCalendar::Branch> CalendarBranch(PlayList* playlist, PlayListStep* step);
    // a schedule by its id, or nullptr
    Schedule* GetScheduleById(wxUint32 id);
    std::list<Command*> GetCommands() const {
        return _commandManager.GetCommands();
    }
    Command* GetCommand(std::string command) const {
        return _commandManager.GetCommand(command);
    }
    CommandManager* GetCommandManager() {
        return &_commandManager;
    };
    bool IsRunning() const {
        return GetRunningPlayList() != nullptr;
    }
    int GetBrightness() const {
        return _brightness;
    }
    void AdjustBrightness(int by) {
        _brightness += by;
        if (_brightness < 0)
            _brightness = 0;
        else if (_brightness > 100)
            _brightness = 100;
    }
    void SetBrightness(int brightness) {
        if (brightness < 0)
            _brightness = 0;
        else if (brightness > 100)
            _brightness = 100;
        else
            _brightness = brightness;
    }
    void ApplyBrightness();
    int Frame(bool outputframe, xScheduleFrame* frame); // called when a frame needs to be displayed ... returns desired frame rate
    int CheckSchedule();
    std::string GetShowDir() const {
        return _showDir;
    }
    // plays a playlist, replacing any manual playlist (including ones waiting to resume or to play next)
    bool PlayPlayList(PlayList* playlist, size_t& rate, bool loop = false, const std::string& step = "", bool forcelast = false, int loops = -1, bool random = false, int steploops = -1);
    // plays a playlist now and afterwards resumes whatever it interrupted, including another manual playlist
    bool PlayPlayListThenResume(PlayList* playlist, size_t& rate, bool restartInterruptedStep);
    // plays a playlist once the running playlist finishes its current step, then carries on with that playlist
    bool PlayPlayListNext(PlayList* playlist, size_t& rate);
    bool IsSomethingPlaying() const {
        return GetRunningPlayList() != nullptr;
    }
    void OptionsChanged() {
        _changeCount++;
    };
    void OutputProcessingChanged() {
        _changeCount++;
    };
    bool Action(const wxString& label, PlayList* selplaylist, PlayListStep* selplayliststep, Schedule* selschedule, size_t& rate, wxString& msg);
    bool Action(const wxString& command, const wxString& parameters, const wxString& data, PlayList* selplaylist, PlayListStep* selplayliststep, Schedule* selschedule, size_t& rate, wxString& msg);
    bool Query(const wxString& command, const wxString& parameters, wxString& data, wxString& msg, const wxString& ip, const wxString& reference);
    bool IsQuery(const wxString& command);
    PlayList* GetPlayList(const std::string& playlist) const;
    void StopPlayList(PlayList* playlist, bool atendofcurrentstep, bool sustain = false, bool stopSchedules = false);
    bool ReleaseFinishedImmediatePlay();
private:
    // requests are what was asked of the playlist that this one takes the place of, if any
    bool StartManualPlayList(PlayList* playlist, size_t& rate, bool loop = false, const std::string& step = "", bool forcelast = false, int loops = -1, bool random = false, int steploops = -1, const PlayListRequests* requests = nullptr);
    void ClearInterruptedPlays();
    // those of one playlist, or all of them
    void StopEventPlayLists(std::optional<wxUint32> id = std::nullopt);
    void CancelPlayNext();
    // StopPlayList without forgetting a "play next" or interrupted playlist waiting on it. By id, as it can delete the
    // playlist it stops.
    void StopRunningPlayList(wxUint32 id, bool atendofcurrentstep, bool sustain = false, bool stopSchedules = false);
    bool StartPlayNextIfReady();
    void PlayBranchPlayList(PlayList* running, const BranchTarget& target, bool done);
    int StopForSync(PlayList* playlist);
public:
    bool StoreData(const wxString& key, const wxString& data, wxString& msg) const;
    bool RetrieveData(const wxString& key, wxString& data, wxString& msg) const;
    bool ToggleOutputToLights(xScheduleFrame* frame, wxString& msg, bool interactive);
    void SuppressVM(bool suppress);
    bool ToggleCurrentPlayListRandom(wxString& msg);
    bool ToggleCurrentPlayListPause(wxString& msg);
    bool ToggleCurrentPlayListLoop(wxString& msg);
    bool ToggleCurrentPlayListStepLoop(wxString& msg);
    bool IsOutputToLights() const;
    // whether data should go out when nobody switched the lights by hand
    bool NeedsOutputToLights() const;
    // false when nothing is playing, also while a schedule whose playlist has finished is still active
    bool IsCurrentPlayListScheduled() const {
        const PlayList* running = GetRunningPlayList();
        return _immediatePlay == nullptr && running != nullptr && running != _queuedSongs;
    }
    void SetOutputToLights(xScheduleFrame* frame, bool otl, bool interactive);
    void StartVirtualMatrices();
    void StopVirtualMatrices();
    void CheckScheduleIntegrity(bool display);
    void ImportxLightsSchedule(const std::string& filename);
    bool DoXyzzy(const wxString& command, const wxString& parameters, wxString& result, const wxString& reference);
    // the state of a running game for the open web pages; doesn't count as somebody playing, so an abandoned game closes
    void GetXyzzyStatus(wxString& result);
    PlayListStep* GetStepContainingPlayListItem(wxUint32 id) const;
    std::string FindStepForFSEQ(const std::string& fseq) const;
    std::string FindStepForTiming(const std::string& timingName) const;
    PlayListStep* FindStepForSync(const std::string& stepName) const;
    std::string DecodePlayList(const std::string& playlistparameter);
    std::string DecodeStep(const std::string& stepparameter);
    std::string DecodeSchedule(const std::string& scheduleparameter);
    std::string DecodeItem(const std::string& itemparameter);
    std::string DecodeButton(const std::string& buttonlabelparameter);
    static std::string xLightsShowDir();
    static std::string xScheduleShowDir();
    bool ShowDirectoriesMatch() const;
    int GetPPS() const;
    void StartListeners();
    int Sync(const std::string& filename, long ms);
    int DoSync(const std::string& filename, long ms);
    bool IsSlave() const;
    bool IsFPPRemoteOrMaster() const;
    bool IsTest() const;
    void SetTestMode(bool test) {
        _testMode = test;
        if (!test)
            AllOff();
    }
};
