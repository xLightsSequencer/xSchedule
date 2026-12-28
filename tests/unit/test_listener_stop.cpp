// Stopping an event listener: the main thread, which makes the light frames, waits for the listener's thread (issue #180).

#include <catch2/catch_test_macros.hpp>

#include "Control.h"
#include "events/ListenerCSVFPP.h"
#include "events/ListenerManager.h"

#include <wx/socket.h>
#include <wx/utils.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <functional>
#include <string>

namespace {
std::atomic<int> syncs{ 0 };

long MsSince(std::chrono::steady_clock::time_point start) {
    return (long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start).count();
}

bool WaitFor(long ms, const std::function<bool()>& done) {
    auto start = std::chrono::steady_clock::now();
    while (!done() && MsSince(start) < ms) wxMilliSleep(5);
    return done();
}
} // namespace

// The listener only hands what it receives to the manager, which needs the whole application. This stands in for it.
int ListenerManager::Sync(const std::string&, long, const std::string&, long) {
    ++syncs;
    return 50;
}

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
