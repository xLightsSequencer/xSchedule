/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include <wx/config.h>
#include <wx/dir.h>
#include <wx/file.h>
#include <wx/filename.h>
#include <wx/log.h>
#include <wx/msgdlg.h>
#include <wx/mstream.h>
#include <wx/sckaddr.h>
#include <wx/socket.h>
#include <wx/wfstream.h>
#include <wx/xml/xml.h>

#include "OpenTextFile.h"
#include "OutputProcess.h"
#include "OutputProcessExcludeDim.h"
#include "Pinger.h"
#include "RGBEffects.h"
#include "RemovedItems.h"
#include "RemoteSync.h"
#include "RunningSchedule.h"
#include "ScheduleManager.h"
#include "xScheduleConfig.h"
#include "ScheduleOptions.h"
#include "Holidays.h"
#include "JSONEscape.h"
#include "StashKey.h"
#include "CommandLimits.h"
#include "CommandModes.h"
#include "CommandParameters.h"
#include "MainWindowRules.h"
#include "ShowBackups.h"
#include "UserButton.h"
#include "XmlText.h"
#include "Xyzzy.h"
#include "xScheduleApp.h"
#include "../xlights/src-ui-wx/shared/utils/wxUtilities.h"
#include "xScheduleMain.h"
#include "../xlights/src-core/media/AudioManager.h"
#include "../xlights/src-core/utils/Parallel.h"
#include "../xlights/src-core/utils/UtilFunctions.h"
#include "../xlights/src-ui-wx/shared/utils/wxUtilities.h"
#include "../xlights/src-core/media/VideoReader.h"
#include "../xlights/src-core/outputs/Controller.h"
#include "../xlights/src-core/outputs/ControllerEthernet.h"
#include "../xlights/src-core/outputs/IPOutput.h"
#include "../xlights/src-core/outputs/Output.h"
#include "../xlights/src-core/outputs/OutputManager.h"
#include "xScheduleVersion.h"
#include "PlayList/BackgroundAndEvents.h"
#include "PlayList/PlayList.h"
#include "PlayList/PlayListItemAudio.h"
#include "PlayList/PlayListItemBranch.h"
#include "PlayList/PlayListItemESEQ.h"
#include "PlayList/PlayListItemFSEQ.h"
#include "PlayList/PlayListItemFSEQVideo.h"
#include "PlayList/PlayListItemText.h"
#include "PlayList/PlayListItemVideo.h"
#include "PlayList/FseqCheck.h"
#include "PlayList/PlayListStep.h"
#include "events/ListenerManager.h"
#include "Diagnostics.h"
#include <wx/stdpaths.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <memory>

#include <nlohmann/json.hpp>

#include <log.h>

// monotonic milliseconds (immune to wall clock changes)
static int64_t SteadyMS() {
    return std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

// Milliseconds since start for the outputs' frame timing. Outputs take a long, which is 32 bits on Windows: a plain
// difference went negative after about 24.8 days and LOR (xxxSerialOutput) outputs then sent a heartbeat every
// frame. Keep it non-negative and let it wrap back to 0, which the heartbeat treats as time moving backwards.
static long OutputTimeMS(int64_t startTime) {
    return (long)((SteadyMS() - startTime) & 0x7FFFFFFF);
}

ScheduleManager::ScheduleManager(xScheduleFrame* frame, const std::string& showDir) {
    spdlog::info("Loading schedule from {}.", showDir);

    // prime fix file with our show directory for any filename fixups
    SetFixFileShowDir(showDir);
    // and the media folders set up in xLights, so media a moved show no longer finds at its saved path is found
    FileUtils::SetFixFileDirectories(GetXLightsMediaDirs());

    _syncManager = std::make_unique<SyncManager>(this);
    _testMode = false;
    _mainThread = wxThread::GetCurrentId();
    _listenerManager = nullptr;
    _pinger = nullptr;
    _webRequestToggle = false;
    _backgroundPlayList = nullptr;
    _queuedSongs = new PlayList();
    _queuedSongs->SetName("Song Queue");
    _fppSyncMaster = nullptr;
    _midiMaster = nullptr;
    _artNetSyncMaster = nullptr;
    _fppSyncMasterUnicast = nullptr;
    _manualOTL = -1;
    _immediatePlay = nullptr;
    _scheduleOptions = nullptr;
    _showDir = showDir;
    _startTime = SteadyMS();
    _outputManager = nullptr;
    _buffer = nullptr;
    _brightness = 100;
    _lastBrightness = 100;
    _xyzzy = nullptr;
    _timerAdjustment = 0;
    _lastXyzzyCommand = wxDateTime::Now();
    _outputManager = new OutputManager();

    _mode = (int)SYNCMODE::STANDALONE;
    _remoteMode = REMOTEMODE::DISABLED;
    wxConfigBase* config = wxConfigBase::Get();
    if (config != nullptr) {
        _mode = config->ReadLong(_("SyncMode"), (int)SYNCMODE::STANDALONE);
        _remoteMode = (REMOTEMODE)config->ReadLong(_("RemoteMode"), (int)REMOTEMODE::DISABLED);
    }

    wxLogNull logNo; // kludge: avoid "error 0" message from wxWidgets after new file is written
    _lastSavedChangeCount = 0;
    _changeCount = 0;
    wxXmlDocument doc;
    _showFileStamp = ShowFileStamp(showDir + "/" + GetScheduleFile());
    doc.Load(showDir + "/" + GetScheduleFile());

    std::string backgroundPlayList = "";

    if (doc.IsOk()) {
        size_t known = 0;
        for (wxXmlNode* n = doc.GetRoot()->GetChildren(); n != nullptr; n = n->GetNext()) {
            if (n->GetType() != wxXML_ELEMENT_NODE) {
                continue;
            }
            if (n->GetName() != "PlayList" && n->GetName() != "Options" && n->GetName() != "OutputProcesses" && n->GetName() != "Background") {
                // most likely added by a newer xSchedule: keep it so saving doesn't lose it
                spdlog::warn("The schedule has an entry of unknown type {}, which is kept but not used.", n->GetName().ToStdString());
                _unknownNodes.Add(known, n);
                continue;
            }
            ++known;
            if (n->GetName() == "PlayList") {
                _playLists.push_back(new PlayList(_outputManager, n));
            } else if (n->GetName() == "Options") {
                _scheduleOptions = new ScheduleOptions(_outputManager, n, GetCommandManager());
                _outputManager->SetParallelTransmission(_scheduleOptions->IsParallelTransmission());
                OutputManager::SetRetryOpen(_scheduleOptions->IsRetryOpen());
                _outputManager->SetSyncEnabled(_scheduleOptions->IsSync());
                Schedule::SetLocation(_scheduleOptions->GetLocation());
                Holidays::SetCountry(Holidays::ResolveCountry(_scheduleOptions->GetHolidayCountry(), _scheduleOptions->GetCity()));
            } else if (n->GetName() == "OutputProcesses") {
                for (wxXmlNode* n1 = n->GetChildren(); n1 != nullptr; n1 = n1->GetNext()) {
                    OutputProcess* op = OutputProcess::CreateFromXml(_outputManager, n1);
                    if (op != nullptr) {
                        _outputProcessing.push_back(op);
                    }
                }
            } else if (n->GetName() == "Background") {
                backgroundPlayList = n->GetAttribute("PlayList", "");
            }
        }
        const auto pjlinkItems = FindPJLinkItems(doc.GetRoot());
        for (const auto& it : pjlinkItems) {
            spdlog::error("The PJLink item in {} is now an empty projector item: PJLink items no longer exist.", it);
        }
        _loadNotice = PJLinkNotice(pjlinkItems);
    } else {
        spdlog::error("Problem loading xml file {}.", (showDir + "/" + GetScheduleFile()));
        // no file is a new show; a file that doesn't load is a damaged one the user must hear about
        _showFileUnreadable = FileExists(showDir + "/" + GetScheduleFile());
    }

    // branch steps name the steps and playlists they go to: match them up now everything is loaded
    for (const auto& it : _playLists) {
        it->ResolveBranchTargets(_playLists);
    }

    if (backgroundPlayList != "" && GetPlayList(backgroundPlayList) != nullptr) {
        _backgroundPlayList = new PlayList(*GetPlayList(backgroundPlayList));
        spdlog::debug("Background playlist loaded. {}.", _backgroundPlayList->GetNameNoTime());
    } else if (backgroundPlayList != "") {
        spdlog::warn("The show's background playlist {} doesn't exist, so there is no background.", backgroundPlayList);
    }

    if (_scheduleOptions == nullptr) {
        _scheduleOptions = new ScheduleOptions();
        Schedule::SetLocation(_scheduleOptions->GetLocation());
        Holidays::SetCountry(Holidays::ResolveCountry(_scheduleOptions->GetHolidayCountry(), _scheduleOptions->GetCity()));
        _outputManager->SetParallelTransmission(_scheduleOptions->IsParallelTransmission());
        _outputManager->SetSyncEnabled(_scheduleOptions->IsSync());
        OutputManager::SetRetryOpen(_scheduleOptions->IsRetryOpen());
    }

    VideoReader::SetHardwareAcceleratedVideo(_scheduleOptions->IsHardwareAcceleratedVideo());

    if (VideoReader::IsHardwareAcceleratedVideo()) {
        spdlog::debug("Hardware accelerated video enabled.");
    } else {
        spdlog::debug("Hardware accelerated video disabled.");
    }

    _outputManager->Load(_showDir, _scheduleOptions->IsSync());
    spdlog::info("Loaded outputs from {}.", _showDir + "/" + _outputManager->GetNetworksFileName());

    SetForceLocalIP(GetForceLocalIP());

    if (_scheduleOptions->IsSendOffWhenNotRunning()) {
        if (!_outputManager->IsOutputting()) {
            if (GetConfigBool("OutputActive", false)) {
                spdlog::warn("Warning: Lights output is already open in another process. This will cause issues.");
            }
            DisableRemoteOutputs();
            if (StartOutputToLights()) SetConfigBool("OutputActive", true);
#ifdef __WXMSW__
            ::SetPriorityClass(::GetCurrentProcess(), ABOVE_NORMAL_PRIORITY_CLASS);
#endif
        }
        ManageBackground();
        spdlog::info("Started outputting to lights ... even though nothing is running.");
        StartVirtualMatrices();
    }

    _listenerManager = new ListenerManager(this);

    _syncManager->Start(_mode, _remoteMode, GetForceLocalIP());

    // This is out frame data buffer ... it cannot be resized
    spdlog::info("Allocated frame buffer of {} bytes", _outputManager->GetTotalChannels());
    _buffer = (uint8_t*)malloc(_outputManager->GetTotalChannels());
    memset(_buffer, 0x00, _outputManager->GetTotalChannels());

#ifdef __WXMSW__
    unsigned long state = ES_CONTINUOUS | ES_SYSTEM_REQUIRED | ES_AWAYMODE_REQUIRED;
    if (_scheduleOptions->IsKeepScreenOn()) {
        state |= ES_DISPLAY_REQUIRED;
    }
    ::SetThreadExecutionState(state);
#endif
}

void ScheduleManager::AddPlayList(PlayList* playlist) {
    _playLists.push_back(playlist);
    _changeCount++;
}

std::list<PlayList*> ScheduleManager::GetPlayLists() {
    return _playLists;
}

// a branch step as the calendar follows it, with its targets found as PlayList::FindBranchStep and PlayBranchPlayList do
std::optional<ScheduleCalendar::Branch> ScheduleManager::CalendarBranch(PlayList* playlist, PlayListStep* step) {
    const PlayListItemBranch* item = step->GetBranch();
    if (item == nullptr) return std::nullopt;

    auto stepIndex = [playlist](const BranchTarget& t) {
        PlayListStep* target = t.id.has_value() ? playlist->GetStep((wxUint32)*t.id) : nullptr;
        if (target == nullptr && !t.name.empty()) target = playlist->GetStep(t.name);
        return target == nullptr ? -1 : playlist->GetStepIndex(target);
    };

    ScheduleCalendar::Branch branch;
    switch (item->GetCondition()) {
    case PlayListItemBranch::Condition::TimeOfDay:
        branch.condition = ScheduleCalendar::Branch::Condition::TimeOfDay;
        break;
    case PlayListItemBranch::Condition::Loop:
        branch.condition = ScheduleCalendar::Branch::Condition::Loop;
        break;
    case PlayListItemBranch::Condition::Always:
        branch.condition = ScheduleCalendar::Branch::Condition::Always;
        break;
    }
    branch.startTime = item->GetStartTime();
    branch.endTime = item->GetEndTime();
    branch.loopEvery = item->GetLoopEvery();
    branch.loopFrom = item->GetLoopFrom();
    branch.falseStep = stepIndex(item->GetFalseStep());
    if (item->PlaysPlayList()) {
        const BranchTarget& t = item->GetTruePlayList();
        PlayList* target = t.id.has_value() ? GetPlayList((int)*t.id) : nullptr;
        if (target == nullptr && !t.name.empty()) target = GetPlayList(t.name);
        int index = 0;
        for (const auto& pl : _playLists) {
            if (pl == target && pl != playlist) branch.truePlayList = index;
            ++index;
        }
    } else {
        branch.trueStep = stepIndex(item->GetTrueStep());
    }
    return branch;
}

ScheduleCalendar::Show ScheduleManager::GetCalendarShow() {
    ScheduleCalendar::Show show;
    for (const auto& pl : _playLists) {
        ScheduleCalendar::PlayListInfo info;
        info.name = pl->GetNameNoTime();
        info.firstOnce = pl->GetFirstOnce();
        info.lastOnce = pl->GetLastOnce();
        for (const auto& step : pl->GetSteps()) {
            if (step->GetEveryStep()) continue; // plays alongside the others, as PlayList::GetLengthMS counts it
            info.steps.push_back({ step->GetNameNoTime(), (long long)step->GetLengthMS(), CalendarBranch(pl, step) });
        }
        const int index = (int)show.playlists.size();
        show.playlists.push_back(std::move(info));
        for (const auto& s : pl->GetSchedules()) {
            show.schedules.push_back({ s, index });
        }
    }
    return show;
}

Schedule* ScheduleManager::GetScheduleById(wxUint32 id) {
    for (const auto& pl : _playLists) {
        for (const auto& s : pl->GetSchedules()) {
            if (s->GetId() == id) return s;
        }
    }
    return nullptr;
}

int ScheduleManager::GetPPS() const {
    if (_outputManager != nullptr) {
        return _outputManager->GetPacketsPerSecond();
    }

    return 0;
}

void ScheduleManager::StartListeners() {
    _listenerManager->StartListeners(GetForceLocalIP());
}

int ScheduleManager::Sync(const std::string& filename, long ms) {
    wxCommandEvent event(EVT_SYNC);
    event.SetString(filename);
    event.SetInt(ms);
    wxPostEvent(wxGetApp().GetTopWindow(), event);
    return 50; // this is a problem
}

// Stops the playlist now instead of posting EVT_STOP: when the master goes to its next song the start is already
// waiting behind this sync, so the event would come after it and stop the new song.
int ScheduleManager::StopForSync(PlayList* playlist) {
    const int frameMS = playlist->GetFrameMS();
    PlayList* p = GetRunningPlayList(playlist->GetId());
    if (p != nullptr) {
        StopPlayList(p, false, !GetOptions()->IsRemoteAllOff(), true);
    }

    // brings the window up to date
    wxCommandEvent event(EVT_DOCHECKSCHEDULE);
    wxPostEvent(wxGetApp().GetTopWindow(), event);

    _listenerManager->SetFrameMS(frameMS);
    return frameMS;
}

int ScheduleManager::DoSync(const std::string& filename, long ms) {
    // spdlog::debug("DoSync Enter");

    PlayList* pl = GetRunningPlayList();
    PlayListStep* pls = nullptr;

    const std::string playing = pl != nullptr && pl->GetRunningStep() != nullptr ? pl->GetRunningStep()->GetNameNoTime() : std::string();
    if (RemoteSync::IsCodeForAnotherStep(filename, playing, ms)) {
        spdlog::debug("Remote sync {} for step '{}' ignored: it is not playing.", ms, filename);
        return pl != nullptr ? pl->GetFrameMS() : 50;
    }

    // adjust the time we received by the desired latency
    if (ms >= 0) {
        ms += GetOptions()->GetRemoteLatency();
    }

    if (filename != "" && pl != nullptr && pl->GetRunningStep() != nullptr && pl->GetRunningStep()->GetNameNoTime() == filename) {
        // right step is running
        pls = pl->GetRunningStep();
    } else if (filename == "" && pl != nullptr) {
        // dont touch the playlist but need to work out which step should be playing
        long stepMS = 0;
        PlayListStep* shouldberunning = pl->GetStepAtTime(ms, stepMS);
        if (RemoteSync::IsStop(ms)) {
            // timecode stop: as an FPP stop does
            spdlog::debug("Remote sync with no filename ... stop.");
            return StopForSync(pl);
        } else if (shouldberunning != nullptr) {
            ms = stepMS;
            if (shouldberunning != pl->GetRunningStep()) {
                spdlog::debug("Remote sync with no filename ... wrong step was running '{}' switching to '{}' at {}ms.", pl->GetRunningStep() != nullptr ? pl->GetRunningStep()->GetNameNoTime() : std::string(), shouldberunning->GetNameNoTime(), ms);
                pl->JumpToStep(shouldberunning->GetNameNoTime());
                wxCommandEvent event2(EVT_SCHEDULECHANGED);
                wxPostEvent(wxGetApp().GetTopWindow(), event2);
            }
            if (pl->GetRunningStep() != nullptr) {
                pl->GetRunningStep()->SetSyncPosition(ms, GetOptions()->GetRemoteAcceptableJitter(), true);
            }
        } else {
            if (RemoteSync::IsPause(ms)) {
                pl->Suspend(true);
            } else if (RemoteSync::IsResume(ms)) {
                pl->Suspend(false);
            } else if (ms < 0) {
                spdlog::debug("Remote sync with no filename ... sync position {}ms is before the start of the playlist.", ms);
            } else {
                spdlog::debug("Remote sync with no filename ... playlist was not sufficiently long for received sync position {}.", ms);
                pl->Stop();
            }
        }
    } else if (filename == "" && pl == nullptr) {
        if (_playLists.size() > 0) {
            // we only access the first playlist for timecode
            pl = new PlayList(*_playLists.front());
            long stepMS = 0;
            PlayListStep* shouldberunning = pl->GetStepAtTime(ms, stepMS);
            ms = stepMS;
            if (shouldberunning == nullptr) {
                spdlog::debug("Remote sync with no filename ... playlist was not sufficiently long for received sync position {}ms.", ms);
                delete pl;
                pl = nullptr;
            } else {
                spdlog::debug("Remote sync with no filename ... starting playlist '{}' step '{}' at {}ms.", pl->GetNameNoTime(), shouldberunning->GetNameNoTime(), ms);
                pl->Start(false, false, false);
                pl->JumpToStep(shouldberunning->GetNameNoTime());
                if (pl->GetRunningStep() != nullptr) {
                    pl->GetRunningStep()->SetSyncPosition(ms, GetOptions()->GetRemoteAcceptableJitter(), true);
                }
                if (_immediatePlay != nullptr) {
                    // a finished one: nothing is running. In slave mode nothing else releases it.
                    _immediatePlay->Stop();
                    delete _immediatePlay;
                }
                _immediatePlay = pl;
                wxCommandEvent event2(EVT_SCHEDULECHANGED);
                wxPostEvent(wxGetApp().GetTopWindow(), event2);
            }
        } else {
            spdlog::warn("Remote sync with no filename ... No playlist found to run.");
        }
    } else {
        if (pl != nullptr) {
            StopPlayList(pl, false);
            pl = nullptr;
        }

        // need to start the playlist step
        if (filename != "") {
            StartStep(filename);
        }
        pl = GetRunningPlayList();
        if (pl != nullptr)
            pls = pl->GetRunningStep();
        wxCommandEvent event2(EVT_SCHEDULECHANGED);
        wxPostEvent(wxGetApp().GetTopWindow(), event2);
    }

    if (pls != nullptr) {
        if (RemoteSync::IsStop(ms)) {
            if (pls->GetNameNoTime() == filename) {
                return StopForSync(pl);
            }
        } else if (RemoteSync::IsPause(ms)) {
            // pause
            if (pls->GetNameNoTime() == filename) {
                pl->Suspend(true);
            }
        } else if (RemoteSync::IsResume(ms)) {
            // unpause
            if (pls->GetNameNoTime() == filename) {
                pl->Suspend(false);
            }
        } else {
            pls->SetSyncPosition((size_t)ms, GetOptions()->GetRemoteAcceptableJitter(), true);
        }
    }

    if (pls != nullptr) {
        _listenerManager->SetFrameMS(pls->GetFrameMS());
        // spdlog::debug("DoSync Leave");
        return pls->GetFrameMS();
    }
    if (pl != nullptr) {
        _listenerManager->SetFrameMS(pl->GetFrameMS());
        // spdlog::debug("DoSync Leave");
        return pl->GetFrameMS();
    }
    _listenerManager->SetFrameMS(50);
    // spdlog::debug("DoSync Leave");
    return 50;
}

void ScheduleManager::UpdatePlaybackSnapshot() {
    PlaybackState state;
    PlayList* pl = GetRunningPlayList();
    if (pl != nullptr && !pl->IsStandingStill()) {
        PlayListStep* step = pl->GetRunningStep();
        state.playing = true;
        state.playlistMS = pl->GetPosition();
        state.stepNo = pl->GetRunningStepIndex();
        state.stepMS = step == nullptr ? 0 : step->GetPosition();
        state.baseTimeCodeSecs = step == nullptr ? -1 : step->GetBaseTimeCodeTime();
    }

    std::lock_guard<std::mutex> lock(_playbackSnapshotLock);
    _playbackSnapshot = state;
    _playbackSnapshotTaken = std::chrono::steady_clock::now();
}

PlaybackState ScheduleManager::GetPlaybackSnapshot() const {
    std::lock_guard<std::mutex> lock(_playbackSnapshotLock);
    PlaybackState state = _playbackSnapshot;
    if (state.playing) {
        auto since = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - _playbackSnapshotTaken).count();
        if (since > 0) {
            state.playlistMS += since;
            state.stepMS += since;
        }
    }
    return state;
}

ScheduleManager::~ScheduleManager() {
    spdlog::debug("ScheduleManager destructor starting.");
    // first, as AllOff() leaves the lights of events on
    while (_eventPlayLists.size() > 0) {
        _eventPlayLists.front()->Stop();
        delete _eventPlayLists.front();
        _eventPlayLists.pop_front();
    }
    AllOff();
    spdlog::debug("ScheduleManager destructor: stopping output.");
    _outputManager->StopOutput();
    SetConfigBool("OutputActive", false);
#ifdef __WXMSW__
    ::SetPriorityClass(::GetCurrentProcess(), NORMAL_PRIORITY_CLASS);
#endif
    spdlog::debug("ScheduleManager destructor: stopping virtual matrices.");
    StopVirtualMatrices();
    ManageBackground();
    spdlog::info("Stopped outputting to lights.");

    // the frame offers to save before it deletes the schedule (xScheduleFrame::PromptToSaveSchedule); a modal
    // prompt here would run the event loop against a half torn down ScheduleManager
    if (IsDirty()) {
        spdlog::warn("ScheduleManager destructor: unsaved schedule changes discarded.");
    }

    spdlog::debug("ScheduleManager destructor: stopping sync manager.");
    _syncManager->Stop(GetForceLocalIP());

    if (_listenerManager != nullptr) {
        spdlog::debug("ScheduleManager destructor: stopping listener manager.");
        _listenerManager->Stop();
        delete _listenerManager;
        spdlog::debug("ScheduleManager destructor: listener manager stopped.");
    }

    while (_overlayData.size() > 0) {
        auto todelete = _overlayData.front();
        _overlayData.remove(todelete);
        delete todelete;
    }

    if (_xyzzy != nullptr) {
        wxString res;
        _xyzzy->Close(res, "");

        // clear the screen
        _xyzzy->DrawBlack(_buffer, _outputManager->GetTotalChannels());

        delete _xyzzy;
        _xyzzy = nullptr;
    }

    if (_backgroundPlayList != nullptr) {
        spdlog::debug("Background playlist stopped and deleted. {}.", _backgroundPlayList->GetNameNoTime());
        _backgroundPlayList->Stop();
        delete _backgroundPlayList;
        _backgroundPlayList = nullptr;
    }

    while (_outputProcessing.size() > 0) {
        auto toremove = _outputProcessing.front();
        _outputProcessing.remove(toremove);
        delete toremove;
    }

    while (_playLists.size() > 0) {
        auto toremove = _playLists.front();
        _playLists.remove(toremove);
        delete toremove;
    }

    if (_immediatePlay != nullptr) {
        delete _immediatePlay;
        _immediatePlay = nullptr;
    }
    ClearInterruptedPlays();

    if (_queuedSongs != nullptr) {
        delete _queuedSongs;
        _queuedSongs = nullptr;
    }

    while (_activeSchedules.size() > 0) {
        auto toremove = _activeSchedules.front();
        _activeSchedules.remove(toremove);
        delete toremove;
    }

    delete _scheduleOptions;
    delete _outputManager;
    _syncManager = nullptr;

    if (_buffer != nullptr) {
        free(_buffer);
    }

#ifdef __WXMSW__
    ::SetThreadExecutionState(ES_CONTINUOUS);
#endif

    spdlog::info("Closed schedule.");
    spdlog::debug("ScheduleManager destructor complete.");
}

std::list<PlayListItem*> ScheduleManager::GetPlayListIps() const {
    std::list<PlayListItem*> res;

    for (const auto& it : _playLists) {
        for (const auto& it2 : it->GetSteps()) {
            for (const auto& it3 : it2->GetItems()) {
                if (it3->HasIP()) {
                    res.push_back(it3);
                }
            }
        }
    }

    return res;
}

bool ScheduleManager::GetWebRequestToggle() {
    bool rc = _webRequestToggle;
    _webRequestToggle = false;
    return rc;
}

bool ScheduleManager::IsDirty() {
    bool res = _lastSavedChangeCount != _changeCount;

    auto it = _playLists.begin();
    while (!res && it != _playLists.end()) {
        res = res || (*it)->IsDirty();
        ++it;
    }

    res = res || _scheduleOptions->IsDirty();

    for (const auto& it2 : _outputProcessing) {
        res = res || it2->IsDirty();
    }

    return res;
}

void ScheduleManager::SetDirty() {
    _changeCount++;
}

void ScheduleManager::MakeShowXml(wxXmlDocument& doc) {
    wxXmlNode* root = new wxXmlNode(nullptr, wxXML_ELEMENT_NODE, "xSchedule");
    doc.SetRoot(root);

    root->AddChild(_scheduleOptions->Save());

    for (const auto& it : _playLists) {
        it->ResolveBranchTargets(_playLists); // save the current names of the steps and playlists branches go to
        root->AddChild(it->Save());
    }

    if (_outputProcessing.size() != 0) {
        wxXmlNode* op = new wxXmlNode(nullptr, wxXML_ELEMENT_NODE, "OutputProcesses");

        for (const auto& it : _outputProcessing) {
            op->AddChild(it->Save());
        }

        root->AddChild(op);
    }

    if (PlayList* original = BackgroundAndEvents::Original(_backgroundPlayList, _playLists); original != nullptr) {
        wxXmlNode* background = new wxXmlNode(nullptr, wxXML_ELEMENT_NODE, "Background");
        background->AddAttribute("PlayList", original->GetNameNoTime()); // the background may still have an old name
        root->AddChild(background);
    }

    _unknownNodes.AddTo(root);

    // one character that XML doesn't allow, pasted into any text or name, would make the whole show unreadable
    if (const size_t removed = XmlText::RemoveInvalid(root); removed > 0) {
        spdlog::warn("Left {} control characters out of the saved schedule, as it couldn't be read again with them.", removed);
    }
}

