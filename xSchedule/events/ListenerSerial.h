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
#include <cstddef>
#include <cstdint>
#include <string>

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

class ListenerSerial : public ListenerBase {
protected:
    std::string _commPort;
    SerialPort* _serial;
    std::string _serialConfig;
    int _baudRate;
    std::string _protocol;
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
