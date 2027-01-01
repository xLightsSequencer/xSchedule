// What other programs and players on the network get from xSchedule and tell it, all of it on 127.0.0.1.
#include "support/Show.h"
#include "Control.h"
#include "ScheduleOptions.h"
#include "md5.h"
#include "nlohmann/json.hpp"
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstring>

namespace {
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

// Once a minute the main window tells every FPP on the network that it is there, in all FPP modes. Call this before such a
// mode is set: it keeps the timer of the schedules, the only slow one, from the window. Schedules don't start then.
void KeepFppPingsIn(Show& s) {
    s.frame->Bind(wxEVT_TIMER, [](wxTimerEvent& e) {
        if (e.GetInterval() < 500) e.Skip();
    });
}
// an fseq file of 20 s: version 1, 512 channels, 400 frames of 50 ms
std::string Fseq() {
    std::string f("PSEQ\x1c\0\0\1\x1c\0\0\2\0\0\x90\1\0\0\x32\0\0\0\0\0\1\2\0\0", 28);
    return f + std::string(512 * 400, '\1');
}
// two steps with a sequence each; a comma in a name is a letter like any other
std::string Sequences(const TempDir& files) {
    return Show::List("P", Show::Step("A", "<PLIFSEQ FSEQFile=\"" + files.Write("a.fseq", Fseq()) + "\" Delay=\"0\"/>") +
                               Show::Step("B", "<PLIFSEQ FSEQFile=\"" + files.Write("b, 2.fseq", Fseq()) + "\" Delay=\"0\"/>"));
}
// what an FPP remote is told, in FPP's own packets or as CSV
struct FppSync {
    int type = -1; // SYNC_PKT_*
    std::string file;
    long ms = 0;
};
FppSync ReadFppSync(const Bytes& b, bool csv) {
    FppSync res;
    if (csv) {
        FPPCSVSync sync;
        REQUIRE(ParseFPPCSVSync(std::string(b.begin(), b.end()), sync));
        res.type = sync.type;
        res.file = sync.sequence;
        res.ms = sync.ms;
        return res;
    }
    ControlPkt header;
    SyncPkt sync;
    REQUIRE(b.size() > sizeof header + sizeof sync);
    memcpy(&header, b.data(), sizeof header);
    memcpy(&sync, b.data() + sizeof header, sizeof sync);
    REQUIRE(std::string(header.fppd, 4) == "FPPD");
    REQUIRE((int)header.pktType == CTRL_PKT_SYNC);
    CHECK((size_t)header.extraDataLen == b.size() - sizeof header);
    CHECK((int)sync.fileType == SYNC_FILE_SEQ);
    CHECK(b.back() == 0);
    res.type = sync.pktType;
    res.file = (const char*)b.data() + sizeof header + offsetof(SyncPkt, filename);
    const float seconds = sync.secondsElapsed;
    res.ms = std::lround(seconds * 1000);
    const long frame = (long)(uint32_t)sync.frameNumber;
    CHECK(frame == res.ms / 50);
    return res;
}
void SendText(int port, const std::string& text) {
    SendUdp(port, Bytes(text.begin(), text.end()));
}
Bytes ArtNet(uint8_t opcode, size_t size) {
    Bytes p(size, 0);
    memcpy(&p[0], "Art-Net", 8);
    p[9] = opcode;
    p[11] = 14;
    return p;
}
// Art-Net timecode with 25 frames a second
Bytes Timecode(int hours, int minutes, int seconds, int frames) {
    Bytes p = ArtNet(0x97, 19);
    p[14] = (uint8_t)frames;
    p[15] = (uint8_t)seconds;
    p[16] = (uint8_t)minutes;
    p[17] = (uint8_t)hours;
    p[18] = 1;
    return p;
}
// An MQTT broker with one topic. It works while Serve() is called.
class Broker {
    std::string _topic;
    std::vector<std::pair<int, std::string>> _clients; // and what they sent
    int _subscriber = -1;
    int _server = socket(AF_INET, SOCK_STREAM, 0);

public:
    const int port = FreePort();
    explicit Broker(const std::string& topic) :
        _topic(topic) {
        const sockaddr_in a = Local(port);
        REQUIRE(bind(_server, (const sockaddr*)&a, sizeof a) == 0);
        REQUIRE(listen(_server, 10) == 0);
        fcntl(_server, F_SETFL, O_NONBLOCK);
    }
    ~Broker() {
        for (const auto& c : _clients) close(c.first);
        close(_server);
    }
    // accepts every connection and says whether one asked for the topic
    bool Serve() {
        for (int c; (c = accept(_server, nullptr, nullptr)) >= 0;) _clients.emplace_back(c, "");
        for (auto& [c, sent] : _clients) {
            char b[1000];
            for (ssize_t n; (n = recv(c, b, sizeof b, MSG_DONTWAIT)) > 0;) {
                if (sent.empty()) send(c, "\x20\2\0\0", 4, MSG_NOSIGNAL); // the connection is accepted
                sent.append(b, n);
            }
            if (sent.find(_topic) != std::string::npos) _subscriber = c;
        }
        return _subscriber >= 0;
    }
    void Publish(const std::vector<std::pair<std::string, std::string>>& messages) {
        std::string p;
        for (const auto& [topic, text] : messages) {
            p += '\x30';
            p += (char)(2 + topic.size() + text.size());
            p += '\0';
            p += (char)topic.size();
            p += topic + text;
        }
        send(_subscriber, p.data(), p.size(), MSG_NOSIGNAL);
    }
};
}  // namespace

