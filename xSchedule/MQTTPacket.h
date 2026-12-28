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

#include <algorithm>
#include <cstdint>
#include <string>
#include <vector>

// Building the MQTT packets xSchedule sends, for the MQTT playlist item and the MQTT events.

namespace MQTTPacketBuilder {

// the longest text a packet can hold
inline constexpr size_t MAX_STRING = 0xFFFF;

// 7 bits a byte, lowest first; the top bit says that another byte follows
inline void AppendInt(std::vector<uint8_t>& pb, int value) {
    do {
        uint8_t enc = value % 128;
        value = value / 128;
        if (value > 0) {
            enc = enc | 128;
        }
        pb.push_back(enc);
    } while (value > 0);
}

inline void AppendString(std::vector<uint8_t>& pb, const std::string& str) {
    size_t len = std::min(str.size(), MAX_STRING);
    pb.push_back((len & 0xFF00) >> 8);
    pb.push_back(len & 0xFF);
    pb.insert(pb.end(), str.begin(), str.begin() + len);
}

// A complete MQTT packet: the type byte, the encoded remaining length and the body.
inline std::vector<uint8_t> MakePacket(uint8_t type, const std::vector<uint8_t>& body) {
    std::vector<uint8_t> res;
    res.reserve(body.size() + 5);
    res.push_back(type);
    AppendInt(res, (int)body.size());
    res.insert(res.end(), body.begin(), body.end());
    return res;
}

// keepAlive: the broker drops the connection when it hears nothing for one and a half times this many seconds
// cleanSession: the broker forgets the client when it disconnects
inline std::vector<uint8_t> MakeConnect(const std::string& clientId, const std::string& username, const std::string& password, uint16_t keepAlive, bool cleanSession = false) {
    std::vector<uint8_t> body;
    AppendString(body, "MQTT");
    body.push_back(0x04); // protocol version
    // I only think I need to handle where user and password are present
    const bool login = username != "" && password != "";
    body.push_back((login ? 0xC0 : 0x00) | (cleanSession ? 0x02 : 0x00)); // flags
    body.push_back(keepAlive >> 8);
    body.push_back(keepAlive & 0xFF);
    AppendString(body, clientId);
    if (login) {
        AppendString(body, username);
        AppendString(body, password);
    }
    return MakePacket(0x10, body);
}

inline std::vector<uint8_t> MakeSubscribe(int packetId, const std::string& topic) {
    std::vector<uint8_t> body;
    body.push_back((packetId & 0xFF00) >> 8);
    body.push_back(packetId & 0xFF);
    AppendString(body, topic);
    body.push_back(0x00); // QoS 0
    return MakePacket(0x82, body);
}

// asks the broker whether it is still there
inline std::vector<uint8_t> MakePing() {
    return MakePacket(0xC0, {});
}

} // namespace MQTTPacketBuilder
