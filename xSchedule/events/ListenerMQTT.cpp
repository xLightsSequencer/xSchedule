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
    wxIPV4address addr;
    addr.Hostname(_ip);
    addr.Service(_port);

    //int keepalive = 60;
    //if (!_client.SetOption(SOL_SOCKET, SO_KEEPALIVE, &keepalive, sizeof(keepalive))) {
    //    spdlog::error("Failed to set MQTT Socket keepalive.");
    //}

    if (_client.Connect(addr, false) || _client.WaitOnConnect(0, 500))
    {
        spdlog::debug("ListenerMQTT connected to {}:{}", _ip, _port);
        const std::vector<uint8_t> packet = MQTTPacketBuilder::MakeConnect(_clientId, _username, _password, 0);
        _client.Write(packet.data(), packet.size());
        if (_client.LastWriteCount() != packet.size()) {
            spdlog::warn("MQTT connect packet only partly sent.");
        }
        uint8_t buffer[1500];
        memset(buffer, 0x00, sizeof(buffer));
        _client.WaitForRead(0, 500);

        _client.Peek(buffer, sizeof(buffer));

        // wait for up to 100ms for data
        int i = 0;
        while (_client.LastCount() == 0 && i < 100)
        {
            wxMilliSleep(1);
            _client.Peek(buffer, sizeof(buffer));
            i++;
        }

        _client.Read(buffer, std::min((int)_client.LastCount(), (int)sizeof(buffer)));
        if (_client.GetLastIOReadSize() > 0)
        {
            if ((buffer[0] & 0xF0) >> 4 == 2)
            {
                _isOk = true;
            }
        }
        if (_isOk) {
            spdlog::debug("ListenerMQTT listening");
        }
    }

    if (!_isOk) {
        spdlog::error("Failed to start MQTT Listener.");
    }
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

bool ListenerMQTT::SendSubscribe(const std::string& topic)
{
    if (topic.length() > MQTTPacketBuilder::MAX_STRING) {
        spdlog::error("MQTT topic too long to subscribe to: {}.", topic);
        return true; // drop it rather than retrying forever
    }

    spdlog::info("MQTT subscribing to topic {}.", topic);
    const std::vector<uint8_t> packet = MQTTPacketBuilder::MakeSubscribe(_msgId, topic);
    _msgId = (_msgId % 0xFFFF) + 1; // packet identifiers are 1-65535
    _client.Write(packet.data(), packet.size());
    return !_client.Error() && _client.LastWriteCount() == packet.size();
}

void ListenerMQTT::SendPendingSubscribes()
{
    std::list<std::string> pending;
    {
        std::unique_lock<std::mutex> lock(_topicLock);
        pending.swap(_toSubscribe);
    }

    std::list<std::string> failed;
    for (const auto& topic : pending) {
        if (!_isOk || !SendSubscribe(topic)) {
            spdlog::debug("MQTT Failed to subscribe to {}", topic);
            failed.push_back(topic);
        }
    }

    if (!failed.empty()) {
        std::unique_lock<std::mutex> lock(_topicLock);
        for (const auto& topic : failed) {
            if (std::find(begin(_toSubscribe), end(_toSubscribe), topic) == end(_toSubscribe)) {
                _toSubscribe.push_back(topic);
            }
        }
    }
}

void ListenerMQTT::Reconnect()
{
    if (std::chrono::steady_clock::now() < _nextRetry) {
        // returning straight away would spin the listener thread
        wxMilliSleep(100);
        return;
    }

    spdlog::info("MQTT listener connecting to {}:{}.", _ip, _port);
    StopProcess();
    StartProcess(_localIP);

    if (_isOk) {
        _retryDelay = std::chrono::seconds(1);
        // the broker forgets our subscriptions when the connection drops
        std::unique_lock<std::mutex> lock(_topicLock);
        _toSubscribe = _subscribed;
    } else {
        _retryDelay = std::min(_retryDelay * 2, std::chrono::milliseconds(std::chrono::minutes(1)));
    }
    _nextRetry = std::chrono::steady_clock::now() + _retryDelay;
}

void ListenerMQTT::StopProcess()
{
    spdlog::info("MQTT Listener stopping.");
    _rx.clear();
    if (_client.IsConnected()) {
        _client.Close();
        spdlog::info("MQTT Listener closed.");
    }
    _isOk = false;
}

void ListenerMQTT::Poll()
{
    if (!_isOk) {
        if (!_stop) {
            Reconnect();
        }
        return;
    }

    // IsConnected() stays true when the broker closes the connection; a read of 0 bytes sets IsClosed()
    if (!_client.IsConnected() || _client.IsClosed()) {
        spdlog::error("MQTT client has disconnected; reconnecting.");
        _isOk = false;
        _rx.clear();
        _retryDelay = std::chrono::seconds(1);
        _nextRetry = std::chrono::steady_clock::now() + _retryDelay;
        return;
    }

    SendPendingSubscribes();

    //spdlog::debug("Polling for MQTT packet.");
    _client.WaitForRead(0, 500);
    if (_stop)
        return;

    unsigned char buffer[1500];
    _client.Peek(buffer, sizeof(buffer));
    if (_client.LastCount() == 0) return;

    _client.Read(buffer, std::min((int)_client.LastCount(), (int)sizeof(buffer)));
    if (_stop)
        return;

    size_t readSize = _client.GetLastIOReadSize();
    if (readSize == 0) {
        return;
    }

    // A read can hold part of a packet or several packets: collect the bytes and take out whole packets
    _rx.insert(_rx.end(), buffer, buffer + std::min(readSize, sizeof(buffer)));

    while (!_rx.empty()) {
        MQTTPacket packet;
        auto res = ParseMQTTPacket(_rx.data(), _rx.size(), packet);
        if (res == MQTTParseResult::INCOMPLETE) {
            break;
        }
        if (res == MQTTParseResult::INVALID) {
            spdlog::error("Invalid MQTT packet; reconnecting.");
            _client.Close();
            _isOk = false;
            _rx.clear();
            _retryDelay = std::chrono::seconds(1);
            _nextRetry = std::chrono::steady_clock::now() + _retryDelay;
            return;
        }

        if (packet.type == 3) {
            spdlog::debug("MQTT Topic: {}.", packet.topic);
            _listenerManager->ProcessPacket(GetType(), packet.topic, packet.payload);
        } else if (packet.type == 9 || packet.type == 13) {
            // SUBACK, PINGRESP
        } else {
            spdlog::debug("Unexpected MQTT Packet: {}.", packet.type);
        }
        _rx.erase(_rx.begin(), _rx.begin() + packet.length);
    }
}