TEST_CASE("OSC remotes get the time of the step, and one stop when the show is paused or the master goes", "[sync]") {
    const int port = FreePort();
    Receiver remote(port);
    Show s(Show::List("P", Show::Step("A", Show::Delay(100))), Show::Options("", Show::Osc(port, FreePort())));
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
    Show s(Show::List("P", Show::Step("A", Show::Delay(100)) + Show::Step("B", Show::Delay(100))), Show::Options("", Show::Osc(FreePort(), port)));
    REQUIRE(s.Do("Set mode", "remote_osc"));
    CHECK(Reacts(s, [&] { SendUdp(port, Osc("/Timecode/B", 20000)); }, [&] { return s.Running() == "B"; }));
    CHECK((s.Running() == "B" && s.Position() >= 20000));
    SendUdp(port, Osc("/Timecode/B", -1));
    CHECK(s.Until([&] { return s.Running() == ""; }));

    s.SM()->GetOptions()->GetOSCOptions()->SetClientPort(other);
    REQUIRE(s.Do("Set mode", "remote_osc"));
    CHECK(Reacts(s, [&] { SendUdp(other, Osc("/Timecode/A", 30000)); }, [&] { return s.Running() == "A"; }));
}

TEST_CASE("FPP remotes are told what plays and where, and get one stop when it ends, is paused or the master goes", "[sync][port]") {
    const bool csv = GENERATE(false, true);
    CAPTURE(csv);
    Receiver remote(csv ? FPP_CTRL_CSV_PORT : FPP_CTRL_PORT);
    TempDir files;
    Show s(Sequences(files), Show::Options("", "<FPPRemote IP=\"127.0.0.1\"/>"));
    KeepFppPingsIn(s);
    std::vector<FppSync> got;
    auto read = [&] {
        for (Bytes b = remote.Next(); !b.empty(); b = remote.Next()) got.push_back(ReadFppSync(b, csv));
    };
    auto stops = [&] { return std::count_if(got.begin(), got.end(), [](const FppSync& p) { return p.type == SYNC_PKT_STOP; }); };
    REQUIRE(s.Do("Set mode", csv ? "master_fppunicastcsv" : "master_fppunicast"));

    REQUIRE(s.Do("Play specified playlist", "P"));
    REQUIRE(s.Until([&] { read(); return !got.empty() && got.back().ms > 1000; }));
    CHECK(got.front().type == SYNC_PKT_START);
    for (size_t i = 0; i < got.size(); ++i) {
        CHECK(got[i].file == "a.fseq");
        if (i > 0) CHECK(got[i].type == SYNC_PKT_SYNC);
        if (i > 1) CHECK(got[i].ms > got[i - 1].ms);
    }
    CHECK(got.back().ms <= (long)s.Position());

    // the next song: the old one stops before the new one starts
    got.clear();
    REQUIRE(s.Do("Next step in current playlist"));
    REQUIRE(s.Until([&] { read(); return got.size() >= 3; }));
    CHECK((got[0].type == SYNC_PKT_STOP && got[0].file == "a.fseq"));
    CHECK((got[1].type == SYNC_PKT_START && got[1].file == "b, 2.fseq"));
    CHECK((got[2].type == SYNC_PKT_SYNC && got[2].file == "b, 2.fseq"));
    REQUIRE(s.Until([&] { read(); return got.back().ms > 1000; }));

    REQUIRE(s.Do("Pause"));
    CHECK(s.Until([&] { read(); return got.back().type == SYNC_PKT_STOP; }));
    CHECK(got.back().file == "b, 2.fseq");
    const long paused = (long)s.Position();
    got.clear();
    s.Run(0.5);
    read();
    CHECK(got.empty());

    // it goes on where it was
    REQUIRE(s.Do("Pause"));
    REQUIRE(s.Until([&] { read(); return got.size() >= 2; }));
    CHECK((got[0].type == SYNC_PKT_START && got[0].file == "b, 2.fseq"));
    CHECK(got[1].type == SYNC_PKT_SYNC);
    CHECK(got[1].ms >= paused);

    got.clear();
    REQUIRE(s.Do("Set mode", "standalone"));
    s.Run(0.5);
    read();
    CHECK(stops() == 1);
    CHECK((!got.empty() && got.back().type == SYNC_PKT_STOP));
}

