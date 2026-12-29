/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "ListenerManager.h"
#include <wx/wx.h>
#include "../RemoteSync.h"
#include "../ScheduleManager.h"
#include "../ScheduleOptions.h"
#include "../StepTimecode.h"
#include <log.h>
#include "EventBase.h"
#include "EventSerial.h"
#include "EventLor.h"
#include "ListenerE131.h"
#include "ListenerFPP.h"
#include "ListenerCSVFPP.h"
#include "ListenerMIDI.h"
#include "ListenerMQTT.h"
#include "ListenerSerial.h"
#include "ListenerSMPTE.h"
#include "ListenerLor.h"
#include "ListenerARTNet.h"
#include "ListenerOSC.h"
#include "EventMIDI.h"
#include "EventMQTT.h"
#include "EventE131.h"
#include "EventARTNet.h"
#include "../PlayList/PlayList.h"
#include "../PlayList/PlayListStep.h"

#include <algorithm>
#include <vector>

wxDEFINE_EVENT(EVT_MIDI, wxCommandEvent);

ListenerManager::ListenerManager(ScheduleManager* scheduleManager) :
    _sync(0),
    _stop(false),
    _pause(false),
    _scheduleManager(scheduleManager),
    _notifyScan(nullptr)
{
    StartListeners(scheduleManager->GetForceLocalIP());
}

std::string ListenerManager::Describe() const
{
    std::string res;
    for (const auto& it : _listeners) {
        if (!res.empty()) res += ", ";
        res += it->GetType() + (it->IsOk() ? " ok" : " not running");
    }
    return res.empty() ? "none" : res;
}

ListenerBase* ListenerManager::GetSyncListener() const
{
    switch (_sync)
    {
    case 1:
        return GetListener("FPP");
    case 5:
        return GetListener("MIDI");
    case 7:
        return GetListener("SMPTE");
    case 3:
        return GetListener("ARTNet");
    case 6:
        return GetListener("FPP CSV");
    case 2:
        return GetListener("OSC");
    default:
        break;
    }
    return nullptr;
}

// -1 when none is chosen
int ListenerManager::GetTimecodeMIDIDeviceId() const
{
    const wxString device = _scheduleManager->GetOptions()->GetMIDITimecodeDevice();
    return device == "" ? -1 : wxAtoi(device.AfterLast(' '));
}

// Whether the settings a listener was started with have changed since, so that it has to make way for a new one
bool ListenerManager::HasNewSettings(ListenerBase* listener, const std::string& localIP) const
{
    auto* options = _scheduleManager->GetOptions();
    const std::string type = listener->GetType();

    if ((type == "E131" || type == "ARTNet" || type == "FPP CSV" || type == "OSC") && listener->GetLocalIP() != localIP) {
        return true;
    }
    if (type == "OSC") {
        return !((ListenerOSC*)listener)->GetOptions().IsSameForRemote(*options->GetOSCOptions());
    }
#if !defined(SKIP_SMPTE)
    if (type == "SMPTE") {
        auto* l = (ListenerSMPTE*)listener;
        return l->GetMode() != options->GetSMPTEMode() || l->GetDevice() != options->GetSMPTEDevice();
    }
#endif
    if (type == "MQTT") {
        // events with the same broker share a connection, which has the login of the first one
        auto* l = (ListenerMQTT*)listener;
        for (auto it : *options->GetEvents()) {
            auto* e = dynamic_cast<EventMQTT*>(it);
            if (e != nullptr && e->GetBrokerIP() == l->GetBrokerIP() && e->GetBrokerPort() == l->GetBrokerPort()) {
                return !l->HasLogin(e->GetUsername(), e->GetPassword(), e->GetClientId());
            }
        }
    }
    return false;
}

