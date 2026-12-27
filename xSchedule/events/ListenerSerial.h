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

// Finds the DMX frames in what an OpenDMX adapter receives: the start code 0, then up to 512 channels. On the line a
// break, a kind of pause, comes before each frame, but the bytes don't show it: some adapters give one more 0 for it and
// others nothing. So it goes by the silence that most senders leave between frames: what comes after it starts with a
// frame, and the number of bytes until the next one shows whether the break is among them. Frames that can't be told
// apart are left out, as an event on the wrong channel is worse than none.
class OpenDMXFrames {
public:
    using Time = std::chrono::steady_clock::time_point;
    static constexpr size_t FRAME = 513;
    // Longer than the 16 ms an FTDI chip by default holds back bytes that don't fill a USB packet
    static constexpr std::chrono::milliseconds SILENCE{ 20 };
    // A sender that leaves no silence: look at this many bytes at a time
    static constexpr size_t HOLD = 4 * (FRAME + 1);

    // Call this after every read, also when it gave nothing. onFrame(channels, count) gets each frame.
    template <typename F>
    void Add(const uint8_t* data, size_t size, Time now, F&& onFrame) {
        if (_marked) {
            for (size_t i = 0; i < size; i++) AddToMarkedFrame(data[i], onFrame);
            return;
        }

        if (size == 0) {
            // only a read that gave nothing shows silence; time between two reads may be this thread being held up
            if (_last == Time()) _last = now;
            if (!_silent && now - _last >= SILENCE) {
                RunEnded(onFrame);
                _run.clear();
                _silent = true;
                _aligned = true;
                _skipped = 0;
            }
            return;
        }

        _silent = false;
        _last = now;
        if (!_aligned) {
            _skipped += size;
            return;
        }
        _run.insert(_run.end(), data, data + size);
        while (_aligned && _run.size() >= HOLD) FramesWithoutSilence(onFrame);
    }

    // The same for a port that marks breaks: FF 00 00 is a break, FF FF the byte FF, and FF 00 xx a byte that arrived
    // damaged. Until the first mark it goes by the silences.
    template <typename F>
    void AddMarked(const uint8_t* data, size_t size, Time now, F&& onFrame) {
        std::vector<uint8_t> bytes;
        for (size_t i = 0; i < size; i++) {
            const uint8_t b = data[i];
            if (_markBytes == 0 && b == 0xFF) {
                _markBytes = 1;
            } else if (_markBytes == 1 && b == 0) {
                _markBytes = 2;
            } else if (_markBytes == 2 && b == 0) {
                _markBytes = 0;
                if (!bytes.empty()) Add(bytes.data(), bytes.size(), now, onFrame);
                bytes.clear();
                Break(onFrame);
            } else {
                _markBytes = 0;
                bytes.push_back(b);
            }
        }
        if (size == 0 || !bytes.empty()) Add(bytes.data(), bytes.size(), now, onFrame);
    }

    // how much has been left out while waiting for a silence
    size_t Skipped() const {
        return _skipped;
    }
    void Clear() {
        *this = OpenDMXFrames();
    }

private:
    enum class BreakByte { UNKNOWN, NO, YES };

    std::vector<uint8_t> _run; // what came since the last silence, less the frames already passed on
    Time _last;                // when something last arrived
    bool _silent = false;
    bool _aligned = false; // _run starts with a frame
    BreakByte _breakByte = BreakByte::UNKNOWN;
    size_t _shortRun = 0; // the length of the last run that was no whole number of full frames
    size_t _skipped = 0;

    bool _marked = false; // the port marks breaks: _run is the frame since the last one
    bool _inFrame = false;
    int _markBytes = 0; // of a mark, seen so far

    // whether _run can be frames of this length: each starts with its break byte, if any, and the start code 0
    bool Fits(size_t length, bool breakByte) const {
        for (size_t at = 0; at < _run.size(); at += length) {
            if (_run[at] != 0) return false;
            if (breakByte && at + 1 < _run.size() && _run[at + 1] != 0) return false;
        }
        return true;
    }
    template <typename F>
    void PassOn(size_t length, bool breakByte, F&& onFrame) {
        const size_t channelsAt = breakByte ? 2 : 1;
        size_t at = 0;
        for (; at + length <= _run.size(); at += length) {
            if (length > channelsAt) onFrame(&_run[at + channelsAt], length - channelsAt);
        }
        _run.erase(_run.begin(), _run.begin() + at);
    }

    template <typename F>
    void RunEnded(F&& onFrame) {
        if (_run.empty() || _run[0] != 0) return;

        for (bool breakByte : { true, false }) {
            const size_t length = breakByte ? FRAME + 1 : FRAME;
            if (_run.size() % length == 0 && Fits(length, breakByte)) {
                _breakByte = breakByte ? BreakByte::YES : BreakByte::NO;
                PassOn(length, breakByte, onFrame);
                return;
            }
        }

        // A sender with fewer channels, or a piece of a frame. A sender keeps to its number of channels, so it is one
        // when the next run has the same length.
        if (_run.size() < 3 || _run.size() >= FRAME) return;
        if (_shortRun == 0 || _run.size() % _shortRun != 0 || !Fits(_shortRun, false)) {
            _shortRun = _run.size();
            return;
        }
        // a break byte can't be told from channel 1 at 0, until that is something else
        if (!Fits(_shortRun, true)) _breakByte = BreakByte::NO;
        PassOn(_shortRun, _breakByte != BreakByte::NO, onFrame);
    }

    // the run has become too long to wait for its end
    template <typename F>
    void FramesWithoutSilence(F&& onFrame) {
        const bool with = Fits(FRAME + 1, true);
        const bool without = Fits(FRAME, false);
        if (with && without && _breakByte == BreakByte::UNKNOWN) {
            // the channels around the breaks are 0: frames resemble each other, so see at which length they do
            const size_t differWith = Differences(FRAME + 1);
            const size_t differWithout = Differences(FRAME);
            if (differWith != differWithout) {
                _breakByte = differWith < differWithout ? BreakByte::YES : BreakByte::NO;
            }
        } else if (with != without) {
            _breakByte = with ? BreakByte::YES : BreakByte::NO;
        }

        if ((!with && !without) || _breakByte == BreakByte::UNKNOWN) {
            _skipped += _run.size();
            _run.clear();
            _aligned = false; // until the next silence
            return;
        }
        const bool breakByte = _breakByte == BreakByte::YES;
        PassOn(breakByte ? FRAME + 1 : FRAME, breakByte, onFrame);
    }
    size_t Differences(size_t length) const {
        size_t res = 0;
        for (size_t i = 0; i + length < _run.size(); i++) {
            if (_run[i] != _run[i + length]) res++;
        }
        return res;
    }

    template <typename F>
    void Break(F&& onFrame) {
        if (_inFrame && _run.size() > 1) onFrame(&_run[1], _run.size() - 1); // a frame with fewer channels
        _marked = true;
        _inFrame = true;
        _run.clear();
        _skipped = 0;
    }
    template <typename F>
    void AddToMarkedFrame(uint8_t b, F&& onFrame) {
        if (!_inFrame) return;
        _run.push_back(b);
        if (_run[0] != 0) {
            _inFrame = false; // a start code for something else than channel values
        } else if (_run.size() == FRAME) {
            onFrame(&_run[1], FRAME - 1);
            _inFrame = false;
        }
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
    bool _breaksMarked = false; // the port marks the breaks between DMX frames
    bool _toldNoSilence = false;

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
