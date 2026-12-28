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
#include <algorithm>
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

// Finds the DMX frames in what an OpenDMX adapter receives: the start code 0, then 512 channels. A break on the line comes
// before each frame, but the bytes don't show it, and a channel at 0 looks like a start code: "only channel 5 on" and "only
// channel 4 on" are the same bytes, again and again. So a frame counts only when it arrives by itself, with a silence
// before and after it, and has the full length. Anything else is left out, as an event on the wrong channel is worse than
// none. That includes senders with fewer channels: two frames of 256 are as long as one of 512.
// What this can't notice: a sender with exactly 511 channels on an adapter that gives a 0 before each frame, and an adapter
// that falls silent at the same place within every frame.
class OpenDMXFrames {
public:
    using Time = std::chrono::steady_clock::time_point;
    static constexpr size_t CHANNELS = 512;
    static constexpr size_t FRAME = CHANNELS + 1;
    // Longer than the 16 ms an FTDI chip by default holds back bytes that don't fill a USB packet, as such a silence can be
    // in the middle of a frame. Shorter than the 22 ms a frame takes, as some drivers pass on a whole frame at a time.
    static constexpr std::chrono::milliseconds SILENCE{ 18 };
    // So many runs of the same length, with something on, come before the first frame that is passed on: a frame that lost a
    // byte, or two short ones that arrived together, can have the right length by chance
    static constexpr int CONFIRM = 20;

    // Call this after every read, also when it gave nothing. onFrame(channels, count) gets each frame.
    template <typename F>
    void Add(const uint8_t* data, size_t size, Time now, F&& onFrame) {
        if (size > 0) {
            _last = now;
            _leftOut += size;
            if (_run.size() <= FRAME + 1) _run.insert(_run.end(), data, data + size);
        } else if (!_run.empty() && now - _last >= SILENCE) {
            // only a read that gave nothing shows silence; time between two reads may be this thread being held up
            if (IsFrame()) {
                _leftOut = 0;
                onFrame(&_run[_break == Break::BEFORE ? 2 : 1], CHANNELS);
            }
            _run.clear();
        }
    }

    // how many bytes arrived since the last frame
    size_t LeftOut() const {
        return _leftOut;
    }

private:
    // Some adapters give one more 0 for the break: before its frame, or, as FTDI chips send what they have when a break
    // arrives, after the frame before it
    enum class Break { UNKNOWN, BEFORE, AFTER };

    std::vector<uint8_t> _run; // what arrived since the last silence
    Time _last;                // when something last arrived
    size_t _length = 0;        // of the runs
    int _confirmed = 0;        // how many had that length
    Break _break = Break::UNKNOWN;
    size_t _leftOut = 0;

    bool IsFrame() {
        if (_run.size() > FRAME + 1) return false;          // several frames: a silence between them was missed
        if (_run.size() == 1 && _run[0] == 0) return false; // a break by itself

        if (_run.size() != _length) StartAgain();
        _length = _run.size();
        if (_length < FRAME || _run[0] != 0) {
            StartAgain();
            return false;
        }
        const bool dark = std::all_of(_run.begin(), _run.end(), [](uint8_t b) { return b == 0; });
        if (!dark) {
            // the same bytes 2, 3 or 19 times (all that 513 and 514 can be divided by) are frames with fewer channels
            if (Repeats(2) || Repeats(3) || Repeats(19)) {
                StartAgain();
                return false;
            }
            if (_length > FRAME && !FindBreak()) return false;
            if (_confirmed < CONFIRM) _confirmed++;
        }
        return _confirmed == CONFIRM && (_length == FRAME || _break != Break::UNKNOWN);
    }
    // With the break's 0 the run starts or ends with 0, 0. If channels 1 and 512 are both off it does both, and which of
    // the zeros is the break isn't known until one of them was on.
    bool FindBreak() {
        const bool before = _run.back() != 0;
        const bool after = _run[1] != 0;
        if (before || after) {
            const Break found = before ? Break::BEFORE : Break::AFTER;
            if (before == after || (_break != Break::UNKNOWN && _break != found)) {
                StartAgain();
                return false;
            }
            _break = found;
        }
        return true;
    }
    bool Repeats(size_t times) const {
        return _length % times == 0 && std::equal(_run.begin() + _length / times, _run.end(), _run.begin());
    }
    void StartAgain() {
        _confirmed = 0;
        _break = Break::UNKNOWN;
    }
};

class ListenerSerial : public ListenerBase {
protected:
    std::string _commPort;
    SerialPort* _serial;
    std::string _serialConfig;
    int _baudRate;
    std::string _protocol;
    OpenDMXFrames _openDMX;
    bool _toldNoFrames = false;
    unsigned char _buffer[2048];
    int _valid; // how many chars in buffer are valid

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