void ListenerManager::StartListeners(const std::string& localIP)
{
    UpdateEventFilter();

    auto it = _listeners.begin();
    while (it != _listeners.end())
    {
        if (HasNewSettings(*it, localIP))
        {
            ListenerBase* l = *it;
            spdlog::info("{} listener starts again with changed settings.", l->GetType());
            l->Stop();
            _listeners.erase(it++);
            delete l;
        }
        else if ((*it)->GetType() == "E131")
        {
            ListenerE131* l = (ListenerE131*)(*it);
            bool found = false;
            for (auto it2 : *_scheduleManager->GetOptions()->GetEvents())
            {
                if (it2->GetType() == "E131")
                {
                    found = true;
                }
            }
            if (!found)
            {
                l->Stop();
                _listeners.erase(it++);
                delete l;
            }
            else
            {
                ++it;
            }
        }
        else if ((*it)->GetType() == "Serial")
        {
            ListenerSerial* l = (ListenerSerial*)(*it);
            bool found = false;
            for (auto it2 : *_scheduleManager->GetOptions()->GetEvents())
            {
                if (it2->GetType() == "Serial" && l->GetCommPort() == ((EventSerial*)it2)->GetCommPort())
                {
                    if (l->GetSpeed() == ((EventSerial*)it2)->GetSpeed() &&
                        l->GetProtocol() == ((EventSerial*)it2)->GetProtocol())
                    {
                        found = true;
                    }
                }
            }
            if (!found)
            {
                l->Stop();
                _listeners.erase(it++);
                delete l;
            }
            else
            {
                ++it;
            }
        }
        else if ((*it)->GetType() == "LOR")
        {
            ListenerLor* l = (ListenerLor*)(*it);
            bool found = false;
            for (auto it2 : *_scheduleManager->GetOptions()->GetEvents())
            {
                if (it2->GetType() == "LOR" && l->GetCommPort() == ((EventLor*)it2)->GetCommPort())
                {
                    if (l->GetSpeed() == ((EventLor*)it2)->GetSpeed() &&
                        l->GetProtocol() == ((EventLor*)it2)->GetProtocol())
                    {
                        found = true;
                    }
                }
            }
            if (!found)
            {
                l->Stop();
                _listeners.erase(it++);
                delete l;
            }
            else
            {
                ++it;
            }
        }
        else if ((*it)->GetType() == "MIDI")
        {
            if (_notifyScan != nullptr || (_sync == 5 && ((ListenerMIDI*)(*it))->GetDeviceId() == GetTimecodeMIDIDeviceId()))
            {
                ++it;
            }
            else
            {
                ListenerMIDI* l = (ListenerMIDI*)(*it);
                bool found = false;
                for (auto it2 : *_scheduleManager->GetOptions()->GetEvents())
                {
                    if (it2->GetType() == "MIDI" && ((EventMIDI*)it2)->GetDeviceId() == l->GetDeviceId())
                    {
                        found = true;
                    }
                }
                if (!found)
                {
                    l->Stop();
                    _listeners.erase(it++);
                    delete l;
                }
                else
                {
                    ++it;
                }
            }
        }
#if !defined(SKIP_SMPTE)
        else if ((*it)->GetType() == "SMPTE")
        {
            if (_sync == 7)
            {
                ++it;
            }
            else
            {
                ListenerSMPTE* l = (ListenerSMPTE*)(*it);
                bool found = false;
                for (auto it2 : *_scheduleManager->GetOptions()->GetEvents())
                {
                    if (it2->GetType() == "SMPTE")
                    {
                        found = true;
                    }
                }
                if (!found)
                {
                    l->Stop();
                    _listeners.erase(it++);
                    delete l;
                }
                else
                {
                    ++it;
                }
            }
        }
#endif
        else if ((*it)->GetType() == "MQTT")
        {
            ListenerMQTT* l = (ListenerMQTT*)(*it);
            bool found = false;
            for (auto it2 : *_scheduleManager->GetOptions()->GetEvents())
            {
                if (it2->GetType() == "MQTT" && l->GetBrokerIP() == ((EventMQTT*)it2)->GetBrokerIP() && l->GetBrokerPort() == ((EventMQTT*)it2)->GetBrokerPort())
                {
                    found = true;
                }
            }
            if (!found)
            {
                l->Stop();
                _listeners.erase(it++);
                delete l;
            }
            else
            {
                ++it;
            }
        }
        else if ((*it)->GetType() == "ARTNet" || (*it)->GetType() == "ARTNetTrigger")
        {
            if (_sync == 3)
            {
                ++it;
            }
            else
            {
                ListenerARTNet* l = (ListenerARTNet*)(*it);
                bool found = false;
                for (auto it2 : *_scheduleManager->GetOptions()->GetEvents())
                {
                    if (it2->GetType() == "ARTNet" || it2->GetType() == "ARTNetTrigger")
                    {
                        found = true;
                    }
                }
                if (!found)
                {
                    l->Stop();
                    _listeners.erase(it++);
                    delete l;
                }
                else
                {
                    ++it;
                }
            }
        }
        else if ((*it)->GetType() == "FPP")
        {
            if (_sync == 1)
            {
                ++it;
            }
            else
            {
                ListenerFPP* l = (ListenerFPP*)(*it);
                bool found = false;
                for (auto it2 : *_scheduleManager->GetOptions()->GetEvents())
                {
                    if (it2->GetType() == "FPP" || it2->GetType() == "FPPCommandPreset")
                    {
                        found = true;
                    }
                }
                if (!found)
                {
                    l->Stop();
                    _listeners.erase(it++);
                    delete l;
                }
                else
                {
                    ++it;
                }
            }
        }
        else if ((*it)->GetType() == "FPP CSV")
        {
            if (_sync == 6)
            {
                ++it;
            }
            else
            {
                ListenerCSVFPP* l = (ListenerCSVFPP*)(*it);
                bool found = false;
                for (auto it2 : *_scheduleManager->GetOptions()->GetEvents())
                {
                    if (it2->GetType() == "FPP CSV")
                    {
                        found = true;
                    }
                }
                if (!found)
                {
                    l->Stop();
                    _listeners.erase(it++);
                    delete l;
                }
                else
                {
                    ++it;
                }
            }
        }
        else if ((*it)->GetType() == "OSC")
        {
            if (_sync == 2)
            {
                ++it;
            }
            else
            {
                ListenerOSC* l = (ListenerOSC*)(*it);
                bool found = false;
                for (auto it2 : *_scheduleManager->GetOptions()->GetEvents())
                {
                    if (it2->GetType() == "OSC")
                    {
                        found = true;
                    }
                }
                if (!found)
                {
                    l->Stop();
                    _listeners.erase(it++);
                    delete l;
                }
                else
                {
                    ++it;
                }
            }
        }
    }

    bool update_lor_unit_ids = false;
    // the FPP listeners are recreated once per call, not once per FPP event
    bool fppRecreated = false;
    bool fppCSVRecreated = false;

    for (auto it3 : *_scheduleManager->GetOptions()->GetEvents())
    {
        if (it3->GetType() == "E131")
        {
            ListenerE131* pl = nullptr;
            bool e131Exists = false;
            for (auto it2 : _listeners)
            {
                if (it2->GetType() == "E131")
                {
                    pl = dynamic_cast<ListenerE131*>(it2);
                    e131Exists = true;
                    break;
                }
            }

            if (!e131Exists)
            {
                _listeners.push_back(new ListenerE131(this, localIP));
                _listeners.back()->Start();
                pl = dynamic_cast<ListenerE131*>(_listeners.back());
            }

            if (pl != nullptr) {
                EventE131* e = dynamic_cast<EventE131*>(it3);
                if (e != nullptr) {
                    pl->AddMulticast(e->GetUniverse());
                }
            }
        }
        else if (it3->GetType() == "ARTNet" || it3->GetType() == "ARTNetTrigger")
        {
            bool artnetExists = false;
            for (auto it2 : _listeners)
            {
                if (it2->GetType() == "ARTNet")
                {
                    artnetExists = true;
                    break;
                }
            }

            if (!artnetExists)
            {
                _listeners.push_back(new ListenerARTNet(this, localIP));
                _listeners.back()->Start();
            }
        }
        else if (it3->GetType() == "FPP" || it3->GetType()== "FPPCommandPreset")
        {
            ListenerBase* current = nullptr;
            bool fppExists = false;
            for (auto it2 : _listeners)
            {
                if (it2->GetType() == "FPP")
                {
                    current = it2;
                    fppExists = true;
                    break;
                }
            }

            if (!fppExists)
            {
                _listeners.push_back(new ListenerFPP(this, localIP));
                _listeners.back()->Start();
                fppRecreated = true;
            }
            else if (!fppRecreated)
            {
                fppRecreated = true;
                // because FPP binds to the type of sync packet it sees (broadcast/multicast/unicast) we need to delete and recreate to ensure it can pick up anything new
                current->Stop();
                _listeners.erase(std::find(_listeners.begin(), _listeners.end(), current));
                delete current;
                _listeners.push_back(new ListenerFPP(this, localIP));
                _listeners.back()->Start();
            }
        }
        else if (it3->GetType() == "FPP CSV")
        {
            ListenerBase* current = nullptr;
            bool fppExists = false;
            for (auto it2 : _listeners)
            {
                if (it2->GetType() == "FPP CSV")
                {
                    current = it2;
                    fppExists = true;
                    break;
                }
            }

            if (!fppExists)
            {
                _listeners.push_back(new ListenerCSVFPP(this, localIP));
                _listeners.back()->Start();
                fppCSVRecreated = true;
            }
            else if (!fppCSVRecreated)
            {
                fppCSVRecreated = true;
                // because FPP binds to the type of sync packet it sees (broadcast/multicast/unicast) we need to delete and recreate to ensure it can pick up anything new
                current->Stop();
                _listeners.erase(std::find(_listeners.begin(), _listeners.end(), current));
                delete current;
                _listeners.push_back(new ListenerCSVFPP(this, localIP));
                _listeners.back()->Start();
            }
        }
        else if (it3->GetType() == "Serial")
        {
            EventSerial* e = (EventSerial*)it3;
            bool portExists = false;
            for (auto it2 : _listeners)
            {
                if (it2->GetType() == "Serial" && ((ListenerSerial*)it2)->GetCommPort() == e->GetCommPort())
                {
                    portExists = true;
                    break;
                }
            }

            if (!portExists)
            {
                _listeners.push_back(new ListenerSerial(this, e->GetCommPort(), e->GetSerialConfig(), e->GetSpeed(), e->GetProtocol()));
                _listeners.back()->Start();
            }
        }
        else if (it3->GetType() == "LOR")
        {
            EventLor* e = (EventLor*)it3;
            bool portExists = false;
            for (auto& it2 : _listeners)
            {
                if (it2->GetType() == "LOR" && ((ListenerLor*)it2)->GetCommPort() == e->GetCommPort())
                {
                    portExists = true;
                    ((ListenerLor*)it2)->AddNewUnitId(e->GetUnitId());
                    update_lor_unit_ids = true;
                    break;
                }
            }

            if (!portExists)
            {
                _listeners.push_back(new ListenerLor(this, e->GetCommPort(), e->GetSerialConfig(), e->GetSpeed(), e->GetProtocol(), e->GetUnitIdString()));
                _listeners.back()->Start();
                ((ListenerLor*)(_listeners.back()))->AddNewUnitId(e->GetUnitId());
                update_lor_unit_ids = true;
            }
        }
        else if (it3->GetType() == "MIDI")
        {
            EventMIDI* e = (EventMIDI*)it3;
            bool midiExists = false;
            for (auto it2 : _listeners)
            {
                if (it2->GetType() == "MIDI" && e->GetDeviceId() == ((ListenerMIDI*)it2)->GetDeviceId())
                {
                    midiExists = true;
                    break;
                }
            }

            if (!midiExists && e->GetDeviceId() >= 0)
            {
                _listeners.push_back(new ListenerMIDI(e->GetDeviceId(), this));
                _listeners.back()->Start();
            }
        }
        // No SMPTPE as there are no events
        else if (it3->GetType() == "MQTT")
        {
            EventMQTT* e = (EventMQTT*)it3;
            bool portExists = false;
            for (auto it2 : _listeners)
            {
                if (it2->GetType() == "MQTT" && ((ListenerMQTT*)it2)->GetBrokerIP() == e->GetBrokerIP() && ((ListenerMQTT*)it2)->GetBrokerPort() == e->GetBrokerPort())
                {
                    portExists = true;
                    break;
                }
            }

            if (!portExists)
            {
                _listeners.push_back(new ListenerMQTT(this, e->GetBrokerIP(), e->GetBrokerPort(), e->GetUsername(), e->GetPassword(), e->GetClientId()));
                _listeners.back()->Start();
            }
        }
        else if (it3->GetType() == "OSC")
        {
            bool oscExists = false;
            for (auto it2 : _listeners)
            {
                if (it2->GetType() == "OSC")
                {
                    oscExists = true;
                    break;
                }
            }

            if (!oscExists)
            {
                _listeners.push_back(new ListenerOSC(this, localIP, *_scheduleManager->GetOptions()->GetOSCOptions()));
                _listeners.back()->Start();
            }
        }
        else if (it3->GetType() == "Data")
        {
            // No listener required
        }
        else
        {
            wxASSERT(false);
        }
    }

    // need to tell LOR listeners to update Unit Ids they need to poll
    if (update_lor_unit_ids)
    {
        for (auto& it2 : _listeners)
        {
            if (it2->GetType() == "LOR")
            {
                ((ListenerLor*)it2)->EndUnitIdList();
            }
        }
    }

    // all the topics of a broker at once, so that a listener knows which ones have gone
    for (auto& it2 : _listeners)
    {
        if (it2->GetType() == "MQTT")
        {
            auto* l = (ListenerMQTT*)it2;
            std::list<std::string> topics;
            for (auto it3 : *_scheduleManager->GetOptions()->GetEvents())
            {
                auto* e = dynamic_cast<EventMQTT*>(it3);
                if (e != nullptr && e->GetBrokerIP() == l->GetBrokerIP() && e->GetBrokerPort() == l->GetBrokerPort())
                {
                    topics.push_back(e->GetTopic());
                }
            }
            l->Subscribe(topics);
        }
    }

    if (_sync == 1)
    {
        bool fppExists = false;
        for (auto it2 : _listeners)
        {
            if (it2->GetType() == "FPP")
            {
                fppExists = true;
                break;
            }
        }

        if (!fppExists)
        {
            _listeners.push_back(new ListenerFPP(this, localIP));
            _listeners.back()->Start();
        }
    }
    else if (_sync == 2)
    {
        bool oscExists = false;
        for (auto it2 : _listeners)
        {
            if (it2->GetType() == "OSC")
            {
                oscExists = true;
                break;
            }
        }

        if (!oscExists)
        {
            _listeners.push_back(new ListenerOSC(this, localIP, *_scheduleManager->GetOptions()->GetOSCOptions()));
            _listeners.back()->Start();
        }
    }
    else if (_sync == 3)
    {
        bool artnetExists = false;
        for (auto it2 : _listeners)
        {
            if (it2->GetType() == "ARTNet")
            {
                artnetExists = true;
                break;
            }
        }

        if (!artnetExists)
        {
            _listeners.push_back(new ListenerARTNet(this, localIP));
            _listeners.back()->Start();
        }
    }
    else if (_sync == 5)
    {
        const int devid = GetTimecodeMIDIDeviceId();
        bool midiExists = false;
        for (auto it2 : _listeners)
        {
            if (it2->GetType() == "MIDI" && ((ListenerMIDI*)it2)->GetDeviceId() == devid)
            {
                midiExists = true;
                break;
            }
        }

        if (!midiExists)
        {
            if (devid >= 0)
            {
                _listeners.push_back(new ListenerMIDI(devid, this));
                _listeners.back()->Start();
            }
            else                 {
                spdlog::error("No midi timecode device specified.");
            }
        }
    }
    else if (_sync == 6)
    {
        bool fppExists = false;
        for (auto it2 : _listeners)
        {
            if (it2->GetType() == "FPP CSV")
            {
                fppExists = true;
                break;
            }
        }

        if (!fppExists)
        {
            _listeners.push_back(new ListenerCSVFPP(this, localIP));
            _listeners.back()->Start();
        }
    }
#if !defined(SKIP_SMPTE)
    else if (_sync == 7)
    {
        int mode = _scheduleManager->GetOptions()->GetSMPTEMode();
        bool smpteExists = false;
        for (auto it2 : _listeners)
        {
            if (it2->GetType() == "SMPTE")
            {
                smpteExists = true;
                break;
            }
        }

        if (!smpteExists)
        {
            _listeners.push_back(new ListenerSMPTE(mode, this, _scheduleManager->GetOptions()->GetSMPTEDevice()));
            _listeners.back()->Start();
        }
    }
#endif
}

