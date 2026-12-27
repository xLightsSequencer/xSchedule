/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "ListenerMQTT.h"
#include "ListenerManager.h"
#include "../xlights/src-core/outputs/IPOutput.h"
#include "../ScheduleManager.h"
#include "../ScheduleOptions.h"
#include "../xlights/src-core/utils/UtilFunctions.h"
#include "../xlights/src-ui-wx/shared/utils/wxUtilities.h"
#include "../MQTTPacket.h"

#include <wx/socket.h>

#include <log.h>

namespace {
std::string MQTTRefusedReason(int returnCode)
{
    switch (returnCode) {
    case 1: return "protocol version not supported";
    case 2: return "client id not accepted";
    case 3: return "broker unavailable";
    case 4: return "wrong user name or password";
    case 5: return "not allowed to connect";
    default: return "reason " + std::to_string(returnCode);
    }
}
}

ListenerMQTT::ListenerMQTT(ListenerManager* listenerManager, const std::string& ip, int port, const std::string& username, const std::string& password, const std::string& clientId, const std::string& localIP) : ListenerBase(listenerManager, localIP)
{
    _ip = ip;
    _port = port;
    _username = username;
    _password = password;
    _clientId = clientId;
}

void ListenerMQTT::Start()
{
    spdlog::debug("MQTT listener starting.");
    _thread = new ListenerThread(this, _localIP);
}