bool ScheduleManager::SaveToBackups(std::string& error) {
    wxXmlDocument doc;
    MakeShowXml(doc);
    wxMemoryOutputStream out;
    if (!doc.Save(out)) {
        error = "Could not write the show.";
        return false;
    }
    std::string content(out.GetSize(), '\0');
    out.CopyTo(content.data(), content.size());
    return ShowBackups::Add(_showDir, GetScheduleFile(), content, wxDateTime::Now(), error);
}

bool ScheduleManager::Save() {
    wxXmlDocument doc;
    MakeShowXml(doc);

    // write to a temporary file that replaces the show file only once it is complete,
    // so a failed save (disk full, folder not writable) cannot damage the existing schedule
    // keep the show as it was before this save; a failed backup is reported but doesn't stop the save
    std::string backupError;
    if (!ShowBackups::Take(_showDir, GetScheduleFile(), wxDateTime::Now(), backupError)) {
        spdlog::warn("Could not back up the schedule before saving: {}", backupError);
    }

    const std::string file = _showDir + "/" + GetScheduleFile();
    wxTempFileOutputStream out(file);
    if (!out.IsOk() || !XmlText::Save(doc, out) || !out.Commit()) {
        out.Discard();
        spdlog::error("Unable to save schedule to {}.", file);
        return false;
    }
    ClearDirty();
    _showFileUnreadable = false;
    _loadNotice.clear();
    _showFileStamp = ShowFileStamp(file);
    spdlog::info("Saved Schedule to {}.", file);
    return true;
}

void ScheduleManager::ClearDirty() {
    _lastSavedChangeCount = _changeCount;

    for (const auto& it : _playLists) {
        it->ClearDirty();
    }

    _scheduleOptions->ClearDirty();

    for (const auto& it : _outputProcessing) {
        it->ClearDirty();
    }
}

void ScheduleManager::RemovePlayList(PlayList* playlist) {
    // What plays is a copy of it. Those put aside for another playlist, and events, which can loop forever, go now.
    const wxUint32 id = playlist->GetId();
    for (auto it = _interruptedPlays.begin(); it != _interruptedPlays.end();) {
        if ((*it)->GetId() == id) {
            (*it)->Stop();
            delete *it;
            it = _interruptedPlays.erase(it);
        } else {
            ++it;
        }
    }
    // One started by hand ends after its step, or now when it is paused and would never get there. CheckSchedule() ends
    // the one of a schedule.
    if (_immediatePlay != nullptr && _immediatePlay->GetId() == id) {
        StopPlayList(playlist, !_immediatePlay->IsPaused());
    }

    spdlog::info("Deleting playlist {}.", playlist->GetNameNoTime());
    if (_playNext == playlist->GetId()) {
        CancelPlayNext();
    }
    if (_backgroundPlayList != nullptr && _backgroundPlayList->GetId() == playlist->GetId()) {
        SetBackgroundPlayList(nullptr);
    }
    StopEventPlayLists(id);
    _playLists.remove(playlist);
    _changeCount++;
}

void ScheduleManager::StopEventPlayLists(std::optional<wxUint32> id) {
    bool stopped = false;
    for (auto it = _eventPlayLists.begin(); it != _eventPlayLists.end();) {
        if (!id.has_value() || (*it)->GetId() == *id) {
            spdlog::info("Stopped event playlist {}.", (*it)->GetNameNoTime());
            (*it)->Stop();
            delete *it;
            it = _eventPlayLists.erase(it);
            stopped = true;
        } else {
            ++it;
        }
    }
    if (stopped && _eventPlayLists.empty() && GetRunningPlayList() == nullptr) {
        AllOff(); // no other frame may follow, and its lights would stay on
    }
}

// The background is a copy of its playlist. No command loads it again, as "Refresh current playlist" does for a show, so
// it follows the change by itself.
void ScheduleManager::PlayListEdited(PlayList* playlist) {
    if (_backgroundPlayList != nullptr && _backgroundPlayList->GetId() == playlist->GetId()) {
        _backgroundPlayList->Stop();
        delete _backgroundPlayList;
        _backgroundPlayList = new PlayList(*playlist); // Frame() starts it
        spdlog::debug("Background playlist loaded again as it was edited. {}.", _backgroundPlayList->GetNameNoTime());
    }
}

PlayList* ScheduleManager::GetRunningPlayList(int id) const {
    if (_immediatePlay != nullptr && _immediatePlay->IsRunning() && _immediatePlay->GetId() == (wxUint32)id) {
        return _immediatePlay;
    }
    for (auto it : _activeSchedules) {
        if (it->GetPlayList()->GetId() == (wxUint32)id) {
            return it->GetPlayList();
        }
    }
    return nullptr;
}

bool ScheduleManager::HasSchedule(wxUint32 id) const {
    for (const auto& it : _playLists) {
        for (const auto& it2 : it->GetSchedules()) {
            if (it2->GetId() == id) return true;
        }
    }
    return false;
}

bool ScheduleManager::IsPlaying(const PlayList* playlist) const {
    const auto plays = [playlist](const PlayList* it) { return it != nullptr && it->GetId() == playlist->GetId() && it->IsRunning(); };
    if (plays(_immediatePlay)) return true;
    if (std::any_of(_interruptedPlays.begin(), _interruptedPlays.end(), plays)) return true;
    if (std::any_of(_eventPlayLists.begin(), _eventPlayLists.end(), plays)) return true;
    return std::any_of(_activeSchedules.begin(), _activeSchedules.end(), [&plays](const RunningSchedule* it) { return plays(it->GetPlayList()); });
}

PlayList* ScheduleManager::GetRunningPlayList() const {
    // find the highest priority running playlist
    PlayList* running = nullptr;

    if (_immediatePlay != nullptr && _immediatePlay->IsRunning()) {
        running = _immediatePlay;
    } else if (RunningSchedule* rs = GetRunningSchedule(); rs != nullptr) {
        running = rs->GetPlayList(); // it is only there when it goes before the queue
    } else if (_queuedSongs->GetStepCount() > 0 && _queuedSongs->IsRunning()) {
        running = _queuedSongs;
    }

    return running;
}

void ScheduleManager::StopAll(bool sustain) {
    spdlog::info("Stopping all playlists.");

    _syncManager->SendStop();

    CancelPlayNext();
    ClearInterruptedPlays();
    if (_immediatePlay != nullptr) {
        _immediatePlay->Stop();
        delete _immediatePlay;
        _immediatePlay = nullptr;
    }

    if (_queuedSongs->IsRunning()) {
        _queuedSongs->Stop();
        _queuedSongs->RemoveAllSteps();
    }

    for (auto it = _activeSchedules.begin(); it != _activeSchedules.end(); ++it) {
        (*it)->Stop();
    }

    while (_eventPlayLists.size() > 0) {
        _eventPlayLists.front()->Stop();
        delete _eventPlayLists.front();
        _eventPlayLists.pop_front();
    }

    if (!sustain) {
        if (!IsSlave() || GetOptions()->IsRemoteAllOff()) {
            AllOff();
        }
    }
}

void ScheduleManager::AllOff() {
    spdlog::debug("Turning all the lights off.");

    memset(_buffer, 0x00, _outputManager->GetTotalChannels()); // clear out any prior frame data
    _outputManager->StartFrame(0);

    // Except the background and event lights. An event that ends here is kept until the next Frame(), which turns its lights
    // off: without it this could be the last frame sent.
    const bool lights = BackgroundAndEvents::FrameWithoutShow(_backgroundPlayList, _scheduleOptions->IsSendBackgroundWhenNotRunning(), _eventPlayLists, _buffer, _outputManager->GetTotalChannels(), true, true);
    if (lights) {
        // apply any overlay data
        for (auto it = _overlayData.begin(); it != _overlayData.end(); ++it) {
            (*it)->Set(_buffer, _outputManager->GetTotalChannels());
        }
    }

    // apply any output processing
    for (const auto& it : _outputProcessing) {
        it->Frame(_buffer, _outputManager->GetTotalChannels(), _outputProcessing);
    }

    if (lights && _brightness < 100) {
        ApplyBrightness();
    }

    for (const auto& it : *GetOptions()->GetVirtualMatrices()) {
        it->Frame(_buffer, _outputManager->GetTotalChannels());
    }

    _outputManager->SetManyChannels(0, _buffer, _outputManager->GetTotalChannels());
    _outputManager->EndFrame();
}

void ScheduleManager::ApplyBrightness() {
    if (_brightness == 100)
        return;

    if (_brightness != _lastBrightness) {
        _lastBrightness = _brightness;
        CreateBrightnessArray();
    }

    auto totalChannels = _outputManager->GetTotalChannels();

    auto ed = OutputProcess::GetExcludeDim(_outputProcessing, 1, totalChannels);

    if (ed.size() == 0) { // handle the simple case fast
        // uint8_t* pb = _buffer;
        // for (size_t i = 0; i < totalChannels; ++i) {
        //     *pb = _brightnessArray[*pb];
        //     pb++;
        // }
        parallel_for(0, totalChannels, [this](int i) {
            _buffer[i] = _brightnessArray[_buffer[i]];
        });
    } else {
        auto exclude = ed.begin();
        uint8_t* pb = _buffer;
        for (size_t i = 0; i < (size_t)totalChannels; ++i) {
            while (exclude != ed.end() && i > (*exclude)->GetLastExcludeChannel() - 1)
                ++exclude;
            bool ex = (exclude != ed.end() && i >= (*exclude)->GetFirstExcludeChannel() - 1);

            if (!ex) {
                *pb = _brightnessArray[*pb];
            }
            pb++;
        }
    }
}

int ScheduleManager::Frame(bool outputframe, xScheduleFrame* frame) {
    static bool reentry = false;
    static int oldrate = 50;

    if (reentry)
        return oldrate;

    reentry = true;

    wxStopWatch sw;

    int rate = 0;
    long totalChannels = _outputManager->GetTotalChannels();

    // timeout xyzzy if no api calls for 15 seconds
    if (_xyzzy != nullptr && (wxDateTime::Now() - _lastXyzzyCommand).GetSeconds() > 15) {
        spdlog::info("Stopping xyzzy due to timeout.");

        wxString msg;
        DoXyzzy("close", "", msg, "");
    }

    if (const PlayList* playing = GetRunningPlayList(); playing == nullptr || playing->IsStandingStill()) {
        // whatever ended or paused the last playlist, such as a hard stop of a schedule, and in test mode too
        _syncManager->StopRemotes();
    }

    if (IsTest()) {
        long msec = OutputTimeMS(_startTime);

        if (outputframe) {
            memset(_buffer, 0x00, totalChannels); // clear out any prior frame data
            _outputManager->StartFrame(msec);
            TestFrame(_buffer, totalChannels, msec);

            // apply any output processing
            for (const auto& it : _outputProcessing) {
                it->Frame(_buffer, totalChannels, _outputProcessing);
            }

            if (_brightness < 100) {
                ApplyBrightness();
            }

            for (const auto& it : *GetOptions()->GetVirtualMatrices()) {
                it->Frame(_buffer, totalChannels);
            }

            _outputManager->SetManyChannels(0, _buffer, totalChannels);
            _outputManager->EndFrame();
        }
    } else {
        if (!IsSlave() && ReleaseFinishedImmediatePlay()) {
            // let any suspended schedule carry on now rather than at the next schedule check
            wxCommandEvent event(EVT_DOCHECKSCHEDULE);
            wxPostEvent(wxGetApp().GetTopWindow(), event);
            wxCommandEvent event2(EVT_SCHEDULECHANGED);
            wxPostEvent(wxGetApp().GetTopWindow(), event2);
        }
        PlayList* running = GetRunningPlayList();
        {
            // what was playing, for the stall watchdog's report
            PlayListStep* step = running != nullptr ? running->GetRunningStep() : nullptr;
            if (step != _diagnosticsStep) {
                _diagnosticsStep = step;
                Diagnostics::SetPlaying(step != nullptr ? running->GetNameNoTime() + " / " + step->GetNameNoTime() : std::string());
            }
        }
        if (running != nullptr || _xyzzy != nullptr) {
            rate = 50;
            std::string fseq = "";
            std::string media = "";

            if (running != nullptr) {
                fseq = running->GetActiveSyncItemFSEQ();
                media = running->GetActiveSyncItemMedia();
                rate = running->GetFrameMS();
            }

            long msec = OutputTimeMS(_startTime);

            if (outputframe) {
                memset(_buffer, 0x00, totalChannels); // clear out any prior frame data
                _outputManager->StartFrame(msec);
            }

            bool done = false;
            if (running != nullptr) {
                spdlog::debug("Frame: About to run step frame {}ms", sw.Time());
                Diagnostics::Activity activity("playing a step");
                done = running->Frame(_buffer, totalChannels, outputframe);
                spdlog::debug("Frame: step frame done {}ms", sw.Time());

                if (auto call = running->TakePendingBranchPlayList(); call.has_value() && !IsSlave()) {
                    PlayBranchPlayList(running, *call, done);
                }

                // while it stands still its remotes are stopped. The first sync after that starts them again where it is.
                if (running->GetRunningStep() != nullptr && !running->IsStandingStill()) {
                    size_t fms;
                    std::string tsn = "";
                    auto ts = running->GetRunningStep()->GetTimeSource(fms);
                    if (ts != nullptr) {
                        tsn = running->GetRunningStep()->GetTimeSource(fms)->GetNameNoTime();
                    }

                    Diagnostics::Activity activity("sending sync");
                    _syncManager->SendSync(rate,
                                           running->GetRunningStep()->GetLengthMS(),
                                           running->GetRunningStep()->GetPosition(),
                                           running->GetPosition(),
                                           fseq,
                                           media,
                                           running->GetRunningStep()->GetNameNoTime(),
                                           tsn,
                                           running->GetRunningStepIndex(),
                                           running->GetRunningStep()->GetBaseTimeCodeTime());
                }

                // for queued songs we must remove the queued song when it finishes
                if (running == _queuedSongs) {
                    if (_queuedSongs->GetRunningStep() != _queuedSongs->GetSteps().front()) {
                        PlayListStep* finished = _queuedSongs->GetSteps().front();
                        _queuedSongs->RemoveStep(finished);
                        delete finished;
                        wxCommandEvent event(EVT_DOCHECKSCHEDULE);
                        wxPostEvent(wxGetApp().GetTopWindow(), event);
                        wxCommandEvent event2(EVT_SCHEDULECHANGED);
                        wxPostEvent(wxGetApp().GetTopWindow(), event2);
                    }
                }
            }

            BackgroundAndEvents::FrameBackground(_backgroundPlayList, _buffer, totalChannels, outputframe);

            if (_eventPlayLists.size() > 0) {
                Diagnostics::Activity activity("playing event playlists");
                BackgroundAndEvents::FrameEvents(_eventPlayLists, _buffer, totalChannels, outputframe);
            }

            if (_xyzzy != nullptr) {
                _xyzzy->Frame(_buffer, totalChannels, outputframe);
            }

            if (outputframe) {
                // apply any overlay data
                for (auto it = _overlayData.begin(); it != _overlayData.end(); ++it) {
                    (*it)->Set(_buffer, totalChannels);
                }

                frame->ManipulateBuffer(_buffer, totalChannels);

                spdlog::debug("Frame: Overlay data done {}ms", sw.Time());

                // apply any output processing
                for (auto it = _outputProcessing.begin(); it != _outputProcessing.end(); ++it) {
                    (*it)->Frame(_buffer, totalChannels, _outputProcessing);
                }

                spdlog::debug("Frame: Output processing done {}ms", sw.Time());

                if (outputframe && _brightness < 100) {
                    ApplyBrightness();
                }

                spdlog::debug("Frame: Brightness done {}ms", sw.Time());

                for (const auto& it : *GetOptions()->GetVirtualMatrices()) {
                    it->Frame(_buffer, totalChannels);
                }

                spdlog::debug("Frame: Virtual matrices done {}ms", sw.Time());

                _listenerManager->ProcessFrame(_buffer, totalChannels);

                spdlog::debug("Frame: Listening done {}ms", sw.Time());

                Diagnostics::Activity activity("sending output to the controllers");
                _outputManager->SetManyChannels(0, _buffer, totalChannels);

                spdlog::debug("Frame: Data set {}ms", sw.Time());

                _outputManager->EndFrame();

                spdlog::debug("Frame: Data sent {}ms", sw.Time());
            }

            if (done) {
                if (running != nullptr) {
                    _syncManager->SendStop();

                    // playlist is done
                    if (!running->IsSuspended()) {
                        // it ended by itself: a waiting "play next" or interrupted playlist still plays after it
                        StopRunningPlayList(running->GetId(), false);
                    }
                }

                wxCommandEvent event(EVT_DOCHECKSCHEDULE);
                wxPostEvent(wxGetApp().GetTopWindow(), event);
                wxCommandEvent event2(EVT_SCHEDULECHANGED);
                wxPostEvent(wxGetApp().GetTopWindow(), event2);
            }
        } else {
            if (_scheduleOptions->IsSendOffWhenNotRunning()) {
                if (outputframe) {
                    memset(_buffer, 0x00, totalChannels); // clear out any prior frame data
                    _outputManager->StartFrame(0);
                    _outputManager->AllOff(false);
                }

                if (BackgroundAndEvents::FrameWithoutShow(_backgroundPlayList, _scheduleOptions->IsSendBackgroundWhenNotRunning(), _eventPlayLists, _buffer, totalChannels, outputframe)) {
                    if (outputframe) {
                        // apply any overlay data
                        for (auto it = _overlayData.begin(); it != _overlayData.end(); ++it) {
                            (*it)->Set(_buffer, totalChannels);
                        }

                        frame->ManipulateBuffer(_buffer, totalChannels);
                    }
                }

                // once per frame: on the tick in between, the buffer still holds the finished frame
                if (outputframe) {
                    // apply any output processing
                    for (const auto& it : _outputProcessing) {
                        it->Frame(_buffer, totalChannels, _outputProcessing);
                    }

                    if (_brightness < 100) {
                        ApplyBrightness();
                    }

                    for (const auto& it : *GetOptions()->GetVirtualMatrices()) {
                        it->Frame(_buffer, totalChannels);
                    }

                    _listenerManager->ProcessFrame(_buffer, totalChannels);

                    _outputManager->SetManyChannels(0, _buffer, totalChannels);
                    _outputManager->EndFrame();
                }
            } else {
                if (_eventPlayLists.size() > 0) {
                    if (outputframe) {
                        memset(_buffer, 0x00, totalChannels); // clear out any prior frame data
                        _outputManager->StartFrame(0);
                        _outputManager->AllOff(false);
                    }

                    BackgroundAndEvents::FrameEvents(_eventPlayLists, _buffer, totalChannels, outputframe);

                    if (outputframe) {
                        frame->ManipulateBuffer(_buffer, totalChannels);

                        // apply any output processing
                        for (auto it2 = _outputProcessing.begin(); it2 != _outputProcessing.end(); ++it2) {
                            (*it2)->Frame(_buffer, totalChannels, _outputProcessing);
                        }

                        if (_brightness < 100) {
                            ApplyBrightness();
                        }

                        for (auto it2 : *GetOptions()->GetVirtualMatrices()) {
                            it2->Frame(_buffer, totalChannels);
                        }

                        _outputManager->SetManyChannels(0, _buffer, totalChannels);
                        _outputManager->EndFrame();
                    }

                    if (_eventPlayLists.size() == 0) {
                        // last event playlist ended ... turn everything off
                        _outputManager->AllOff(true);
                        for (auto& it2 : *GetOptions()->GetVirtualMatrices()) {
                            it2->AllOff();
                        }
                    }
                }
            }
        }
    }

    UpdatePlaybackSnapshot();

    reentry = false;
    if (rate == 0)
        rate = 50;
    oldrate = rate;

    if (_overrideMS != 0) {
        rate = _overrideMS;
    }

    return rate;
}

bool ScheduleManager::IsSlave() const {
    if (_syncManager != nullptr) {
        return _syncManager->IsSlave();
    }
    return false;
}

bool ScheduleManager::IsFPPRemoteOrMaster() const {
    if (_syncManager != nullptr) {
        return _syncManager->IsFPPRemoteOrMaster();
    }
    return false;
}

void ScheduleManager::CreateBrightnessArray() {
    for (size_t i = 0; i < 256; ++i) {
        int b = (i * _brightness) / 100;
        _brightnessArray[i] = (uint8_t)(b & 0xFF);
    }
}

bool ScheduleManager::PlayPlayList(PlayList* playlist, size_t& rate, bool loop, const std::string& step, bool forcelast, int plloops, bool random, int steploops) {
    CancelPlayNext();
    ClearInterruptedPlays();
    return StartManualPlayList(playlist, rate, loop, step, forcelast, plloops, random, steploops);
}

void ScheduleManager::ClearInterruptedPlays() {
    for (auto it : _interruptedPlays) {
        it->Stop();
        delete it;
    }
    _interruptedPlays.clear();
}

// Forget a waiting "play next", and let the playlist that was to pause for it carry on into its next step.
void ScheduleManager::CancelPlayNext() {
    if (!_playNext.has_value()) {
        return;
    }
    spdlog::info("Cancelling the playlist waiting to play next.");
    _playNext.reset();
    PlayList* running = GetRunningPlayList();
    if (running != nullptr && !running->IsSuspended()) {
        running->ClearSuspendAtEndOfCurrentStep();
    }
}

bool ScheduleManager::PlayPlayListThenResume(PlayList* playlist, size_t& rate, bool restartInterruptedStep) {
    if (playlist == nullptr) {
        return false;
    }

    if (_immediatePlay != nullptr && _immediatePlay->IsRunning()) {
        spdlog::info("Manual playlist {} interrupted by {}.", _immediatePlay->GetNameNoTime(), playlist->GetNameNoTime());
        if (restartInterruptedStep) {
            _immediatePlay->SetRestartStepOnResume(true);
        }
        if (!_immediatePlay->IsSuspended()) {
            _immediatePlay->Suspend(true);
        }
        _immediatePlay->ClearSuspendAtEndOfCurrentStep(); // nothing would resume it there
        _interruptedPlays.push_back(_immediatePlay);
        _immediatePlay = nullptr;
        if (_interruptedPlays.size() > 10) {
            spdlog::info("Too many interrupted playlists, dropping {}.", _interruptedPlays.front()->GetNameNoTime());
            _interruptedPlays.front()->Stop();
            delete _interruptedPlays.front();
            _interruptedPlays.pop_front();
        }
    } else if (restartInterruptedStep) {
        // a scheduled or queued playlist is suspended, and later resumed, by StartManualPlayList
        PlayList* running = GetRunningPlayList();
        if (running != nullptr) {
            running->SetRestartStepOnResume(true);
        }
    }
    return StartManualPlayList(playlist, rate);
}

bool ScheduleManager::PlayPlayListNext(PlayList* playlist, size_t& rate) {
    if (playlist == nullptr) {
        return false;
    }

    PlayList* running = GetRunningPlayList();
    if (running == nullptr || running->IsSuspended()) {
        _playNext.reset();
        return PlayPlayListThenResume(playlist, rate, false);
    }
    spdlog::info("Playlist {} will play when {} finishes its current step.", playlist->GetNameNoTime(), running->GetNameNoTime());
    _playNext = playlist->GetId();
    running->SetSuspendAtEndOfCurrentStep();
    return true;
}

// A branch step in the running playlist asked for another playlist to play before it carries on: hand it to "play
// next", which starts it on the next frame and resumes the running playlist afterwards.
void ScheduleManager::PlayBranchPlayList(PlayList* running, const BranchTarget& target, bool done) {
    PlayList* p = target.id.has_value() ? GetPlayList((int)*target.id) : nullptr;
    if (p == nullptr && !target.name.empty()) {
        p = GetPlayList(target.name);
    }
    if (p == nullptr || p->GetId() == running->GetId()) {
        spdlog::warn("A branch in playlist {} can't play playlist '{}'.", running->GetNameNoTime(), target.name);
        return;
    }
    _playNext = p->GetId();
    if (!done) {
        // the step after the branch has just started: pause it, and start it again once the other playlist ends
        running->SetRestartStepOnResume(true);
        running->Suspend(true);
    }
}

// Start a waiting "play next" once the playlist it waits for has paused at the end of its step (or ended). This
// has to happen before anything else is resumed, as that would resume the playlist that just paused for it.
bool ScheduleManager::StartPlayNextIfReady() {
    if (!_playNext.has_value()) {
        return false;
    }
    PlayList* running = GetRunningPlayList();
    if (running != nullptr && !running->IsSuspended()) {
        // The playlist it waits for is still in its step, or something that goes first was put in front of it.
        // Anything else (a song requested since, or a schedule behind it that the user paused) isn't waited for.
        RunningSchedule* rs = GetRunningSchedule();
        const bool goesFirst = running == _immediatePlay ||
                               (rs != nullptr && !running->IsPaused() && rs->GetSchedule()->GetPriority() > Schedule::GetMaxSchedulePriorityBelowQueued());
        if (goesFirst || running->IsSuspendingAtEndOfCurrentStep()) {
            return false;
        }
    }

    PlayList* p = GetPlayList((int)*_playNext);
    _playNext.reset();
    if (p == nullptr) {
        return false;
    }
    spdlog::info("Playing playlist {} next.", p->GetNameNoTime());
    size_t rate = 50;
    return PlayPlayListThenResume(p, rate, false);
}

bool ScheduleManager::StartManualPlayList(PlayList* playlist, size_t& rate, bool loop, const std::string& step, bool forcelast, int plloops, bool random, int steploops, const PlayListRequests* requests) {
    bool result = true;

    if (playlist == nullptr) {
        spdlog::info("Error PlayPlayList called with null playlist.");
        return false;
    }
    spdlog::info("Playing playlist {}.", playlist->GetNameNoTime());

    if (_immediatePlay != nullptr) {
        _immediatePlay->Stop();
        delete _immediatePlay;
        _immediatePlay = nullptr;
    }

    if (_queuedSongs != nullptr && _queuedSongs->IsRunning()) {
        spdlog::info("Suspending queued playlist so immediate can play.");
        _queuedSongs->Suspend(true);
    }

    // this needs to create a copy of everything ... including steps etc
    for (auto it = _activeSchedules.begin(); it != _activeSchedules.end(); ++it) {
        if (!(*it)->GetPlayList()->IsSuspended()) {
            spdlog::info("Suspending playlist {} due to schedule {} so immediate can play.", (*it)->GetPlayList()->GetNameNoTime(), (*it)->GetSchedule()->GetName());
            (*it)->GetPlayList()->Suspend(true);
        }
    }

    _immediatePlay = new PlayList(*playlist);
    wxASSERT(_immediatePlay != nullptr);
    if (step != "") {
        _immediatePlay->Start(loop, random, plloops, step);
        // a branch step can resolve to nothing (no matching target on the last step), leaving no step running
        if (_immediatePlay->GetRunningStep() != nullptr) {
            _immediatePlay->GetRunningStep()->SetLoops(steploops);
        }
    } else {
        _immediatePlay->Start(loop, random, plloops);
    }

    if (requests != nullptr) {
        requests->ApplyTo(*_immediatePlay, _immediatePlay->GetStep(step) != nullptr);
    }
    if (forcelast) {
        _immediatePlay->StopAtEndOfCurrentStep();
    }

    // play the zero frame immediately ... this ensures the first frame happens in less than the first frame time
    Frame(true, ((xScheduleApp*)wxTheApp)->GetFrame());

    rate = 25; // always start fast
    return result;
}