void ListenerManager::SetRemoteOSC()
{
    _sync = 2;
    StartListeners(_scheduleManager->GetForceLocalIP());
}

void ListenerManager::SetRemoteFPP()
{
    _sync = 1;
    StartListeners(_scheduleManager->GetForceLocalIP());
}

void ListenerManager::SetRemoteCSVFPP()
{
    _sync = 6;
    StartListeners(_scheduleManager->GetForceLocalIP());
}

void ListenerManager::SetRemoteMIDI()
{
    _sync = 5;
    StartListeners(_scheduleManager->GetForceLocalIP());
}

void ListenerManager::SetRemoteSMPTE()
{
    _sync = 7;
    StartListeners(_scheduleManager->GetForceLocalIP());
}

void ListenerManager::SetRemoteNone()
{
    _sync = 0;
    StartListeners(_scheduleManager->GetForceLocalIP());
}

void ListenerManager::SetRemoteArtNet()
{
    _sync = 3;
    StartListeners(_scheduleManager->GetForceLocalIP());
}

void ListenerManager::MidiRedirect(wxWindow* notify, int deviceId)
{
    if (notify == nullptr && _notifyScan == nullptr)
    {
        // nothing to do
    }
    else if (notify == nullptr && _notifyScan != nullptr)
    {
        _notifyScan = nullptr;
        // this will stop the MIDI if it isnt meant to be running
        StartListeners(_scheduleManager->GetForceLocalIP());
    }
    else if (_notifyScan == nullptr && notify != nullptr)
    {
        _notifyScan = notify;
        bool found = false;
        for (auto it : _listeners)
        {
            if (it->GetType() == "MIDI" && ((ListenerMIDI*)it)->GetDeviceId() == deviceId)
            {
                found = true;
                break;
            }
        }

        if (!found)
        {
            ListenerMIDI* lm = new ListenerMIDI(deviceId, this);
            _listeners.push_back(lm);
            lm->Start();
        }
    }
    else
    {
        wxASSERT(false);
    }
}

