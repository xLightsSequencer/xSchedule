/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include <wx/notebook.h>
#include <wx/xml/xml.h>

#include "PlayListItemSerial.h"
#include "PlayListItemSerialPanel.h"
#include "../xlights/src-core/utils/UtilFunctions.h"
#include "../xlights/src-ui-wx/shared/utils/wxUtilities.h"
#include "../xlights/src-core/outputs/SerialOutput.h"
#include "../xlights/src-core/outputs/serial.h"

#include "../Diagnostics.h"
#include "../SavedChoice.h"

#include <log.h>

#include <deque>
#include <map>
#include <mutex>
#include <string>
#include <vector>

PlayListItemSerial::PlayListItemSerial(wxXmlNode* node) :
    PlayListItem(node) {
    _started = false;
    _commPort = "COM1";
    _configuration = "8N1";
    _speed = 19200;
    _data = "";
    PlayListItemSerial::Load(node);
}

void PlayListItemSerial::Load(wxXmlNode* node) {
    PlayListItem::Load(node);
    _commPort = node->GetAttribute("CommPort", "COM1");
    _configuration = node->GetAttribute("Configuration", "8N1");
    _speed = wxAtoi(node->GetAttribute("Speed", "19200"));
    _data = UnXmlSafe(node->GetAttribute("Data", ""));
}

PlayListItemSerial::PlayListItemSerial() :
    PlayListItem() {
    _type = "PLISERIAL";
    _started = false;
    _commPort = SavedChoice::NewItemPort();
    _configuration = "8N1";
    _speed = 19200;
    _data = "";
}

PlayListItem* PlayListItemSerial::Copy(const bool isClone) const {
    PlayListItemSerial* res = new PlayListItemSerial();
    res->_commPort = _commPort;
    res->_configuration = _configuration;
    res->_speed = _speed;
    res->_data = _data;
    res->_started = false;
    PlayListItem::Copy(res, isClone);

    return res;
}

wxXmlNode* PlayListItemSerial::Save() {
    wxXmlNode* node = new wxXmlNode(nullptr, wxXML_ELEMENT_NODE, GetType());

    node->AddAttribute("CommPort", _commPort);
    node->AddAttribute("Configuration", _configuration);
    node->AddAttribute("Speed", wxString::Format("%d", _speed));
    node->AddAttribute("Data", XmlSafe(_data));

    PlayListItem::Save(node);

    return node;
}

std::string PlayListItemSerial::GetTitle() const {
    return "Serial";
}

void PlayListItemSerial::Configure(wxNotebook* notebook) {
    notebook->AddPage(new PlayListItemSerialPanel(notebook, this), GetTitle(), true);
}

std::string PlayListItemSerial::GetNameNoTime() const {
    if (_name != "")
        return _name;

    return _commPort;
}

std::string PlayListItemSerial::GetTooltip() {
    return "Use \\xAA to enter binary values where AA is a hexadecimal value.\n\n" + GetTagHint();
}

namespace {

struct SerialJob {
    int speed = 0;
    std::string configuration;
    std::vector<unsigned char> data;
};

// Opening, writing and closing a port can take a while, or hang, so each port in use has a thread of its own rather than
// holding up the frame timer. One thread per port keeps what is sent to a port in order, and stops two items that fire
// together both trying to open it.
class SerialThread : public wxThread {
    static constexpr size_t MAX_WAITING = 100;

    // never destroyed: a thread can still be running when xSchedule exits
    static std::mutex& Lock() {
        static auto* lock = new std::mutex();
        return *lock;
    }
    // the jobs waiting for each port that has a thread
    static std::map<std::string, std::deque<SerialJob>>& Waiting() {
        static auto* waiting = new std::map<std::string, std::deque<SerialJob>>();
        return *waiting;
    }

    std::string _port;

    static void Write(const std::string& port, SerialJob& job) {
        spdlog::debug("Opening serial port {}. Baud rate = {}. Config = {}.", port, job.speed, job.configuration);

        SerialPort serial;
        int errcode = serial.Open(port, job.speed, job.configuration.c_str());
        if (errcode < 0) {
            std::string available;
            for (const auto& it : SerialOutput::GetAvailableSerialPorts()) {
                if (!available.empty()) available += ", ";
                available += it;
            }
            spdlog::warn("Unable to open serial port {}. Error code = {}. Available ports: {}", port, errcode, available);
            return;
        }
        spdlog::debug("    Serial port {} open.", port);

        if (serial.IsOpen()) {
            serial.Write((char*)job.data.data(), job.data.size());

            int i = 0;
            while (serial.WaitingToWrite() != 0 && (i < 10)) {
                wxMilliSleep(5);
                ++i;
            }
            serial.Close();
            spdlog::debug("    Serial port {} closed.", port);
        }
    }

public:
    explicit SerialThread(const std::string& port) :
        wxThread(wxTHREAD_DETACHED), _port(port) {}

    static void Send(const std::string& port, SerialJob&& job) {
        std::lock_guard<std::mutex> lock(Lock());
        auto it = Waiting().find(port);
        if (it != Waiting().end()) {
            if (it->second.size() >= MAX_WAITING) {
                spdlog::warn("Serial port {} is not responding. Data not sent.", port);
                return;
            }
            it->second.push_back(std::move(job));
            return;
        }
        Waiting()[port].push_back(std::move(job));
        auto thread = new SerialThread(port);
        if (thread->Run() != wxTHREAD_NO_ERROR) {
            spdlog::error("Unable to start a thread to send to serial port {}.", port);
            Waiting().erase(port);
            delete thread;
        }
    }

    virtual void* Entry() override {
        Diagnostics::ThreadName threadName("serial item");
        while (true) {
            SerialJob job;
            {
                std::lock_guard<std::mutex> lock(Lock());
                auto it = Waiting().find(_port);
                if (it->second.empty()) {
                    Waiting().erase(it);
                    return nullptr;
                }
                job = std::move(it->second.front());
                it->second.pop_front();
            }
            Write(_port, job);
        }
    }
};

} // namespace

void PlayListItemSerial::Frame(uint8_t* buffer, size_t size, size_t ms, size_t framems, bool outputframe) {
    if (ms >= _delay && !_started) {
        _started = true;

        // tags are filled in here: they read the playing playlist
        const auto data = DecodeEscapedData(ReplaceTags(_data));

        spdlog::info("Sending serial {}.", _data);

        if (_commPort == "NotConnected") {
            spdlog::warn("Serial port {} not opened for {} as it is tagged as not connected.", _commPort, GetNameNoTime());
            // dont set ok to false ... while this is not really open it is not an error as the user meant it to be not connected.
        } else {
            SerialJob job;
            job.speed = _speed;
            job.configuration = _configuration;
            job.data.assign(data.begin(), data.end());
            SerialThread::Send(_commPort, std::move(job));
        }
    }
}

void PlayListItemSerial::Start(long stepLengthMS) {
    PlayListItem::Start(stepLengthMS);

    _started = false;
}