// A manual playlist can end without going through StopPlayList (next step on the last step, a jump to a step that
// doesn't exist, a timecode stop, an empty playlist). Left in place, it keeps every schedule suspended.
// It also starts a waiting "play next", or resumes a manual playlist that "play now then resume" interrupted.
bool ScheduleManager::ReleaseFinishedImmediatePlay() {
    bool changed = false;
    if (_immediatePlay != nullptr && !_immediatePlay->IsRunning()) {
        spdlog::info("Manual playlist {} has ended.", _immediatePlay->GetNameNoTime());
        delete _immediatePlay;
        _immediatePlay = nullptr;
        changed = true;
    }
    if (StartPlayNextIfReady()) {
        changed = true;
    } else if (_immediatePlay == nullptr && !_interruptedPlays.empty()) {
        _immediatePlay = _interruptedPlays.back();
        _interruptedPlays.pop_back();
        spdlog::info("Resuming manual playlist {}.", _immediatePlay->GetNameNoTime());
        _immediatePlay->Suspend(false);
        changed = true;
    }
    return changed;
}

bool compare_runningschedules(const RunningSchedule* first, const RunningSchedule* second) {
    // the calendar (ScheduleCalendar) ranks the schedules it predicts with the same rule
    return Schedule::PlaysBefore(*first->GetSchedule(), *second->GetSchedule());
}

int ScheduleManager::CheckSchedule() {
    if (_syncManager->IsSlave())
        return 50;

    ReleaseFinishedImmediatePlay();

    spdlog::debug("Checking the schedule ...");

    bool higherThanQueuedPlayListScheduleFound = false;
    bool cutShort = false;

    // check all the schedules and add into the list any that should be in the active schedules list
    for (const auto& it : _playLists) {
        auto schedules = it->GetSchedules();
        for (const auto& it2 : schedules) {
            spdlog::debug("   Checking playlist {} schedule {}.", it->GetNameNoTime(), it2->GetName());
            if (it2->CheckActive()) {
                spdlog::debug("   It should be active.");
                const wxDateTime now = wxDateTime::Now();

                // One that is still there from its last time makes room for a fresh start. It was paused, or put aside for
                // another playlist, when its off time came and never got to its end, or its last song ran on until now.
                if (RunningSchedule* last = GetRunningSchedule(it2); last != nullptr && last->IsLeftOver(*it2, now)) {
                    spdlog::info("   Scheduler removing playlist {} due to schedule {}: it is left from its last time.", it->GetNameNoTime(), it2->GetName());
                    if (last->GetPlayList()->IsRunning()) cutShort = true;
                    _activeSchedules.remove(last);
                    delete last;
                }

                bool found = false;

                for (const auto& it3 : _activeSchedules) {
                    if (it3->GetSchedule()->GetId() == it2->GetId()) {
                        // one that has finished only waits for its time window to end
                        if (it3->GetSchedule()->GetPriority() > Schedule::GetMaxSchedulePriorityBelowQueued() && it3->IsPlayingOrDue()) {
                            higherThanQueuedPlayListScheduleFound = true;
                        }
                        found = true;
                        break;
                    }
                }

                // some playlist are only allowed to start in specific minutes
                if (!found && it2->ShouldFire(now)) {
                    // is hasnt been active before now
                    RunningSchedule* rs = new RunningSchedule(it, it2);
                    if (rs->GetSchedule() != nullptr && rs->GetSchedule()->GetPriority() > Schedule::GetMaxSchedulePriorityBelowQueued()) {
                        higherThanQueuedPlayListScheduleFound = true;
                    }
                    _activeSchedules.push_back(rs);
                    rs->GetPlayList()->StartSuspended(rs->GetSchedule()->GetLoop(), rs->GetSchedule()->GetRandom(), rs->GetSchedule()->GetLoops());
                    // it fired now, even if the playlist took a while to open or has to wait for the lights
                    rs->GetSchedule()->DidFire(now);

                    if (_scheduleOptions->IsLateStartingScheduleUsesTime()) {
                        long late = rs->GetSchedule()->GetTimeSinceDue().GetSeconds().ToLong();
                        if (late > 5) {
                            spdlog::debug("Schedule {} started {} seconds late so jumping ahead.", rs->GetSchedule()->GetName(), late);
                            rs->GetPlayList()->SetPosition(late);
                        }
                    }

                    spdlog::info("   Scheduler starting suspended playlist {} due to schedule {}.", it->GetNameNoTime(), it2->GetName());
                } else {
                    spdlog::debug("   It was already in the list.");
                }
            }
        }
    }

    // a show plays its own copy of the playlist and the schedule: one whose schedule was deleted, alone or with its
    // playlist, ends as if the schedule was switched off
    for (const auto& it : _activeSchedules) {
        if (it->GetSchedule()->GetEnabled() && !HasSchedule(it->GetSchedule()->GetId())) {
            spdlog::info("   Schedule {} of playlist {} was deleted.", it->GetSchedule()->GetName(), it->GetPlayList()->GetNameNoTime());
            it->GetSchedule()->SetEnabled(false);
        }
    }

    std::list<RunningSchedule*> todelete;
    for (const auto& it : _activeSchedules) {
        if (!it->GetSchedule()->CheckActive()) {
            if (!it->GetPlayList()->IsRunning()) {
                spdlog::info("   Scheduler removing playlist {} due to schedule {}.", it->GetPlayList()->GetNameNoTime(), it->GetSchedule()->GetName());
                // this shouldnt be in the list any longer
                todelete.push_back(it);
            } else {
                const bool finishing = it->GetPlayList()->IsFinishingUp();
                const bool playing = !it->GetPlayList()->IsPaused() && !it->GetPlayList()->IsSuspended();
                if (RunningSchedule::EndsAtOnce(it->GetSchedule()->IsHardStop(), it->GetSchedule()->GetEnabled(), playing, finishing)) {
                    spdlog::info("   Scheduler telling playlist {} due to schedule {} it is time to hard stop.", it->GetPlayList()->GetNameNoTime(), it->GetSchedule()->GetName());
                    // only the schedule's own copy ends: anything else playing, even the same playlist started by
                    // hand, carries on without a black frame
                    it->Stop();
                    cutShort = true;
                    todelete.push_back(it);
                } else if (!finishing) {
                    if (it->GetSchedule()->IsStopAtEndOfLoop()) {
                        // finish the current pass through the playlist (and its end steps) then stop
                        if (!it->GetPlayList()->IsStoppingAtEndOfThisLoop()) {
                            spdlog::info("   Scheduler telling playlist {} due to schedule {} to stop at the end of this loop.", it->GetPlayList()->GetNameNoTime(), it->GetSchedule()->GetName());
                            it->GetPlayList()->SetStepLooping(false); // a looping step would never reach the end of the loop
                            it->GetPlayList()->StopAtEndOfThisLoop();
                        }
                    } else {
                        spdlog::info("   Scheduler telling playlist {} due to schedule {} it is time to finish up.", it->GetPlayList()->GetNameNoTime(), it->GetSchedule()->GetName());
                        it->GetPlayList()->JumpToEndStepsAtEndOfCurrentStep();
                    }
                }
            }
        }
    }

    bool deactivated = false;
    for (const auto& it : todelete) {
        if (!it->GetSchedule()->GetEnabled()) deactivated = true;
        _activeSchedules.remove(it);
        delete it;
    }
    if (deactivated) {
        // it may have been activated again while it finished: start it now rather than at the next schedule check
        wxCommandEvent event(EVT_DOCHECKSCHEDULE);
        wxPostEvent(wxGetApp().GetTopWindow(), event);
    }

    if ((cutShort || (todelete.size() > 0 && _activeSchedules.size() == 0)) && GetRunningPlayList() == nullptr) {
        // A schedule cut short or the last active one removed, and nothing else is playing ... lets blank the show
        AllOff();
    }

    int framems = 50;

    _activeSchedules.sort(compare_runningschedules);

    // One that is past its time but still finishing goes before the queue too. Only the first one that runs counts: the
    // others wait for it. Not when it is paused: it wouldn't finish, and nor would those behind it.
    for (const auto& it : _activeSchedules) {
        if (it->GetPlayList()->IsRunning()) {
            if (it->GetSchedule()->GetPriority() > Schedule::GetMaxSchedulePriorityBelowQueued() && !it->GetSchedule()->CheckActive() && !it->GetPlayList()->IsPaused()) {
                higherThanQueuedPlayListScheduleFound = true;
            }
            break;
        }
    }

    if (_immediatePlay == nullptr) {
        if (higherThanQueuedPlayListScheduleFound && !_queuedSongs->IsSuspended()) {
            _queuedSongs->Suspend(true);
        }
        if (_queuedSongs->GetSteps().size() == 0 || higherThanQueuedPlayListScheduleFound) {
            RunningSchedule* toUnsuspend = nullptr;
            bool first = true;
            for (const auto& it : _activeSchedules) {
                if (first) {
                    const wxDateTime now = wxDateTime::Now();
                    if (it->IsPlayingOrDue(now)) {
                        first = false;

                        PlayList* actuallyRunningPlaylist = GetRunningPlayList();

                        // not waited for, as a step that stands still never ends: the song queue, which is put aside
                        // above, and a playlist that the user paused
                        if (actuallyRunningPlaylist != nullptr && actuallyRunningPlaylist != it->GetPlayList() && actuallyRunningPlaylist != _queuedSongs && !actuallyRunningPlaylist->IsPaused() && it->GetSchedule()->GetGracefullyInterrupt()) {
                            spdlog::info("   Playlist {} being gracefully interrupted by schedule {} on Playlist {}.", actuallyRunningPlaylist->GetNameNoTime(), it->GetSchedule()->GetName(), it->GetPlayList()->GetNameNoTime());
                            actuallyRunningPlaylist->SetSuspendAtEndOfCurrentStep();
                            if (!it->GetPlayList()->IsRunning() &&
                                it->GetSchedule()->GetFireFrequency() != "Fire once" &&
                                it->GetSchedule()->ShouldFire(now)) {
                                it->GetPlayList()->StartSuspended(it->GetSchedule()->GetLoop(), it->GetSchedule()->GetRandom(), it->GetSchedule()->GetLoops());
                                it->GetSchedule()->DidFire(now); // it fired now, though it plays when the step ends
                            }
                        } else {
                            if (!it->GetPlayList()->IsRunning() &&
                                it->GetSchedule()->GetFireFrequency() != "Fire once" &&
                                it->GetSchedule()->ShouldFire(now)) {
                                it->GetPlayList()->StartSuspended(it->GetSchedule()->GetLoop(), it->GetSchedule()->GetRandom(), it->GetSchedule()->GetLoops());
                                it->GetSchedule()->DidFire(now);
                                toUnsuspend = it;
                            } else if (it->GetPlayList()->IsSuspended()) {
                                toUnsuspend = it;
                            }
                        }
                    }
                } else {
                    if (!it->GetPlayList()->IsSuspended() && toUnsuspend != nullptr) {
                        spdlog::info("   Suspending playlist {} due to schedule {}.", it->GetPlayList()->GetNameNoTime(), it->GetSchedule()->GetName());
                        it->GetPlayList()->Suspend(true);
                    }
                }
            }
            if (toUnsuspend != nullptr) {
                spdlog::info("   Unsuspending playlist {} due to schedule {}.", toUnsuspend->GetPlayList()->GetNameNoTime(), toUnsuspend->GetSchedule()->GetName());
                framems = toUnsuspend->GetPlayList()->Suspend(false);
            }
        } else {
            // we should be playing our queued song
            // make sure they are all suspended
            for (const auto& it : _activeSchedules) {
                if (!it->GetPlayList()->IsSuspended()) {
                    spdlog::info("   Suspending playlist {} due to schedule {} so immediate can play.", it->GetPlayList()->GetNameNoTime(), it->GetSchedule()->GetName());
                    it->GetPlayList()->Suspend(true);
                }
            }

            if (!_queuedSongs->IsRunning()) {
                // we need to start it
                _queuedSongs->Start();
            } else if (_queuedSongs->IsSuspended()) {
                // we need to unsuspend it
                _queuedSongs->Suspend(false);
            } else {
                // it is already running
            }

            if (_queuedSongs->GetRunningStep() != nullptr) {
                framems = _queuedSongs->GetRunningStep()->GetFrameMS();
            }
        }
    } else {
        // make sure they are all suspended
        for (const auto& it : _activeSchedules) {
            if (!it->GetPlayList()->IsSuspended()) {
                spdlog::info("   Suspending playlist {} due to schedule {} so immediate can play.", it->GetPlayList()->GetNameNoTime(), it->GetSchedule()->GetName());
                it->GetPlayList()->Suspend(true);
            }
        }

        if (_queuedSongs->GetSteps().size() > 0 && !_queuedSongs->IsSuspended()) {
            spdlog::info("   Suspending queued playlist so immediate can play.");
            _queuedSongs->Suspend(true);
        }

        if (_immediatePlay->GetRunningStep() != nullptr) {
            framems = _immediatePlay->GetRunningStep()->GetFrameMS();
        }
    }

    spdlog::debug("   Active scheduled playlists: {}", _activeSchedules.size());
    for (const auto& it : _activeSchedules) {
        if (it->GetPlayList() != nullptr && it->GetSchedule() != nullptr) {
            PlayListStep* step = it->GetPlayList()->GetRunningStep();
            std::string runstate = it->IsStopped() ? _("Stopped") : it->GetPlayList()->IsRunning() ? _("Running")
                                                                : it->GetPlayList()->IsSuspended() ? _("Suspended")
                                                                                                   : _("Done");
            std::string suspend = it->GetPlayList()->IsSuspended() ? _("Suspended") : _("");
            std::string stepname = step == nullptr ? _("").ToStdString() : step->GetNameNoTime();
            std::string pos = std::string(step == nullptr ? _("") : FORMATTIME(step->GetPosition()));
            std::string len = std::string(step == nullptr ? _("") : FORMATTIME(step->GetLengthMS()));

            spdlog::debug("        Playlist {}, Schedule {} Priority {} {} {} Step '{}' Time {}/{}",
                              it->GetPlayList()->GetName(),
                              it->GetSchedule()->GetName(),
                              it->GetSchedule()->GetPriority(),
                              runstate,
                              suspend,
                              stepname,
                              pos,
                              len);
        } else {
            spdlog::error("        Weird playlist or schedule was null.");
        }
    }

    if (_overrideMS != 0) {
        framems = _overrideMS;
    }

    return framems;
}

std::string ScheduleManager::FormatTime(size_t timems) {
    return wxString::Format(wxT("%ld:%02ld.%03ld"), (long)(timems / 60000), (long)((timems % 60000) / 1000), (long)(timems % 1000)).ToStdString();
}

std::string ScheduleManager::GetStatus() const {
    PlayList* curr = GetRunningPlayList();

    if (!IsSomethingPlaying()) {
        return "Idle";
    }

    return "Playing " + curr->GetRunningStep()->GetNameNoTime() + " " + curr->GetRunningStep()->GetStatus();
}

bool ScheduleManager::IsQuery(const wxString& command) {
    wxString c = command.Lower();
    if (c == "getplaylists" ||
        c == "getplayliststeps" ||
        c == "getmatrices" ||
        c == "getplayingeffects" ||
        c == "getqueuedsteps" ||
        c == "listwebfolders" ||
        c == "getnextscheduledplaylist" ||
        c == "getplaylistschedules" ||
        c == "getplaylistschedule" ||
        c == "getplayingstatus" ||
        c == "getrangesset" ||
        c == "getbuttons" ||
        c == "getcalendar" ||
        c == "getnightplan" ||
        c == "getmatrix") {
        return true;
    }
    return false;
}

PlayList* ScheduleManager::GetPlayList(const std::string& playlist) const {
    for (const auto& it : _playLists) {
        if (wxString(it->GetNameNoTime()).Lower() == wxString(playlist).Lower()) {
            return it;
        }
    }

    return nullptr;
}

bool ScheduleManager::IsQueuedPlaylistRunning() const {
    return GetRunningPlayList() != nullptr && _queuedSongs->GetId() == GetRunningPlayList()->GetId();
}