int ListenerManager::Sync(const std::string& filename, long ms, const std::string& type, long stepIndex)
{
    if (!_stop) {
        RunOnMainThread([this, filename, ms, type, stepIndex]() {
            DoSync(filename, ms, type, stepIndex);
        });
    }
    return _lastFrameMS;
}

void ListenerManager::SyncOSCStep(const std::string& stepName, const std::string& timingName, long ms, int32_t frame, float progress, const std::string& type)
{
    if (!_stop) {
        RunOnMainThread([this, stepName, timingName, ms, frame, progress, type]() {
            if (_stop) return;

            std::string step = stepName;
            long position = ms;
            if (_sync == 2) {
                if (step.empty()) {
                    step = _scheduleManager->FindStepForTiming(timingName);
                    // Not a timing item here: go on with the name as it is. It may be a step's name. If not, what plays
                    // stops, as for an unknown step name: OSC has no stop, so the old song would play on.
                    if (step.empty()) step = timingName;
                }
                if (progress >= 0 || frame >= 0) {
                    PlayListStep* pls = _scheduleManager->FindStepForSync(step);
                    if (progress >= 0) {
                        position = RemoteSync::PositionForProgress(progress, pls != nullptr ? pls->GetLengthMS() : RemoteSync::UNKNOWN_STEP_LENGTH_MS);
                    } else {
                        position = RemoteSync::PositionForFrame(frame, pls != nullptr ? pls->GetFrameMS() : RemoteSync::UNKNOWN_STEP_FRAME_MS);
                    }
                }
            }
            DoSync(step, position, type, NO_STEP);
        });
    }
}