TEST_CASE("an FPP CSV remote plays the step with the sequence of its master", "[sync][port]") {
    TempDir files;
    Show s(Sequences(files));
    KeepFppPingsIn(s);
    REQUIRE(s.Do("Set mode", "remote_fppcsv"));
    REQUIRE(Reacts(s, [&] { SendText(FPP_CTRL_CSV_PORT, "FPP,1,0,2,a.fseq,5,250\n"); }, [&] { return s.Running() == "A"; }));
    CHECK(s.Until([&] { return s.Position() >= 5250; }, 3)); // by itself it would take longer

    // a sequence that this computer doesn't have, and a stop for one that doesn't play
    SendText(FPP_CTRL_CSV_PORT, "FPP,1,0,2,other.fseq,1,0\n");
    SendText(FPP_CTRL_CSV_PORT, "FPP,1,0,1,b, 2.fseq\n");
    s.Run(0.5);
    CHECK(s.Running() == "A");
    CHECK(s.Position() >= 5250); // its time isn't taken for the song that plays

    SendText(FPP_CTRL_CSV_PORT, "FPP,1,0,2,b, 2.fseq,9,0\n");
    CHECK(s.Until([&] { return s.Running() == "B" && s.Position() >= 9000; }, 5));
    SendText(FPP_CTRL_CSV_PORT, "FPP,1,0,1,b, 2.fseq\n");
    CHECK(s.Until([&] { return s.Running() == ""; }, 5)); // long before its end
}