// localhost/xScheduleCommand?Command=<command>&Parameters=<comma separated parameters>
bool ScheduleManager::Action(const wxString& command, const wxString& parametersIn, const wxString& data, PlayList* selplaylist, PlayListStep* selplayliststep, Schedule* selschedule, size_t& rate, wxString& msg) {
    Diagnostics::Activity activity("running a command", command.ToStdString());
    bool result = true;
    bool scheduleChanged = false;

    Command* cmd = _commandManager.GetCommand(command);

    if (cmd == nullptr) {
        result = false;
        msg = "Unknown command.";
    } else {
        if (!cmd->IsValid(parametersIn, selplaylist, selplayliststep, selschedule, this, msg, IsQueuedPlaylistRunning())) {
            result = false;
        } else {
            if (_mainThread != wxThread::GetCurrentId()) {
                spdlog::debug("Action '{}':'{}' arrived not on main thread ... switching threads.",
                              command.ToStdString(), parametersIn.ToStdString());

                // Because of what this function can do calling it on the main thread is dangerous ... so we need to switch threads
                ActionMessageData* amd = new ActionMessageData(command, parametersIn, data);
                amd->_source = Diagnostics::GetCommandSource();
                wxCommandEvent event(EVT_DOACTION);
                event.SetClientData(amd);
                wxPostEvent(wxGetApp().GetTopWindow(), event);
            } else {
                // the commands with several parameters split them up themselves
                const wxString parameters = cmd->_parms == 1 ? CommandParameters::Single(parametersIn) : parametersIn;
                const std::string source = Diagnostics::GetCommandSource();
                spdlog::info("Command '{}' '{}' from {}.", command.ToStdString(), parameters.ToStdString(), source.empty() ? std::string("xSchedule") : source);
                if (command == "Stop all now") {
                    // we cant stop here as this might be in the middle of playing the playlist
                    wxCommandEvent event(EVT_STOP);
                    event.SetInt(-1);
                    wxPostEvent(wxGetApp().GetTopWindow(), event);
                    scheduleChanged = true;
                } else if (command == "Close xSchedule") {
                    if (xScheduleFrame::IsWindowOpen()) {
                        msg = xScheduleFrame::WindowOpenMessage();
                        result = false;
                    } else {
                        wxCommandEvent event(EVT_QUIT);
                        wxPostEvent(wxGetApp().GetTopWindow(), event);
                    }
                } else if (command == "Stop") {
                    PlayList* p = GetRunningPlayList();
                    if (p != nullptr) {
                        wxCommandEvent event(EVT_STOP);
                        event.SetInt(p->GetId());
                        wxPostEvent(wxGetApp().GetTopWindow(), event);
                    }
                    scheduleChanged = true;
                } else if (command == "Play selected playlist") {
                    if (selplaylist != nullptr) {
                        if (!PlayPlayList(selplaylist, rate)) {
                            result = false;
                            msg = "Unable to start playlist.";
                        }
                    }
                    scheduleChanged = true;
                } else if (command == "Play selected playlist step") {
                    if (selplaylist != nullptr) {
                        if (selplayliststep != nullptr) {
                            std::string step = selplayliststep->GetNameNoTime();
                            if (!PlayPlayList(selplaylist, rate, false, step, true)) {
                                result = false;
                                msg = "Unable to start playlist step.";
                            }
                        }
                    }
                    scheduleChanged = true;
                } else if (command == "Play selected playlist step looped") {
                    if (selplaylist != nullptr) {
                        if (selplayliststep != nullptr) {
                            std::string step = selplayliststep->GetNameNoTime();
                            if (!PlayPlayList(selplaylist, rate, false, step, true)) {
                                result = false;
                                msg = "Unable to start playlist step.";
                            } else if (PlayList* rp = GetRunningPlayList(); rp != nullptr) {
                                rp->SetStepLooping(true);
                                rp->ClearStopAtEndOfCurrentStep();
                            }
                        }
                    }
                    scheduleChanged = true;
                } else if (command == "Adjust frame interval by ms") {
                    if (_overrideMS != 0) {
                        rate = _overrideMS;
                    } else if (GetRunningPlayList() != nullptr) {
                        rate = GetRunningPlayList()->GetFrameMS();
                    } else {
                        rate = 2 * rate;
                    }
                    rate = (size_t)CommandLimits::FrameInterval((long long)rate + wxAtoi(parameters));
                    if (rate == 0) {
                        _overrideMS = 0;
                        if (GetRunningPlayList() != nullptr) {
                            rate = GetRunningPlayList()->GetFrameMS();
                        }
                        spdlog::debug("Frame rate override cleared. Frame rate now {}ms", rate);
                    } else {
                        _overrideMS = rate;
                        spdlog::debug("Frame rate adjusted by {}ms to {}ms", wxAtoi(parameters), rate);
                    }
                } else if (command == "Set frame interval to ms") {
                    rate = (size_t)CommandLimits::FrameInterval(wxAtoi(parameters));
                    if (rate == 0) {
                        _overrideMS = 0;
                        if (GetRunningPlayList() != nullptr) {
                            rate = GetRunningPlayList()->GetFrameMS();
                        }
                        spdlog::debug("Frame rate override cleared. Frame rate now {}ms", rate);
                    } else {
                        _overrideMS = rate;
                        spdlog::debug("Frame rate set to {}ms", rate);
                    }
                } else if (command == "Play selected playlist looped") {
                    if (selplaylist != nullptr) {
                        if (!PlayPlayList(selplaylist, rate, true)) {
                            result = false;
                            msg = "Unable to start playlist.";
                        }
                    }
                    scheduleChanged = true;
                } else if (command == "Play specified playlist") {
                    PlayList* p = GetPlayList(DecodePlayList(parameters));
                    if (p == nullptr || !PlayPlayList(p, rate)) {
                        result = false;
                        msg = "Unable to start playlist.";
                    }
                    scheduleChanged = true;
                } else if (command == "Play specified playlist next") {
                    PlayList* p = GetPlayList(DecodePlayList(parameters));
                    if (p == nullptr || !PlayPlayListNext(p, rate)) {
                        result = false;
                        msg = "Unable to start playlist.";
                    }
                    scheduleChanged = true;
                } else if (command == "Play specified playlist now then resume" || command == "Play specified playlist now then restart interrupted step") {
                    PlayList* p = GetPlayList(DecodePlayList(parameters));
                    if (p == nullptr || !PlayPlayListThenResume(p, rate, command == "Play specified playlist now then restart interrupted step")) {
                        result = false;
                        msg = "Unable to start playlist.";
                    }
                    scheduleChanged = true;
                } else if (command == "Play specified playlist if not running") {
                    PlayList* running = GetRunningPlayList();
                    PlayList* p = GetPlayList(DecodePlayList(parameters));

                    if (p != nullptr) {
                        if (running == nullptr || running->GetId() != p->GetId()) {
                            if (!PlayPlayList(p, rate)) {
                                result = false;
                                msg = "Unable to start playlist.";
                            }
                        } else {
                            result = false;
                            msg = "Playlist not started as it is already running.";
                        }
                    }
                    scheduleChanged = true;
                } else if (command == "Change show folder") {
                    if (xScheduleFrame::IsWindowOpen()) {
                        // what is open there belongs to the show that would be unloaded
                        msg = xScheduleFrame::WindowOpenMessage();
                        result = false;
                    } else if (parameters == "" || wxDir::Exists(parameters)) {
                        wxCommandEvent event(EVT_CHANGESHOWFOLDER);
                        event.SetString(parameters);
                        wxPostEvent(wxGetApp().GetTopWindow(), event);
                    } else {
                        msg = "Change show folder: Folder does not exist '" + parameters + "'";
                        result = false;
                    }
                } else if (command == "Fire plugin event") {
                    wxArrayString ep = wxSplit(parameters, '|');
                    if (ep.size() > 0) {
                        std::string plugin = ep[0];

                        // everything after the plugin is for the plugin, also when it holds a | of its own
                        std::string eps = "";
                        for (size_t i = 1; i < ep.size(); ++i) {
                            eps += (i > 1 ? "|" : "") + ep[i].ToStdString();
                        }

                        PluginManager& plugins = ((xScheduleApp*)wxTheApp)->GetFrame()->GetPluginManager();
                        if (plugin == "*") {
                            result = plugins.FireEvent("Command", eps);
                            if (!result) {
                                msg = "No running plugin used the event";
                            }
                        } else if (const std::string found = plugins.FindPlugin(plugin); found == "") {
                            msg = "Plugin not found";
                            result = false;
                        } else if (!plugins.IsStarted(found)) {
                            msg = "Plugin is not started";
                            result = false;
                        } else if (!plugins.FirePluginEvent(found, "Command", eps)) {
                            msg = "The plugin did not use the event";
                            result = false;
                        }
                    } else {
                        msg = "No plugin specified";
                        result = false;
                    }
                } else if (command == "Start plugin") {
                    auto plugin = ((xScheduleApp*)wxTheApp)->GetFrame()->GetPluginManager().GetPluginFromLabel(parameters);
                    if (plugin == "") {
                        msg = "Plugin not found";
                        result = false;
                    } else {
                        if (!((xScheduleApp*)wxTheApp)->GetFrame()->GetPluginManager().StartPlugin(plugin, _showDir, _scheduleOptions->GetOurURL())) {
                            msg = "Plugin could not be started";
                            result = false;
                        }
                    }
                    ((xScheduleApp*)wxTheApp)->GetFrame()->PluginStateChanged();
                } else if (command == "Stop plugin") {
                    auto plugin = ((xScheduleApp*)wxTheApp)->GetFrame()->GetPluginManager().GetPluginFromLabel(parameters);
                    if (plugin == "") {
                        msg = "Plugin not found";
                        result = false;
                    } else {
                        if (!((xScheduleApp*)wxTheApp)->GetFrame()->GetPluginManager().StopPlugin(plugin)) {
                            msg = "Plugin could not be stopped";
                            result = false;
                        }
                    }
                    ((xScheduleApp*)wxTheApp)->GetFrame()->PluginStateChanged();
                } else if (command == "Send command to plugin") {
                    wxArrayString split = wxSplit(parameters, ',');
                    std::string plugin;
                    std::string command;
                    std::string params;
                    if (split.size() > 0)
                        plugin = split[0];
                    if (split.size() > 1)
                        command = split[1];
                    if (split.size() > 2)
                        params = split[2];

                    if (split.size() < 2) {
                        msg = "Plugin command requires at least the plugin name and a command";
                        result = false;
                    } else {
                        auto p = ((xScheduleApp*)wxTheApp)->GetFrame()->GetPluginManager().GetPluginFromLabel(plugin);
                        if (p == "") {
                            msg = "Plugin not found";
                            result = false;
                        } else {
                            std::string m;
                            ((xScheduleApp*)wxTheApp)->GetFrame()->GetPluginManager().SendCommand(p, command, params, &result, &m);
                            msg = m;
                        }
                    }
                } else if (command == "Set mode") {
                    std::string unknown;
                    if (const auto modes = CommandModes::Parse(parameters.ToStdString(), unknown); modes.has_value()) {
                        SetTestMode(modes->test);
                        SetMode(modes->mode, modes->remote);
                    } else {
                        result = false;
                        msg = "Invalid mode set '" + unknown + "'";
                    }
                } else if (command == "Play specified playlist if nothing running") {
                    PlayList* running = GetRunningPlayList();
                    PlayList* p = GetPlayList(DecodePlayList(parameters));

                    if (p != nullptr) {
                        if (running == nullptr) {
                            if (!PlayPlayList(p, rate)) {
                                result = false;
                                msg = "Unable to start playlist.";
                            }
                        } else {
                            result = false;
                            msg = "Playlist not started as something is already running.";
                        }
                    }
                    scheduleChanged = true;
                } else if (command == "Play specified playlist looped") {
                    PlayList* p = GetPlayList(DecodePlayList(parameters));

                    if (p != nullptr) {
                        if (!PlayPlayList(p, rate, true)) {
                            result = false;
                            msg = "Unable to start playlist.";
                        }
                    }
                    scheduleChanged = true;
                } else if (command == "Stop specified playlist") {
                    PlayList* p = GetPlayList(DecodePlayList(parameters));

                    if (p != nullptr) {
                        wxCommandEvent event(EVT_STOP);
                        event.SetInt(p->GetId());
                        wxPostEvent(wxGetApp().GetTopWindow(), event);
                    }
                    scheduleChanged = true;
                } else if (command == "Stop specified playlist at end of current step") {
                    PlayList* p = GetPlayList(DecodePlayList(parameters));

                    if (p != nullptr) {
                        wxCommandEvent event(EVT_STOP);
                        event.SetInt(p->GetId());
                        event.SetString("end");
                        wxPostEvent(wxGetApp().GetTopWindow(), event);
                    }
                    scheduleChanged = true;
                } else if (command == "Stop playlist at end of current step") {
                    PlayList* p = GetRunningPlayList();

                    if (p != nullptr) {
                        wxCommandEvent event(EVT_STOP);
                        event.SetInt(p->GetId());
                        event.SetString("end");
                        wxPostEvent(wxGetApp().GetTopWindow(), event);
                    }
                    scheduleChanged = true;
                } else if (command == "Stop specified playlist at end of current loop") {
                    PlayList* p = GetPlayList(DecodePlayList(parameters));
                    if (p != nullptr) {
                        // act on the copy that is actually playing (a schedule plays its own copy)
                        p = GetRunningPlayList(p->GetId());
                    }

                    if (p != nullptr) {
                        p->StopAtEndOfThisLoop();
                    }
                    scheduleChanged = true;
                } else if (command == "Jump to play once at end at end of current step and then stop") {
                    PlayList* p = GetRunningPlayList();

                    if (p != nullptr) {
                        p->JumpToEndStepsAtEndOfCurrentStep();
                    }
                    scheduleChanged = true;
                } else if (command == "Stop playlist at end of current loop") {
                    PlayList* p = GetRunningPlayList();

                    if (p != nullptr) {
                        p->StopAtEndOfThisLoop();
                    }
                    scheduleChanged = true;
                } else if (command == "Pause") {
                    result = ToggleCurrentPlayListPause(msg);
                    scheduleChanged = true;
                } else if (command == "Next step in current playlist") {
                    PlayList* p = GetRunningPlayList();

                    if (p != nullptr) {
                        if (_queuedSongs != nullptr && p->GetId() == _queuedSongs->GetId()) {
                            _queuedSongs->Stop(true); // the next song is loaded and starts below
                            if (!_queuedSongs->GetSteps().empty()) {
                                PlayListStep* skipped = _queuedSongs->GetSteps().front();
                                _queuedSongs->RemoveStep(skipped);
                                delete skipped;
                            }
                            _queuedSongs->Start();
                            if (_playNext.has_value() && _queuedSongs->IsRunning()) {
                                // Start() forgets the pause a waiting "play next" asked for, and the skipped song was
                                // what it waited for: pause the queue now so it plays, then carry on with the queue
                                _queuedSongs->SetRestartStepOnResume(true);
                                _queuedSongs->Suspend(true);
                            }
                        } else {
                            p->JumpToNextStep();
                            rate = 25; // always start fast
                        }
                    }
                    scheduleChanged = true;
                } else if (command == "Add n Seconds To Current Step Position") {
                    PlayList* p = GetRunningPlayList();
                    int seconds = wxAtoi(parameters);

                    if (p != nullptr) {
                        PlayListStep* pls = p->GetRunningStep();
                        if (pls != nullptr) {
                            pls->Advance(seconds);
                        } else {
                            result = false;
                            msg = "Current playlist has no running step.";
                        }
                    } else {
                        result = false;
                        msg = "No playlist playing.";
                    }
                } else if (command == "Restart step in current playlist") {
                    PlayList* p = GetRunningPlayList();

                    if (p != nullptr) {
                        p->RestartCurrentStep();
                    }
                    scheduleChanged = true;
                } else if (command == "Prior step in current playlist") {
                    PlayList* p = GetRunningPlayList();

                    if (p != nullptr) {
                        p->JumpToPriorStep();
                        rate = 25; // always start fast                        }
                    }
                    scheduleChanged = true;
                } else if (command == "Toggle loop current step") {
                    result = ToggleCurrentPlayListStepLoop(msg);
                    scheduleChanged = true;
                } else if (command == "Play specified step in specified playlist looped") {
                    wxString parameter = parameters;
                    wxArrayString split = wxSplit(parameter, ',');

                    std::string pl = DecodePlayList(split[0].ToStdString());
                    std::string step = DecodeStep(split[1].ToStdString());

                    PlayList* p = GetPlayList(pl);

                    if (p != nullptr) {
                        if (!PlayPlayList(p, rate, false, step)) {
                            result = false;
                            msg = "Unable to start playlist.";
                        } else if (PlayList* rp = GetRunningPlayList(); rp != nullptr) {
                            rp->SetStepLooping(true);
                        }
                    }
                    scheduleChanged = true;
                } else if (command == "Run process") {
                    bool run = false;
                    wxString parameter = parameters;
                    wxArrayString split = wxSplit(parameter, ',');

                    std::string pl = DecodePlayList(split[0].ToStdString());
                    std::string step = DecodeStep(split[1].ToStdString());
                    std::string item = DecodeItem(split[2].ToStdString());

                    if (pl == "" && step == "") {
                        PlayListItem* pli = FindRunProcessNamed(item);
                        if (pli != nullptr) {
                            if (pli->GetTitle() == "Run Process") {
                                pli->Start(pli->GetDurationMS());
                                pli->Frame(nullptr, 0, 50, 50, true);
                                pli->Stop();
                                run = true;
                            }
                        }
                    } else {
                        PlayList* p = GetPlayList(pl);
                        if (p != nullptr) {
                            PlayListStep* pls = p->GetStep(step);

                            if (pls != nullptr) {
                                PlayListItem* pli = pls->GetItem(item);

                                if (pli != nullptr) {
                                    if (pli->GetTitle() == "Run Process") {
                                        pli->Start(pli->GetDurationMS());
                                        pli->Frame(nullptr, 0, 50, 50, true);
                                        pli->Stop();
                                        run = true;
                                    }
                                }
                            }
                        }
                    }
                    if (!run) {
                        result = false;
                        msg = "Unable to find run process.";
                    }
                } else if (command == "Run event playlist step") {
                    wxString parameter = parameters;
                    wxArrayString split = wxSplit(parameter, ',');

                    std::string pl = DecodePlayList(split[0].ToStdString());
                    std::string step = DecodeStep(split[1].ToStdString());

                    PlayList* p = GetPlayList(pl);
                    if (p != nullptr) {
                        PlayListStep* pls = p->GetStep(step);

                        if (pls != nullptr) {
                            spdlog::info("Playing event playlist {} step {}.", p->GetNameNoTime(), pls->GetNameNoTime());

                            _eventPlayLists.push_back(PlayList::CopyWithOnlyStep(*p, step));
                            _eventPlayLists.back()->Start(false, false, 0, step);
                            _eventPlayLists.back()->StopAtEndOfCurrentStep();
                        }
                    }
                } else if (command == "Run event playlist step looped") {
                    wxString parameter = parameters;
                    wxArrayString split = wxSplit(parameter, ',');

                    std::string pl = DecodePlayList(split[0].ToStdString());
                    std::string step = DecodeStep(split[1].ToStdString());

                    PlayList* p = GetPlayList(pl);
                    if (p != nullptr) {
                        PlayListStep* pls = p->GetStep(step);

                        if (pls != nullptr) {
                            // a loop of this step already running is replaced; another copy would only play on top of it
                            for (auto it2 = _eventPlayLists.begin(); it2 != _eventPlayLists.end();) {
                                if ((*it2)->GetId() == p->GetId() && (*it2)->IsStepLooping() &&
                                    (*it2)->GetRunningStep() != nullptr && (*it2)->GetRunningStep()->GetId() == pls->GetId()) {
                                    (*it2)->Stop();
                                    delete *it2;
                                    it2 = _eventPlayLists.erase(it2);
                                } else {
                                    ++it2;
                                }
                            }

                            spdlog::info("Playing event playlist {} step {}.", p->GetNameNoTime(), pls->GetNameNoTime());

                            _eventPlayLists.push_back(PlayList::CopyWithOnlyStep(*p, step));
                            _eventPlayLists.back()->Start(false, false, 0, step);
                            _eventPlayLists.back()->LoopStep(step);
                        }
                    }
                } else if (command == "Run event playlist step unique") {
                    wxString parameter = parameters;
                    wxArrayString split = wxSplit(parameter, ',');

                    std::string pl = DecodePlayList(split[0].ToStdString());
                    std::string step = DecodeStep(split[1].ToStdString());

                    PlayList* p = GetPlayList(pl);
                    if (p != nullptr) {
                        PlayListStep* pls = p->GetStep(step);

                        if (pls != nullptr) {
                            // stop and remove any existing items from the specified playlist
                            auto it2 = _eventPlayLists.begin();
                            while (it2 != _eventPlayLists.end()) {
                                if ((*it2)->GetId() == p->GetId()) {
                                    auto temp = it2;
                                    ++it2;
                                    (*temp)->Stop();
                                    delete *temp;
                                    _eventPlayLists.remove(*temp);
                                } else {
                                    ++it2;
                                }
                            }

                            spdlog::info("Playing event playlist {} step {}.", p->GetNameNoTime(), pls->GetNameNoTime());

                            _eventPlayLists.push_back(PlayList::CopyWithOnlyStep(*p, step));
                            _eventPlayLists.back()->Start(false, false, 0, step);
                            _eventPlayLists.back()->StopAtEndOfCurrentStep();
                        }
                    }
                } else if (command == "Stop event playlist if playing step") {
                    wxString parameter = parameters;
                    wxArrayString split = wxSplit(parameter, ',');

                    std::string pl = DecodePlayList(split[0].ToStdString());
                    std::string step = DecodeStep(split[1].ToStdString());

                    PlayList* p = GetPlayList(pl);
                    if (p != nullptr) {
                        PlayListStep* pls = p->GetStep(step);

                        if (pls != nullptr) {
                            // stop and remove any existing items from the specified playlist
                            auto it2 = _eventPlayLists.begin();
                            while (it2 != _eventPlayLists.end()) {
                                if ((*it2)->GetId() == p->GetId() && (*it2)->GetRunningStep() != nullptr &&
                                    ((*it2)->GetRunningStep()->GetId() == pls->GetId())) {
                                    auto temp = it2;
                                    ++it2;
                                    (*temp)->Stop();
                                    delete *temp;
                                    _eventPlayLists.remove(*temp);
                                    spdlog::info("Stopped event playlist {} step {}.", p->GetNameNoTime(), pls->GetNameNoTime());
                                } else {
                                    ++it2;
                                }
                            }
                        }
                    }
                } else if (command == "Set playlist as background") {
                    std::string pl = DecodePlayList(parameters);

                    PlayList* p = GetPlayList(pl);
                    if (p != nullptr) {
                        SetBackgroundPlayList(p);
                        spdlog::info("Set playlist as background {}.", p->GetNameNoTime());
                    }
                } else if (command == "Clear background playlist") {
                    SetBackgroundPlayList(nullptr);
                    spdlog::info("Clear background playlist.");
                } else if (command == "Stop all event playlists") {
                    StopEventPlayLists();
                } else if (command == "Stop event playlist") {
                    std::string pl = DecodePlayList(parameters);

                    PlayList* p = GetPlayList(pl);
                    if (p != nullptr) {
                        StopEventPlayLists(p->GetId());
                    }
                } else if (command == "Run event playlist step unique looped") {
                    wxString parameter = parameters;
                    wxArrayString split = wxSplit(parameter, ',');

                    std::string pl = DecodePlayList(split[0].ToStdString());
                    std::string step = DecodeStep(split[1].ToStdString());

                    PlayList* p = GetPlayList(pl);
                    if (p != nullptr) {
                        PlayListStep* pls = p->GetStep(step);

                        if (pls != nullptr) {
                            // stop and remove any existing items from the specified playlist
                            auto it2 = _eventPlayLists.begin();
                            while (it2 != _eventPlayLists.end()) {
                                if ((*it2)->GetId() == p->GetId()) {
                                    auto temp = it2;
                                    ++it2;
                                    (*temp)->Stop();
                                    delete *temp;
                                    _eventPlayLists.remove(*temp);
                                } else {
                                    ++it2;
                                }
                            }

                            spdlog::info("Playing event playlist {} step {}.", p->GetNameNoTime(), pls->GetNameNoTime());

                            _eventPlayLists.push_back(PlayList::CopyWithOnlyStep(*p, step));
                            _eventPlayLists.back()->Start(false, false, 0, step);
                            _eventPlayLists.back()->LoopStep(step);
                        }
                    }
                } else if (command == "Run event playlist step if idle") {
                    wxString parameter = parameters;
                    wxArrayString split = wxSplit(parameter, ',');

                    std::string pl = DecodePlayList(split[0].ToStdString());
                    std::string step = DecodeStep(split[1].ToStdString());

                    PlayList* p = GetPlayList(pl);
                    if (p != nullptr) {
                        bool running = false;
                        // stop and remove any existing items from the specified playlist
                        auto it2 = _eventPlayLists.begin();
                        while (it2 != _eventPlayLists.end()) {
                            if ((*it2)->GetId() == p->GetId()) {
                                running = true;
                                break;
                            } else {
                                ++it2;
                            }
                        }

                        if (!running) {
                            PlayListStep* pls = p->GetStep(step);

                            if (pls != nullptr) {
                                spdlog::info("Playing event playlist {} step {}.", p->GetNameNoTime(), pls->GetNameNoTime());

                                _eventPlayLists.push_back(PlayList::CopyWithOnlyStep(*p, step));
                                _eventPlayLists.back()->Start(false, false, 0, step);
                                _eventPlayLists.back()->StopAtEndOfCurrentStep();
                            }
                        } else {
                            spdlog::info("Event playlist {} step {} not started because playlist is already playing.", p->GetNameNoTime(), step);
                        }
                    }
                } else if (command == "Run event playlist step if idle looped") {
                    wxString parameter = parameters;
                    wxArrayString split = wxSplit(parameter, ',');

                    std::string pl = DecodePlayList(split[0].ToStdString());
                    std::string step = DecodeStep(split[1].ToStdString());

                    PlayList* p = GetPlayList(pl);
                    if (p != nullptr) {
                        bool running = false;
                        // stop and remove any existing items from the specified playlist
                        auto it2 = _eventPlayLists.begin();
                        while (it2 != _eventPlayLists.end()) {
                            if ((*it2)->GetId() == p->GetId()) {
                                running = true;
                                break;
                            } else {
                                ++it2;
                            }
                        }

                        if (!running) {
                            PlayListStep* pls = p->GetStep(step);

                            if (pls != nullptr) {
                                spdlog::info("Playing event playlist {} step {}.", p->GetNameNoTime(), pls->GetNameNoTime());

                                _eventPlayLists.push_back(PlayList::CopyWithOnlyStep(*p, step));
                                _eventPlayLists.back()->Start(false, false, 0, step);
                                _eventPlayLists.back()->LoopStep(step);
                            }
                        } else {
                            spdlog::info("Event playlist {} step {} not started because playlist is already playing.", p->GetNameNoTime(), step);
                        }
                    }
                } else if (command == "Play specified playlist step once only") {
                    wxString parameter = parameters;
                    wxArrayString split = wxSplit(parameter, ',');

                    std::string pl = DecodePlayList(split[0].ToStdString());
                    std::string step = DecodeStep(split[1].ToStdString());

                    PlayList* p = GetPlayList(pl);

                    if (p != nullptr) {
                        if (!PlayPlayList(p, rate, false, step, true)) {
                            result = false;
                            msg = "Unable to start playlist.";
                        }
                    }
                    scheduleChanged = true;
                } else if (command == "Enqueue playlist step") {
                    wxString parameter = parameters;
                    wxArrayString split = wxSplit(parameter, ',');

                    std::string pl = DecodePlayList(split[0].ToStdString());
                    std::string step = DecodeStep(split[1].ToStdString());

                    PlayList* p = GetPlayList(pl);

                    if (p != nullptr) {
                        PlayListStep* pls = p->GetStep(step);

                        if (pls != nullptr) {
                            if (_queuedSongs->GetSteps().size() == 0 || (_queuedSongs->GetSteps().size() > 0 && _queuedSongs->GetSteps().back()->GetId() != pls->GetId())) {
                                _queuedSongs->AddStep(new PlayListStep(*pls), -1);
                                if (!_queuedSongs->IsRunning()) {
                                    _queuedSongs->StartSuspended();
                                }
                                wxCommandEvent event(EVT_DOCHECKSCHEDULE);
                                wxPostEvent(wxGetApp().GetTopWindow(), event);
                                wxCommandEvent event2(EVT_SCHEDULECHANGED);
                                wxPostEvent(wxGetApp().GetTopWindow(), event2);
                            } else {
                                result = false;
                                msg = "step is already at the end of the list ... I wont add a duplicate.";
                            }
                        } else {
                            result = false;
                            msg = "Unknown step.";
                        }
                    }
                    scheduleChanged = true;
                } else if (command == "Clear playlist queue") {
                    // the remotes only stop if the queue was what they were following, not another playlist
                    const bool queuePlaying = IsQueuedPlaylistRunning();
                    if (_queuedSongs->IsRunning()) {
                        _queuedSongs->Stop();
                    }

                    _queuedSongs->RemoveAllSteps();
                    if (queuePlaying) {
                        _syncManager->SendStop();
                    }

                    wxCommandEvent event(EVT_DOCHECKSCHEDULE);
                    wxPostEvent(wxGetApp().GetTopWindow(), event);
                    scheduleChanged = true;
                } else if (command == "Play playlist starting at step") {
                    wxString parameter = parameters;
                    wxArrayString split = wxSplit(parameter, ',');

                    std::string pl = DecodePlayList(split[0].ToStdString());
                    std::string step = DecodeStep(split[1].ToStdString());

                    PlayList* p = GetPlayList(pl);

                    if (p != nullptr) {
                        if (!PlayPlayList(p, rate, false, step)) {
                            result = false;
                            msg = "Unable to start playlist.";
                        }
                    }
                    scheduleChanged = true;
                } else if (command == "Play playlist starting at step looped") {
                    wxString parameter = parameters;
                    wxArrayString split = wxSplit(parameter, ',');

                    std::string pl = DecodePlayList(split[0].ToStdString());
                    std::string step = DecodeStep(split[1].ToStdString());

                    PlayList* p = GetPlayList(pl);

                    if (p != nullptr) {
                        if (!PlayPlayList(p, rate, true, step)) {
                            result = false;
                            msg = "Unable to start playlist.";
                        }
                    }
                    scheduleChanged = true;
                } else if (command == "Play playlist step") {
                    wxString parameter = parameters;
                    wxArrayString split = wxSplit(parameter, ',');

                    std::string pl = DecodePlayList(split[0].ToStdString());
                    std::string step = DecodeStep(split[1].ToStdString());

                    PlayList* p = GetPlayList(pl);

                    if (p != nullptr) {
                        if (!PlayPlayList(p, rate, false, step, true)) {
                            result = false;
                            msg = "Unable to start playlist.";
                        }
                    }
                    scheduleChanged = true;
                } else if (command == "Set step position") {
                    PlayList* p = GetRunningPlayList();

                    if (p != nullptr) {
                        PlayListStep* s = p->GetRunningStep();
                        if (s != nullptr) {
                            const long long lastFrame = (long long)PlayListStep::LastFrameMS(s->GetLengthMS(), s->GetFrameMS());
                            long long ms = std::min(CommandLimits::StepPositionMS(wxAtoi(parameters), (long long)s->GetLengthMS()), lastFrame);
                            s->SetSyncPosition((size_t)ms, 0, true); // exactly there: the jitter is for following a master
                        } else {
                            result = false;
                            msg = "No step running.";
                        }
                    } else {
                        result = false;
                        msg = "No playlist running.";
                    }
                } else if (command == "Set step position ms") {
                    PlayList* p = GetRunningPlayList();

                    if (p != nullptr) {
                        PlayListStep* s = p->GetRunningStep();
                        if (s != nullptr) {
                            long ms = wxAtoi(parameters);
                            if (ms < 0)
                                ms = 0;
                            const size_t lastFrame = PlayListStep::LastFrameMS(s->GetLengthMS(), s->GetFrameMS());
                            if ((size_t)ms > lastFrame)
                                ms = (long)lastFrame;
                            s->SetSyncPosition((size_t)ms, 0, true); // exactly there: the jitter is for following a master
                        } else {
                            result = false;
                            msg = "No step running.";
                        }
                    } else {
                        result = false;
                        msg = "No playlist running.";
                    }
                } else if (command == "Jump to specified step in current playlist") {
                    PlayList* p = GetRunningPlayList();

                    // the step may be given as id:<id>. An unknown step would stop the playlist.
                    const std::string step = DecodeStep(parameters.ToStdString());
                    if (p != nullptr && p->GetStep(step) != nullptr) {
                        p->JumpToStep(step);
                        rate = 25; // always start fast
                    } else if (p != nullptr) {
                        result = false;
                        msg = "Unknown step.";
                    }
                    scheduleChanged = true;
                } else if (command == "Jump to specified step in current playlist at the end of current step") {
                    PlayList* p = GetRunningPlayList();

                    const std::string step = DecodeStep(parameters.ToStdString());
                    if (p != nullptr && p->GetStep(step) != nullptr) {
                        p->JumpToStepAtEndOfCurrentStep(step);
                    } else if (p != nullptr) {
                        result = false;
                        msg = "Unknown step.";
                    }
                    scheduleChanged = true;
                } else if (command == "Jump to random step in current playlist") {
                    PlayList* p = GetRunningPlayList();

                    if (p != nullptr) {
                        auto r = p->GetRandomStepForCommand();
                        if (r != nullptr) {
                            p->JumpToStep(PlayListStep::GetStepNameWithId(r->GetId()));
                            rate = 25; // always start fast
                            scheduleChanged = true;
                        } else {
                            result = false;
                            msg = "The playlist has no steps to play.";
                        }
                    }
                } else if (command == "Jump to random step in specified playlist" || command == "Play one random step in specified playlist") {
                    PlayList* p = GetPlayList(DecodePlayList(parameters));

                    if (p != nullptr) {
                        auto r = p->GetRandomStepForCommand();
                        if (r != nullptr) {
                            PlayPlayList(p, rate, false, PlayListStep::GetStepNameWithId(r->GetId()), command == "Play one random step in specified playlist");
                            scheduleChanged = true;
                        } else {
                            result = false;
                            msg = "The playlist has no steps to play.";
                        }
                    }
                } else if (command == "Start test mode") {
                    wxArrayString pp = wxSplit(parameters, '|');
                    // nothing is changed when the mode or the model isn't known
                    std::string testMode;
                    if (pp.size() > 0 && pp[0] != "") {
                        testMode = TestOptions::FindMode(pp[0].ToStdString());
                        if (testMode == "") {
                            result = false;
                            msg = "Unknown test mode '" + pp[0] + "'.";
                        }
                    }
                    long start = -1;
                    long end = -1;
                    if (result && pp.size() > 1 && pp[1] != "") {
                        wxString data1;
                        wxString msg1;
                        RetrieveData("GetModels", data1, msg1);
                        try {
                            nlohmann::json root = nlohmann::json::parse(data1.ToStdString());

                            if (root.contains("models") && root["models"].is_array()) {
                                auto models = root["models"];
                                for (const auto& m : models) {
                                    if (m.contains("name") && m["name"].get<std::string>() == pp[1]) {
                                        start = wxAtoi(m["startchannel"].get<std::string>()) - 1;
                                        end = start + wxAtoi(m["channels"].get<std::string>()) - 1;
                                        break;
                                    }
                                }
                            }
                            if (start == -1) {
                                spdlog::error("Unable to find model '{}' in models JSON", pp[1].ToStdString());
                            }
                        } catch (const std::exception& ex) {
                            spdlog::error("Unable to load models JSON: {}", ex.what());
                        }
                        if (start == -1) {
                            result = false;
                            msg = "Unknown model '" + pp[1] + "'.";
                        }
                    }
                    if (!result) {
                        pp.clear();
                    }
                    if (pp.size() > 0) {
                        GetOptions()->GetTestOptions()->SetMode(testMode == "" ? "Alternate" : testMode);
                    }
                    if (pp.size() > 1) {
                        GetOptions()->GetTestOptions()->SetBounds(start, end);
                    }
                    if (pp.size() > 2) {
                        int interval = wxAtoi(pp[2]);
                        if (interval > 0) {
                            GetOptions()->GetTestOptions()->SetInterval(interval);
                        }
                    }
                    if (pp.size() > 3) {
                        GetOptions()->GetTestOptions()->SetLevel1(wxAtoi(pp[3]));
                    }
                    if (pp.size() > 4) {
                        GetOptions()->GetTestOptions()->SetLevel2(wxAtoi(pp[4]));
                    }
                    if (result) {
                        SetTestMode(true);
                    }
                } else if (command == "Stop test mode") {
                    GetOptions()->GetTestOptions()->ClearBounds();
                    SetTestMode(false);
                } else if (command == "Add to the current schedule n minutes") {
                    RunningSchedule* rs = GetRunningSchedule();
                    if (rs != nullptr && rs->GetSchedule() != nullptr) {
                        // Past the off time the playlist was told to end, so that is taken back, with a stop that the user
                        // asked for earlier: the later wish wins. Before the off time only the user can have told it to.
                        if (rs->GetSchedule()->AddMinsToRunning(wxAtoi(parameters))) {
                            rs->GetPlayList()->TakeBackEnding();
                        }
                        wxCommandEvent event(EVT_DOCHECKSCHEDULE);
                        wxPostEvent(wxGetApp().GetTopWindow(), event);
                    }
                } else if (command == "Set volume to") {
                    int volume = wxAtoi(parameters);
                    SetVolume(volume);
                } else if (command == "Adjust volume by") {
                    int volume = wxAtoi(parameters);
                    AdjustVolumeBy(volume);
                } else if (command == "Toggle output to lights") {
                    result = ToggleOutputToLights(nullptr, msg, false);
                } else if (command == "Toggle mute") {
                    ToggleMute();
                } else if (command == "Increase brightness by n%") {
                    int by = wxAtoi(parameters);
                    AdjustBrightness(by);
                } else if (command == "Set brightness to n%") {
                    int b = wxAtoi(parameters);
                    SetBrightness(b);
                } else if (command == "Toggle current playlist random") {
                    result = ToggleCurrentPlayListRandom(msg);
                    scheduleChanged = true;
                } else if (command == "Toggle current playlist loop") {
                    result = ToggleCurrentPlayListLoop(msg);
                    scheduleChanged = true;
                } else if (command == "Save schedule") {
                    if (!Save()) {
                        result = false;
                        msg = "Unable to save the schedule.";
                    }
                    scheduleChanged = true;
                } else if (command == "Run command at end of current step") {
                    const auto [stepCommand, stepParameters] = CommandParameters::SplitCommand(parameters);

                    // a mistake in it is told now, not when it runs
                    if (const Command* check = _commandManager.GetCommand(stepCommand.ToStdString()); check == nullptr) {
                        result = false;
                        msg = "Unknown command '" + stepCommand + "'.";
                    } else {
                        result = check->AreParametersValid(stepParameters, this, msg);
                    }

                    PlayList* p = result ? GetRunningPlayList() : nullptr;

                    if (p != nullptr) {
                        p->AddCommandAtEndOfCurrentStep(stepCommand.ToStdString(), stepParameters.ToStdString());

                        // A song queued at the end of a scheduled playlist's step (Remote Falcon's graceful
                        // interrupt) plays straight after that step: the command only runs once the playlist
                        // has moved on, so pause there, as "play next" does, rather than let the next step
                        // start and then be cut off. That step restarts from its beginning after the queue.
                        if (stepCommand == "Enqueue playlist step" && p != _immediatePlay && p != _queuedSongs) {
                            p->SetSuspendAtEndOfCurrentStep();
                        }
                    }
                } else if (command == "Restart selected schedule") {
                    if (selschedule != nullptr) {
                        for (auto it = _activeSchedules.begin(); it != _activeSchedules.end(); ++it) {
                            if ((*it)->GetSchedule()->GetId() == selschedule->GetId()) {
                                auto todelete = *it;
                                _activeSchedules.erase(it);
                                todelete->GetPlayList()->Stop();
                                delete todelete;
                                wxCommandEvent event(EVT_DOCHECKSCHEDULE);
                                wxPostEvent(wxGetApp().GetTopWindow(), event);
                                wxCommandEvent event2(EVT_SCHEDULECHANGED);
                                wxPostEvent(wxGetApp().GetTopWindow(), event2);
                                break;
                            }
                        }
                    }
                    scheduleChanged = true;
                } else if (command == "Restart all schedules") {
                    for (auto it : _activeSchedules) {
                        delete it;
                    }
                    _activeSchedules.clear();
                    wxCommandEvent event(EVT_DOCHECKSCHEDULE);
                    wxPostEvent(wxGetApp().GetTopWindow(), event);
                    scheduleChanged = true;
                } else if (command == "Restart named schedule") {
                    auto rs = GetRunningSchedule(DecodeSchedule(parameters));
                    if (rs != nullptr) {
                        rs->Reset();
                        wxCommandEvent event(EVT_DOCHECKSCHEDULE);
                        wxPostEvent(wxGetApp().GetTopWindow(), event);
                        wxCommandEvent event2(EVT_SCHEDULECHANGED);
                        wxPostEvent(wxGetApp().GetTopWindow(), event2);
                    }
                    scheduleChanged = true;
                } else if (command == "Deactivate all schedules") {
                    for (const auto& it : _playLists) {
                        auto schedules = it->GetSchedules();
                        for (const auto& it2 : schedules) {
                            SetScheduleEnabled(it2, false);
                        }
                    }
                    wxCommandEvent event(EVT_DOCHECKSCHEDULE);
                    wxPostEvent(wxGetApp().GetTopWindow(), event);
                    scheduleChanged = true;
                } else if (command == "Activate all schedules") {
                    for (const auto& it : _playLists) {
                        auto schedules = it->GetSchedules();
                        for (const auto& it2 : schedules) {
                            SetScheduleEnabled(it2, true);
                        }
                    }
                    wxCommandEvent event(EVT_DOCHECKSCHEDULE);
                    wxPostEvent(wxGetApp().GetTopWindow(), event);
                    scheduleChanged = true;
                } else if (command == "Activate specified schedule") {
                    // by name (any case) or id:<id>, as "Restart named schedule"
                    const std::string name = DecodeSchedule(parameters.ToStdString());
                    bool found = false;
                    for (const auto& it : _playLists) {
                        auto schedules = it->GetSchedules();
                        for (const auto& it2 : schedules) {
                            if (it2->IsNamed(name)) {
                                SetScheduleEnabled(it2, true);
                                found = true;
                            }
                        }
                    }
                    if (!found) {
                        result = false;
                        msg = "Unknown schedule.";
                    }
                    wxCommandEvent event(EVT_DOCHECKSCHEDULE);
                    wxPostEvent(wxGetApp().GetTopWindow(), event);
                    scheduleChanged = true;
                } else if (command == "Deactivate specified schedule") {
                    // by name (any case) or id:<id>, as "Restart named schedule"
                    const std::string name = DecodeSchedule(parameters.ToStdString());
                    bool found = false;
                    for (const auto& it : _playLists) {
                        auto schedules = it->GetSchedules();
                        for (const auto& it2 : schedules) {
                            if (it2->IsNamed(name)) {
                                SetScheduleEnabled(it2, false);
                                found = true;
                            }
                        }
                    }
                    if (!found) {
                        result = false;
                        msg = "Unknown schedule.";
                    }
                    wxCommandEvent event(EVT_DOCHECKSCHEDULE);
                    wxPostEvent(wxGetApp().GetTopWindow(), event);
                    scheduleChanged = true;
                } else if (command == "Restart playlist schedules") {
                    auto plname = DecodePlayList(parameters);
                    auto pl = GetPlayList(plname);
                    if (pl != nullptr) {
                        for (const auto& it : _activeSchedules) {
                            if (it->GetPlayList()->GetId() == pl->GetId()) {
                                if (!it->GetPlayList()->IsRunning()) {
                                    // need to restart this one
                                    it->Reset();
                                }
                            }
                        }
                    }
                    wxCommandEvent event(EVT_DOCHECKSCHEDULE);
                    wxPostEvent(wxGetApp().GetTopWindow(), event);
                    scheduleChanged = true;
                } else if (command == "PressButton") {
                    UserButton* b = _scheduleOptions->GetButton(DecodeButton(parameters));

                    if (b != nullptr) {
                        std::string c = b->GetCommand();
                        std::string p = _commandManager.JoinParameters(c, b->GetParameters(), "", "");

                        // a button can press another, but buttons that end up pressing themselves would never finish
                        static constexpr int MAX_BUTTON_PRESSES = 10;
                        if (_buttonPresses >= MAX_BUTTON_PRESSES) {
                            spdlog::warn("Button {} not pressed: the buttons press each other in a loop.", b->GetLabel());
                            result = false;
                            msg = "Buttons press each other in a loop.";
                        } else if (c != "") {
                            ++_buttonPresses;
                            result = Action(c, p, "", selplaylist, selplayliststep, selschedule, rate, msg);
                            --_buttonPresses;
                        }
                    } else {
                        result = false;
                        msg = "Unknown button.";
                    }
                } else if (command == "Play specified playlist n times") {
                    wxString parameter = parameters;
                    wxArrayString split = wxSplit(parameter, ',');

                    std::string pl = DecodePlayList(split[0].ToStdString());
                    int loops = wxAtoi(split[1]);
                    PlayList* p = GetPlayList(pl);

                    if (p != nullptr) {
                        if (!PlayPlayList(p, rate, loops > 1, "", false, loops)) {
                            result = false;
                            msg = "Unable to start playlist.";
                        }
                    }
                    scheduleChanged = true;
                } else if (command == "Refresh current playlist") {
                    if (IsCurrentPlayListScheduled()) {
                        auto rs = GetRunningSchedule();
                        auto plid = rs->GetPlayList()->GetId();
                        auto sid = rs->GetSchedule()->GetId();
                        Schedule schedule(*rs->GetSchedule()); // knows the minutes added to the running show

                        bool loop = rs->GetPlayList()->IsLooping();
                        std::string step = "";
                        if (rs->GetPlayList()->GetRunningStep() != nullptr) {
                            // by id, as it may have a new name
                            step = PlayListStep::GetStepNameWithId(rs->GetPlayList()->GetRunningStep()->GetId());
                        }
                        const PlayListRequests requests = PlayListRequests::Of(*rs->GetPlayList());
                        int loopsLeft = rs->GetPlayList()->GetLoopsLeft();
                        bool random = rs->GetPlayList()->IsRandom();

                        rs->GetPlayList()->Stop();
                        _syncManager->SendStop();
                        _activeSchedules.remove(rs);
                        delete rs;

                        PlayList* pl = nullptr;
                        Schedule* sc = nullptr;

                        for (const auto& it : _playLists) {
                            if (it->GetId() == plid) {
                                pl = it;
                                break;
                            }
                        }

                        if (pl != nullptr) {
                            auto schs = pl->GetSchedules();
                            for (const auto& it : schs) {
                                if (it->GetId() == sid) {
                                    sc = it;
                                    break;
                                }
                            }

                            if (sc != nullptr) {
                                schedule.UpdateFrom(*sc);
                                rs = new RunningSchedule(pl, &schedule); // plays its own copies
                                _activeSchedules.push_back(rs);
                                rs->GetPlayList()->StartSuspended(loop, random, loopsLeft, step);
                                requests.ApplyTo(*rs->GetPlayList(), rs->GetPlayList()->GetStep(step) != nullptr);
                                if (requests.suspendAtEndOfStep) {
                                    // what waits for the end of its step would start now if nothing seemed to play
                                    rs->GetPlayList()->Suspend(false);
                                }

                                _activeSchedules.sort(compare_runningschedules);
                            }
                        }

                        CheckSchedule();
                    } else if (_immediatePlay != nullptr) {
                        PlayList* p = GetRunningPlayList();
                        if (p != nullptr) {
                            bool loop = p->IsLooping();
                            const PlayListRequests requests = PlayListRequests::Of(*p);
                            int loopsLeft = p->GetLoopsLeft();
                            bool random = p->IsRandom();

                            // by id, as it may have a new name
                            const std::string step = PlayListStep::GetStepNameWithId(p->GetRunningStep()->GetId());
                            int steploopsleft = p->GetRunningStep()->GetLoopsLeft();

                            p->Stop();
                            _syncManager->SendStop();

                            auto plid = p->GetId();

                            for (const auto& it : _playLists) {
                                if (it->GetId() == plid) {
                                    // not PlayPlayList: what waits for this playlist to end keeps waiting
                                    StartManualPlayList(it, rate, loop, step, false, loopsLeft, random, steploopsleft, &requests);
                                    break;
                                }
                            }
                        }
                    } else {
                        result = false;
                        msg = GetRunningPlayList() == nullptr ? "No playlist is playing." : "Only scheduled and immediately played playlists can be restarted.";
                    }
                    scheduleChanged = true;
                } else if (command == "Bring to foreground") {
                    ((wxFrame*)wxGetApp().GetTopWindow())->Iconize(false);
                    wxGetApp().GetTopWindow()->Raise();
                } else if (command == "Set current text") {
                    wxString parameter = parameters;
                    wxArrayString split = wxSplit(parameter, ',');

                    std::string textname = DecodeItem(split[0].ToStdString());
                    PlayListItemText* pliText = nullptr;
                    PlayList* p = GetRunningPlayList();
                    if (p != nullptr) {
                        pliText = p->GetRunningText(textname);
                    }
                    if (pliText == nullptr && _backgroundPlayList != nullptr) {
                        pliText = _backgroundPlayList->GetRunningText(textname);
                    }

                    if (pliText != nullptr) {
                        wxString text = "";
                        if (split.size() > 1) {
                            text = split[1];
                        }

                        wxString properties = "";
                        if (split.size() > 2) {
                            properties = split[2];
                        }

                        DoText(pliText, text, properties);
                    } else {
                        result = false;
                        msg = "Text not found to set ... it may not be running.";
                    }
                } else if (command == "Set pixels") {
                    wxString parameter = parameters;
                    wxArrayString split = wxSplit(parameter, ',');

                    long scl = split.empty() ? 0 : std::strtol(split[0].ToStdString().c_str(), nullptr, 10);
                    size_t sc = scl > 0 ? (size_t)scl : 0;

                    APPLYMETHOD blendMode = APPLYMETHOD::METHOD_OVERWRITE;
                    if (split.size() > 1) {
                        blendMode = EncodeBlendMode(split[1].ToStdString());
                    }

                    PixelData* p = nullptr;
                    if (sc == 0) {
                        result = false;
                        msg = "Set pixels needs a start channel of 1 or more.";
                    } else {
                        for (const auto& it : _overlayData) {
                            if (it->GetStartChannel() == sc) {
                                p = it;
                                if (data.length() == 0) {
                                    spdlog::debug("Pixel overlay data removed.");
                                    _overlayData.remove(p);
                                    delete p;
                                } else {
                                    spdlog::debug("Pixel overlay data changed.");
                                    p->SetData(data, blendMode);
                                }
                                break;
                            }
                        }

                        if (p == nullptr && data.length() != 0) {
                            spdlog::debug("Pixel overlay data added.");
                            p = new PixelData(sc, data, blendMode);
                            _overlayData.push_back(p);
                        }
                    }
                } else if (command == "Set pixel range") {
                    wxString parameter = parameters;
                    wxArrayString split = wxSplit(parameter, ',');

                    if (split.size() < 4) {
                        result = false;
                        msg = "Set pixel range did not get all the parameters '" + parameter + "'";
                    } else {
                        // channel numbers come from the web API: negative or huge values must not size the overlay
                        long scl = std::strtol(split[0].ToStdString().c_str(), nullptr, 10);
                        long chl = std::strtol(split[1].ToStdString().c_str(), nullptr, 10);
                        size_t sc = scl > 0 ? (size_t)scl : 0;
                        size_t ch = chl > 0 ? (size_t)chl : 0;
                        size_t total = _outputManager != nullptr ? _outputManager->GetTotalChannels() : 0;
                        if (sc == 0 || chl < 0 || sc > total || ch > total - sc + 1) {
                            result = false;
                            msg = "Set pixel range start channel or channel count is outside the show's channels '" + parameter + "'";
                            sc = 0;
                        }
                        wxColor c(split[2]);
                        APPLYMETHOD blendMode = APPLYMETHOD::METHOD_OVERWRITE;
                        blendMode = EncodeBlendMode(split[3].ToStdString());

                        bool changed = false;
                        for (auto it = _overlayData.begin(); sc != 0 && it != _overlayData.end(); ++it) {
                            if ((*it)->GetStartChannel() == sc) {
                                if (ch != 0 && (*it)->GetSize() == ch) {
                                    spdlog::debug("Pixel overlay data changed.");
                                    (*it)->SetColor(c, blendMode);
                                    changed = true;
                                } else {
                                    // removed, or replaced below by one of the new size
                                    spdlog::debug("Pixel overlay data removed.");
                                    delete *it;
                                    _overlayData.erase(it);
                                }
                                break;
                            }
                        }

                        if (!changed && ch != 0 && sc != 0) {
                            spdlog::debug("Pixel overlay data added.");
                            _overlayData.push_back(new PixelData(sc, ch, c, blendMode));
                        }
                    }
                } else if (command == "Clear all overlays") {
                    std::list<PixelData*>::iterator i = _overlayData.begin();
                    while (i != _overlayData.end()) {
                        spdlog::debug("Pixel overlay data removed.");
                        delete *i;
                        i = _overlayData.erase(i);
                    }
                } else if (command == "Play specified playlist step n times") {
                    wxString parameter = parameters;
                    wxArrayString split = wxSplit(parameter, ',');

                    std::string pl = DecodePlayList(split[0].ToStdString());
                    std::string step = DecodeStep(split[1].ToStdString());
                    int loops = wxAtoi(split[2]);

                    PlayList* p = GetPlayList(pl);

                    if (p != nullptr) {
                        if (!PlayPlayList(p, rate, false, step, false, -1, false, loops)) {
                            result = false;
                            msg = "Unable to start playlist.";
                        }
                    }
                    scheduleChanged = true;
                } else {
                    result = false;
                    msg = "Unrecognised command. Check command case.";
                }
            }
        }
    }

    if (!result) {
        spdlog::error("Action failed: {}", msg.ToStdString());

        wxCommandEvent event(EVT_STATUSMSG);
        event.SetString(msg);
        wxPostEvent(wxGetApp().GetTopWindow(), event);
    }

    // Clean up immediate play if one of the actions led to it stopping, and let a suspended schedule carry on now
    // rather than at the next schedule check. Off the main thread, Frame() releases it instead.
    if (_mainThread == wxThread::GetCurrentId() && ReleaseFinishedImmediatePlay()) {
        wxCommandEvent event(EVT_DOCHECKSCHEDULE);
        wxPostEvent(wxGetApp().GetTopWindow(), event);
        scheduleChanged = true;
    }

    if (scheduleChanged) {
        wxCommandEvent event(EVT_SCHEDULECHANGED);
        wxPostEvent(wxGetApp().GetTopWindow(), event);
    }

    if (_overrideMS != 0) {
        rate = _overrideMS;
    }

    return result;
}