void ListenerManager::DoSync(const std::string& filename, long ms, const std::string& type, long stepIndex)
{
    if (_stop) return;

    if (stepIndex != NO_STEP) {
        if (stepIndex < 0) return; // before the first step

        // the step's start time comes from the running playlist, which only the main thread may read. With none running
        // ScheduleManager::DoSync starts the first playlist.
        PlayList* pl = _scheduleManager->GetRunningPlayList();
        if (pl == nullptr) {
            const auto playLists = _scheduleManager->GetPlayLists();
            if (!playLists.empty()) pl = playLists.front();
        }
        if (pl != nullptr) {
            ms += pl->GetStepStartTimeMS((size_t)stepIndex);
        }
    }

    if ((_sync == 1 && type == "FPP") || (_sync == 6 && type == "FPP CSV"))
    {
        const std::string step = filename.empty() ? std::string() : _scheduleManager->FindStepForFSEQ(filename);
        if (RemoteSync::FollowsFPPSync(filename, step, ms)) {
            _lastFrameMS = _scheduleManager->Sync(step, ms);
        }
    }
    else if ((_sync == 3 && type == "ARTNet") ||
        (_sync == 2 && type == "OSC") ||
        (_sync == 5 && type == "MIDI") ||
        (_sync == 7 && type == "SMPTE"))
    {
		if (RemoteSync::IsDue(filename, ms, _lastSyncStep, _lastSyncMS))
		{
			_lastFrameMS = _scheduleManager->Sync(filename, ms);
            _lastSyncMS = ms;
            _lastSyncStep = filename;
        }
    }
    else
    {
        _lastFrameMS = 50;
    }
}

