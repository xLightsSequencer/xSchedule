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
#include <chrono>
#include <list>
#include <mutex>
#include <string>
#include <vector>

#include <wx/sckipc.h>
#include <wx/wx.h>

class wxDatagramSocket;

// Received MQTT packets: kept free of the socket so it can be tested
enum class MQTTParseResult { OK,
                             INCOMPLETE,
                             INVALID };
struct MQTTPacket {
    int type = 0;
    size_t length = 0; // bytes the whole packet takes in the stream
    std::string topic;   // PUBLISH only
    std::string payload; // PUBLISH only
};
constexpr size_t MQTT_MAX_PACKET = 256 * 1024;
// Takes the first whole packet out of the received bytes. INCOMPLETE: wait for more bytes; INVALID: the stream
// can't be trusted any more.
inline MQTTParseResult ParseMQTTPacket(const uint8_t* data, size_t size, MQTTPacket& packet)
{
    if (size < 2) return MQTTParseResult::INCOMPLETE;

    // remaining length: 1 to 4 bytes, 7 bits each
    size_t remaining = 0;
    size_t index = 1;
    int shift = 0;
    for (;;) {
        if (index >= size) return MQTTParseResult::INCOMPLETE;
        uint8_t b = data[index++];
        remaining |= (size_t)(b & 0x7F) << shift;
        if ((b & 0x80) == 0) break;
        shift += 7;
        if (shift > 21) return MQTTParseResult::INVALID;
    }
    if (remaining > MQTT_MAX_PACKET) return MQTTParseResult::INVALID;
    if (size - index < remaining) return MQTTParseResult::INCOMPLETE;

    packet.type = (data[0] & 0xF0) >> 4;
    packet.length = index + remaining;
    packet.topic.clear();
    packet.payload.clear();

    if (packet.type == 3) {
        // PUBLISH: topic (2 byte length + bytes), packet id if QoS > 0, then the payload
        const uint8_t* body = data + index;
        if (remaining < 2) return MQTTParseResult::INVALID;
        size_t topicLen = ((size_t)body[0] << 8) | body[1];
        size_t pos = 2;
        if (remaining - pos < topicLen) return MQTTParseResult::INVALID;
        packet.topic.assign((const char*)body + pos, topicLen);
        pos += topicLen;
        int qos = (data[0] >> 1) & 0x03;
        if (qos > 0) {
            if (remaining - pos < 2) return MQTTParseResult::INVALID;
            pos += 2;
        }
        packet.payload.assign((const char*)body + pos, remaining - pos);
    }
    return MQTTParseResult::OK;
}

class ListenerMQTT : public ListenerBase {
    std::string _ip = "127.0.0.1";
    std::string _username = "";
    std::string _password = "";
    std::string _clientId = "xSchedule";
    bool _cleanSession = false; // the broker forgets the client when it disconnects
    int _port = 1883;
    wxSocketClient _client;
    // topics still to send a subscribe for; filled on the main thread, sent by the listener thread, which is the
    // only thread that uses the socket
    std::list<std::string> _toSubscribe;
    // every topic asked for, to subscribe again after reconnecting
    std::list<std::string> _subscribed;
    std::mutex _topicLock;
    std::chrono::steady_clock::time_point _nextRetry;
    std::chrono::milliseconds _retryDelay = std::chrono::seconds(1);
    int _msgId = 1;
    std::vector<uint8_t> _rx; // received bytes not yet making a whole packet

    bool SendSubscribe(const std::string& topic);
    void SendPendingSubscribes();
    void Reconnect();

public:
    ListenerMQTT(ListenerManager* _listenerManager, const std::string& ip, int port, const std::string& username = "", const std::string& password = "", const std::string& clientId = "", const std::string& localIP = "");
    virtual ~ListenerMQTT() {
    }
    virtual void Start() override;
    virtual void Stop() override;
    virtual std::string GetType() const override {
        return "MQTT";
    }
    virtual void StartProcess(const std::string& localIP) override;
    virtual void StopProcess() override;
    virtual void Poll() override;
    virtual bool PollsWhenNotOk() const override {
        return true;
    }
    std::string GetBrokerIP() const {
        return _ip;
    }
    int GetBrokerPort() const {
        return _port;
    }
    void Subscribe(const std::string& topic);
};