TEST_CASE("an Art-Net remote goes where the timecode says and stops at all zeros", "[sync][port]") {
    const bool stepNumbers = GENERATE(false, true); // the hours are the number of the step
    CAPTURE(stepNumbers);
    Show s(Show::List("P", Show::Step("A", Show::Delay(100)) + Show::Step("B", Show::Delay(100))), Show::Options(stepNumbers ? "StepMMSSTimecodeFormat=\"TRUE\"" : ""));
    REQUIRE(s.Do("Set mode", "remote_artnet"));
    // 30.48 s into the second step
    const Bytes second = stepNumbers ? Timecode(1, 0, 30, 12) : Timecode(0, 2, 10, 12);
    REQUIRE(Reacts(s, [&] { SendUdp(6454, second); }, [&] { return s.Running() == "B"; }));
    CHECK(s.Position() >= 30480);
    CHECK(s.Position() < 60000);
    SendUdp(6454, Timecode(0, 0, 20, 0));
    CHECK(s.Until([&] { return s.Running() == "A"; }));
    CHECK(s.Position() >= 20000);
    CHECK(s.Position() < 50000);
    SendUdp(6454, Timecode(0, 0, 0, 0));
    CHECK(s.Until([&] { return s.Running() == ""; }));
}

// The listeners' sockets belong to threads of their own. When the main loop watched them too, this crashed on Linux.
TEST_CASE("changing the mode while OSC packets arrive is safe", "[sync]") {
    const int port = FreePort();
    Show s(Show::List("P", Show::Step("A", Show::Delay(100))), Show::Options("", Show::Osc(FreePort(), port)));
    Sender packets(port, Osc("/x", 1));
    for (int i = 0; i < 40; ++i) { // one round crashed only now and then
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
    Show s(Show::List("P", Show::Step("A", Show::Delay(100))) + Show::List("Q", Show::Step("Q1", Show::Delay(100))), Show::Options("", events + Show::Osc(FreePort(), osc)));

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

TEST_CASE("an Art-Net trigger runs the command of its own event only", "[events][port]") {
    Show s(Show::List("P", Show::Step("A", Show::Delay(100))) + Show::List("Q", Show::Step("Q1", Show::Delay(100))),
           Show::Options("", R"(<Events><EventARTNetTrigger OEM="258" Key="2" SubKey="3" Command="Play specified playlist" Name="a" CommandParm1="P" CommandParm2="" CommandParm3=""/>)"
                             R"(<EventARTNetTrigger OEM="258" Key="2" SubKey="4" Command="Play specified playlist" Name="b" CommandParm1="Q" CommandParm2="" CommandParm3=""/></Events>)"));
    Bytes trigger = ArtNet(0x99, 18 + 512);
    trigger[14] = 1; // OEM 258, high byte first
    trigger[15] = 2;
    trigger[16] = 2;
    trigger[17] = 3;
    CHECK(Reacts(s, [&] { SendUdp(6454, trigger); }, [&] { return s.Running() == "A"; }));
    trigger[17] = 4;
    CHECK(Reacts(s, [&] { SendUdp(6454, trigger); }, [&] { return s.Running() == "Q1"; }));
    trigger[14] = 3; // another maker's
    trigger[17] = 3;
    SendUdp(6454, trigger);
    s.Run(0.5);
    CHECK(s.Running() == "Q1");
}

TEST_CASE("an MQTT message runs the command of its topic with the values in it", "[events]") {
    Broker broker("house/+/dim");
    Show s("", Show::Options("", "<Events><EventMQTT Topic=\"house/+/dim\" IP=\"127.0.0.1\" Port=\"" + std::to_string(broker.port) +
                                     "\" ClientId=\"c\" Command=\"Set brightness to n%\" Name=\"a\" CommandParm1=\"%DATA2%\" CommandParm2=\"\" CommandParm3=\"\"/></Events>"));
    REQUIRE(s.SM()->GetBrightness() == 100);
    REQUIRE(s.Until([&] { return broker.Serve(); }, 60)); // a slow start makes it wait before it connects again
    broker.Publish({ { "house/tree/dim", "on,40" }, { "house/tree/colour", "on,70" } });
    CHECK(s.Until([&] { return s.SM()->GetBrightness() == 40; }));
    s.Run(0.3);
    CHECK(s.SM()->GetBrightness() == 40);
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
