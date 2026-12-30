// What other programs and players on the network get from xSchedule and tell it, all of it on 127.0.0.1.
#include "support/Show.h"
#include "ScheduleOptions.h"
#include "md5.h"
#include "nlohmann/json.hpp"

#include <algorithm>
#include <cstring>

namespace {
std::string OscOptions(int masterPort, int remotePort) {
    return "<OSC ServerPort=\"" + std::to_string(masterPort) + "\" ClientPort=\"" + std::to_string(remotePort) +
           "\" IP=\"127.0.0.1\" Time=\"Milliseconds (int)\" TimeBased=\"True\"/>";
}
// sends a packet until it has done its work: the first ones can be lost while the listener starts
bool Reacts(Show& s, const std::function<void()>& send, const std::function<bool()>& done) {
    return s.Until([&] {
        if (done()) return true;
        send();
        s.Run(0.1);
        return done();
    });
}
// one request, answered while the program runs
std::string Request(Show& s, const std::string& path, const std::string& headers = "", const std::string& body = "") {
    const int c = socket(AF_INET, SOCK_STREAM, 0);
    const sockaddr_in a = Local(s.port);
    REQUIRE(connect(c, (const sockaddr*)&a, sizeof a) == 0);
    fcntl(c, F_SETFL, O_NONBLOCK);
    const std::string r = std::string(body == "" ? "GET " : "POST ") + path + " HTTP/1.1\r\nHost: 127.0.0.1\r\n" + headers +
                          (body == "" ? "" : "Content-Length: " + std::to_string(body.size()) + "\r\n") + "\r\n" + body;
    send(c, r.data(), r.size(), 0);
    std::string got;
    CHECK(s.Until([&] {
        char b[4096];
        for (ssize_t n; (n = recv(c, b, sizeof b, 0)) > 0;) got.append(b, n);
        const auto h = got.find("\r\n\r\n");
        const auto l = got.find("Content-Length: ");
        return h != std::string::npos && l != std::string::npos && got.size() >= h + 4 + atoi(got.c_str() + l + 16);
    }));
    close(c);
    return got;
}
std::string Body(const std::string& response) {
    const auto h = response.find("\r\n\r\n");
    return h == std::string::npos ? "" : response.substr(h + 4);
}
}  // namespace

TEST_CASE("OSC remotes get the time of the step, and one stop when the show is paused or the master goes", "[sync]") {
    const int port = FreePort();
    Receiver remote(port);
    Show s(Show::List("P", Show::Step("A", Show::Delay(100))), Show::Options("", OscOptions(port, FreePort())));
    std::vector<int> times;
    // the packets that came until now; every one has to be for this step
    auto read = [&] {
        for (Bytes b = remote.Next(); !b.empty(); b = remote.Next()) {
            REQUIRE(b.size() == Osc("/Timecode/A", 0).size());
            CHECK(std::string((const char*)b.data()) == "/Timecode/A");
            const uint8_t* n = &b[b.size() - 4];
            times.push_back(n[0] << 24 | n[1] << 16 | n[2] << 8 | n[3]);
        }
    };
    REQUIRE(s.Do("Set mode", "master_osc"));
    REQUIRE(s.Do("Play specified playlist", "P"));
    CHECK(s.Until([&] { read(); return !times.empty() && times.back() > 500; }));
    CHECK(std::is_sorted(times.begin(), times.end()));
    CHECK(times.back() <= (int)s.Position());

    REQUIRE(s.Do("Pause"));
    CHECK(s.Until([&] { read(); return !times.empty() && times.back() == -1; }));
    const int paused = (int)s.Position();
    times.clear();
    s.Run(0.5);
    read();
    CHECK(times.empty());

    REQUIRE(s.Do("Pause"));
    CHECK(s.Until([&] { read(); return !times.empty() && times.back() > paused + 200; }));
    CHECK((!times.empty() && times.front() >= paused));

    times.clear();
    REQUIRE(s.Do("Set mode", "standalone"));
    s.Run(0.5);
    read();
    CHECK(std::count(times.begin(), times.end(), -1) == 1);
    CHECK((!times.empty() && times.back() == -1));
}

TEST_CASE("an OSC remote follows its master, also after its port was changed", "[sync]") {
    const int port = FreePort(), other = FreePort();
    Show s(Show::List("P", Show::Step("A", Show::Delay(100)) + Show::Step("B", Show::Delay(100))), Show::Options("", OscOptions(FreePort(), port)));
    REQUIRE(s.Do("Set mode", "remote_osc"));
    CHECK(Reacts(s, [&] { SendUdp(port, Osc("/Timecode/B", 20000)); }, [&] { return s.Running() == "B"; }));
    CHECK((s.Running() == "B" && s.Position() >= 20000));
    SendUdp(port, Osc("/Timecode/B", -1));
    CHECK(s.Until([&] { return s.Running() == ""; }));

    s.SM()->GetOptions()->GetOSCOptions()->SetClientPort(other);
    REQUIRE(s.Do("Set mode", "remote_osc"));
    CHECK(Reacts(s, [&] { SendUdp(other, Osc("/Timecode/A", 30000)); }, [&] { return s.Running() == "A"; }));
}