long ListenerManager::GetStepMMSSIndex(int& hours) const
{
    if (!_scheduleManager->GetOptions()->IsUseStepMMSSTimecodeFormat()) {
        return NO_STEP;
    }

    // the hours are a step number; the step's start time is added in DoSync and the hours must not count as time
    long step = StepTimecode::StepForHours(hours, _scheduleManager->GetOptions()->GetMIDITimecodeOffset());
    hours = 0;
    return step;
}

ListenerBase* ListenerManager::GetListener(const std::string listener) const
{
    for (const auto& it : _listeners) {
        if (listener == it->GetType())
            return it;
    }
    return nullptr;
}

void ListenerManager::SetFrameMS(int frameMS)
{
    for (auto it: _listeners)
    {
        it->SetFrameMS(frameMS);
    }
}

ListenerManager::~ListenerManager()
{
    Stop();
    while (_listeners.size() > 0)
    {
        delete _listeners.back();
        _listeners.pop_back();
    }
}

void ListenerManager::RunOnMainThread(std::function<void()>&& fn)
{
    if (wxIsMainThread()) {
        fn();
    } else {
        _mainThreadHandler.CallAfter(std::move(fn));
    }
}

void ListenerManager::UpdateEventFilter()
{
    std::set<std::string> sources;
    std::map<std::string, std::set<int>> universes;
    for (const auto& it : *_scheduleManager->GetOptions()->GetEvents()) {
        sources.insert(it->GetType());
        if (it->IsUniverseProcess()) {
            if (auto e = dynamic_cast<EventE131*>(it); e != nullptr) {
                universes[it->GetType()].insert(e->GetUniverse());
            } else if (auto a = dynamic_cast<EventARTNet*>(it); a != nullptr) {
                universes[it->GetType()].insert(a->GetUniverse());
            } else {
                // a universe event we can't filter on: let everything for it through
                universes.erase(it->GetType());
            }
        }
    }

    std::lock_guard<std::mutex> lock(_eventFilterLock);
    _eventSources = std::move(sources);
    _eventUniverses = std::move(universes);
}

