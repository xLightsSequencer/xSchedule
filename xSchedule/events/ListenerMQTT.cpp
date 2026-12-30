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
#include "../MQTTClientId.h"
#include "../MQTTPacket.h"

#include <wx/socket.h>

#ifndef __WXMSW__
#include <cerrno>
#include <fcntl.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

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

// Reads what has arrived without waiting. Above 0: the number of bytes; 0: nothing to read; below 0: the connection has gone.
// Not wxSocketClient::Read: it takes a connection that Windows has given up (WSAECONNABORTED) for one with nothing to
// read yet and tries again for ever, and outside Windows it waits.
int ReadArrived(wxSocketClient& client, uint8_t* buffer, size_t size)
{
#ifdef __WXMSW__
    const int read = ::recv(client.GetSocket(), (char*)buffer, (int)size, 0);
    if (read < 0 && WSAGetLastError() == WSAEWOULDBLOCK) return 0;
#else
    const int read = (int)::recv(client.GetSocket(), buffer, size, MSG_DONTWAIT);
    if (read < 0 && (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR)) return 0;
#endif
    return read > 0 ? read : -1; // a read of nothing: the other end has closed the connection
}

#ifndef __WXMSW__
// Outside Windows a wxSOCKET_BLOCK socket waits in connect() for as long as the system likes, which is minutes when the
// broker's computer is off, and Stop() on the main thread waits for the listener thread. So try the address first. Only a
// broker that goes away in the instant between this and the real connection can still hold it up.
bool AcceptsConnections(const wxIPV4address& addr, int waitMS)
{
    const int s = ::socket(AF_INET, SOCK_STREAM, 0);
    if (s < 0) return false;
    ::fcntl(s, F_SETFL, ::fcntl(s, F_GETFL, 0) | O_NONBLOCK);
    bool ok = ::connect(s, addr.GetAddressData(), (socklen_t)addr.GetAddressDataLen()) == 0;
    if (!ok && errno == EINPROGRESS) {
        pollfd waiting{ s, POLLOUT, 0 };
        int error = 0;
        socklen_t size = sizeof(error);
        ok = ::poll(&waiting, 1, waitMS) == 1 && ::getsockopt(s, SOL_SOCKET, SO_ERROR, &error, &size) == 0 && error == 0;
    }
    ::close(s);
    return ok;
}
#endif
}