bool ScheduleManager::Action(const wxString& label, PlayList* selplaylist, PlayListStep* selplayliststep, Schedule* selschedule, size_t& rate, wxString& msg) {
    UserButton* b = _scheduleOptions->GetButton(label);

    if (b != nullptr) {
        std::string command = b->GetCommand();
        std::string parameters = _commandManager.JoinParameters(command, b->GetParameters(), "", "");

        return Action(command, parameters, "", selplaylist, selplayliststep, selschedule, rate, msg);
    } else {
        msg = "Unknown button.";
        if (_overrideMS != 0) {
            rate = _overrideMS;
        }
        return false;
    }
}

void ScheduleManager::StopPlayList(PlayList* playlist, bool atendofcurrentstep, bool sustain, bool stopSchedules) {
    const wxUint32 id = playlist->GetId(); // playlist can be the manual one, which is deleted below
    if (!atendofcurrentstep && _playNext.has_value()) {
        // stopping the playlist waiting to play next, or the one it waits for, means it shouldn't start later
        PlayList* running = GetRunningPlayList();
        if (*_playNext == id || (running != nullptr && running->GetId() == id)) {
            CancelPlayNext();
        }
    }
    for (auto it = _interruptedPlays.begin(); it != _interruptedPlays.end();) {
        if ((*it)->GetId() == id) {
            if (atendofcurrentstep) {
                (*it)->StopAtEndOfCurrentStep();
            } else {
                (*it)->Stop();
                delete *it;
                it = _interruptedPlays.erase(it);
                continue;
            }
        }
        ++it;
    }
    StopRunningPlayList(id, atendofcurrentstep, sustain, stopSchedules);
}

void ScheduleManager::StopRunningPlayList(wxUint32 id, bool atendofcurrentstep, bool sustain, bool stopSchedules) {
    // the remotes only stop if this playlist was what they were following, not one that waits while another plays
    auto stopRemotes = [this](const PlayList* playList) {
        if (playList == GetRunningPlayList()) {
            _syncManager->SendStop();
        }
    };

    if (_immediatePlay != nullptr && _immediatePlay->GetId() == id) {
        if (atendofcurrentstep) {
            _immediatePlay->StopAtEndOfCurrentStep();
        } else {
            _syncManager->SendStop();
            _immediatePlay->Stop();
            delete _immediatePlay;
            _immediatePlay = nullptr;
        }
    }

    for (const auto& it : _playLists) {
        if (it->GetId() == id && it->IsRunning()) {
            if (atendofcurrentstep) {
                it->StopAtEndOfCurrentStep();
            } else {
                stopRemotes(it);
                it->Stop();
            }
        }
    }

    // a schedule plays its own copy of the playlist, which the loop above never matches
    if (stopSchedules) {
        for (const auto& it : _activeSchedules) {
            if (it->GetPlayList()->GetId() == id && it->GetPlayList()->IsRunning()) {
                if (atendofcurrentstep) {
                    it->GetPlayList()->StopAtEndOfCurrentStep();
                } else {
                    stopRemotes(it->GetPlayList());
                    it->Stop();
                }
            }
        }
    }

    // not while something plays: another playlist, or this one until the end of its step
    if (!sustain && GetRunningPlayList() == nullptr) {
        if (!IsSlave() || GetOptions()->IsRemoteAllOff()) {
            AllOff();
        }
    }
}

void ScheduleManager::GetNextScheduledPlayList(PlayList** p, Schedule** s, NextTriggers& nextTriggers) {
    *p = nullptr;
    *s = nullptr;
    ;
    wxDateTime next = wxDateTime((time_t)0);
    for (const auto& pit : _playLists) {
        auto schedules = pit->GetSchedules();
        for (const auto& sit : schedules) {
            wxDateTime n = nextTriggers.Get(sit);
            if (n != wxDateTime((time_t)0)) {
                if (next == wxDateTime((time_t)0)) {
                    *p = pit;
                    *s = sit;
                    next = n;
                } else if (n < next) {
                    *p = pit;
                    *s = sit;
                    next = n;
                }
            }
        }
    }
}

// 127.0.0.1/xScheduleStash?Command=Store&Key=<key> ... this must be posted with the data in the body of the request ... key must be filename legal
// 127.0.0.1/xScheduleStash?Command=Retrieve&Key=<key> ... this returs a text response with the data if successful

// 127.0.0.1/xScheduleQuery?Query=GetPlayLists&Parameters=
// 127.0.0.1/xScheduleQuery?Query=GetPlayListSteps&Parameters=<playlistname>
// 127.0.0.1/xScheduleQuery?Query=GetPlayingStatus&Parameters=
// 127.0.0.1/xScheduleQuery?Query=GetButtons&Parameters=

