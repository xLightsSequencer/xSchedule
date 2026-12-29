/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "ListenerARTNet.h"
#include "ListenerManager.h"
#include "../xlights/src-core/utils/UtilFunctions.h"
#include "../xlights/src-ui-wx/shared/utils/wxUtilities.h"
#include "../xlights/src-core/outputs/ArtNetOutput.h"
#include "../ScheduleManager.h"
#include "../ScheduleOptions.h"
#include <log.h>
#include <wx/socket.h>

bool ListenerARTNet::IsValidHeader(uint8_t* buffer) {
    return buffer[0] == 'A' &&
           buffer[1] == 'r' &&
           buffer[2] == 't' &&
           buffer[3] == '-' &&
           buffer[4] == 'N' &&
           buffer[5] == 'e' &&
           buffer[6] == 't' &&
           buffer[7] == 0x00;
}

ListenerARTNet::ListenerARTNet(ListenerManager* listenerManager, const std::string& localIP) :
    ListenerBase(listenerManager, localIP) {
    _socket = nullptr;
}

void ListenerARTNet::Start() {
    spdlog::debug("ARTNet listener starting.");
    _thread = new ListenerThread(this, _localIP);
}

void ListenerARTNet::Stop() {
    if (!_stop) {
        spdlog::debug("ARTNet listener stopping.");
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

void ListenerARTNet::StartProcess(const std::string& localIP) {
    wxIPV4address localaddr;
    if (localIP == "") {
        localaddr.AnyAddress();
    } else {
        localaddr.Hostname(localIP);
    }
    localaddr.Service(ARTNET_PORT);

    // wxSOCKET_BLOCK: the socket belongs to this thread alone. Without it the main thread's event loop watches it too.
    _socket = new wxDatagramSocket(localaddr, wxSOCKET_BLOCK | wxSOCKET_BROADCAST | wxSOCKET_REUSEADDR);
    if (_socket == nullptr) {
        spdlog::error("Error opening datagram for ARTNet reception. {}", (const char*)localaddr.IPAddress().c_str());
    } else if (!_socket->IsOk()) {
        spdlog::error("Error opening datagram for ARTNet reception. {} OK : FALSE", (const char*)localaddr.IPAddress().c_str());
        delete _socket;
        _socket = nullptr;
    } else if (_socket->Error()) {
        spdlog::error("Error opening datagram for ARTNet reception. {} : {} {}", _socket->LastError(), (const char*)DecodeIPError(_socket->LastError()).c_str(), (const char*)localaddr.IPAddress().c_str());
        delete _socket;
        _socket = nullptr;
    } else {
        _socket->SetTimeout(1);
        _socket->Notify(false);
        spdlog::info("ARTNet reception datagram opened successfully.");
        _isOk = true;
    }
}

void ListenerARTNet::StopProcess() {
    if (_socket != nullptr) {
        spdlog::info("ARTNet Listener closed.");
        _socket->Close();
        delete _socket;
        _socket = nullptr;
    }
}

void ListenerARTNet::Poll() {


    if (_socket != nullptr) {
        unsigned char buffer[2048];
        memset(buffer, 0x00, sizeof(buffer));

        // wxStopWatch sw;
        // logger_base.debug("Trying to read ARTNet packet.");
        // Read() waits up to a second for a packet, so wait here instead, where a stop is noticed soon
        if (!_socket->WaitForRead(0, STOP_CHECK_MS) || _stop)
            return;
        _socket->Read(&buffer[0], sizeof(buffer));
        if (_stop)
            return;
        // logger_base.debug(" Read done. %ldms", sw.Time());

        if (_socket->GetLastIOReadSize() != 0) {
            long readSize = (long)_socket->GetLastIOReadSize();
            if (readSize >= 10 && IsValidHeader(buffer)) {
                // logger_base.debug("Processing packet.");
                if (buffer[9] == 0x50) {
                    // ARTNet data packet: never trust the length field beyond what was actually received
                    long size = ((buffer[16] << 8) + buffer[17]) & 0x0FFF;
                    size = std::min(size, readSize - ARTNET_PACKET_HEADERLEN);
                    size = std::min(size, 512L);
                    int universe = ArtNetDmxUniverse(buffer);
                    if (size > 0) {
                        _listenerManager->ProcessPacket(GetType(), universe, &buffer[ARTNET_PACKET_HEADERLEN], size);
                    }
                } else if (buffer[9] == 0x99) {
                    // Trigger data packet
                    ArtNetTrigger trigger;
                    if (ParseArtNetTrigger(buffer, readSize, trigger)) {
                        _listenerManager->ProcessPacket(GetType() + "Trigger", trigger.oem, trigger.keys, 2);
                    }
                } else if (buffer[9] == 0x97) {
                    // Timecode data packet
                    int frames = buffer[14];
                    int secs = buffer[15];
                    int mins = buffer[16];
                    int hours = buffer[17];
                    int mode = buffer[18];
                    _lastMode = mode;

                    const bool stop = IsArtNetTimecodeStop(buffer);
                    long stepIndex = _listenerManager->GetStepMMSSIndex(hours);

                    long ms = ((hours * 60 + mins) * 60 + secs) * 1000;
                    switch (mode) {
                    case 0:
                        // 24 fps
                        ms += frames * 1000 / 24;
                        break;
                    case 1:
                        // 25 fps
                        ms += frames * 1000 / 25;
                        break;
                    case 2:
                        // 29.97 fps
                        ms += frames * 100000 / 2997;
                        break;
                    case 3:
                        // 30 fps
                        ms += frames * 1000 / 30;
                        break;
                    default:
                        break;
                    }

                    // logger_base.debug("Timecode packet mode %d %d:%d:%d.%d => %ldms", mode, hours, mins, secs, frames, ms);

                    if (stop) {
                        // This is a stop
                        _listenerManager->Sync("", 0xFFFFFFFF, GetType());
                    } else {
                        _listenerManager->Sync("", ms, GetType(), stepIndex);
                    }
                }
                // logger_base.debug("Processing packet done.");
            }
        }
    }
}