ListenerMQTT::ListenerMQTT(ListenerManager* listenerManager, const std::string& ip, int port, const std::string& username, const std::string& password, const std::string& clientId, const std::string& localIP) : ListenerBase(listenerManager, localIP)
{
    _ip = ip;
    _port = port;
    _username = username;
    _password = password;
    _chosenClientId = clientId;
    _clientId = MQTTConnectionClientId(clientId); // kept when connecting again, so that the broker ends a dead connection
    _cleanSession = _clientId != clientId;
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
    struct Lookup {
        wxIPV4address addr;
        bool found = false;
    };
    auto lookup = std::make_shared<Lookup>(); // shared, because an abandoned lookup still uses it
    if (!DoneBeforeStop([lookup, ip = _ip] { lookup->found = lookup->addr.Hostname(ip); }, _stop)) {
        return false;
    }
    if (!lookup->found) {
        // the address would stay 0.0.0.0, which is this computer on Linux
        spdlog::warn("MQTT broker {} was not found.", _ip);
        return false;
    }
    wxIPV4address& addr = lookup->addr;
    addr.Service(_port);

#ifndef __WXMSW__
    if (!AcceptsConnections(addr, 500)) {
        return false;
    }
#endif

    // wxSOCKET_BLOCK: the socket belongs to this thread alone. Without it the main thread's event loop watches it too.
    _client = std::make_unique<wxSocketClient>(wxSOCKET_BLOCK);
    _client->SetTimeout(5); // for sending on Windows; the default is 10 minutes
    if (!_client->Connect(addr, false)) {
        _client->WaitOnConnect(0, 500); // also true when the broker refuses
    }
    if (!_client->IsConnected()) {
        return false;
    }

#ifndef __WXMSW__
    // the socket itself blocks here, so wxWidgets never gets to its own timeout
    const timeval sendTimeout{ 5, 0 };
    ::setsockopt(_client->GetSocket(), SOL_SOCKET, SO_SNDTIMEO, &sendTimeout, sizeof(sendTimeout));
#endif

    spdlog::debug("ListenerMQTT connected to {}:{}", _ip, _port);
    if (!Send(MQTTPacketBuilder::MakeConnect(_clientId, _username, _password, (uint16_t)MQTTConnectionTimer::KEEP_ALIVE.count(), _cleanSession))) {
        spdlog::warn("MQTT connect packet not sent.");
        return false;
    }

    // Wait up to 2 seconds for the answer. What the broker sends right after it stays in _rx for Poll.
    const auto giveUp = std::chrono::steady_clock::now() + std::chrono::seconds(2);
    MQTTPacket packet;
    auto res = MQTTParseResult::INCOMPLETE;
    while (res == MQTTParseResult::INCOMPLETE && !_stop && std::chrono::steady_clock::now() < giveUp) {
        const bool open = Receive(STOP_CHECK_MS);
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
    // also true when the connection has gone
    if (!_client->WaitForRead(0, waitMS) || _stop) return true;

    uint8_t buffer[1500];
    const int read = ReadArrived(*_client, buffer, sizeof(buffer));
    if (read > 0) {
        _rx.insert(_rx.end(), buffer, buffer + read);
        _timer.Heard();
    }
    return read > 0 || (read == 0 && _client->IsConnected());
}

void ListenerMQTT::Lost(const std::string& why)
{
    spdlog::error("MQTT connection to {}:{} lost, reconnecting: {}.", _ip, _port, why);
    StopProcess();
    _timer.Lost(std::chrono::steady_clock::now());
}

void ListenerMQTT::Subscribe(const std::list<std::string>& topics)
{
    // To subscribe again makes the broker send its retained messages again, and the events would run. This is also called
    // when only something else has changed, such as the mode.
    if (topics == _topics) return;
    _topics = topics;

    // Many brokers send a message once for each subscription that covers it, and every time the events would run. So
    // leave out what another topic covers already ("house/tree/dim" when there is "house/+/dim"), and unsubscribe from it
    // too: with a client id of the user's own the broker may still have it from an earlier run.
    std::list<std::string> wanted;
    for (const auto& topic : topics) {
        if (std::any_of(begin(wanted), end(wanted), [&](const std::string& it) { return MQTTTopicMatches(it, topic); })) continue;
        wanted.remove_if([&](const std::string& it) { return MQTTTopicMatches(topic, it); });
        wanted.push_back(topic);
    }

    // Only queued here: this runs on the main thread and the listener thread owns the socket. Poll sends it.
    std::unique_lock<std::mutex> lock(_topicLock);

    for (const auto& topic : _subscribed) {
        if (std::find(begin(wanted), end(wanted), topic) == end(wanted)) _toUnsubscribe.push_back(topic);
    }
    _toUnsubscribe.insert(end(_toUnsubscribe), begin(topics), end(topics));
    _toUnsubscribe.remove_if([&](const std::string& it) { return std::find(begin(wanted), end(wanted), it) != end(wanted); });
    _toSubscribe = wanted;
    _subscribed = wanted;
}

bool ListenerMQTT::SendPendingSubscribes()
{
    std::list<std::string> pending;
    std::list<std::string> gone;
    {
        std::unique_lock<std::mutex> lock(_topicLock);
        pending.swap(_toSubscribe);
        gone.swap(_toUnsubscribe);
    }

    for (const auto& topic : gone) {
        if (topic.empty() || topic.length() > MQTTPacketBuilder::MAX_STRING) continue; // was never subscribed to
        spdlog::info("MQTT unsubscribing from topic {}.", topic);
        if (!Send(MQTTPacketBuilder::MakeUnsubscribe(_msgId, topic))) {
            return false;
        }
        _msgId = (_msgId % 0xFFFF) + 1;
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
            wxMilliSleep(STOP_CHECK_MS);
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
    // a short wait, so that a stop is noticed soon while the broker has nothing to say
    const bool open = Receive(STOP_CHECK_MS);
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
        } else if (packet.type != 9 && packet.type != 11 && packet.type != 13) { // SUBACK, UNSUBACK, PINGRESP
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