bool ScheduleManager::Query(const wxString& command, const wxString& parameters, wxString& data, wxString& msg, const wxString& ip, const wxString& referenceIn) {
    const std::string reference = JSONEscape(referenceIn.ToStdString());
    wxASSERT(IsQuery(command));

    bool result = true;
    data = "";
    std::string c = command.Lower();
    if (c == "getplaylists") {
        bool first = true;
        data = "{\"playlists\":[";
        for (const auto& it : _playLists) {
            if (first) {
                first = false;
            } else {
                data += ",";
            }
            data += "{\"name\":\"" + JSONSafe(it->GetNameNoTime()) +
                    "\",\"id\":\"" + wxString::Format(wxT("%i"), it->GetId()).ToStdString() +
                    "\",\"nextscheduled\":\"" + it->GetNextScheduledTime() +
                    "\",\"length\":\"" + FormatTime(it->GetLengthMS()) +
                    "\",\"lengthms\":\"" + wxString::Format("%ld", (long)it->GetLengthMS()) + "\"}";
        }
        data += "],\"reference\":\"" + reference + "\"}";
    } else if (c == "getplayingeffects") {
        bool first = true;
        data = "{\"playingeffects\":[";
        for (const auto& it : _eventPlayLists) {
            if (first) {
                first = false;
            } else {
                data += ",";
            }
            auto running = it->GetRunningStep();
            if (running != nullptr) {
                data += "{\"name\":\"" + JSONSafe(running->GetNameNoTime()) + "\"}";
            }
        }
        data += "],\"reference\":\"" + reference + "\"}";
    } else if (c == "getplayliststeps") {
        PlayList* p = GetPlayList(DecodePlayList(parameters));

        if (p != nullptr) {
            data = "{\"steps\":[";
            auto steps = p->GetSteps();
            for (auto it = steps.begin(); it != steps.end(); ++it) {
                if (it != steps.begin()) {
                    data += ",";
                }

                std::string first;
                if (*it == steps.front() && p->GetFirstOnce()) {
                    first = "\",\"startonly\":\"true";
                } else {
                    first = "\",\"startonly\":\"false";
                }

                std::string last;
                if (*it == steps.back() && p->GetLastOnce()) {
                    last = "\",\"endonly\":\"true";
                } else {
                    last = "\",\"endonly\":\"false";
                }

                data += "{\"name\":\"" + JSONSafe((*it)->GetNameNoTime()) +
                        "\",\"id\":\"" + wxString::Format(wxT("%i"), (*it)->GetId()).ToStdString() +
                        first + last +
                        "\",\"everystep\":\"" + ((*it)->GetEveryStep() ? _("true") : _("false")) +
                        "\",\"offset\":\"" + (*it)->GetStartTime(p) +
                        "\",\"length\":\"" + FormatTime((*it)->GetLengthMS()) +
                        "\",\"lengthms\":\"" + wxString::Format("%ld", (long)(*it)->GetLengthMS()) + "\"}";
            }
            data += "],\"reference\":\"" + reference + "\"}";
        } else {
            data = "{\"steps\":[],\"reference\":\"" + reference + "\"}";
            result = false;
            msg = "Playlist '" + parameters + "' not found.";
        }
    } else if (c == "getmatrices") {
        data = "{\"matrices\":[";
        auto ms = _scheduleOptions->GetMatrices();
        for (auto it = ms->begin(); it != ms->end(); ++it) {
            if (it != ms->begin()) {
                data += ",";
            }
            data += "\"" + JSONSafe((*it)->GetName()) + "\"";
        }
        data += "],\"reference\":\"" + reference + "\"}";
    } else if (c == "getmatrix") {
        auto ms = _scheduleOptions->GetMatrices();
        for (auto it : *ms) {
            if (wxString(it->GetName()).Lower() == wxString(parameters).Lower()) {
                data = "{\"name\":\"" + JSONSafe(it->GetName()) +
                       "\",\"width\":\"" + wxString::Format(wxT("%i"), it->GetWidth()) +
                       "\",\"height\":\"" + wxString::Format(wxT("%i"), it->GetHeight()) +
                       "\",\"startchannel\":\"" + it->GetStartChannel() +
                       "\",\"channels\":\"" + wxString::Format(wxT("%zu"), it->GetChannels()) +
                       "\",\"startlocation\":\"" + it->GetStartLocation() +
                       "\",\"orientation\":\"" + it->GetOrientation() +
                       "\",\"strings\":\"" + wxString::Format(wxT("%i"), it->GetStrings()) +
                       "\",\"stringlength\":\"" + wxString::Format(wxT("%i"), it->GetStringLength()) +
                       "\",\"strandsperstring\":\"" + wxString::Format(wxT("%i"), it->GetStrandsPerString()) +
                       "\",\"reference\":\"" + reference + "\"}";
            }
        }
        if (data.IsEmpty()) // not found
        {
            data = "{\"name\":\"\",\"width\":\"\",\"height\":\"\",\"startchannel\":\"\",\"channels\":\"\",\"startlocation\":\"\",\"orientation\":\"\",\"strings\":\"\",\"stringlength\":\"\",\"strandsperstring\":\"\",\"reference\":\"" + reference + "\"}";
        }
    } else if (c == "getrangesset") {
        bool first = true;
        data = "{\"overlaychannels\":[";
        for (const auto& it : _overlayData) {
            if (!first) {
                data += ",";
            }
            data += "{\"startchannel\":\"" + wxString::Format("%ld", (long)it->GetStartChannel()) +
                    "\",\"channels\":\"" + wxString::Format(wxT("%ld"), (long)it->GetSize()) +
                    "\"}";
            first = false;
        }
        data += "],\"reference\":\"" + reference + "\"}";
    } else if (c == "getqueuedsteps") {
        PlayList* p = _queuedSongs;

        data = "{\"steps\":[";
        auto steps = p->GetSteps();
        for (auto it = steps.begin(); it != steps.end(); ++it) {
            if (it != steps.begin()) {
                data += ",";
            }
            data += "{\"name\":\"" + JSONSafe((*it)->GetNameNoTime()) +
                    "\",\"id\":\"" + wxString::Format(wxT("%i"), (*it)->GetId()).ToStdString() +
                    "\",\"length\":\"" + FormatTime((*it)->GetLengthMS()) +
                    "\",\"lengthms\":\"" + wxString::Format("%ld", (long)((*it)->GetLengthMS())) + "\"}";
        }
        data += "],\"reference\":\"" + reference + "\"}";
    } else if (c == "listwebfolders") {
        if (wxString(parameters).Contains("..")) {
            result = false;
            msg = "Illegal request.";
        } else {
            // parameters holds the subdirectory to scan ... blank is the web directory

#ifdef __WXMSW__
            wxString d = wxFileName(wxStandardPaths::Get().GetExecutablePath()).GetPath();
#elif __LINUX__
            wxString d = wxStandardPaths::Get().GetDataDir();
            if (!wxDir::Exists(d)) {
                d = wxFileName(wxStandardPaths::Get().GetExecutablePath()).GetPath();
            }
#else
            wxString d = wxStandardPaths::Get().GetResourcesDir();
#endif
            d += "/" + _scheduleOptions->GetWWWRoot();

            if (parameters != "") {
                d += "/" + parameters;
            }

            if (!wxDir::Exists(d)) {
                result = false;
                msg = "Unknown folder.";
            } else {
                wxDir dir(d);

                data = "{\"folders\":[";
                bool first = true;
                wxString dirname;
                bool found = dir.GetFirst(&dirname, "", wxDIR_DIRS);

                while (found) {
                    if (!first) {
                        data += ",";
                    }
                    first = false;
                    data += "\"" + JSONSafe(dirname.ToStdString()) + "\"";

                    found = dir.GetNext(&dirname);
                }
                data += "],\"reference\":\"" + reference + "\"}";
            }
        }
    } else if (c == "getnextscheduledplaylist") {
        PlayList* p = nullptr;
        Schedule* s = nullptr;
        NextTriggers nextTriggers;
        GetNextScheduledPlayList(&p, &s, nextTriggers);

        if (p == nullptr) {
            data = "{\"playlistname\":\"\",\"playlistid\":\"\",\"schedulename\":\"\",\"scheduleid\":\"\",\"start\":\"Never\",\"end\":\"\",\"reference\":\"" + reference + "\"}";
        } else {
            data = "{\"playlistname\":\"" + JSONSafe(p->GetNameNoTime()) + "\"," +
                   "\"playlistid\":\"" + wxString::Format("%i", p->GetId()).ToStdString() + "\"," +
                   "\"schedulename\":\"" + JSONSafe(s->GetName()) + "\"," +
                   "\"scheduleid\":\"" + wxString::Format("%i", s->GetId()).ToStdString() + "\"," +
                   "\"start\":\"" + s->GetNextTriggerTime(nextTriggers.Get(s)) + "\"," +
                   "\"end\":\"" + s->GetEndTimeAsString() + "\"," +
                   "\"reference\":\"" + reference + "\"" +
                   "}";
        }
    } else if (c == "getplaylistschedules") {
        PlayList* p = GetPlayList(DecodePlayList(parameters));
        if (p != nullptr) {
            data = "{\"schedules\":[";
            auto scheds = p->GetSchedules();
            for (auto it = scheds.begin(); it != scheds.end(); ++it) {
                if (it != scheds.begin()) {
                    data += ",";
                }
                data += (*it)->GetJSON("");
            }
            data += "],\"reference\":\"" + reference + "\"}";
        } else {
            data = "{\"schedules\":[],\"reference\":\"" + reference + "\"}";
            result = false;
            msg = "Playlist '" + parameters + "' not found.";
        }
    } else if (c == "getplaylistschedule") {
        wxArrayString plsc = wxSplit(parameters, ',');

        if (plsc.Count() == 2) {
            PlayList* p = GetPlayList(DecodePlayList(plsc[0].ToStdString()));
            if (p != nullptr) {
                Schedule* schedule = p->GetSchedule(DecodeSchedule(plsc[1].ToStdString()));

                if (schedule != nullptr) {
                    data = schedule->GetJSON(referenceIn.ToStdString());
                } else {
                    result = false;
                    msg = "Playlist '" + plsc[0] + "' does not have a schedule '" + plsc[1] + "'.";
                }
            } else {
                result = false;
                msg = "Playlist '" + plsc[0] + "' not found.";
            }
        } else {
            result = false;
            msg = "Incorrect parameters. Playlist and schedule expected: " + parameters;
        }
    } else if (c == "getplayingstatus") {
        PlayList* p = GetRunningPlayList();
        if (p == nullptr || p->GetRunningStep() == nullptr) {
            data = "{\"status\":\"idle\",\"outputtolights\":\"" + std::string(_outputManager->IsOutputting() ? "true" : "false") +
                   "\",\"autooutputtolights\":\"" + (_manualOTL == -1 ? "true" : "false") +
                   "\",\"overlays\":\"" + std::to_string(_overlayData.size()) +
                   "\",\"volume\":\"" + wxString::Format(wxT("%i"), GetVolume()) +
                   "\",\"brightness\":\"" + wxString::Format(wxT("%i"), GetBrightness()) +
                   "\",\"ip\":\"" + ip +
                   "\",\"version\":\"" + xschedule_version_string +
                   "\",\"reference\":\"" + reference +
                   "\",\"passwordset\":\"" + (_scheduleOptions->GetPassword() == "" ? "false" : "true") +
                   "\",\"time\":\"" + wxDateTime::Now().Format("%Y-%m-%d %H:%M:%S") +
                   "\"," + GetPingStatus() + "}";
        } else {
            std::string nextsong;
            std::string nextsongid;

            if (p->IsRandom()) {
                nextsong = "God knows";
                nextsongid = "";
            } else {
                auto next = p->PeekNextStep();
                if (next == nullptr) {
                    nextsong = "";
                    nextsongid = "";
                } else {
                    nextsong = next->GetNameNoTime();
                    nextsongid = wxString::Format(wxT("%i"), next->GetId());
                }
            }

            RunningSchedule* rs = GetRunningSchedule();

            data = "{\"status\":\"" + std::string(p->IsPaused() ? "paused" : "playing") +
                   "\",\"playlist\":\"" + JSONSafe(p->GetNameNoTime()) +
                   "\",\"playlistid\":\"" + wxString::Format(wxT("%i"), p->GetId()).ToStdString() +
                   "\",\"playlistlooping\":\"" + (p->IsLooping() || p->GetLoopsLeft() > 0 ? "true" : "false") +
                   "\",\"playlistloopsleft\":\"" + wxString::Format(wxT("%i"), p->GetLoopsLeft()).ToStdString() +
                   "\",\"random\":\"" + (p->IsRandom() ? "true" : "false") +
                   "\",\"step\":\"" + JSONSafe(p->GetRunningStep()->GetNameNoTime()) +
                   "\",\"stepid\":\"" + wxString::Format(wxT("%i"), p->GetRunningStep()->GetId()).ToStdString() +
                   "\",\"steplooping\":\"" + (p->IsStepLooping() || p->GetRunningStep()->GetLoopsLeft() > 0 ? "true" : "false") +
                   "\",\"steploopsleft\":\"" + wxString::Format(wxT("%i"), p->GetRunningStep()->GetLoopsLeft()).ToStdString() +
                   "\",\"length\":\"" + FormatTime(p->GetRunningStep()->GetLengthMS()) +
                   "\",\"lengthms\":\"" + wxString::Format("%ld", (long)(p->GetRunningStep()->GetLengthMS())) +
                   "\",\"position\":\"" + FormatTime(p->GetRunningStep()->GetPosition()) +
                   "\",\"positionms\":\"" + wxString::Format("%ld", (long)(p->GetRunningStep()->GetPosition())) +
                   "\",\"left\":\"" + FormatTime(PlayListStep::GetTimeLeft(p->GetRunningStep()->GetLengthMS(), p->GetRunningStep()->GetPosition())) +
                   "\",\"leftms\":\"" + wxString::Format("%ld", (long)PlayListStep::GetTimeLeft(p->GetRunningStep()->GetLengthMS(), p->GetRunningStep()->GetPosition())) +
                   "\",\"playlistposition\":\"" + FormatTime(p->GetPosition()) +
                   "\",\"playlistpositionms\":\"" + wxString::Format("%ld", (long)(p->GetPosition())) +
                   "\",\"playlistleft\":\"" + FormatTime(PlayListStep::GetTimeLeft(p->GetLengthMS(), p->GetPosition())) +
                   "\",\"playlistleftms\":\"" + wxString::Format("%ld", (long)PlayListStep::GetTimeLeft(p->GetLengthMS(), p->GetPosition())) +
                   "\",\"trigger\":\"" + std::string(IsCurrentPlayListScheduled() ? "scheduled" : (_immediatePlay != nullptr) ? "manual"
                                                                                                                              : "queued") +
                   "\",\"schedulename\":\"" + std::string((IsCurrentPlayListScheduled() && rs != nullptr) ? JSONSafe(rs->GetSchedule()->GetName()) : "N/A") +
                   "\",\"scheduleend\":\"" + std::string((IsCurrentPlayListScheduled() && rs != nullptr) ? rs->GetSchedule()->GetNextEndTime() : "N/A") +
                   "\",\"scheduleid\":\"" + std::string((IsCurrentPlayListScheduled() && rs != nullptr) ? wxString::Format(wxT("%i"), rs->GetSchedule()->GetId()).ToStdString() : "N/A") +
                   "\",\"nextstep\":\"" + JSONSafe(nextsong) +
                   "\",\"nextstepid\":\"" + nextsongid +
                   "\",\"version\":\"" + xschedule_version_string +
                   "\",\"queuelength\":\"" + wxString::Format(wxT("%ld"), (long)_queuedSongs->GetSteps().size()) +
                   "\",\"volume\":\"" + wxString::Format(wxT("%i"), GetVolume()) +
                   "\",\"brightness\":\"" + wxString::Format(wxT("%i"), GetBrightness()) +
                   "\",\"time\":\"" + wxDateTime::Now().Format("%Y-%m-%d %H:%M:%S") +
                   "\",\"ip\":\"" + ip +
                   "\",\"reference\":\"" + reference +
                   "\",\"autooutputtolights\":\"" + (_manualOTL == -1 ? "true" : "false") +
                   "\",\"overlays\":\"" + std::to_string(_overlayData.size()) +
                   "\",\"passwordset\":\"" + (_scheduleOptions->GetPassword() == "" ? "false" : "true") +
                   "\",\"outputtolights\":\"" + std::string(_outputManager->IsOutputting() ? "true" : "false") +
                   "\"," + GetPingStatus() + "}";

            // spdlog::info("{}", data);
        }
    } else if (c == "getbuttons") {
        data = _scheduleOptions->GetButtonsJSON(_commandManager, referenceIn.ToStdString());
    } else if (c == "getcalendar") {
        // GetCalendar: Parameters=YYYY-MM-DD,YYYY-MM-DD[,inactive] (first and last night, at most 62 nights).
        // For each night the holidays, whether schedules of the same priority overlap, and the schedules that start
        // that night (start and end as YYYY-MM-DD HH:MM; skipped for a skip date; inactive ones only when asked).
        auto parts = wxSplit(parameters, ',');
        wxDateTime from;
        wxDateTime to;
        if (parts.size() < 2 || !from.ParseISODate(parts[0].Trim().Trim(false)) || !to.ParseISODate(parts[1].Trim().Trim(false)) ||
            to < from || ScheduleCalendar::DaysBetween(from, to) > 61) {
            result = false;
            msg = "Expected the first and last night, YYYY-MM-DD,YYYY-MM-DD, at most 62 nights apart.";
        } else {
            const bool inactive = parts.size() > 2 && parts[2].Trim().Trim(false).Lower() == "inactive";
            const auto show = GetCalendarShow();
            const auto nights = ScheduleCalendar::NightsFrom(show, from, ScheduleCalendar::DaysBetween(from, to) + 1, inactive);
            auto when = [](const wxDateTime& t) { return t.Format("%Y-%m-%d %H:%M").ToStdString(); };
            data = "{\"nights\":[";
            for (size_t i = 0; i < nights.size(); ++i) {
                const auto& n = nights[i];
                if (i > 0) data += ",";
                data += "{\"date\":\"" + n.date.FormatISODate().ToStdString() + "\",\"holidays\":\"" + JSONSafe(n.holidays) +
                        "\",\"overlap\":" + (n.samePriority.empty() ? "false" : "true") + ",\"schedules\":[";
                for (size_t w = 0; w < n.windows.size(); ++w) {
                    const auto& win = n.windows[w];
                    const auto& e = show.schedules[win.entry];
                    if (w > 0) data += ",";
                    data += "{\"id\":\"" + std::to_string(e.schedule->GetId()) + "\",\"name\":\"" + JSONSafe(e.schedule->GetName()) +
                            "\",\"playlist\":\"" + JSONSafe(show.playlists[e.playlist].name) + "\",\"priority\":" + std::to_string(e.schedule->GetPriority()) +
                            ",\"start\":\"" + when(win.start) + "\",\"end\":\"" + when(win.end) + "\",\"enabled\":" + (win.enabled ? "true" : "false") +
                            ",\"skipped\":" + (win.skipped ? "true" : "false") + "}";
                }
                data += "]}";
            }
            data += "],\"reference\":\"" + reference + "\"}";
        }
    } else if (c == "getnightplan") {
        // GetNightPlan: Parameters=YYYY-MM-DD. The night played out step by step, as the Calendar tab's night shows
        // it, and the timing findings (see ScheduleCalendar::PlayByPlay).
        wxDateTime night;
        if (!night.ParseISODate(wxString(parameters).Trim().Trim(false))) {
            result = false;
            msg = "Expected the night, YYYY-MM-DD.";
        } else {
            constexpr size_t maxPlays = 2000;
            const auto show = GetCalendarShow();
            const auto n = ScheduleCalendar::NightOf(show, night, false);
            std::vector<ScheduleCalendar::Finding> findings;
            const auto plays = ScheduleCalendar::PlayByPlay(show, night, maxPlays, &findings);
            auto when = [](const wxDateTime& t) { return t.Format("%Y-%m-%d %H:%M:%S").ToStdString(); };
            auto name = [&show](int entry) {
                return entry >= 0 && entry < (int)show.schedules.size() ? show.schedules[entry].schedule->GetName() : std::string();
            };
            auto kindName = [](ScheduleCalendar::Finding::Kind k) {
                switch (k) {
                case ScheduleCalendar::Finding::Kind::RunsLate:
                    return "runslate";
                case ScheduleCalendar::Finding::Kind::StartsLate:
                    return "startslate";
                case ScheduleCalendar::Finding::Kind::CutOff:
                    return "cutoff";
                case ScheduleCalendar::Finding::Kind::GoesDark:
                    return "goesdark";
                }
                return "";
            };
            data = "{\"date\":\"" + n.date.FormatISODate().ToStdString() + "\",\"holidays\":\"" + JSONSafe(n.holidays) + "\",\"skipped\":[";
            bool first = true;
            for (const auto& w : n.windows) {
                if (!w.skipped) continue;
                data += std::string(first ? "" : ",") + "\"" + JSONSafe(name(w.entry)) + "\"";
                first = false;
            }
            data += "],\"plays\":[";
            for (size_t i = 0; i < plays.size(); ++i) {
                const auto& p = plays[i];
                const bool dark = p.kind == ScheduleCalendar::Play::Kind::Dark;
                if (i > 0) data += ",";
                data += "{\"start\":\"" + when(p.start) + "\",\"end\":\"" + when(p.end) + "\",\"kind\":\"" + (dark ? "dark" : "step") + "\"";
                if (!dark) {
                    const auto& e = show.schedules[p.entry];
                    data += ",\"schedule\":\"" + JSONSafe(e.schedule->GetName()) + "\",\"id\":\"" + std::to_string(e.schedule->GetId()) +
                            "\",\"playlist\":\"" + JSONSafe(show.playlists[e.playlist].name) + "\",\"step\":\"" + JSONSafe(p.step) + "\"";
                }
                data += ",\"note\":\"" + JSONSafe(p.note) + "\"}";
            }
            data += "],\"truncated\":" + std::string(plays.size() >= maxPlays ? "true" : "false") + ",\"findings\":[";
            for (size_t i = 0; i < findings.size(); ++i) {
                const auto& f = findings[i];
                if (i > 0) data += ",";
                data += "{\"at\":\"" + when(f.at) + "\",\"kind\":\"" + kindName(f.kind) + "\",\"schedule\":\"" + JSONSafe(name(f.entry)) +
                        "\",\"amountms\":" + std::to_string(f.amountMS) + ",\"text\":\"" + JSONSafe(ScheduleCalendar::Describe(show, f)) + "\"}";
            }
            data += "],\"reference\":\"" + reference + "\"}";
        }
    } else {
        result = false;
        msg = "Unknown query.";
    }

    return result;
}

static std::atomic<bool> __startingOutputToLights = false;

bool ScheduleManager::IsStartingOutputToLights() {
    return __startingOutputToLights;
}

// xSchedule runs unattended: an output that will not open (e.g. an unplugged USB DMX adapter) is skipped and
// logged, and the others keep going. The xLights core only asks "continue?" when interactive; otherwise it
// closes every output as soon as one fails.
bool ScheduleManager::StartOutputToLights() {
    OutputManager::SetConfirmCallback([](const std::string& message, const std::string&) {
        spdlog::warn("{} Continuing with the other outputs.", message);
        return true;
    });

    struct Starting {
        Starting() {
            __startingOutputToLights = true;
            OutputManager::SetInteractive(true);
        }
        ~Starting() {
            OutputManager::SetInteractive(false);
            __startingOutputToLights = false;
        }
    } starting;
    return _outputManager->StartOutput();
}

void ScheduleManager::DisableRemoteOutputs() {
    // The only way to undo this disable is to restart xSchedule
    // That is not ideal but solving it would require adding amybe a session disable in output
    // and at this time of year i am not inclined to introduce that change - fix this in 2019

    if (_syncManager->IsMaster(SYNCMODE::FPPBROADCASTMASTER) || _syncManager->IsMaster(SYNCMODE::FPPUNICASTMASTER) || _syncManager->IsMaster(SYNCMODE::FPPUNICASTCSVMASTER) || _syncManager->IsMaster(SYNCMODE::FPPMULTICASTMASTER)) {
        std::list<std::string> remotes = GetOptions()->GetFPPRemotes();

        for (auto it = remotes.begin(); it != remotes.end(); ++it) {
            auto outputs = _outputManager->GetOutputs();
            for (auto ito = outputs.begin(); ito != outputs.end(); ++ito) {
                if ((*ito)->IsIpOutput() && (*it == (*ito)->GetIP() || *it == (*ito)->GetResolvedIP())) {
                    spdlog::debug("Output '{}' disabled as this is a listed remote to receive FPP Sync packets.", (*ito)->GetLongDescription());
                    spdlog::debug("    The only way to re-enable these outputs is to shut down xSchedule and restart it.");
                    (*ito)->Enable(false);
                }
            }
        }
    }
}

std::string ScheduleManager::GetPingStatus() {
    std::string res = "\"pingstatus\":[";

    if (_pinger != nullptr) {
        auto ps = _pinger->GetPingers();

        bool first = true;
        for (auto it : ps) {
            if (first) {
                first = false;
            } else {
                res += ",";
            }

            res += "{\"controller\":\"" + it->GetIP() + " " + JSONSafe(it->GetName()) +
                   "\",\"ip\":\"" + it->GetIP() +
                   "\",\"result\":\"" + APinger::GetPingResultName(it->GetPingResult()) +
                   "\",\"failcount\":\"" + wxString::Format("%i", it->GetFailCount()) + "\"}";
        }
    }

    res += "]";
    return res;
}

bool ScheduleManager::StoreData(const wxString& key, const wxString& data, wxString& msg) const {
    bool result = true;

    if (!IsValidStashKey(key)) {
        msg = "Invalid key.";
        return false;
    }

    if (!wxDir::Exists(_showDir + "/xScheduleData")) {
        wxDir sd(_showDir);
        sd.Make(_showDir + "/xScheduleData");
    }

    std::string filename = _showDir + "/xScheduleData/" + key + ".dat";

    wxFile dataFile(filename, wxFile::write);

    if (dataFile.IsOpened()) {
        // as UTF-8, all of it: size() counts characters, not bytes. RetrieveData reads it back with wxConvAuto.
        if (!dataFile.Write(data, wxConvUTF8)) {
            result = false;
            msg = "Unable to write file " + filename;
        }
    } else {
        result = false;
        msg = "Unable to create file " + filename;
    }

    return result;
}

bool ScheduleManager::RetrieveData(const wxString& key, wxString& data, wxString& msg) const {
    bool result = true;

    if (!IsValidStashKey(key)) {
        data = "";
        msg = "Invalid key.";
        return false;
    }

    std::string filename = _showDir + "/xScheduleData/" + key + ".dat";

    if (!wxFile::Exists(filename)) {
        data = "";
        result = false;
    } else {
        wxFile dataFile(filename);

        wxString d = "";
        dataFile.ReadAll(&d);
        data = d;
    }

    return result;
}

bool ScheduleManager::ToggleCurrentPlayListRandom(wxString& msg) {
    PlayList* p = GetRunningPlayList();

    if (p != nullptr) {
        if (p->GetShuffle()) {
            msg = "The playlist is set to always shuffle.";
            return false;
        }
        return p->SetRandom(!p->IsRandom());
    } else {
        msg = "No playlist currently playing.";
        return false;
    }
}

bool ScheduleManager::ToggleCurrentPlayListPause(wxString& msg) {
    PlayList* p = GetRunningPlayList();
    if (p != nullptr) {
        p->TogglePause();
        if (p->IsPaused() && p != _immediatePlay && _playNext.has_value()) {
            // or a waiting "play next" would start now, instead of when this carries on and its step ends
            p->SetSuspendAtEndOfCurrentStep();
        }
    } else {
        msg = "No playlist currently playing.";
        return false;
    }

    return true;
}

bool ScheduleManager::ToggleCurrentPlayListLoop(wxString& msg) {
    PlayList* p = GetRunningPlayList();

    if (p != nullptr) {
        return p->SetLooping(!p->IsLooping());
    } else {
        msg = "No playlist currently playing.";
        return false;
    }
}

bool ScheduleManager::ToggleCurrentPlayListStepLoop(wxString& msg) {
    PlayList* p = GetRunningPlayList();

    if (p != nullptr) {
        if (p->IsStepLooping()) {
            p->SetStepLooping(false);
        } else {
            p->SetStepLooping(true);
        }
        return true;
    } else {
        msg = "No playlist currently playing.";
        return false;
    }
}

bool ScheduleManager::IsOutputToLights() const {
    return _outputManager != nullptr && _outputManager->IsOutputting();
}

bool ScheduleManager::NeedsOutputToLights() const {
    return GetRunningPlayList() != nullptr || IsXyzzy() || IsTest();
}

int ScheduleManager::GetNonStoppedCount() const {
    int count = 0;
    for (auto it = _activeSchedules.begin(); it != _activeSchedules.end(); ++it) {
        if (!(*it)->IsStopped()) {
            count++;
        }
    }
    return count;
}

RunningSchedule* ScheduleManager::GetRunningSchedule() const {
    if (_immediatePlay != nullptr)
        return nullptr;

    bool highPrioritySchedule = false;
    for (const auto& it : _activeSchedules) {
        if (it->GetPlayList()->IsRunning() && !it->GetPlayList()->IsSuspended() && it->GetSchedule()->GetPriority() > Schedule::GetMaxSchedulePriorityBelowQueued()) {
            highPrioritySchedule = true;
            break;
        }
    }

    // a suspended queue waits: until then the schedule that is still playing is the one running
    if (!highPrioritySchedule && _queuedSongs->IsRunning() && !_queuedSongs->IsSuspended())
        return nullptr;
    if (_activeSchedules.size() == 0)
        return nullptr;

    for (const auto& it : _activeSchedules) {
        if (it->GetPlayList()->IsRunning() && !it->GetPlayList()->IsSuspended()) {
            return it;
        }
    }

    return nullptr;
}

bool ScheduleManager::IsScheduleActive(Schedule* schedule) {
    for (auto it = _activeSchedules.begin(); it != _activeSchedules.end(); ++it) {
        if ((*it)->GetSchedule()->GetId() == schedule->GetId())
            return true;
    }

    return false;
}

void ScheduleManager::SetScheduleEnabled(Schedule* schedule, bool enabled) {
    schedule->SetEnabled(enabled);
    // A running show has its own copy of the schedule: once that is off, the next schedule check ends the show as at
    // its off time. Switched on again before that check, nothing changes for the show, also if it was stopped or has
    // finished. After that check the copy stays off, so that it goes and the show starts afresh.
    RunningSchedule* rs = GetRunningSchedule(schedule);
    if (rs != nullptr && (!enabled || rs->GetSchedule()->IsActive())) {
        rs->GetSchedule()->SetEnabled(enabled);
    }
}

RunningSchedule* ScheduleManager::GetRunningSchedule(Schedule* schedule) const {
    for (auto it = _activeSchedules.begin(); it != _activeSchedules.end(); ++it) {
        if ((*it)->GetSchedule()->GetId() == schedule->GetId())
            return *it;
    }

    return nullptr;
}

RunningSchedule* ScheduleManager::GetRunningSchedule(const std::string& schedulename) const {
    for (auto it = _activeSchedules.begin(); it != _activeSchedules.end(); ++it) {
        if (wxString((*it)->GetSchedule()->GetName()).Lower() == wxString(schedulename).Lower())
            return *it;
    }

    return nullptr;
}

void ScheduleManager::SetOutputToLights(xScheduleFrame* frame, bool otl, bool interactive) {
    // prevent this function being reentered
    static bool reenter = false;
    if (reenter)
        return;
    reenter = true;

    wxStopWatch sw;

    if (_outputManager != nullptr) {
        if (otl) {
            if (!IsOutputToLights()) {
                if (GetConfigBool("OutputActive", false) && interactive) {
                    wxMessageBox("Warning: Lights output is already open in another process. This will cause issues.", "WARNING", 4 | wxCENTRE, frame);
                }
                DisableRemoteOutputs();
                bool success = StartOutputToLights();
                if (success) SetConfigBool("OutputActive", true);
#ifdef __WXMSW__
                ::SetPriorityClass(::GetCurrentProcess(), ABOVE_NORMAL_PRIORITY_CLASS);
#endif
                StartVirtualMatrices();
                ManageBackground();
                spdlog::debug("Turned on output to lights {}ms", sw.Time());
                GetListenerManager()->ProcessPacket("State", "Lights On");
                if (!success) {
                    GetListenerManager()->ProcessPacket("State", "Output Open Error");
                }
            }
        } else {
            if (IsOutputToLights()) {
                _outputManager->StopOutput();
                SetConfigBool("OutputActive", false);
#ifdef __WXMSW__
                ::SetPriorityClass(::GetCurrentProcess(), NORMAL_PRIORITY_CLASS);
#endif
                StopVirtualMatrices();
                ManageBackground();
                spdlog::debug("Turned off output to lights {}ms", sw.Time());
                GetListenerManager()->ProcessPacket("State", "Lights Off");
            }
        }
    }

    reenter = false;
}