void ListenerMQTT::Stop()
{
    if (!_stop)
    {
        spdlog::debug("MQTT listener stopping.");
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

void ListenerMQTT::StartProcess(const std::string& localIP)
{
    _isOk = false;
    _rx.clear();

    if (Connect()) {
        spdlog::debug("ListenerMQTT listening");
        _timer.Connected(std::chrono::steady_clock::now());
        {
            // the broker may have forgotten our subscriptions when the connection dropped
            std::unique_lock<std::mutex> lock(_topicLock);
            _toSubscribe = _subscribed;
        }
        _isOk = true;
    } else if (!_stop) {
        spdlog::error("Failed to start MQTT Listener.");
        StopProcess();
        _timer.Lost(std::chrono::steady_clock::now());
    }
}

bool ListenerMQTT::Connect()
{
    wxIPV4address addr;
    addr.Hostname(_ip);
    addr.Service(_port);

    // NOWAIT_READ: a read with nothing to read returns, instead of waiting for the socket's own timeout of 10 minutes
    _client = std::make_unique<wxSocketClient>(wxSOCKET_NOWAIT_READ);
    if (!_client->Connect(addr, false)) {
        _client->WaitOnConnect(0, 500); // also true when the broker refuses
    }
    if (!_client->IsConnected()) {
        return false;
    }

    spdlog::debug("ListenerMQTT connected to {}:{}", _ip, _port);
    if (!Send(MQTTPacketBuilder::MakeConnect(_clientId, _username, _password, (uint16_t)MQTTConnectionTimer::KEEP_ALIVE.count()))) {
        spdlog::warn("MQTT connect packet not sent.");
        return false;
    }

    // Wait up to 2 seconds for the answer. What the broker sends right after it stays in _rx for Poll.
    const auto giveUp = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    MQTTPacket packet;
    auto res = MQTTParseResult::INCOMPLETE;
    while (res == MQTTParseResult::INCOMPLETE && !_stop && std::chrono::steady_clock::now() < giveUp) {
        const bool open = Receive(100);
        res = ParseMQTTPacket(_rx.data(), _rx.size(), packet);
        if (!open) break;
    }
    if (res != MQTTParseResult::OK || packet.type != 2) {
        if (!_stop) {
            spdlog::warn("MQTT broker {}:{} did not answer the connect packet.", _ip, _port);
        }
        return false;
    }
    if (packet.returnCode != 0) {
        spdlog::error("MQTT broker {}:{} refused the connection: {}.", _ip, _port, MQTTRefusedReason(packet.returnCode));
        return false;
    }
    _rx.erase(_rx.begin(), _rx.begin() + packet.length);
    return true;
}

bool ListenerMQTT::Send(const std::vector<uint8_t>& packet)
{
    _client->Write(packet.data(), packet.size());
    if (_client->Error() || _client->LastWriteCount() != packet.size()) {
        return false;
    }
    _timer.Sent(std::chrono::steady_clock::now());
    return true;
}

bool ListenerMQTT::Receive(long waitMS)
{
    _client->WaitForRead(0, waitMS);
    if (_stop) return true;

    uint8_t buffer[1500];
    _client->Read(buffer, sizeof(buffer));
    const size_t read = _client->LastReadCount();
    // the broker closed the connection (a read of nothing), or it broke off (an error); nothing to read is neither
    if (read == 0) return !_client->IsClosed() && !_client->Error();

    _rx.insert(_rx.end(), buffer, buffer + read);
    return true;
}

void ListenerMQTT::Lost(const std::string& why)
{
    spdlog::error("MQTT connection to {}:{} lost, reconnecting: {}.", _ip, _port, why);
    StopProcess();
    _timer.Lost(std::chrono::steady_clock::now());
}

void ListenerMQTT::Subscribe(const std::string& topic)
{
    // Only queued here: this runs on the main thread and the listener thread owns the socket. Poll sends it.
    std::unique_lock<std::mutex> lock(_topicLock);

    if (std::find(begin(_subscribed), end(_subscribed), topic) == end(_subscribed)) {
        _subscribed.push_back(topic);
    }
    if (std::find(begin(_toSubscribe), end(_toSubscribe), topic) == end(_toSubscribe)) {
        _toSubscribe.push_back(topic);
    }
}

bool ListenerMQTT::SendPendingSubscribes()
{
    std::list<std::string> pending;
    {
        std::unique_lock<std::mutex> lock(_topicLock);
        pending.swap(_toSubscribe);
    }

    for (const auto& topic : pending) {
        if (topic.length() > MQTTPacketBuilder::MAX_STRING) {
            spdlog::error("MQTT topic too long to subscribe to: {}.", topic);
            continue;
        }
        spdlog::info("MQTT subscribing to topic {}.", topic);
        if (!Send(MQTTPacketBuilder::MakeSubscribe(_msgId, topic))) {
            return false; // all topics are sent again after reconnecting
        }
        _msgId = (_msgId % 0xFFFF) + 1; // packet identifiers are 1-65535
    }
    return true;
}

void ListenerMQTT::StopProcess()
{
    _rx.clear();
    if (_client != nullptr) {
        _client.reset();
        spdlog::info("MQTT Listener closed.");
    }
    _isOk = false;
}

void ListenerMQTT::Poll()
{
    if (!_isOk) {
        if (_stop) return;
        if (!_timer.MayConnect(std::chrono::steady_clock::now())) {
            // returning straight away would spin the listener thread
            wxMilliSleep(100);
            return;
        }
        spdlog::info("MQTT listener connecting to {}:{}.", _ip, _port);
        StartProcess(_localIP);
        return;
    }

    if (!SendPendingSubscribes()) {
        Lost("a subscribe could not be sent");
        return;
    }

    //spdlog::debug("Polling for MQTT packet.");
    const bool open = Receive(500);
    if (_stop)
        return;

    // A read can hold part of a packet or several packets: take out the whole packets
    while (!_rx.empty()) {
        MQTTPacket packet;
        auto res = ParseMQTTPacket(_rx.data(), _rx.size(), packet);
        if (res == MQTTParseResult::INCOMPLETE) {
            break;
        }
        if (res == MQTTParseResult::INVALID) {
            Lost("invalid packet received");
            return;
        }

        if (packet.type == 3) {
            spdlog::debug("MQTT Topic: {}.", packet.topic);
            _listenerManager->ProcessPacket(GetType(), packet.topic, packet.payload);
        } else if (packet.type == 13) {
            _timer.PingAnswered();
        } else if (packet.type != 9) { // SUBACK
            spdlog::debug("Unexpected MQTT Packet: {}.", packet.type);
        }
        _rx.erase(_rx.begin(), _rx.begin() + packet.length);
    }

    if (!open) {
        Lost("the broker closed the connection");
        return;
    }

    // only after reading, so an answer that has already arrived counts
    const auto now = std::chrono::steady_clock::now();
    if (_timer.IsPingOverdue(now)) {
        Lost("the broker no longer answers");
    } else if (_timer.IsPingDue(now)) {
        if (Send(MQTTPacketBuilder::MakePing())) {
            _timer.PingSent(now);
        } else {
            Lost("a ping could not be sent");
        }
    }
}
