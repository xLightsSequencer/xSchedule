/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "ListenerCSVFPP.h"
#include "ListenerManager.h"
#include "../xlights/src-core/utils/UtilFunctions.h"
#include "../xlights/src-ui-wx/shared/utils/wxUtilities.h"
#include "../xlights/src-core/outputs/IPOutput.h"
#include "../Control.h"
#include <log.h>
#include <wx/socket.h>

bool ListenerCSVFPP::IsValidHeader(uint8_t* buffer) {
    return buffer[0] == 'F' &&
           buffer[1] == 'P' &&
           buffer[2] == 'P' &&
           buffer[3] == ',' &&
           buffer[4] == '1' &&
           buffer[5] == ',' &&
           buffer[6] == '0';
}

ListenerCSVFPP::ListenerCSVFPP(ListenerManager* listenerManager, const std::string& localIP) :
    ListenerBase(listenerManager, localIP) {
    _socket = nullptr;
}

void ListenerCSVFPP::Start() {
    spdlog::debug("FPP CSV listener starting.");
    _thread = new ListenerThread(this, _localIP);
}

void ListenerCSVFPP::Stop() {

    if (!_stop) {
        spdlog::debug("FPP CSV listener stopping.");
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

void ListenerCSVFPP::StartProcess(const std::string& localIP) {
    wxIPV4address localaddr;
    if (localIP == "") {
        localaddr.AnyAddress();
    } else {
        localaddr.Hostname(localIP);
    }
    localaddr.Service(FPP_CTRL_CSV_PORT);

    // wxSOCKET_BLOCK: the socket belongs to this thread alone. Without it the main thread's event loop watches it too.
    _socket = new wxDatagramSocket(localaddr, wxSOCKET_BLOCK);
    if (_socket == nullptr) {
        spdlog::error("Error opening datagram for FPP CSV reception. {}", (const char*)localaddr.IPAddress().c_str());
    } else if (!_socket->IsOk()) {
        spdlog::error("Error opening datagram for FPP CSV reception. {} OK : FALSE", (const char*)localaddr.IPAddress().c_str());
        delete _socket;
        _socket = nullptr;
    } else if (_socket->Error()) {
        spdlog::error("Error opening datagram for FPP CSV reception. {} : {} {}", _socket->LastError(), (const char*)DecodeIPError(_socket->LastError()).c_str(), (const char*)localaddr.IPAddress().c_str());
        delete _socket;
        _socket = nullptr;
    } else {
        _socket->SetTimeout(1);
        _socket->Notify(false);
        spdlog::info("FPP CSV reception datagram opened successfully.");
        _isOk = true;
    }
}

void ListenerCSVFPP::StopProcess() {
    if (_socket != nullptr) {
        spdlog::info("FPP CSV Listener closed.");
        _socket->Close();
        delete _socket;
        _socket = nullptr;
    }
    _isOk = false;
}

void ListenerCSVFPP::Poll() {

    if (_socket != nullptr) {
        unsigned char buffer[2048];
        memset(buffer, 0x00, sizeof(buffer));

        // wxStopWatch sw;
        // logger_base.debug("Trying to read FPP unicast packet.");
        // Read() waits up to a second for a packet, so wait here instead, where a stop is noticed soon
        if (!_socket->WaitForRead(0, STOP_CHECK_MS) || _stop)
            return;
        // leave room for a terminator: the packet is treated as a string
        _socket->Read(&buffer[0], sizeof(buffer) - 1);
        if (_stop)
            return;
        // logger_base.debug(" Read done. %ldms", sw.Time());

        if (_socket->GetLastIOReadSize() != 0) {
            if (IsValidHeader(buffer)) {
                char* cr = strchr((char*)buffer, '\n');
                if (cr != nullptr) {
                    *cr = 0x00;
                }

                wxString msg = wxString((const char*)buffer);

                if (msg == _lastMessage) {
                    // we dont want to double process
                } else {
                    spdlog::debug("Pkt {}.", (const char*)msg.c_str());
                    _lastMessage = msg;
                    wxArrayString components = wxSplit(msg, ',');

                    if (components.size() >= 5) {
                        // uint8_t packetType = wxAtoi(components[3]);
                        std::string fileName = components[4].ToStdString();
                        int action = wxAtoi(components[3]);
                        if (components.size() >= 7 && action == SYNC_PKT_SYNC) {
                            int secondsElapsed = wxAtoi(components[5]) * 1000 + wxAtoi(components[6]);
                            _listenerManager->Sync(fileName, secondsElapsed, GetType());
                        } else if (action == SYNC_PKT_STOP) {
                            spdlog::debug("!!!!!!!!!!!!!!!!!!!!!!!!!!! Remote stop {}.", (const char*)fileName.c_str());
                            _listenerManager->Sync(fileName, 0xFFFFFFFF, GetType());
                        } else if (action == SYNC_PKT_START) {
                            spdlog::debug("!!!!!!!!!!!!!!!!!!!!!!!!!!! Remote start {}.", (const char*)fileName.c_str());
                            _listenerManager->Sync(fileName, 0, GetType());
                        }
                    }
                    spdlog::debug("Pkt dispatched.");
                }
            }
        }
    }
}
