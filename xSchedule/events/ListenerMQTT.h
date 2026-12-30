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
#include <atomic>
#include <chrono>
#include <functional>
#include <future>
#include <list>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <wx/sckipc.h>
#include <wx/wx.h>

// Received MQTT packets: kept free of the socket so it can be tested
enum class MQTTParseResult { OK,
                             INCOMPLETE,
                             INVALID };
struct MQTTPacket {
    int type = 0;
    size_t length = 0; // bytes the whole packet takes in the stream
    std::string topic;   // PUBLISH only
    std::string payload; // PUBLISH only
    int returnCode = 0;  // CONNACK only: 0 when the broker accepted the connection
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
    packet.returnCode = 0;

    if (packet.type == 2) {
        // CONNACK: flags, then the return code
        if (remaining < 2) return MQTTParseResult::INVALID;
        packet.returnCode = data[index + 1];
    } else if (packet.type == 3) {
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

// Keeping the connection to the broker: when to ask whether it is still there, when it counts as lost and when to
// connect again. The time is passed in, so it can be tested.
class MQTTConnectionTimer {
public:
    using Time = std::chrono::steady_clock::time_point;

    // sent in the connect packet: the broker gives up on us after one and a half times this
    static constexpr std::chrono::seconds KEEP_ALIVE{ 60 };
    // A connection that only receives can't tell a quiet broker from one that has gone, so a ping is sent this long
    // after the last packet sent, and the broker has PING_TIMEOUT to answer it
    static constexpr std::chrono::seconds PING_AFTER{ 30 };
    static constexpr std::chrono::seconds PING_TIMEOUT{ 10 };
    // The wait before connecting again doubles from MIN_RETRY to MAX_RETRY. It only starts over once a connection has
    // lasted for STABLE, so a broker that accepts us and then drops us isn't asked every second.
    static constexpr std::chrono::seconds MIN_RETRY{ 1 };
    static constexpr std::chrono::seconds MAX_RETRY{ 60 };
    static constexpr std::chrono::seconds STABLE{ 10 };

    void Connected(Time now) {
        _connected = true;
        _connectedAt = now;
        _lastSent = now;
        _pingWaiting = false;
    }
    void Sent(Time now) {
        _lastSent = now;
    }
    bool IsPingDue(Time now) const {
        return _connected && !_pingWaiting && now - _lastSent >= PING_AFTER;
    }
    void PingSent(Time now) {
        _lastSent = now;
        _pingSentAt = now;
        _pingWaiting = true;
    }
    // Anything the broker sends shows that it is there: behind a queue of messages its answer to a ping can take a while.
    void Heard() {
        _pingWaiting = false;
    }
    bool IsPingOverdue(Time now) const {
        return _connected && _pingWaiting && now - _pingSentAt >= PING_TIMEOUT;
    }
    // the connection was lost or could not be made
    void Lost(Time now) {
        if (_connected && now - _connectedAt >= STABLE) {
            _retryDelay = MIN_RETRY;
        }
        _connected = false;
        _pingWaiting = false;
        _retryAt = now + _retryDelay;
        _retryDelay = std::min(_retryDelay * 2, MAX_RETRY);
    }
    bool MayConnect(Time now) const {
        return !_connected && now >= _retryAt;
    }

private:
    bool _connected = false;
    bool _pingWaiting = false;
    Time _connectedAt;
    Time _lastSent;
    Time _pingSentAt;
    Time _retryAt;
    std::chrono::seconds _retryDelay = MIN_RETRY;
};

// Runs work on a thread of its own and waits for it, but no longer than until stop is set. To look up a name can take many
// seconds when the name server doesn't answer, and Stop() on the main thread waits for the listener thread. After false
// the work is still going on, so it may only use what it owns.
inline bool DoneBeforeStop(std::function<void()> work, const std::atomic<bool>& stop)
{
    std::packaged_task<void()> task(std::move(work));
    const auto done = task.get_future();
    std::thread(std::move(task)).detach();
    while (done.wait_for(std::chrono::milliseconds(20)) != std::future_status::ready) {
        if (stop) return false;
    }
    return true;
}

class ListenerMQTT : public ListenerBase {
    std::string _ip = "127.0.0.1";
    std::string _username = "";
    std::string _password = "";
    std::string _clientId = "xSchedule";
    std::string _chosenClientId; // as it is in the event
    bool _cleanSession = false; // the broker forgets the client when it disconnects
    int _port = 1883;
    // A new one for every connection: a wxSocketClient that has seen the other end close keeps reporting that. Made
    // and used on the listener thread only.
    std::unique_ptr<wxSocketClient> _client;
    std::list<std::string> _topics; // what the events want; only used on the main thread
    // topics still to send a subscribe or unsubscribe for; filled on the main thread, sent by the listener thread, which
    // is the only thread that uses the socket
    std::list<std::string> _toSubscribe;
    std::list<std::string> _toUnsubscribe;
    // every topic asked for, to subscribe again after reconnecting
    std::list<std::string> _subscribed;
    std::mutex _topicLock;
    MQTTConnectionTimer _timer;
    int _msgId = 1;
    std::vector<uint8_t> _rx; // received bytes not yet making a whole packet

    bool Connect();
    void Lost(const std::string& why);
    // false when the connection has gone
    bool Send(const std::vector<uint8_t>& packet);
    // adds what has arrived to _rx, waiting for up to waitMS; false when the connection has gone
    bool Receive(long waitMS);
    bool SendPendingSubscribes();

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
    bool HasLogin(const std::string& username, const std::string& password, const std::string& clientId) const {
        return _username == username && _password == password && _chosenClientId == clientId;
    }
    // all the topics the events want
    void Subscribe(const std::list<std::string>& topics);
};