bool ListenerManager::IsWanted(const std::string& source) const
{
    if (_pause || _stop) return false;
    std::lock_guard<std::mutex> lock(_eventFilterLock);
    return _eventSources.find(source) != _eventSources.end();
}

bool ListenerManager::IsWanted(const std::string& source, int universe) const
{
    if (_pause || _stop) return false;
    std::lock_guard<std::mutex> lock(_eventFilterLock);
    if (_eventSources.find(source) == _eventSources.end()) return false;
    auto it = _eventUniverses.find(source);
    return it == _eventUniverses.end() || it->second.find(universe) != it->second.end();
}

// Pausing (while the Events dialog is open) drops whatever arrives, including calls already queued for the main
// thread: they check again when they run.
void ListenerManager::Pause(bool pause)
{
    wxASSERT(wxIsMainThread());
    _pause = pause;
}

void ListenerManager::ProcessFrame(uint8_t* buffer, long buffsize)
{
    // called from the frame loop, on the main thread
    wxASSERT(wxIsMainThread());
    if (_pause || _stop) return;

    // handle any data events
    for (auto& it : *_scheduleManager->GetOptions()->GetEvents())
    {
        if (it->IsFrameProcess())
        {
            it->Process(buffer, buffsize, _scheduleManager);
        }
    }
}

void ListenerManager::ProcessPacket(const std::string& source, int universe, uint8_t* buffer, long buffsize)
{
    if (!wxIsMainThread() && !IsWanted(source, universe)) return;

    std::vector<uint8_t> data(buffer, buffer + std::max(0L, buffsize));
    RunOnMainThread([this, source, universe, data = std::move(data)]() mutable {
        if (_pause || _stop) return;
        for (auto& it : *_scheduleManager->GetOptions()->GetEvents()) {
            if (it->GetType() == source) {
                it->Process(universe, data.data(), (long)data.size(), _scheduleManager);
            }
        }
    });
}

void ListenerManager::ProcessPacket(const std::string& source, const std::string& state, long buffsize)
{
    if (!wxIsMainThread() && !IsWanted(source)) return;

    RunOnMainThread([this, source, state]() {
        if (_pause || _stop) return;
        for (auto& it : *_scheduleManager->GetOptions()->GetEvents()) {
            if (it->GetType() == source) {
                it->Process(state, _scheduleManager);
            }
        }
    });
}

