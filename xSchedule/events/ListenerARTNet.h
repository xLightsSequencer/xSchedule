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
#include <cstdint>
#include <string>
#include <wx/wx.h>

class wxDatagramSocket;

// An ArtTimeCode packet has the frames, seconds, minutes and hours at bytes 14 to 17. All zeros is a stop.
inline bool IsArtNetTimecodeStop(const uint8_t* packet)
{
    return packet[14] == 0 && packet[15] == 0 && packet[16] == 0 && packet[17] == 0;
}

// A master that is playing sends its first frame as frame 1, so that remotes don't take it as a stop
inline void KeepArtNetTimecodePlaying(uint8_t* packet)
{
    if (IsArtNetTimecodeStop(packet)) {
        packet[14] = 1;
    }
}

// The universe (15 bit Port-Address) of an ArtDmx packet: SubUni at byte 14, Net at byte 15. Byte 13 is the
// Physical input port, which says nothing about the universe.
inline int ArtNetDmxUniverse(const uint8_t* packet)
{
    return packet[14] | ((packet[15] & 0x7F) << 8);
}

// An ArtTrigger packet: Oem at bytes 14 and 15 (high byte first), Key at 16 and SubKey at 17. Bytes 12 and 13 are filler.
struct ArtNetTrigger {
    int oem = 0;
    uint8_t keys[2] = { 0, 0 }; // key, sub key
};
// false when the packet is too short
inline bool ParseArtNetTrigger(const uint8_t* packet, long size, ArtNetTrigger& trigger)
{
    if (size < 18) return false;
    trigger.oem = (packet[14] << 8) | packet[15];
    trigger.keys[0] = packet[16];
    trigger.keys[1] = packet[17];
    return true;
}

class ListenerARTNet : public ListenerBase
{
    wxDatagramSocket* _socket;
    uint8_t _lastMode = 0;

    bool IsValidHeader(uint8_t* buffer);

public:
    ListenerARTNet(ListenerManager* _listenerManager, const std::string& localIP);
    virtual ~ListenerARTNet() {}
    virtual void Start() override;
    virtual void Stop() override;
    virtual std::string GetType() const override { return "ARTNet"; }
    virtual void StartProcess(const std::string& localIP) override;
    virtual void StopProcess() override;
    virtual void Poll() override;
    virtual std::string FormatTime(size_t timems) const override {
        return ListenerBase::FormatTime(_lastMode, timems);
    }
};
