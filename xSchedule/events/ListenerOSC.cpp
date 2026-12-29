/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "ListenerOSC.h"
#include "ListenerManager.h"
#include "../xlights/src-core/utils/UtilFunctions.h"
#include "../xlights/src-ui-wx/shared/utils/wxUtilities.h"
#include "../xlights/src-core/outputs/IPOutput.h"
#include "../OSCPacket.h"

#include <wx/socket.h>

#include <log.h>

ListenerOSC::ListenerOSC(ListenerManager* listenerManager, const std::string& localIP, const OSCOptions& options) :
    ListenerBase(listenerManager, localIP), _options(options) {
    _frameMS = 50;
    _socket = nullptr;
}

void ListenerOSC::Start() {
    spdlog::debug("OSC listener starting.");
    _thread = new ListenerThread(this, _localIP);
}

void ListenerOSC::Stop() {
    
    if (!_stop) {
        spdlog::debug("OSC listener stopping.");
        // the socket belongs to the listener thread, which checks for a stop every STOP_CHECK_MS
        if (_thread != nullptr) {
            _stop = true;
            _thread->Stop();
            _thread->Delete();
            delete _thread;
            _thread = nullptr;
        }
    }
}

void ListenerOSC::StartProcess(const std::string& localIP) {
    wxIPV4address localaddr;
    if (localIP == "") {
        localaddr.AnyAddress();
    } else {
        localaddr.Hostname(localIP);
    }
    int port = _options.GetClientPort();
    localaddr.Service(port);

    // wxSOCKET_BLOCK: the socket belongs to this thread alone. Without it the main thread's event loop watches it too.
    _socket = new wxDatagramSocket(localaddr, wxSOCKET_BLOCK | wxSOCKET_BROADCAST);
    if (_socket == nullptr) {
        spdlog::error("Error opening datagram for OSC reception on port {}. {}", port, (const char*)localaddr.IPAddress().c_str());
    } else if (!_socket->IsOk()) {
        spdlog::error("Error opening datagram for OSC reception on port {}. {} OK : FALSE", port, (const char*)localaddr.IPAddress().c_str());
        delete _socket;
        _socket = nullptr;
    } else if (_socket->Error()) {
        spdlog::error("Error opening datagram for OSC reception on port {}. {} : {} {}", port, _socket->LastError(), (const char*)DecodeIPError(_socket->LastError()).c_str(), (const char*)localaddr.IPAddress().c_str());
        delete _socket;
        _socket = nullptr;
    } else {
        _socket->SetTimeout(1);
        _socket->Notify(false);
        spdlog::info("OSC reception datagram opened successfully on port {}.", port);
        _isOk = true;
    }
}

void ListenerOSC::StopProcess() {
    if (_socket != nullptr) {
        spdlog::info("OSC Listener closed.");
        _socket->Close();
        delete _socket;
        _socket = nullptr;
    }
    _isOk = false;
}

void ListenerOSC::Poll() {

    if (_socket != nullptr) {
        unsigned char buffer[2048];
        memset(buffer, 0x00, sizeof(buffer));

        // wxStopWatch sw;
        // logger_base.debug("Trying to read OSC packet.");
        // Read() waits for a packet, so wait here instead, where a stop is noticed soon
        if (!_socket->WaitForRead(0, STOP_CHECK_MS) || _stop)
            return;
        _socket->Read(&buffer[0], sizeof(buffer));
        auto read = _socket->GetLastIOReadSize();

        if (_stop)
            return;
        // logger_base.debug(" Read done. %ldms", sw.Time());

        if (read != 0) {
            OSCPacket packet(buffer, (int)std::min((size_t)read, sizeof(buffer)), &_options);

            if (packet.IsSync()) {
                std::string stepname = packet.GetStepName();
                std::string timingname = packet.GetTimingName();

                if (stepname != "" || timingname != "") {
                    _listenerManager->SyncOSCStep(stepname, timingname, packet.GetMS(), packet.GetFrame(), packet.GetProgress(), GetType());
                }
            } else if (packet.IsOk()) {
                spdlog::debug("OSC Path: {}.", (const char*)packet.GetPath().c_str());
                _listenerManager->ProcessPacket(GetType(), packet.GetPath(), packet.GetP1(), packet.GetP2(), packet.GetP3());
            } else if (packet.IsWrongKindOfNumber()) {
                if (!_warnedKindOfNumber) {
                    _warnedKindOfNumber = true;
                    spdlog::warn("OSC timecode {} is ignored: it has a whole number where the format chosen in the OSC settings needs a decimal one, or the other way round.", packet.GetPath());
                }
            } else {
                spdlog::debug("Invalid OSC Packet.");
                DumpBinary(buffer, read);
            }
        }
    }
}