void ListenerManager::ProcessPacket(const std::string& source, int deviceId, uint8_t status, uint8_t channel, uint8_t data1, uint8_t data2)
{
    // a MIDI event panel scanning for a message (see MidiRedirect) wants everything
    if (!wxIsMainThread() && _notifyScan == nullptr && !IsWanted(source)) return;
    if (_stop) return;

    RunOnMainThread([this, source, deviceId, status, channel, data1, data2]() {
        DoProcessPacket(source, deviceId, status, channel, data1, data2);
    });
}

void ListenerManager::DoProcessPacket(const std::string& source, int deviceId, uint8_t status, uint8_t channel, uint8_t data1, uint8_t data2)
{
    if (_stop) return;

    if (_notifyScan != nullptr && source == "MIDI")
    {
        wxCommandEvent event(EVT_MIDI);
        int value = (((int)status & 0xF0) << 24) +
            (((int)channel & 0x0F) << 16) +
            ((int)data1 << 8) +
            (int)data2;
        event.SetInt(value);
        wxPostEvent(_notifyScan.load(), event);
        return;
    }

    if (_pause) return;

    for (auto& it : *_scheduleManager->GetOptions()->GetEvents())
    {
        if (it->GetType() == source)
        {
            if (source == "MIDI")
            {
                if (((EventMIDI*)it)->GetDeviceId() == deviceId)
                {
                    it->Process(status, channel, data1, data2, _scheduleManager);
                }
            }
            else
            {
                it->Process(status, channel, data1, data2, _scheduleManager);
            }
        }
    }
}

void ListenerManager::ProcessPacket(const std::string& source, const std::string& commPort, uint8_t* buffer, long buffsize, int subtype)
{
    if (!wxIsMainThread() && !IsWanted(source)) return;

    std::vector<uint8_t> data(buffer, buffer + std::max(0L, buffsize));
    RunOnMainThread([this, source, commPort, subtype, data = std::move(data)]() mutable {
        if (_pause || _stop) return;
        for (auto& it : *_scheduleManager->GetOptions()->GetEvents()) {
            if ((it->GetType() == source) && (subtype == it->GetSubType())) {
                it->Process(commPort, data.data(), (long)data.size(), _scheduleManager);
            }
        }
    });
}

void ListenerManager::ProcessPacket(const std::string& source, const std::string& id)
{
    if (!wxIsMainThread() && !IsWanted(source)) return;

    RunOnMainThread([this, source, id]() {
        if (_pause || _stop) return;
        for (auto& it : *_scheduleManager->GetOptions()->GetEvents()) {
            if (it->GetType() == source) {
                it->Process(id, _scheduleManager);
            }
        }
    });
}

void ListenerManager::ProcessPacket(const std::string& source, const std::string& path, const std::string& p1, const std::string& p2, const std::string& p3)
{
    if (!wxIsMainThread() && !IsWanted(source)) return;

    RunOnMainThread([this, source, path, p1, p2, p3]() {
        if (_pause || _stop) return;
        for (auto& it : *_scheduleManager->GetOptions()->GetEvents()) {
            if (it->GetType() == source) {
                it->Process(path, p1, p2, p3, _scheduleManager);
            }
        }
    });
}

void ListenerManager::ProcessPacket(const std::string& source, bool result, const std::string& ip, const std::string& name)
{
    if (!wxIsMainThread() && !IsWanted(source)) return;

    RunOnMainThread([this, source, result, ip, name]() {
        if (_pause || _stop) return;
        for (auto& it : *_scheduleManager->GetOptions()->GetEvents()) {
            if (it->GetType() == source) {
                it->Process(result, ip, name, _scheduleManager);
            }
        }
    });
}

void ListenerManager::ProcessPacket(const std::string& source, const std::string& topic, const std::string& data)
{
    if (!wxIsMainThread() && !IsWanted(source)) return;

    RunOnMainThread([this, source, topic, data]() {
        if (_pause || _stop) return;
        for (auto& it : *_scheduleManager->GetOptions()->GetEvents()) {
            if (it->GetType() == source) {
                it->Process(topic, data, _scheduleManager);
            }
        }
    });
}

void ListenerManager::Stop()
{
    _stop = true;
    for (auto& it : _listeners)
    {
        it->Stop();
    }
}
