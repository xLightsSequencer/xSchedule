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
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

class SerialPort;

// An Enttec Pro style DMX packet: 0x7E, label, length (low byte first), the length's worth of data, 0xE7. The data
// starts with the DMX start code (xLights' DMX output, label 6) or, for a received DMX packet (label 5), with a
// status byte and then the start code.
struct SerialDMXPacket {
    enum class Result { INCOMPLETE, // wait for more bytes
                        RESYNC,     // not a packet: drop the start byte and look for the next one
                        PACKET };
    Result result = Result::INCOMPLETE;
    size_t channelsAt = 0; // where channel 1 is
    size_t channels = 0;
    size_t length = 0; // the whole packet, end byte included
};

// data starts with the 0x7E start byte; capacity is the most a packet may take up
inline SerialDMXPacket ParseSerialDMXPacket(const uint8_t* data, size_t valid, size_t capacity)
{
    SerialDMXPacket res;
    if (valid < 4) return res;

    const size_t len = data[2] | (data[3] << 8);
    const size_t header = data[1] == 5 ? 2 : 1;
    if (len + 5 > capacity) {
        res.result = SerialDMXPacket::Result::RESYNC;
        return res;
    }
    if (valid < len + 5) return res;
    if (data[4 + len] != 0xE7) {
        res.result = SerialDMXPacket::Result::RESYNC;
        return res;
    }

    res.result = SerialDMXPacket::Result::PACKET;
    res.channelsAt = 4 + header;
    res.channels = len > header ? len - header : 0;
    res.length = len + 5;
    return res;
}

// Puts the bytes of an OpenDMX adapter back together into DMX frames: the start code 0, then up to 512 channels.
// They arrive in pieces, and the serial port doesn't say where the break before a frame was. So a frame is complete
// when all its 513 bytes are there or, for a sender that uses fewer channels, when the line has been silent for a while.
class OpenDMXFrames {
public:
    using Time = std::chrono::steady_clock::time_point;
    static constexpr size_t FRAME = 513;
    // Longer than the 16 ms an FTDI chip by default holds back bytes that don't fill a USB packet
    static constexpr std::chrono::milliseconds SILENCE{ 20 };

    // Call this after every read, also when it gave nothing. onFrame(channels, count) gets each frame.
    template <typename F>
    void Add(const uint8_t* data, size_t size, Time now, F&& onFrame) {
        if (size == 0) {
            // only a read that gave nothing shows silence; time between two reads may be this thread being held up
            if (!_silent && now - _last >= SILENCE) {
                _silent = true;
                Finish(onFrame);
            }
            return;
        }

        if (_silent) {
            // A new frame, unless the adapter was only slow with the rest of this one: a frame starts with a 0. After
            // a long run of frames without a silence between them, a silence says nothing about where a frame starts.
            if (data[0] == 0 && _run < 2 * FRAME) _frame.clear();
            _silent = false;
            _run = 0;
        }
        _last = now;
        _run += size;
        for (size_t i = 0; i < size; i++) {
            if (_frame.empty() && data[i] != 0) continue; // not a start code
            _frame.push_back(data[i]);
            if (_frame.size() == FRAME) {
                Finish(onFrame);
                _frame.clear();
            }
        }
    }
    void Clear() {
        *this = OpenDMXFrames();
    }

private:
    std::vector<uint8_t> _frame; // the frame arriving now, from its start code
    Time _last;                  // when something last arrived
    bool _silent = true;
    size_t _run = 0; // bytes since the last silence

    template <typename F>
    void Finish(F&& onFrame) {
        if (_frame.size() > 1) onFrame(&_frame[1], _frame.size() - 1);
    }
};

class ListenerSerial : public ListenerBase {
protected:
    std::string _commPort;
    SerialPort* _serial;
    std::string _serialConfig;
    int _baudRate;
    std::string _protocol;
    unsigned char _buffer[2048];
    int _valid; // how many chars in buffer are valid
    OpenDMXFrames _openDMX;

    // the port has gone (a USB adapter unplugged): closes it, and the listener thread reopens it every 30 seconds until
    // it is back
    void PortLost();

public:
    ListenerSerial(ListenerManager* _listenerManager, const std::string& commPort, const std::string& serialConfig, int baudRate, const std::string& protocol);
    virtual ~ListenerSerial() {
    }
    virtual void Start() override;
    virtual void Stop() override;
    virtual std::string GetType() const override {
        return "Serial";
    }
    std::string GetCommPort() const {
        return _commPort;
    }
    virtual void StartProcess(const std::string& localIP) override;
    virtual void StopProcess() override;
    virtual void Poll() override;
    std::string GetProtocol() const {
        return _protocol;
    }
    int GetSpeed() const {
        return _baudRate;
    }
};
