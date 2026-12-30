// Starting and stopping event listeners. The main thread, which makes the light frames, waits for the listener's thread
// (issue #180) and must keep its hands off the listener's socket (issue #285).

#include <catch2/catch_test_macros.hpp>

#include "Control.h"
#include "MQTTPacket.h"
#include "ScheduleOptions.h"
#include "events/ListenerARTNet.h"
#include "events/ListenerCSVFPP.h"
#include "events/ListenerE131.h"
#include "events/ListenerFPP.h"
#include "events/ListenerMQTT.h"
#include "events/ListenerManager.h"
#include "events/ListenerOSC.h"
#include "events/ListenerSerial.h"

#include <wx/socket.h>
#include <wx/utils.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <functional>
#include <future>
#include <memory>
#include <string>
#include <vector>

#ifndef __WXMSW__
#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

namespace {
std::atomic<int> syncs{ 0 };
std::atomic<int> packets{ 0 };

long MsSince(std::chrono::steady_clock::time_point start) {
    return (long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
}

bool WaitFor(long ms, const std::function<bool()>& done) {
    auto start = std::chrono::steady_clock::now();
    while (!done() && MsSince(start) < ms) wxMilliSleep(5);
    return done();
}
} // namespace

// The listeners only hand what they receive to the manager, which needs the whole application. These stand in for it.
int ListenerManager::Sync(const std::string&, long, const std::string&, long) {
    ++syncs;
    return 50;
}
void ListenerManager::SyncOSCStep(const std::string&, const std::string&, long, int32_t, float, const std::string&) {}
long ListenerManager::GetStepMMSSIndex(int&) const { return NO_STEP; }
void ListenerManager::ProcessPacket(const std::string&, int, uint8_t*, long) {}
void ListenerManager::ProcessPacket(const std::string&, const std::string&, uint8_t*, long, int) { ++packets; }
void ListenerManager::ProcessPacket(const std::string&, const std::string&) {}
void ListenerManager::ProcessPacket(const std::string&, const std::string&, const std::string&, const std::string&, const std::string&) {}
void ListenerManager::ProcessPacket(const std::string&, const std::string&, const std::string&) {}

TEST_CASE("An idle network listener stops without holding up the lights", "[listener][port]") {
    wxSocketBase::Initialize();
    long quickest = 10000;
    for (int i = 0; i < 4; ++i) {
        ListenerCSVFPP listener(nullptr, "127.0.0.1");
        listener.Start();
        if (!WaitFor(5000, [&] { return listener.IsOk(); })) SKIP("the port is in use");
        // the read used to wait a second at a time: stop at different moments of it
        wxMilliSleep(100 + 60 * i);
        auto start = std::chrono::steady_clock::now();
        listener.Stop();
        quickest = std::min(quickest, MsSince(start));
    }
    CHECK(quickest < 400); // it took 600 ms or more every time; a busy computer can make one of them late, not all
    wxSocketBase::Shutdown();
}

TEST_CASE("A network listener still receives what is sent to it", "[listener][port]") {
    wxSocketBase::Initialize();
    {
        ListenerCSVFPP listener(nullptr, "127.0.0.1");
        listener.Start();
        if (!WaitFor(5000, [&] { return listener.IsOk(); })) SKIP("the port is in use");
        syncs = 0;

        wxIPV4address from, to;
        from.Hostname("127.0.0.1");
        from.Service(0);
        to.Hostname("127.0.0.1");
        to.Service(FPP_CTRL_CSV_PORT);
        wxDatagramSocket sender(from, wxSOCKET_NOWAIT);
        for (int second = 1; second <= 3; ++second) {
            const std::string packet = "FPP,1,0," + std::to_string(SYNC_PKT_SYNC) + ",Song.fseq," + std::to_string(second) + ",0\n";
            sender.SendTo(to, packet.c_str(), (wxUint32)packet.size());
            CHECK(WaitFor(5000, [&] { return syncs == second; }));
        }
        listener.Stop();
    }
    wxSocketBase::Shutdown();
}

TEST_CASE("A listener for MQTT asks for each message once and lets go of topics that have gone", "[listener][mqtt]") {
    wxSocketBase::Initialize();
    {
        // a broker that answers the connect packet and keeps the rest
        wxIPV4address any;
        any.Hostname("127.0.0.1");
        any.Service(0);
        wxSocketServer server(any, wxSOCKET_BLOCK);
        REQUIRE(server.IsOk());
        wxIPV4address at;
        server.GetLocal(at);

        ListenerMQTT listener(nullptr, "127.0.0.1", at.Service(), "token", "", "me");
        CHECK(listener.HasLogin("token", "", "me"));
        CHECK_FALSE(listener.HasLogin("token", "secret", "me"));
        CHECK_FALSE(listener.HasLogin("other", "", "me"));
        CHECK_FALSE(listener.HasLogin("token", "", "you"));
        listener.Subscribe({ "house/tree/dim", "house/+/dim", "show", "house/+/dim" });
        listener.Start();

        std::unique_ptr<wxSocketBase> client;
        std::vector<uint8_t> received;
        auto next = [&] { // the next whole packet
            MQTTPacket packet;
            while (ParseMQTTPacket(received.data(), received.size(), packet) == MQTTParseResult::INCOMPLETE) {
                if (!client->WaitForRead(10)) return std::vector<uint8_t>();
                uint8_t byte = 0;
                client->Read(&byte, 1);
                if (client->LastReadCount() == 0) return std::vector<uint8_t>();
                received.push_back(byte);
            }
            std::vector<uint8_t> whole;
            whole.swap(received);
            return whole;
        };
        using namespace MQTTPacketBuilder;
        // Outside Windows it first tries whether the broker answers, with a connection of its own. And it connects again when
        // this test was too slow to answer.
        std::vector<uint8_t> first;
        while (first.empty()) {
            REQUIRE(server.WaitForAccept(60));
            client.reset(server.Accept(false));
            REQUIRE(client != nullptr);
            received.clear();
            const auto connect = next();
            if (connect.empty()) continue;
            REQUIRE(connect == MakeConnect("me", "token", "", 60));
            const uint8_t accepted[] = { 0x20, 2, 0, 0 };
            client->Write(accepted, sizeof(accepted));
            first = next();
        }
        // covered by "house/+/dim", but the broker may still have it from an earlier run
        CHECK(first == MakeUnsubscribe(1, "house/tree/dim"));
        CHECK(next() == MakeSubscribe(2, "house/+/dim"));
        CHECK(next() == MakeSubscribe(3, "show"));

        // the same topics again send nothing, or the broker would send its retained messages again: the packets that come
        // next belong to the change after it
        listener.Subscribe({ "house/tree/dim", "house/+/dim", "show", "house/+/dim" });
        CHECK_FALSE(client->WaitForRead(0, 300));
        listener.Subscribe({ "show", "house/#" });
        CHECK(next() == MakeUnsubscribe(4, "house/+/dim"));
        CHECK(next() == MakeSubscribe(5, "show"));
        CHECK(next() == MakeSubscribe(6, "house/#"));
        listener.Stop();
    }
    wxSocketBase::Shutdown();
}

TEST_CASE("A name server that doesn't answer can't hold up the stop of an MQTT listener", "[listener][mqtt]") {
    std::atomic<bool> stop = false;
    auto done = std::make_shared<std::atomic<bool>>(false);
    CHECK(DoneBeforeStop([done] { *done = true; }, stop));
    CHECK(*done);

    // work that only ends when this test lets it: without the look at stop this would never come back
    auto letGo = std::make_shared<std::promise<void>>();
    auto ended = std::make_shared<std::promise<void>>();
    stop = true;
    CHECK_FALSE(DoneBeforeStop([letGo, ended] { letGo->get_future().wait(); ended->set_value(); }, stop));
    letGo->set_value();
    ended->get_future().wait();
}

#ifndef __WXMSW__
namespace {
// The flags of this program's UDP socket on a port, -1 when there is none
int UDPSocketFlags(int port) {
    for (int fd = 0; fd < 1024; ++fd) {
        int type = 0;
        socklen_t size = sizeof(type);
        if (getsockopt(fd, SOL_SOCKET, SO_TYPE, &type, &size) != 0 || type != SOCK_DGRAM) continue;
        sockaddr_in address{};
        size = sizeof(address);
        if (getsockname(fd, (sockaddr*)&address, &size) == 0 && address.sin_family == AF_INET && ntohs(address.sin_port) == port) return fcntl(fd, F_GETFL);
    }
    return -1;
}
} // namespace

// wxWidgets makes a socket non-blocking when it lets the main loop watch it. The main loop could then use a socket that the
// listener's thread had just deleted, and the program crashed.
TEST_CASE("The main loop doesn't watch the sockets of listeners", "[listener][port]") {
    OSCOptions options;
    options.SetClientPort(19002);
    struct Case {
        int port;
        std::function<ListenerBase*()> make;
    };
    const std::vector<Case> cases = {
        { 5568, [] { return new ListenerE131(nullptr, "127.0.0.1"); } },
        { 6454, [] { return new ListenerARTNet(nullptr, "127.0.0.1"); } },
        { FPP_CTRL_PORT, [] { return new ListenerFPP(nullptr, "127.0.0.1"); } },
        { FPP_CTRL_CSV_PORT, [] { return new ListenerCSVFPP(nullptr, "127.0.0.1"); } },
        { 19002, [&] { return new ListenerOSC(nullptr, "127.0.0.1", options); } },
    };
    wxSocketBase::Initialize();
    int started = 0;
    for (const auto& c : cases) {
        std::unique_ptr<ListenerBase> listener(c.make());
        CAPTURE(listener->GetType());
        listener->Start();
        if (WaitFor(5000, [&] { return listener->IsOk(); })) {
            ++started;
            const int flags = UDPSocketFlags(c.port);
            CHECK(flags != -1);
            CHECK((flags & O_NONBLOCK) == 0);
        }
        listener->Stop();
    }
    wxSocketBase::Shutdown();
    if (started < (int)cases.size()) SKIP("a port is in use");
}

TEST_CASE("A serial listener notices that its port has gone", "[listener][serial]") {
    const int adapter = posix_openpt(O_RDWR | O_NOCTTY);
    REQUIRE(adapter >= 0);
    REQUIRE(grantpt(adapter) == 0);
    REQUIRE(unlockpt(adapter) == 0);

    ListenerSerial listener(nullptr, ptsname(adapter), "8N1", 57600, "DMX");
    listener.StartProcess("");
    REQUIRE(listener.IsOk());

    // nothing to read is no reason to give up the port
    for (int i = 0; i < 20; ++i) listener.Poll();
    CHECK(listener.IsOk());

    packets = 0;
    const uint8_t dmx[] = { 0x7E, 6, 2, 0, 0, 255, 0xE7 };
    REQUIRE(write(adapter, dmx, sizeof(dmx)) == (ssize_t)sizeof(dmx));
    CHECK(WaitFor(5000, [&] { listener.Poll(); return packets == 1; }));
    CHECK(listener.IsOk());

    close(adapter); // unplugged
    WaitFor(5000, [&] { listener.Poll(); return !listener.IsOk(); });
    CHECK_FALSE(listener.IsOk()); // so its thread opens the port again when it is back
    listener.StopProcess();
}
#endif
