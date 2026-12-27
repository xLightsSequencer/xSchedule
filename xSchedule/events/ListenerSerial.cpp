/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "ListenerSerial.h"
#include <log.h>
#include "../xlights/src-core/outputs/serial.h"
#include "../xlights/src-core/outputs/SerialOutput.h"
#include "ListenerManager.h"

#ifdef __linux__
#include <termios.h>
#endif

namespace {
// Asks the port to show where the breaks between DMX frames are. Windows can't, and on macOS this would undo the port's
// speed, so there they have to be worked out.
bool MarkBreaks([[maybe_unused]] SerialPort& port)
{
#ifdef __linux__
    struct Access : SerialPort {
        static int Fd(SerialPort& p) { return p.*(&Access::_fd); }
    };
    const int fd = Access::Fd(port);
    termios settings;
    if (tcgetattr(fd, &settings) != 0) return false;
    settings.c_iflag &= ~(IGNBRK | BRKINT);
    settings.c_iflag |= PARMRK;
    return tcsetattr(fd, TCSANOW, &settings) == 0;
#else
    return false;
#endif
}
}

ListenerSerial::ListenerSerial(ListenerManager* listenerManager, const std::string& commPort, const std::string& serialConfig, int baudRate, const std::string& protocol) : ListenerBase(listenerManager, "")
{
    _serial = nullptr;
    _commPort = commPort;
    _serialConfig = serialConfig;
    _baudRate = baudRate;
    _protocol = protocol;
    memset(_buffer, 0x00, sizeof(_buffer));
    _valid = 0;
}

void ListenerSerial::Start()
{
    spdlog::debug("Serial listener starting.");
    _thread = new ListenerThread(this, _localIP);
}

void ListenerSerial::Stop()
{
    if (!_stop)
    {
        spdlog::debug("Serial listener stopping.");
        if (_thread != nullptr)
        {
            _stop = true;
            _thread->Stop();
            _thread->Delete();
            delete _thread;
            _thread = nullptr;
        }
    }
}

void ListenerSerial::StartProcess(const std::string& localIP)
{
    if (_commPort == "Not Connected") return;

    _serial = new SerialPort();

    spdlog::debug("Opening serial port {}. Baud rate = {}. Config = {}.", (const char*)_commPort.c_str(), _baudRate, (const char*)_serialConfig.c_str());

    int errcode = _serial->Open(_commPort, _baudRate, _serialConfig.c_str());
    if (errcode < 0)
    {
        spdlog::warn("Unable to open serial port {}. Error code = {}", (const char*)_commPort.c_str(), errcode);
        delete _serial;
        _serial = nullptr;

        std::string p = "";
        auto ports = SerialOutput::GetAvailableSerialPorts();
        for (auto it = ports.begin(); it != ports.end(); ++it)
        {
            if (p != "") p += ", ";
            p += *it;
        }

        [[maybe_unused]] wxString msg = wxString::Format(_("Error occurred while connecting to %s network on %s (Available Ports %s) \n\n") +
            _("Things to check:\n") +
            _("1. Are all required cables plugged in?\n") +
            _("2. Is there another program running that is accessing the port (like the LOR Control Panel)? If so, then you must close the other program and then restart xLights.\n") +
            _("3. If this is a USB dongle, are the FTDI Virtual COM Port drivers loaded?\n\n") +
            _("Unable to open serial port %s. Error code = %d"),
            (const char *)GetType().c_str(),
            (const char *)GetCommPort().c_str(),
            (const char *)p.c_str(),
            (const char *)_commPort.c_str(),
            errcode);
        //wxMessageBox(msg, _("Communication Error"), wxOK);
    }
    else
    {
        spdlog::debug("    Serial port {} open.", (const char*)_commPort.c_str());
        _breaksMarked = _protocol == "OpenDMX" && MarkBreaks(*_serial);
        _isOk = true;
    }
}

void ListenerSerial::StopProcess()
{
    if (_serial != nullptr)
    {
        _serial->Close();
        delete _serial;
        _serial = nullptr;
    }
    _isOk = false;
}

void ListenerSerial::PortLost()
{
    spdlog::warn("Serial port {} stopped responding; trying to reopen it every 30 seconds.", _commPort);
    StopProcess();
    _valid = 0;
    _openDMX.Clear();
    _toldNoSilence = false;
}

void ListenerSerial::Poll()
{
    if (_serial == nullptr) {
        wxMilliSleep(50);
        return;
    }

    if (_valid >= (int)sizeof(_buffer)) {
        // a full buffer that never made a packet is noise; start again
        _valid = 0;
    }

    int read = _serial->Read((char*)(_buffer + _valid), sizeof(_buffer) - _valid);
    if (_stop) return;
    if (read < 0) {
        // Adding -1 to _valid used to walk it backwards past the start of the buffer
        PortLost();
        return;
    }
    if (read == 0) {
        // the port read returns straight away when nothing has arrived; without a pause this loop used a whole core.
        // Carry on below anyway in case an earlier read left more than one packet in the buffer.
        wxMilliSleep(2);
    }
    _valid += read;

    if (_protocol == "DMX")
    {
        if (_valid < 5) return;

        int i = 0;
        while (i < _valid && *(_buffer + i) != 0x7E)
        {
            i++;
        }
        memmove(_buffer, (_buffer + i), sizeof(_buffer) - i);
        _valid -= i;

        // At this point the start byte is at the start of the buffer. The data comes off the wire on the listener
        // thread, so it is checked rather than asserted.
        SerialDMXPacket packet = ParseSerialDMXPacket(_buffer, _valid, sizeof(_buffer));
        if (packet.result == SerialDMXPacket::Result::INCOMPLETE) return;

        if (packet.result == SerialDMXPacket::Result::RESYNC) {
            // not a whole packet we can hold; drop this start byte and look for the next one
            spdlog::debug("Serial DMX packet without its end byte or too long; resyncing.");
            memmove(_buffer, _buffer + 1, sizeof(_buffer) - 1);
            _valid -= 1;
            return;
        }

        if (packet.channels > 0) {
            _listenerManager->ProcessPacket(GetType(), _commPort, &_buffer[packet.channelsAt], (long)packet.channels, 0);
        }
        memmove(_buffer, _buffer + packet.length, sizeof(_buffer) - packet.length);
        _valid -= (int)packet.length;
    }
    else if (_protocol == "OpenDMX")
    {
        const auto now = std::chrono::steady_clock::now();
        const auto onFrame = [this](uint8_t* channels, size_t count) {
            _listenerManager->ProcessPacket(GetType(), _commPort, channels, (long)count, 0);
        };
        if (_breaksMarked) {
            _openDMX.AddMarked(_buffer, (size_t)_valid, now, onFrame);
        } else {
            _openDMX.Add(_buffer, (size_t)_valid, now, onFrame);
        }
        _valid = 0;

        if (!_toldNoSilence && _openDMX.Skipped() > 100 * OpenDMXFrames::FRAME) {
            spdlog::warn("OpenDMX on {}: the sender leaves no pause between its frames, so where they start can't be seen. Its events wait for one.", _commPort);
            _toldNoSilence = true;
        }
    }
}