void ScheduleManager::ManualOutputToLightsClick(xScheduleFrame* frame) {
    _manualOTL++;
    if (_manualOTL > 1)
        _manualOTL = -1;
    if (_manualOTL == 1) {
        if (GetConfigBool("OutputActive", false)) {
            wxMessageBox("Warning: Lights output is already open in another process. This will cause issues.", "WARNING", 4 | wxCENTRE, frame);
        }
        DisableRemoteOutputs();
        if (StartOutputToLights()) SetConfigBool("OutputActive", true);
#ifdef __WXMSW__
        ::SetPriorityClass(::GetCurrentProcess(), ABOVE_NORMAL_PRIORITY_CLASS);
#endif
        StartVirtualMatrices();
        ManageBackground();
        GetListenerManager()->ProcessPacket("State", "Lights On");
    } else if (_manualOTL == 0) {
        _outputManager->StopOutput();
        SetConfigBool("OutputActive", false);
#ifdef __WXMSW__
        ::SetPriorityClass(::GetCurrentProcess(), NORMAL_PRIORITY_CLASS);
#endif
        StopVirtualMatrices();
        ManageBackground();
        GetListenerManager()->ProcessPacket("State", "Lights Off");
    }
}

bool ScheduleManager::ToggleOutputToLights(xScheduleFrame* frame, wxString& msg, bool interactive) {
    const bool on = _outputManager->IsOutputting();
    _manualOTL = MainWindowRules::LightsAfterToggle(on, _scheduleOptions->IsSendOffWhenNotRunning() || NeedsOutputToLights());
    SetOutputToLights(frame, !on, interactive);

    return true;
}

void ScheduleManager::SuppressVM(bool suppress) {
    auto v = GetOptions()->GetVirtualMatrices();

    for (auto it = v->begin(); it != v->end(); ++it) {
        (*it)->Suppress(suppress);
    }
}

void ScheduleManager::SetVolume(int volume) {
    int cv = volume;
    if (cv < 0)
        cv = 0;
    if (cv > 100)
        cv = 100;
    AudioManager::SetGlobalVolume(cv);
}

void ScheduleManager::AdjustVolumeBy(int volume) {
    int cv = GetVolume();
    cv += volume;
    SetVolume(cv);
}

int ScheduleManager::GetVolume() const {
    return AudioManager::GetGlobalVolume();
}

size_t ScheduleManager::GetTotalChannels() const {
    if (_outputManager != nullptr)
        return _outputManager->GetTotalChannels();

    return 0;
}

void ScheduleManager::ToggleMute() {
    static int savevolume = 100;
    if (GetVolume() > 0) {
        savevolume = GetVolume();
        SetVolume(0);
    } else {
        SetVolume(savevolume);
    }
}

void ScheduleManager::ToggleBrightness() {
    static int savebrightness = 100;
    if (GetBrightness() > 0) {
        savebrightness = GetBrightness();
        SetBrightness(0);
    } else {
        SetBrightness(savebrightness);
    }
}

void ScheduleManager::SetMode(int mode, REMOTEMODE remote) {
    _mode = mode;
    _remoteMode = remote;

    wxConfigBase* config = wxConfigBase::Get();
    config->Write(_("SyncMode"), (long)_mode);
    config->Write(_("RemoteMode"), (long)_remoteMode);
    config->Flush();

    _syncManager->Start(mode, remote, GetForceLocalIP());
}

PlayList* ScheduleManager::GetPlayList(int id) const {
    for (auto it = _playLists.begin(); it != _playLists.end(); ++it) {
        if ((*it)->GetId() == (wxUint32)id)
            return *it;
    }

    return nullptr;
}

void ScheduleManager::SetBackgroundPlayList(PlayList* playlist) {

    if (playlist == nullptr && _backgroundPlayList != nullptr) {
        spdlog::debug("Background playlist stopped and deleted. {}.", _backgroundPlayList->GetNameNoTime());
        _backgroundPlayList->Stop();
        delete _backgroundPlayList;
        _backgroundPlayList = nullptr;
        _changeCount++;
    } else if (playlist != nullptr) {
        if (_backgroundPlayList == nullptr) {
            _backgroundPlayList = new PlayList(*playlist);
            spdlog::debug("Background playlist loaded. {}.", _backgroundPlayList->GetNameNoTime());
            _changeCount++;
        } else {
            if (playlist->GetId() != _backgroundPlayList->GetId()) {
                spdlog::debug("Background playlist stopped and deleted. {}.", _backgroundPlayList->GetNameNoTime());
                _backgroundPlayList->Stop();
                delete _backgroundPlayList;
                _backgroundPlayList = new PlayList(*playlist);
                spdlog::debug("Background playlist loaded. {}.", _backgroundPlayList->GetNameNoTime());
                _changeCount++;
            }
        }
    }
}

void ScheduleManager::ManageBackground() {
    if (_backgroundPlayList != nullptr) {
        if (IsOutputToLights()) {
            spdlog::debug("Background playlist stopped and deleted. {}.", _backgroundPlayList->GetNameNoTime());
            _backgroundPlayList->Stop();
            int id = _backgroundPlayList->GetId();
            delete _backgroundPlayList;
            _backgroundPlayList = nullptr;
            PlayList* pl = GetPlayList(id);
            if (pl != nullptr) {
                _backgroundPlayList = new PlayList(*pl);
                _backgroundPlayList->Start(true);
                spdlog::debug("Background playlist loaded and started. {}.", _backgroundPlayList->GetNameNoTime());
            }
        } else {
            spdlog::debug("Background playlist stopped. {}.", _backgroundPlayList->GetNameNoTime());
            _backgroundPlayList->Stop();
            AllOff();
        }
    }
}

void LogAndWrite(wxFile& f, const std::string& msg) {

    spdlog::debug("CheckSchedule: " + msg);
    if (f.IsOpened()) {
        f.Write(msg + "\r\n");
    }
}

std::string ScheduleManager::GetOurIP() const {
    std::string ip = "UNKNOWN IP";

    wxDatagramSocket* testSocket;
    wxIPV4address addr;
    if (GetForceLocalIP() != "") {
        addr.Hostname(GetForceLocalIP());
        testSocket = new wxDatagramSocket(addr, wxSOCKET_NOWAIT);
    } else {
        addr.AnyAddress();
        testSocket = new wxDatagramSocket(addr, wxSOCKET_NOWAIT);
        addr.Hostname(wxGetFullHostName());
        if (addr.IPAddress() == "255.255.255.255") {
            addr.Hostname(wxGetHostName());
        }
    }

    ip = addr.IPAddress().ToStdString();

    if (testSocket == nullptr || !testSocket->IsOk() || testSocket->Error()) {
        ip = "UNKNOWN IP";
    }

    if (testSocket != nullptr) {
        delete testSocket;
    }

    return ip;
}

bool ScheduleManager::ShowDirectoriesMatch() const {
    std::string xlsd = xLightsShowDir();
    std::string xssd = xScheduleShowDir();

    if (xlsd != "" && xssd != "" && !IsSameFolder(xlsd, xssd)) {
        return false;
    }

    return true;
}

void ScheduleManager::CheckScheduleIntegrity(bool display) {
    int errcount = 0;
    int warncount = 0;
    int errcountsave = 0;
    int warncountsave = 0;

    wxFile f;
    wxString filename = wxFileName::CreateTempFileName("xLightsCheckSchedule") + ".txt";

    if (display) {
        f.Open(filename, wxFile::write);
        if (!f.IsOpened()) {
            spdlog::warn("Unable to create results file for Check Schedule. Aborted.");
            wxMessageBox(_("Unable to create results file for Check Schedule. Aborted."), _("Error"));
            return;
        }
    }

    LogAndWrite(f, "Checking schedule.");
    wxDatagramSocket* testSocket;
    wxIPV4address addr;
    if (GetForceLocalIP() != "") {
        LogAndWrite(f, "Forced local IP address." + GetForceLocalIP());
        addr.Hostname(GetForceLocalIP());
        testSocket = new wxDatagramSocket(addr, wxSOCKET_NOWAIT);
    } else {
        addr.AnyAddress();
        testSocket = new wxDatagramSocket(addr, wxSOCKET_NOWAIT);
        addr.Hostname(wxGetFullHostName());
        if (addr.IPAddress() == "255.255.255.255") {
            addr.Hostname(wxGetHostName());
        }
    }

    LogAndWrite(f, "");
    LogAndWrite(f, "Full host name: " + wxGetFullHostName().ToStdString());
    LogAndWrite(f, "IP Address we are outputting data from: " + addr.IPAddress().ToStdString());
    LogAndWrite(f, "If your PC has multiple network connections (such as wired and wireless) this should be the IP Address of the adapter your controllers are connected to. If it isn't, your controllers may not receive output data.");
    LogAndWrite(f, "If you are experiencing this problem you may need to set the local IP address to use.");

    if (testSocket == nullptr || !testSocket->IsOk() || testSocket->Error()) {
        wxString msg("    ERR: Cannot create socket on IP address '");
        msg += addr.IPAddress();
        msg += "'. Is the network connected?    ";
        if (testSocket != nullptr && testSocket->IsOk()) {
            msg = msg + wxString::Format("Error %d : ", testSocket->LastError()) + DecodeIPError(testSocket->LastError());
        }
        LogAndWrite(f, msg.ToStdString());
        errcount++;
    }

    if (testSocket != nullptr) {
        delete testSocket;
    }

    errcountsave = errcount;
    warncountsave = warncount;

    // Missing networks file
    LogAndWrite(f, "");
    LogAndWrite(f, "Missing networks file");

    wxString file = GetShowDir() + "/" + _outputManager->GetNetworksFileName();

    if (!wxFile::Exists(file)) {
        wxString msg = wxString::Format("    ERR: %s not found. It should be here '%s'.", _outputManager->GetNetworksFileName(), file);
        LogAndWrite(f, msg.ToStdString());
        errcount++;
    }

    if (errcount + warncount == errcountsave + warncountsave) {
        LogAndWrite(f, "    No problems found");
    }
    errcountsave = errcount;
    warncountsave = warncount;

    // xlights and xschedule show directories match
    LogAndWrite(f, "");
    LogAndWrite(f, "xSchedule show directory matches xLights");

    std::string xlsd = xLightsShowDir();
    std::string xssd = xScheduleShowDir();

    if (xlsd != "" && xssd != "" && !IsSameFolder(xlsd, xssd)) {
        wxString msg = wxString::Format("    ERR: xLights show directory %s does not match xSchedule show directory %s.", xlsd.c_str(), xssd.c_str());
        LogAndWrite(f, msg.ToStdString());
        errcount++;
    }

    if (errcount + warncount == errcountsave + warncountsave) {
        LogAndWrite(f, "    No problems found");
    }
    errcountsave = errcount;
    warncountsave = warncount;

    LogAndWrite(f, "");
    LogAndWrite(f, "Inactive Outputs");

    // Check for inactive outputs
    for (const auto& it : _outputManager->GetControllers()) {
        if (!it->IsActive()) {
            wxString msg = wxString::Format("    WARN: Inactive controller %s:%s:%s.",
                                            it->GetName().c_str(), it->GetColumn1Label().c_str(), it->GetColumn2Label().c_str());
            LogAndWrite(f, msg.ToStdString());
            warncount++;
        }
    }

    if (errcount + warncount == errcountsave + warncountsave) {
        LogAndWrite(f, "    No problems found");
    }
    errcountsave = errcount;
    warncountsave = warncount;

    // multiple outputs to same universe and same IP
    LogAndWrite(f, "");
    LogAndWrite(f, "Multiple outputs sending to same destination");

    std::list<std::string> used;
    auto outputs = _outputManager->GetAllOutputs();
    for (auto n = outputs.begin(); n != outputs.end(); ++n) {
        if ((*n)->IsIpOutput()) {
            std::string usedval = (*n)->GetIP() + "|" + (*n)->GetUniverseString();

            if (std::find(used.begin(), used.end(), usedval) != used.end()) {
                wxString msg = wxString::Format("    ERR: Multiple outputs being sent to the same controller (%s) and universe %s.", (*n)->GetIP().c_str(), (*n)->GetUniverseString().c_str());
                LogAndWrite(f, msg.ToStdString());
                errcount++;
            } else {
                used.push_back(usedval);
            }
        } else if ((*n)->IsSerialOutput()) {
            if (std::find(used.begin(), used.end(), (*n)->GetCommPort()) != used.end()) {
                wxString msg = wxString::Format("    ERR: Multiple outputs being sent to the same comm port %s %s.", (*n)->GetType().c_str(), (*n)->GetCommPort().c_str());
                LogAndWrite(f, msg.ToStdString());
                errcount++;
            } else {
                used.push_back((*n)->GetCommPort());
            }
        }
    }

    if (errcount + warncount == errcountsave + warncountsave) {
        LogAndWrite(f, "    No problems found");
    }
    errcountsave = errcount;
    warncountsave = warncount;

    // duplicate playlist names
    LogAndWrite(f, "");
    LogAndWrite(f, "Duplicate playlist names");

    for (auto n = _playLists.begin(); n != _playLists.end(); ++n) {
        auto n1 = n;
        ++n1;

        while (n1 != _playLists.end()) {
            if ((*n1)->GetNameNoTime() == (*n)->GetNameNoTime()) {
                wxString msg = wxString::Format("    ERR: Multiple PlayLists named '%s'. Commands which rely on playlist name may pick up the wrong one.", (*n)->GetNameNoTime().c_str());
                LogAndWrite(f, msg.ToStdString());
                errcount++;
            }

            ++n1;
        }
    }

    if (errcount + warncount == errcountsave + warncountsave) {
        LogAndWrite(f, "    No problems found");
    }
    errcountsave = errcount;
    warncountsave = warncount;

    // Duplicate step names within a playlist
    LogAndWrite(f, "");
    LogAndWrite(f, "Duplicate step names within a playlist");

    for (auto n = _playLists.begin(); n != _playLists.end(); ++n) {
        auto steps = (*n)->GetSteps();
        for (auto s = steps.begin(); s != steps.end(); ++s) {
            auto s1 = s;
            ++s1;

            while (s1 != steps.end()) {
                if ((*s1)->GetNameNoTime() == (*s)->GetNameNoTime()) {
                    wxString msg = wxString::Format("    ERR: Multiple playlists steps named '%s' exist in playlist '%s'. Commands which rely on step name may pick up the wrong one.", (*s)->GetNameNoTime().c_str(), (*n)->GetNameNoTime().c_str());
                    LogAndWrite(f, msg.ToStdString());
                    errcount++;
                }

                ++s1;
            }
        }
    }

    if (errcount + warncount == errcountsave + warncountsave) {
        LogAndWrite(f, "    No problems found");
    }
    errcountsave = errcount;
    warncountsave = warncount;

    // Duplicate schedule names within a playlist
    LogAndWrite(f, "");
    LogAndWrite(f, "Duplicate schedule names within a playlist");

    for (auto n = _playLists.begin(); n != _playLists.end(); ++n) {
        auto scheds = (*n)->GetSchedules();
        for (auto s = scheds.begin(); s != scheds.end(); ++s) {
            auto s1 = s;
            ++s1;

            while (s1 != scheds.end()) {
                if ((*s1)->GetName() == (*s)->GetName()) {
                    wxString msg = wxString::Format("    ERR: Multiple playlists schedules named '%s' exist in playlist '%s'. Commands which rely on schedule name may pick up the wrong one.", (*s)->GetName().c_str(), (*n)->GetNameNoTime().c_str());
                    LogAndWrite(f, msg.ToStdString());
                    errcount++;
                }

                ++s1;
            }
        }
    }

    if (errcount + warncount == errcountsave + warncountsave) {
        LogAndWrite(f, "    No problems found");
    }
    errcountsave = errcount;
    warncountsave = warncount;

    // Empty Playlists
    LogAndWrite(f, "");
    LogAndWrite(f, "Empty playlists");

    for (auto n = _playLists.begin(); n != _playLists.end(); ++n) {
        if ((*n)->GetSteps().size() == 0) {
            wxString msg = wxString::Format("    WARN: Playlist '%s' has no steps.", (*n)->GetNameNoTime().c_str());
            LogAndWrite(f, msg.ToStdString());
            warncount++;
        }
    }

    if (errcount + warncount == errcountsave + warncountsave) {
        LogAndWrite(f, "    No problems found");
    }
    errcountsave = errcount;
    warncountsave = warncount;

    // Empty Steps
    LogAndWrite(f, "");
    LogAndWrite(f, "Empty steps");

    for (auto n = _playLists.begin(); n != _playLists.end(); ++n) {
        auto steps = (*n)->GetSteps();
        for (auto s = steps.begin(); s != steps.end(); ++s) {
            if ((*s)->GetItems().size() == 0) {
                wxString msg = wxString::Format("    WARN: Playlist '%s' has step '%s' with no items.", (*n)->GetNameNoTime().c_str(), (*s)->GetNameNoTime().c_str());
                LogAndWrite(f, msg.ToStdString());
                warncount++;
            }
        }
    }

    if (errcount + warncount == errcountsave + warncountsave) {
        LogAndWrite(f, "    No problems found");
    }
    errcountsave = errcount;
    warncountsave = warncount;

    // Song#:MM:SS timecode sends the number of the step as the hours
    if (_syncManager->IsMaster(SYNCMODE::MIDIMASTER) && _scheduleOptions->IsUseStepMMSSTimecodeFormat()) {
        LogAndWrite(f, "");
        LogAndWrite(f, "Steps that Song#:MM:SS MIDI timecode has no room for");

        for (const auto& it : _playLists) {
            long number = 0;
            for (const auto& s : it->GetSteps()) {
                if (s->GetBaseTimeCodeTime() < 0 && !StepTimecode::FitsMIDI(number, _scheduleOptions->GetMIDITimecodeOffset())) {
                    LogAndWrite(f, "    WARN: Playlist '" + it->GetNameNoTime() + "' step '" + s->GetNameNoTime() + "' (number " + std::to_string(number + 1) + "): MIDI timecode remotes show another step from here on. Use Art-Net timecode, or a playlist with fewer steps.");
                    warncount++;
                    break;
                }
                ++number;
            }
        }

        if (errcount + warncount == errcountsave + warncountsave) {
            LogAndWrite(f, "    No problems found");
        }
        errcountsave = errcount;
        warncountsave = warncount;
    }

    // Multiple FSEQ in one step
    LogAndWrite(f, "");
    LogAndWrite(f, "Steps with multiple FSEQs");

    for (auto n = _playLists.begin(); n != _playLists.end(); ++n) {
        auto steps = (*n)->GetSteps();
        for (auto s = steps.begin(); s != steps.end(); ++s) {
            int fseqcount = 0;

            auto items = (*s)->GetItems();

            for (auto i = items.begin(); i != items.end(); ++i) {
                if (wxString((*i)->GetTitle()).Contains("FSEQ")) {
                    fseqcount++;
                }
            }

            if (fseqcount > 1) {
                wxString msg = wxString::Format("    WARN: Playlist '%s' has step '%s' with more than one FSEQ item.", (*n)->GetNameNoTime().c_str(), (*s)->GetNameNoTime().c_str());
                LogAndWrite(f, msg.ToStdString());
                warncount++;
            }
        }
    }

    if (errcount + warncount == errcountsave + warncountsave) {
        LogAndWrite(f, "    No problems found");
    }
    errcountsave = errcount;
    warncountsave = warncount;

    // FSEQ files with wrong number of channels
    LogAndWrite(f, "");
    long totalChannels = _outputManager->GetTotalChannels();
    std::string title = wxString::Format("FSEQs without %ld channels", totalChannels).ToStdString();
    LogAndWrite(f, title);
    totalChannels = roundTo4(totalChannels);

    for (auto n = _playLists.begin(); n != _playLists.end(); ++n) {
        auto steps = (*n)->GetSteps();
        for (auto s = steps.begin(); s != steps.end(); ++s) {
            auto items = (*s)->GetItems();

            for (auto i = items.begin(); i != items.end(); ++i) {
                if (wxString((*i)->GetTitle()).Contains("FSEQ")) {
                    long ch = roundTo4((*i)->GetFSEQChannels());
                    if (ch < totalChannels) {
                        wxString msg = wxString::Format("    ERR: Playlist '%s' has step '%s' with FSEQ item %s with %ld channels when it should be %ld channels.",
                                                        (*n)->GetNameNoTime().c_str(),
                                                        (*s)->GetNameNoTime().c_str(),
                                                        (*i)->GetNameNoTime().c_str(),
                                                        ch,
                                                        totalChannels);
                        LogAndWrite(f, msg.ToStdString());
                        errcount++;
                    } else if (ch > totalChannels) {
                        wxString msg = wxString::Format("    WARN: Playlist '%s' has step '%s' with FSEQ item %s with %ld channels when only %ld channels are configured to be sent out.",
                                                        (*n)->GetNameNoTime().c_str(),
                                                        (*s)->GetNameNoTime().c_str(),
                                                        (*i)->GetNameNoTime().c_str(),
                                                        ch,
                                                        totalChannels);
                        LogAndWrite(f, msg.ToStdString());
                        warncount++;
                    }
                }
            }
        }
    }

    if (errcount + warncount == errcountsave + warncountsave) {
        LogAndWrite(f, "    No problems found");
    }
    errcountsave = errcount;
    warncountsave = warncount;

    // Sequence files that are shorter than their header says
    LogAndWrite(f, "");
    LogAndWrite(f, "Incomplete sequence files");

    for (const auto& pl : _playLists) {
        std::list<PlayListStep*> steps = pl->GetSteps();
        for (const auto& s : pl->GetEverySteps()) steps.push_back(s);
        for (const auto& s : steps) {
            for (const auto& i : s->GetItems()) {
                std::string file;
                if (auto fseq = dynamic_cast<PlayListItemFSEQ*>(i); fseq != nullptr) file = fseq->GetFSEQFileName();
                if (auto video = dynamic_cast<PlayListItemFSEQVideo*>(i); video != nullptr) file = video->GetFSEQFileName();
                if (auto eseq = dynamic_cast<PlayListItemESEQ*>(i); eseq != nullptr) file = eseq->GetESEQFileName();
                if (file == "") continue;
                if (const FseqCheck check = FseqCheck::File(file); check.IsCut()) {
                    LogAndWrite(f, "    ERR: Playlist '" + pl->GetNameNoTime() + "' has step '" + s->GetNameNoTime() + "' with '" + file + "': " + check.Describe());
                    errcount++;
                }
            }
        }
    }

    if (errcount + warncount == errcountsave + warncountsave) {
        LogAndWrite(f, "    No problems found");
    }
    errcountsave = errcount;
    warncountsave = warncount;

    // Multiple Audio in one step
    LogAndWrite(f, "");
    LogAndWrite(f, "Steps with multiple audio");

    for (auto n = _playLists.begin(); n != _playLists.end(); ++n) {
        auto steps = (*n)->GetSteps();
        for (auto s = steps.begin(); s != steps.end(); ++s) {
            int audiocount = 0;

            auto items = (*s)->GetItems();

            for (auto i = items.begin(); i != items.end(); ++i) {
                if ((*i)->GetTitle() == "Audio" ||
                    ((*i)->GetTitle() == "FSEQ" && ((PlayListItemFSEQ*)(*i))->GetAudioFilename() != "") ||
                    ((*i)->GetTitle() == "FSEQ & Video" && ((PlayListItemFSEQVideo*)(*i))->GetAudioFilename() != "")) {
                    audiocount++;
                }
            }

            if (audiocount > 1) {
                wxString msg = wxString::Format("    WARN: Playlist '%s' has step '%s' with more than one item playing audio.", (*n)->GetNameNoTime().c_str(), (*s)->GetNameNoTime().c_str());
                LogAndWrite(f, msg.ToStdString());
                warncount++;
            }
        }
    }

    if (errcount + warncount == errcountsave + warncountsave) {
        LogAndWrite(f, "    No problems found");
    }
    errcountsave = errcount;
    warncountsave = warncount;

    // Excessive video in one step
    LogAndWrite(f, "");
    LogAndWrite(f, "Steps with many videos");

    for (auto n = _playLists.begin(); n != _playLists.end(); ++n) {
        auto steps = (*n)->GetSteps();
        for (auto s = steps.begin(); s != steps.end(); ++s) {
            int videocount = 0;

            auto items = (*s)->GetItems();

            for (auto i = items.begin(); i != items.end(); ++i) {
                if (wxString((*i)->GetTitle()).Contains("Video")) {
                    videocount++;
                }
            }

            if (videocount > 3) {
                wxString msg = wxString::Format("    WARN: Playlist '%s' has step '%s' with more than 3 videos ... this can cause performance issues.", (*n)->GetNameNoTime().c_str(), (*s)->GetNameNoTime().c_str());
                LogAndWrite(f, msg.ToStdString());
                warncount++;
            }
        }
    }

    if (errcount + warncount == errcountsave + warncountsave) {
        LogAndWrite(f, "    No problems found");
    }
    errcountsave = errcount;
    warncountsave = warncount;

    // Duplicate matrix names
    LogAndWrite(f, "");
    LogAndWrite(f, "Duplicate matrix names");

    used.clear();
    auto m = GetOptions()->GetMatrices();
    for (auto n = m->begin(); n != m->end(); ++n) {
        if (std::find(used.begin(), used.end(), (*n)->GetName()) == used.end()) {
            used.push_back((*n)->GetName());
        } else {
            wxString msg = wxString::Format("    ERR: Duplicate matrix '%s'.", (*n)->GetName().c_str());
            LogAndWrite(f, msg.ToStdString());
            errcount++;
        }
    }

    if (errcount + warncount == errcountsave + warncountsave) {
        LogAndWrite(f, "    No problems found");
    }
    errcountsave = errcount;
    warncountsave = warncount;

    // Matrices greater than available channels
    LogAndWrite(f, "");
    LogAndWrite(f, "Matrices greater than available channels");

    m = GetOptions()->GetMatrices();
    for (auto n = m->begin(); n != m->end(); ++n) {
        const long lastChannel = (*n)->GetStartChannelAsNumber() + (long)(*n)->GetChannels() - 1;
        if (lastChannel > (long)_outputManager->GetTotalChannels()) {
            wxString msg = wxString::Format("    ERR: Matrix '%s' is meant to finish at channel %ld but last available channel is %ld.", (*n)->GetName().c_str(), lastChannel, (long)_outputManager->GetTotalChannels());
            LogAndWrite(f, msg.ToStdString());
            errcount++;
        }
    }

    if (errcount + warncount == errcountsave + warncountsave) {
        LogAndWrite(f, "    No problems found");
    }
    errcountsave = errcount;
    warncountsave = warncount;

    // Matrices whose start channel can't be worked out
    LogAndWrite(f, "");
    LogAndWrite(f, "Matrices without a start channel");

    for (const auto& it : *GetOptions()->GetMatrices()) {
        if (it->GetStartChannelAsNumber() < 1) {
            LogAndWrite(f, "    ERR: Matrix '" + it->GetName() + "' starts at '" + it->GetStartChannel() + "', which can't be worked out, so nothing is shown on it. Check the controller or model in xLights, or type in the start channel.");
            errcount++;
        }
    }
    {
        std::optional<RGBEffects> effects; // the layout can be large: only read when it is needed
        for (const auto& it : *GetOptions()->GetVirtualMatrices()) {
            // one made from a model takes the model's start channel each time it starts
            const wxXmlNode* model = nullptr;
            if (it->GetFromModel() != "") {
                if (!effects) effects.emplace();
                model = effects->GetModel(it->GetFromModel());
            }
            const std::string start = model == nullptr ? it->GetStartChannel() : effects->GetStartChannel(model);
            if (_outputManager->DecodeStartChannel(start) < 1) {
                LogAndWrite(f, "    ERR: Virtual Matrix '" + it->GetName() + "' starts at '" + start + "', which can't be worked out, so nothing is shown in it. Check the controller or model in xLights, or type in the start channel.");
                errcount++;
            }
        }
    }

    if (errcount + warncount == errcountsave + warncountsave) {
        LogAndWrite(f, "    No problems found");
    }
    errcountsave = errcount;
    warncountsave = warncount;

    // Virtual Matrices greater than available channels
    LogAndWrite(f, "");
    LogAndWrite(f, "Virtual matrices greater than available channels");

    auto vm = GetOptions()->GetVirtualMatrices();
    for (auto n = vm->begin(); n != vm->end(); ++n) {
        if ((*n)->GetStartChannelAsNumber() + (*n)->GetChannels() - 1 > (size_t)_outputManager->GetTotalChannels()) {
            wxString msg = wxString::Format("    ERR: Virtual Matrix '%s' is meant to finish at channel %ld but last available channel is %ld.", (*n)->GetName().c_str(), (long)((*n)->GetStartChannelAsNumber() + (*n)->GetChannels() - 1), (long)_outputManager->GetTotalChannels());
            LogAndWrite(f, msg.ToStdString());
            errcount++;
        }
    }

    if (errcount + warncount == errcountsave + warncountsave) {
        LogAndWrite(f, "    No problems found");
    }
    errcountsave = errcount;
    warncountsave = warncount;

    // Duplicate virtual matrix names
    LogAndWrite(f, "");
    LogAndWrite(f, "Duplicate virtual matrix names");

    used.clear();
    vm = GetOptions()->GetVirtualMatrices();
    for (auto n = vm->begin(); n != vm->end(); ++n) {
        if (std::find(used.begin(), used.end(), (*n)->GetName()) == used.end()) {
            used.push_back((*n)->GetName());
        } else {
            wxString msg = wxString::Format("    ERR: Duplicate virtual matrix '%s'.", (*n)->GetName().c_str());
            LogAndWrite(f, msg.ToStdString());
            errcount++;
        }
    }

    if (errcount + warncount == errcountsave + warncountsave) {
        LogAndWrite(f, "    No problems found");
    }
    errcountsave = errcount;
    warncountsave = warncount;

    // Output processing present
    LogAndWrite(f, "");
    LogAndWrite(f, "Output processing present");

    if (_outputProcessing.size() > 0) {
        wxString msg = wxString::Format("    WARN: %d Output Processes present. This would explain why xSchedule output looks different to xlights output.", (int)_outputProcessing.size());
        LogAndWrite(f, msg.ToStdString());
        warncount++;
    }

    if (errcount + warncount == errcountsave + warncountsave) {
        LogAndWrite(f, "    No problems found");
    }
    errcountsave = errcount;
    warncountsave = warncount;

    // Multiple schedules with the same priority
    LogAndWrite(f, "");
    LogAndWrite(f, "Multiple schedules with the same priority");

    std::vector<int> priorities;
    priorities.resize(20);

    for (auto n = _playLists.begin(); n != _playLists.end(); ++n) {
        auto scheds = (*n)->GetSchedules();
        for (auto s = scheds.begin(); s != scheds.end(); ++s) {
            priorities[(*s)->GetPriority()]++;
        }
    }

    for (uint32_t i = 0; i < 20; ++i) {
        if (priorities[i] > 1) {
            wxString msg = wxString::Format("    WARN: More than one schedule has priority %u. If these trigger at the same time then it is not certain which we will choose.", i);
            LogAndWrite(f, msg.ToStdString());
            warncount++;
        }
    }

    if (errcount + warncount == errcountsave + warncountsave) {
        LogAndWrite(f, "    No problems found");
    }
    errcountsave = errcount;
    warncountsave = warncount;

    // No web password
    LogAndWrite(f, "");
    LogAndWrite(f, "No password set on website");

    if (_scheduleOptions->GetPassword() == "") {
        wxString msg = wxString::Format("    WARN: Website does not have a password set.");
        LogAndWrite(f, msg.ToStdString());
        warncount++;
    }

    if (errcount + warncount == errcountsave + warncountsave) {
        LogAndWrite(f, "    No problems found");
    }
    errcountsave = errcount;
    warncountsave = warncount;

    // Non standard web port
    LogAndWrite(f, "");
    LogAndWrite(f, "Non standard web port");

    if (_scheduleOptions->GetWebServerPort() != 80) {
        wxString msg = wxString::Format("    WARN: Website is listening on a non standard port %d.", _scheduleOptions->GetWebServerPort());
        LogAndWrite(f, msg.ToStdString());
        warncount++;
    }

    if (errcount + warncount == errcountsave + warncountsave) {
        LogAndWrite(f, "    No problems found");
    }
    errcountsave = errcount;
    warncountsave = warncount;

    // API Only mode
    LogAndWrite(f, "");
    LogAndWrite(f, "Web in API only mode");

    if (_scheduleOptions->GetAPIOnly()) {
        wxString msg = wxString::Format("    WARN: Website is listening only for API calls. It will not allow connection from a browser.");
        LogAndWrite(f, msg.ToStdString());
        warncount++;
    }

    if (errcount + warncount == errcountsave + warncountsave) {
        LogAndWrite(f, "    No problems found");
    }
    errcountsave = errcount;
    warncountsave = warncount;

    // Web server folder blank
    LogAndWrite(f, "");
    LogAndWrite(f, "Web server folder blank");

    if (_scheduleOptions->GetWWWRoot() == "") {
        wxString msg = wxString::Format("    ERR: Website folder is set to blank.");
        LogAndWrite(f, msg.ToStdString());
        errcount++;
    }

    if (errcount + warncount == errcountsave + warncountsave) {
        LogAndWrite(f, "    No problems found");
    }
    errcountsave = errcount;
    warncountsave = warncount;

    // Missing index.html
    LogAndWrite(f, "");
    LogAndWrite(f, "Missing index.html");

    wxString d;
#ifdef __WXMSW__
    d = wxFileName(wxStandardPaths::Get().GetExecutablePath()).GetPath();
#elif __LINUX__
    d = wxStandardPaths::Get().GetDataDir();
    if (!wxDir::Exists(d)) {
        d = wxFileName(wxStandardPaths::Get().GetExecutablePath()).GetPath();
    }
#else
    d = wxStandardPaths::Get().GetResourcesDir();
#endif

    file = d + "/" + _scheduleOptions->GetWWWRoot() + "/index.html";

    if (_scheduleOptions->GetWWWRoot() != "" && !wxFile::Exists(file)) {
        wxString msg = wxString::Format("    ERR: index.html not found. It should be here '%s'.", file);
        LogAndWrite(f, msg.ToStdString());
        errcount++;
    }

    if (errcount + warncount == errcountsave + warncountsave) {
        LogAndWrite(f, "    No problems found");
    }
    errcountsave = errcount;
    warncountsave = warncount;

    // Missing referenced files
    LogAndWrite(f, "");
    LogAndWrite(f, "Missing referenced files");

    for (auto n = _playLists.begin(); n != _playLists.end(); ++n) {
        auto steps = (*n)->GetSteps();
        for (auto s = steps.begin(); s != steps.end(); ++s) {
            auto items = (*s)->GetItems();

            for (auto i = items.begin(); i != items.end(); ++i) {
                auto missing = (*i)->GetMissingFiles();

                for (auto ff = missing.begin(); ff != missing.end(); ++ff) {
                    wxString msg = wxString::Format("    ERR: Playlist '%s' step '%s' item '%s' references file '%s' which does not exist.", (*n)->GetNameNoTime().c_str(), (*s)->GetNameNoTime().c_str(), (*i)->GetNameNoTime().c_str(), ff->c_str());
                    LogAndWrite(f, msg.ToStdString());
                    errcount++;

                    for (size_t j = 0; j < ff->length(); ++j) {
                        if (ff->at(j) < 32) {
                            msg = wxString::Format("    ERR: Playlist '%s' step '%s' item '%s' references file '%s' which contains illegal character 0x%x.", (*n)->GetNameNoTime().c_str(), (*s)->GetNameNoTime().c_str(), (*i)->GetNameNoTime().c_str(), ff->c_str(), (int)ff->at(j));
                            LogAndWrite(f, msg.ToStdString());
                            errcount++;
                        }
                    }
                }
            }
        }
    }

    if (errcount + warncount == errcountsave + warncountsave) {
        LogAndWrite(f, "    No problems found");
    }

    LogAndWrite(f, "");
    LogAndWrite(f, "Check schedule done.");
    LogAndWrite(f, wxString::Format("Errors: %d. Warnings: %d", errcount, warncount).ToStdString());

    if (f.IsOpened()) {
        f.Close();

        if (OpenTextFile(filename)) {
            spdlog::debug("Viewing xSchedule Check Schedule results {}.", filename.ToStdString());
        } else {
            spdlog::warn("Unable to view xSchedule Check Schedule results {}.", filename.ToStdString());
            wxMessageBox(_("Unable to show xSchedule Check Schedule results."), _("Error"));
        }
    }
}

