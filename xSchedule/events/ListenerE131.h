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
#include <algorithm>
#include <cstdint>
#include <cstring>
#include <mutex>
#include <string>
#include <vector>
#include <wx/wx.h>

class wxSocketEvent;
class wxDatagramSocket;

// where channel 1 is in an E1.31 data packet; the start code is right before it
constexpr long E131_LEVELS_AT = 126;
// How many light levels an E1.31 packet has, 0 when it has none that count: a packet that is not for the lights (preview
// data, or the end of a stream), or that holds something else than levels, such as the priorities some desks send for
// every address (start code 0xDD)
inline long E131LightLevels(const uint8_t* packet, long received)
{
    constexpr uint8_t PREVIEW = 0x80;
    constexpr uint8_t STREAM_TERMINATED = 0x40;
    constexpr uint8_t ROOT_VECTOR_EXTENDED = 8; // universe discovery and synchronisation packets

    if (received <= E131_LEVELS_AT) return 0;
    if (packet[0] != 0x00 || packet[1] != 0x10 || memcmp(packet + 4, "ASC-E1.17", 9) != 0) return 0;
    if (packet[21] == ROOT_VECTOR_EXTENDED) return 0;
    if ((packet[112] & (PREVIEW | STREAM_TERMINATED)) != 0) return 0;
    if (packet[E131_LEVELS_AT - 1] != 0) return 0; // start code

    // The root layer length counts from offset 16 to the end of the packet, so the number of values is length - 110.
    // Never trust it beyond what was actually received.
    const long size = (((packet[16] << 8) + packet[17]) & 0x0FFF) - 110;
    return std::clamp(std::min(size, received - E131_LEVELS_AT), 0L, 512L);
}

class ListenerE131 : public ListenerBase
{
    // _socket is created, used and deleted on the listener thread only
    wxDatagramSocket* _socket;
    // Universes are added on the main thread; the listener thread subscribes them on its own socket.
    std::mutex _multicastLock;
    std::vector<uint16_t> _multicastUniverses;
    std::vector<uint16_t> _pendingSubscribe;

    void Subscribe(uint16_t universe);
    void DeleteSocket();

	public:
        ListenerE131(ListenerManager* _listenerManager, const std::string& localIP);
		virtual ~ListenerE131() {}
		virtual void Start() override;
        virtual void Stop() override;
        virtual std::string GetType() const override { return "E131"; }
        virtual void StartProcess(const std::string& localIP) override;
        virtual void StopProcess() override;
        virtual void Poll() override;
        void AddMulticast(uint16_t universe);
};