// The listeners' sockets belong to threads of their own. When the main loop watched them too, this crashed on Linux.
TEST_CASE("changing the mode while OSC packets arrive is safe", "[sync]") {
    const int port = FreePort();
    Show s(Show::List("P", Show::Step("A", Show::Delay(100))), Show::Options("", OscOptions(FreePort(), port)));
    Sender packets(port, Osc("/x", 1));
    for (int i = 0; i < 20; ++i) {
        CAPTURE(i);
        REQUIRE(s.Do("Set mode", "remote_osc"));
        s.Run(0.15);
        REQUIRE(s.Do("Set mode", "standalone"));
        // a new socket in the place of the one that is gone
        const int c = socket(AF_INET, SOCK_STREAM, 0);
        const sockaddr_in a = Local(s.port);
        CHECK(connect(c, (const sockaddr*)&a, sizeof a) == 0);
        s.Run(0.02);
        close(c);
        s.Run(0.02);
    }
}

TEST_CASE("E1.31, OSC and Art-Net packets run their commands", "[events][port]") {
    const int osc = FreePort();
    const std::string events =
        R"(<Events><EventE131 Universe="5" Channel="3" Command="Set brightness to n%" Name="a" CommandParm1="%CHVALUE100%" CommandParm2="" CommandParm3="" Condition="On Change" Threshold="1"/>)"
        R"(<EventOSC Path="/go" Parm1Type="Integer" Parm2Type="None" Parm3Type="None" Command="Play specified playlist" Name="b" CommandParm1="P" CommandParm2="" CommandParm3="" Condition="Equals" Threshold="0"/>)"
        R"(<EventARTNet Universe="6" Channel="2" Command="Play specified playlist" Name="c" CommandParm1="Q" CommandParm2="" CommandParm3="" Condition="Equals" Threshold="9"/></Events>)";
    Show s(Show::List("P", Show::Step("A", Show::Delay(100))) + Show::List("Q", Show::Step("Q1", Show::Delay(100))), Show::Options("", events + OscOptions(FreePort(), osc)));

    Bytes e131(126 + 512, 0);
    e131[1] = 0x10;
    memcpy(&e131[4], "ASC-E1.17", 9);
    e131[16] = 0x72;
    e131[17] = 0x6e;
    e131[21] = 4;
    e131[43] = 2;
    e131[114] = 5; // universe
    e131[117] = 2;
    e131[118] = 0xa1;
    e131[122] = 1;
    e131[123] = 2;
    e131[124] = 1;
    e131[126 + 2] = 128;
    CHECK(Reacts(s, [&] { ++e131[111]; SendUdp(5568, e131); }, [&] { return s.SM()->GetBrightness() == 50; }));

    CHECK(Reacts(s, [&] { SendUdp(osc, Osc("/go", 1)); }, [&] { return s.Running() == "A"; }));

    Bytes artnet(18 + 512, 0);
    memcpy(&artnet[0], "Art-Net", 8);
    artnet[9] = 0x50;
    artnet[11] = 14;
    artnet[14] = 6; // universe
    artnet[16] = 2;
    artnet[18 + 1] = 9;
    CHECK(Reacts(s, [&] { ++artnet[12]; SendUdp(6454, artnet); }, [&] { return s.Running() == "Q1"; }));
}

TEST_CASE("the web API needs the password and then runs commands", "[web]") {
    Show s(Show::List("P", Show::Step("A", Show::Delay(100))), Show::Options("Password=\"made-up\" PasswordTimeout=\"30\" APIOnly=\"FALSE\""));
    CHECK(Body(Request(s, "/xScheduleCommand?Command=Play%20specified%20playlist&Parameters=P")).find("not logged in") != std::string::npos);
    CHECK(Body(Request(s, "/xScheduleQuery?Query=GetPlaylists&Parameters=")).find("not logged in") != std::string::npos);
    CHECK(Body(Request(s, "/xScheduleStash?Command=retrieve&Key=k")).find("not logged in") != std::string::npos);
    CHECK(s.Running() == "");
    CHECK(Body(Request(s, "/xScheduleLogin?Credential=00")).find("Login failed") != std::string::npos);
    CHECK(Body(Request(s, "/xScheduleLogin?Credential=" + md5("127.0.0.1made-up"))).find("\"ok\"") != std::string::npos);
    CHECK(Body(Request(s, "/xScheduleCommand?Command=Play%20specified%20playlist&Parameters=P")).find("\"ok\"") != std::string::npos);
    CHECK(s.Until([&] { return s.Running() == "A"; }));
    const std::string status = Body(Request(s, "/xScheduleQuery?Query=GetPlayingStatus&Reference=a%22b"));
    CAPTURE(status);
    REQUIRE(nlohmann::json::accept(status));
    CHECK(nlohmann::json::parse(status).value("step", "") == "A");
    CHECK(nlohmann::json::parse(status).value("reference", "") == "a\"b");
    // a value is stored and comes back
    CHECK(Body(Request(s, "/xScheduleStash?Command=store&Key=k", "", "some text")).find("\"ok\"") != std::string::npos);
    CHECK(Body(Request(s, "/xScheduleStash?Command=retrieve&Key=k")) == "some text");
    // a page of another site and files outside the web folder
    CHECK(Request(s, "/xScheduleQuery?Query=GetPlaylists", "Origin: http://example.invalid\r\n").find("403") != std::string::npos);
    CHECK(Request(s, "/xScheduleWeb/../xlights.xschedule").find("404") != std::string::npos);
}