void ScheduleManager::ImportxLightsSchedule(const std::string& filename) {
    wxFileName fn(filename);
    std::string base = fn.GetPath().ToStdString();

    wxXmlDocument doc;
    doc.Load(filename);

    if (doc.IsOk()) {
        for (wxXmlNode* n = doc.GetRoot()->GetChildren(); n != nullptr; n = n->GetNext()) {
            if (n->GetName() == "playlists") {
                for (wxXmlNode* n1 = n->GetChildren(); n1 != nullptr; n1 = n1->GetNext()) {
                    if (n1->GetName() == "playlist") {
                        std::string name = n1->GetAttribute("name", "").ToStdString();
                        PlayList* p = new PlayList();
                        p->SetName(name);
                        for (wxXmlNode* n2 = n1->GetChildren(); n2 != nullptr; n2 = n2->GetNext()) {
                            if (n2->GetName() == "listitem") {
                                std::string itemname = n2->GetAttribute("name", "").ToStdString();
                                int delay = wxAtoi(n2->GetAttribute("delay", "0"));
                                PlayListStep* step = new PlayListStep();
                                step->SetName(itemname);
                                std::string ext = wxFileName(itemname).GetExt().Lower().ToStdString();
                                if (PlayListItemAudio::IsAudio(ext)) {
                                    PlayListItemAudio* pli = new PlayListItemAudio();
                                    pli->SetAudioFile(base + "/" + itemname);
                                    pli->SetDelay(delay * 1000);
                                    step->AddItem(pli);
                                } else if (PlayListItemVideo::IsVideo(ext)) {
                                    PlayListItemVideo* pli = new PlayListItemVideo(_scheduleOptions);
                                    pli->SetVideoFile(base + "/" + itemname);
                                    pli->SetDelay(delay * 1000);
                                    step->AddItem(pli);
                                } else if (ext == "fseq") {
                                    PlayListItemFSEQ* pli = new PlayListItemFSEQ(_outputManager);
                                    pli->SetFSEQFileName(base + "/" + itemname);
                                    pli->SetDelay(delay * 1000);
                                    step->AddItem(pli);
                                }
                                p->AddStep(step, p->GetSteps().size());
                            }
                        }
                        AddPlayList(p);
                    }
                }
            }
        }
    } else {
        spdlog::error("Invalid xLights schedule file.");
        wxMessageBox("Invalid xLights schedule file.");
    }
}

bool ScheduleManager::DoXyzzy(const wxString& command, const wxString& parameters, wxString& result, const wxString& referenceIn) {
    _lastXyzzyCommand = wxDateTime::Now();
    // the reference comes from the request and is returned in the JSON results
    const wxString reference = wxString::FromUTF8(JSONEscape(referenceIn.ToStdString(wxConvUTF8)));

    if (command == "highscore") {
        Xyzzy::GetHighScoreJSON(result, reference);
        return true;
    } else if (command == "highscore2") {
        Xyzzy2::GetHighScoreJSON(result, reference);
        return true;
    }

    if (_xyzzy == nullptr) {
        if (command.EndsWith("2")) {
            _xyzzy = new Xyzzy2();
        } else {
            _xyzzy = new Xyzzy();
        }
        wxCommandEvent event(EVT_SCHEDULECHANGED);
        wxPostEvent(wxGetApp().GetTopWindow(), event);
    }

    if (_xyzzy != nullptr) {
        wxString c = command;
        if (c.EndsWith("2"))
            c = c.SubString(0, c.Length() - 2);

        if (c == "initialise") {
            _xyzzy->Initialise(parameters, result, reference, _outputManager);
        } else if (c == "close") {
            // clear the screen
            _xyzzy->DrawBlack(_buffer, _outputManager->GetTotalChannels());

            _xyzzy->Close(result, reference);
            delete _xyzzy;
            _xyzzy = nullptr;

            wxCommandEvent event(EVT_SCHEDULECHANGED);
            wxPostEvent(wxGetApp().GetTopWindow(), event);
        } else {
            _xyzzy->Action(c, parameters, result, reference);
        }

        if (_xyzzy != nullptr && !_xyzzy->IsOk()) {
            delete _xyzzy;
            _xyzzy = nullptr;
        }
    } else {
        return false;
    }

    return true;
}

void ScheduleManager::GetXyzzyStatus(wxString& result) {
    if (_xyzzy != nullptr) {
        _xyzzy->Action("q", "", result, "");
    }
}

PixelData::PixelData(size_t startChannel, const wxString& data, APPLYMETHOD blendMode) {
    _data = nullptr;
    _startChannel = startChannel;
    _blendMode = blendMode;

    ExtractData(data);
}

PixelData::PixelData(size_t startChannel, size_t channels, const wxColor& c, APPLYMETHOD blendMode) {
    _startChannel = startChannel;
    _blendMode = blendMode;
    _size = channels;
    _data = (uint8_t*)malloc(_size);
    if (_data == nullptr) {
        _size = 0;
    }

    SetColor(c, blendMode);
}

void PixelData::SetColor(const wxColor& c, APPLYMETHOD blendMode) {
    _blendMode = blendMode;
    if (_data == nullptr) {
        return;
    }
    size_t size3 = (_size / 3) * 3;

    for (size_t i = 0; i < size3; i += 3) {
        _data[i] = c.Red();
        _data[i + 1] = c.Green();
        _data[i + 2] = c.Blue();
    }

    // handle weird channel counts
    if (_size > size3) {
        _data[size3] = c.Red();
        if (_size > size3 + 1) {
            _data[size3 + 1] = c.Green();
        }
    }
}

PixelData::~PixelData() {
    if (_data != nullptr) {
        free(_data);
    }
}

void PixelData::Set(uint8_t* buffer, size_t size) {
    if (_data != nullptr) {
        Blend(buffer, size, _data, _size, _blendMode, _startChannel - 1);
    }
}

void PixelData::ExtractData(const wxString& data) {
    std::vector<unsigned char> dout;
    base64_decode(data, dout);
    _size = dout.size();

    if (_data != nullptr) {
        free(_data);
    }
    _data = (uint8_t*)malloc(_size);
    if (_data == nullptr) {
        _size = 0;
    } else {
        for (size_t i = 0; i < _size; ++i) {
            *(_data + i) = dout[i];
        }
    }
}

void PixelData::SetData(const wxString& data, APPLYMETHOD blendMode) {
    _blendMode = blendMode;

    ExtractData(data);
}

bool ScheduleManager::DoText(PlayListItemText* pliText, const wxString& text, const wxString& properties) {
    bool valid = true;

    if (pliText == nullptr)
        return false;

    pliText->SetText(text);

    wxArrayString p = wxSplit(properties, '|');

    for (auto it = p.begin(); it != p.end(); ++it) {
        wxArrayString pv = wxSplit(*it, '=');

        if (pv.size() == 2) {
            wxString pvl = pv[0].Lower();

            if (pvl == "color" || pvl == "colour") {
                wxColour c(pv[1]);
                pliText->SetColour(c);
            } else if (pvl == "blendmode") {
                pliText->SetBlendMode(pv[1]);
            } else if (pvl == "speed") {
                pliText->SetSpeed(wxAtoi(pv[1]));
            } else if (pvl == "orientation") {
                pliText->SetOrientation(pv[1]);
            } else if (pvl == "movement") {
                pliText->SetMovement(pv[1]);
            } else if (pvl == "font") {
                wxFont font;
                font.SetNativeFontInfoUserDesc(pv[1]);
                auto f = wxTheFontList->FindOrCreateFont(font.GetPointSize(), font.GetFamily(), font.GetStyle(), font.GetWeight(), font.GetUnderlined(), font.GetFaceName(), font.GetEncoding());
                pliText->SetFont(f);
            } else if (pvl == "x") {
                pliText->SetX(wxAtoi(pv[1]));
            } else if (pvl == "y") {
                pliText->SetY(wxAtoi(pv[1]));
            } else {
                valid = false;
            }
        } else {
            valid = false;
        }
    }

    return valid;
}

void ScheduleManager::StartVirtualMatrices() {
    auto v = GetOptions()->GetVirtualMatrices();

    for (auto it = v->begin(); it != v->end(); ++it) {
        (*it)->Start();
    }
}

void ScheduleManager::StopVirtualMatrices() {
    auto v = GetOptions()->GetVirtualMatrices();

    for (auto it = v->begin(); it != v->end(); ++it) {
        (*it)->Stop();
    }
}

std::string ScheduleManager::FindStepForFSEQ(const std::string& fseq) const {

    for (auto it : _playLists) {
        PlayListStep* pls = it->GetStepWithFSEQ(fseq);

        if (pls != nullptr) {
            return pls->GetNameNoTime();
        }
    }

    spdlog::debug("No step with fseq file '{}' found.", fseq);
    return "";
}

std::string ScheduleManager::FindStepForTiming(const std::string& timingName) const {
    // more than one step may have the item: the one that is playing comes first
    PlayList* pl = GetRunningPlayList();
    if (pl != nullptr) {
        PlayListStep* pls = pl->GetRunningStep();
        size_t ms;
        PlayListItem* ts = pls != nullptr ? pls->GetTimeSource(ms) : nullptr;
        if (ts == nullptr || ts->GetNameNoTime() != timingName) {
            pls = pl->GetStepWithTimingName(timingName);
        }
        if (pls != nullptr) {
            return pls->GetNameNoTime();
        }
    }

    for (const auto& it : _playLists) {
        PlayListStep* pls = it->GetStepWithTimingName(timingName);
        if (pls != nullptr) {
            return pls->GetNameNoTime();
        }
    }

    spdlog::debug("No step with timing item '{}' found.", timingName);
    return "";
}

// The step a sync with this name plays: looked for in the same order as DoSync and StartStep do
PlayListStep* ScheduleManager::FindStepForSync(const std::string& stepName) const {
    PlayList* pl = GetRunningPlayList();
    if (pl != nullptr) {
        PlayListStep* pls = pl->GetRunningStep();
        if (pls == nullptr || pls->GetNameNoTime() != stepName) {
            pls = pl->GetStep(stepName);
        }
        if (pls != nullptr) {
            return pls;
        }
    }

    for (const auto& it : _playLists) {
        PlayListStep* pls = it->GetStep(stepName);
        if (pls != nullptr) {
            return pls;
        }
    }
    return nullptr;
}

void ScheduleManager::StartStep(const std::string stepName) {
    // find this step and run it
    PlayList* pl = GetRunningPlayList();
    PlayListStep* pls = nullptr;
    if (pl != nullptr) {
        pls = pl->GetStep(stepName);
        StopPlayList(pl, false);
    }

    if (pls == nullptr) {
        for (auto it = _playLists.begin(); it != _playLists.end(); ++it) {
            pls = (*it)->GetStep(stepName);

            if (pls != nullptr) {
                pl = *it;
                break;
            }
        }
    }

    if (pl != nullptr && pls != nullptr) {
        spdlog::debug("... Starting {} {}.", pl->GetNameNoTime(), pls->GetNameNoTime());

        size_t rate = 0;
        PlayPlayList(pl, rate, false, pls->GetNameNoTime(), true);

        if (_overrideMS != 0) {
            rate = _overrideMS;
        }

        wxCommandEvent event1(EVT_FRAMEMS);
        event1.SetInt(rate);
        wxPostEvent(wxGetApp().GetTopWindow(), event1);

        wxCommandEvent event2(EVT_SCHEDULECHANGED);
        wxPostEvent(wxGetApp().GetTopWindow(), event2);
    }
}

PlayListItem* ScheduleManager::FindRunProcessNamed(const std::string& item) const {
    PlayListItem* pli = nullptr;

    for (auto it = _playLists.begin(); it != _playLists.end(); ++it) {
        pli = (*it)->FindRunProcessNamed(item);

        if (pli != nullptr)
            break;
    }

    return pli;
}

PlayListStep* ScheduleManager::GetStepContainingPlayListItem(wxUint32 id) const {
    PlayListStep* pls = nullptr;

    for (auto it = _playLists.begin(); it != _playLists.end(); ++it) {
        pls = (*it)->GetStepContainingPlayListItem(id);

        if (pls != nullptr)
            break;
    }

    return pls;
}

std::string ScheduleManager::DecodePlayList(const std::string& playlistparameter) {
    if (wxString(playlistparameter).Lower().StartsWith("id:")) {
        wxUint32 id = wxAtoi(wxString(playlistparameter).Mid(3));
        auto p = GetPlayList(id);
        if (p != nullptr) {
            return p->GetNameNoTime();
        }
        return "";
    }
    return playlistparameter;
}

std::string ScheduleManager::DecodeStep(const std::string& stepparameter) {
    if (wxString(stepparameter).Lower().StartsWith("id:")) {
        wxUint32 id = wxAtoi(wxString(stepparameter).Mid(3));
        return PlayListStep::GetStepNameWithId(id);
    }

    return stepparameter;
}

std::string ScheduleManager::DecodeSchedule(const std::string& scheduleparameter) {
    if (wxString(scheduleparameter).Lower().StartsWith("id:")) {
        wxUint32 id = wxAtoi(wxString(scheduleparameter).Mid(3));
        for (auto it = _playLists.begin(); it != _playLists.end(); ++it) {
            auto s = (*it)->GetSchedule(id);
            if (s != nullptr) {
                return s->GetName();
            }
        }

        return "";
    }

    return scheduleparameter;
}

std::string ScheduleManager::DecodeItem(const std::string& itemparameter) {
    if (wxString(itemparameter).Lower().StartsWith("id:")) {
        wxUint32 id = wxAtoi(wxString(itemparameter).Mid(3));
        for (auto it = _playLists.begin(); it != _playLists.end(); ++it) {
            auto i = (*it)->GetItem(id);
            if (i != nullptr) {
                return i->GetNameNoTime();
            }
        }

        return "";
    }

    return itemparameter;
}

std::string ScheduleManager::DecodeButton(const std::string& buttonlabelparameter) {
    if (wxString(buttonlabelparameter).Lower().StartsWith("id:")) {
        wxUint32 id = wxAtoi(wxString(buttonlabelparameter).Mid(3));
        auto b = _scheduleOptions->GetButton(id);
        if (b != nullptr) {
            return b->GetLabel();
        }
        return "";
    }
    return buttonlabelparameter;
}

std::string ScheduleManager::xLightsShowDir() {
    return ReadXLightsSetting("LastDir");
}

std::string ScheduleManager::xScheduleShowDir() {
    wxString showDir = "";

    wxConfigBase* config = wxConfigBase::Get();
    if (config != nullptr) {
        config->Read(_("SchedulerLastDir"), &showDir);
    }

    return showDir.ToStdString();
}

bool ScheduleManager::IsTest() const {
    return _testMode;
}

void ScheduleManager::TestFrame(uint8_t* buffer, long totalChannels, long msec) {
    if (GetOptions() == nullptr || GetOptions()->GetTestOptions() == nullptr || totalChannels == 0)
        return;

    auto mode = GetOptions()->GetTestOptions()->GetModeCode();
    auto interval = GetOptions()->GetTestOptions()->GetInterval();
    auto level1 = GetOptions()->GetTestOptions()->GetLevel1();
    auto level2 = GetOptions()->GetTestOptions()->GetLevel2();
    if (interval < 1) {
        interval = 1; // the interval comes from the show file, the dialog or the web API; never divide by zero
    }
    long start = 0;
    long end = totalChannels - 1;
    if (GetOptions()->GetTestOptions()->HasBounds()) {
        GetOptions()->GetTestOptions()->GetBounds(start, end);
        // model bounds come from the stashed model list, which need not match this show's outputs
        start = std::max(start, 0L);
        end = std::min(end, totalChannels - 1);
        if (start > end) {
            return;
        }
    }

    if (mode == TESTMODE::TEST_ALTERNATE) {
        auto v1 = level1;
        auto v2 = level2;
        int pos = msec % (2 * interval);
        if (pos >= interval) {
            v1 = level2;
            v2 = level1;
        }
        for (size_t i = (size_t)start; i <= (size_t)end; ++i) {
            if (i % 2 == 0) {
                buffer[i] = v1;
            } else {
                buffer[i] = v2;
            }
        }
    } else if (mode == TESTMODE::TEST_LEVEL1) {
        memset(&buffer[start], level1, end - start + 1);
    } else {
        uint8_t a = level2;
        uint8_t b = level2;
        uint8_t c = level2;
        if (mode == TESTMODE::TEST_A_B_C) {
            int pos = msec % (3 * interval);
            if (pos < interval) {
                a = level1;
            } else if (pos < 2 * interval) {
                b = level1;
            } else {
                c = level1;
            }
        } else if (mode == TESTMODE::TEST_A_B_C_ALL) {
            int pos = msec % (4 * interval);
            if (pos < interval) {
                a = level1;
            } else if (pos < 2 * interval) {
                b = level1;
            } else if (pos < 3 * interval) {
                c = level1;
            } else {
                a = level1;
                b = level1;
                c = level1;
            }
        } else if (mode == TESTMODE::TEST_A_B_C_ALL_NONE) {
            int pos = msec % (5 * interval);
            if (pos < interval) {
                a = level1;
            } else if (pos < 2 * interval) {
                b = level1;
            } else if (pos < 3 * interval) {
                c = level1;
            } else if (pos < 4 * interval) {
                a = level1;
                b = level1;
                c = level1;
            }
        } else if (mode == TESTMODE::TEST_A) {
            a = level1;
        } else if (mode == TESTMODE::TEST_B) {
            b = level1;
        } else if (mode == TESTMODE::TEST_C) {
            c = level1;
        }
        const uint8_t abc[3] = { a, b, c };
        for (size_t i = (size_t)start; i <= (size_t)end; ++i) {
            buffer[i] = abc[(i - (size_t)start) % 3];
        }
    }
}

void ScheduleManager::SetForceLocalIP(const std::string& forceLocalIP) {
    wxConfigBase* config = wxConfigBase::Get();
    config->Write("xLightsLocalIP", wxString(forceLocalIP));

    // output that is already open keeps its address until it is restarted, which Options asks for
    _localIPOverride.Set(*_outputManager, forceLocalIP);
}

std::string ScheduleManager::GetForceLocalIP() const {
    wxConfigBase* config = wxConfigBase::Get();
    wxString localIP;
    config->Read(_("xLightsLocalIP"), &localIP, "");
    if (localIP != "") {
        if (ip_utils::IsValidLocalIP(localIP.ToStdString())) {
            spdlog::info("Forcing output via {}.", localIP.ToStdString());
        } else {
            spdlog::warn("Forcing output via {} IGNORED as the IP does not exist on this machine at this time.", localIP.ToStdString());
        }
    }
    return localIP;
}


