// What leaves for the controllers. [port]: E1.31 has a fixed port, so these run one at a time.
#include "support/Show.h"
#include <catch2/generators/catch_generators.hpp>

#include <algorithm>

namespace {
// a controller with 510 channels
struct Lights : Receiver {
    Bytes levels;
    Lights() : Receiver(5568) {}
    // takes the next frame, if there is one, and says how bright a channel is then: -1 before the first
    int Channel(int c) {
        const Bytes b = Next();
        if (b.size() > 126 && b[43] == 2) levels.assign(b.begin() + 126, b.end());
        return (size_t)c <= levels.size() ? levels[c - 1] : -1;
    }
};
const std::string NETWORKS =
    R"(<Controller Id="1" Name="C" Type="Ethernet" Protocol="E131" IP="127.0.0.1" ActiveState="Active" AutoLayout="1" SuppressDuplicates="0" Monitor="0">)"
    R"(<network NetworkType="E131" ComPort="127.0.0.1" BaudRate="1" MaxChannels="510" Enabled="Yes"/></Controller>)";

std::string All(int value, double seconds) {
    return "<PLIAllSet Duration=\"" + std::to_string((int)(seconds * 1000)) + "\" Value=\"" + std::to_string(value) + "\" ApplyMethod=\"0\" StartChannel=\"1\" Channels=\"0\" Delay=\"0\"/>";
}
}  // namespace

TEST_CASE("a step reaches the controller and the lights go off after it", "[output][port]") {
    Lights c;
    Show s(Show::List("P", Show::Step("A", All(200, 1))), Show::Options(), NETWORKS);
    s.LightsOn();
    REQUIRE(s.Do("Play specified playlist", "P"));
    CHECK(s.Until([&] { return c.Channel(1) == 200; }));
    CHECK(c.Channel(510) == 200);
    CHECK(s.Until([&] { return c.Channel(1) == 0; }));
    CHECK(c.Channel(510) == 0);
}

TEST_CASE("brightness, output processing and overlays change what is sent", "[output][port]") {
    Lights c;
    Show s(Show::List("P", Show::Step("A", All(200, 100))) + "<OutputProcesses><OPDim StartChannel=\"4\" Channels=\"3\" Dim=\"0\" Description=\"\" Enabled=\"TRUE\"/></OutputProcesses>",
           Show::Options(), NETWORKS);
    s.LightsOn();
    REQUIRE(s.Do("Play specified playlist", "P"));
    CHECK(s.Until([&] { return c.Channel(1) == 200 && c.Channel(4) == 0 && c.Channel(7) == 200; }));
    REQUIRE(s.Do("Set pixel range", "10,3,#010203,Overwrite"));
    CHECK(s.Until([&] { return c.Channel(10) == 1 && c.Channel(12) == 3 && c.Channel(13) == 200; }));
    REQUIRE(s.Do("Clear all overlays"));
    CHECK(s.Until([&] { return c.Channel(10) == 200; }));
    REQUIRE(s.Do("Set brightness to n%", "50"));
    CHECK(s.Until([&] { return c.Channel(1) > 0 && c.Channel(1) < 200; }));
}

TEST_CASE("the background plays until it is cleared", "[output][port]") {
    Lights c;
    Show s(Show::List("G", Show::Step("G1", All(30, 100))) + "<Background PlayList=\"G\"/>",
           Show::Options("SendOffWhenNotRunning=\"TRUE\" SendBackgroundWhenNotRunning=\"TRUE\""), NETWORKS);
    s.LightsOn();
    CHECK(s.Until([&] { return c.Channel(1) == 30; }));
    s.Do("Clear background playlist");
    CHECK(s.Until([&] { return c.Channel(1) == 0; }));
}

TEST_CASE("an event playlist lights up while no show plays, and goes off when it ends or is stopped", "[output][port]") {
    const std::string options = GENERATE("", "SendOffWhenNotRunning=\"TRUE\"", "SendBackgroundWhenNotRunning=\"TRUE\"");
    const bool looped = GENERATE(false, true);
    CAPTURE(options, looped);
    Lights c;
    Show s(Show::List("E", Show::Step("E1", All(150, 0.5))), Show::Options(options), NETWORKS);
    s.LightsOn();
    REQUIRE(s.Do(looped ? "Run event playlist step looped" : "Run event playlist step", "E,E1"));
    CHECK(s.Until([&] { return c.Channel(1) == 150; }));
    if (looped) REQUIRE(s.Do("Stop event playlist", "E"));
    CHECK(s.Until([&] { return c.Channel(1) == 0; }));
    CHECK(s.Query("GetPlayingEffects").find("E1") == std::string::npos);
}

TEST_CASE("switching the lights on and off by hand while nothing plays doesn't keep the next show dark", "[output][port]") {
    Lights c;
    Show s(Show::List("P", Show::Step("A", All(200, 100))), Show::Options(), NETWORKS);
    REQUIRE(s.Do("Toggle output to lights"));
    REQUIRE(s.Do("Toggle output to lights"));
    CHECK_FALSE(s.SM()->IsOutputToLights());
    REQUIRE(s.Do("Play specified playlist", "P"));
    CHECK(s.Until([&] { return c.Channel(1) == 200; }));
}

TEST_CASE("an fseq file is sent frame by frame up to its last one", "[output][port]") {
    const std::string kind = GENERATE("PLIFSEQ", "PLIFSEQVideo");
    const bool part = GENERATE(false, true); // only 10 channels, from 101
    const bool more = part; // with a step after it, or at the end of the playlist
    CAPTURE(kind, part);
    // version 1: a 28 byte header, 512 channels, 40 frames of 50 ms, every channel is the number of its frame
    std::string fseq("PSEQ\x1c\0\0\1\x1c\0\0\2\0\0\x28\0\0\0\x32\0\0\0\0\0\1\2\0\0", 28);
    for (int f = 1; f <= 40; ++f) fseq += std::string(512, (char)f);
    TempDir files;
    const std::string file = files.Write("a.fseq", fseq);

    Lights c;
    Show s(Show::List("P", Show::Step("A", "<" + kind + " FSEQFile=\"" + file + "\" ApplyMethod=\"0\" StartChannel=\"" + (part ? "101" : "1") + "\" Channels=\"" + (part ? "10" : "0") + "\" Delay=\"0\"/>") +
                                 (more ? Show::Step("B", All(200, 0.5)) : "")),
           Show::Options(), NETWORKS);
    s.LightsOn();
    int last = 0;
    for (int i = 0; i < 15 && last < 40; ++i) { // a slow computer leaves out frames, also the last one
        CAPTURE(i);
        REQUIRE(s.Do("Play specified playlist", "P"));
        std::vector<int> seen;
        bool others = false;
        const auto begin = std::chrono::steady_clock::now();
        REQUIRE(s.Until([&] {
            const int v = c.Channel(105);
            if (v <= 0 || v == 200) return !seen.empty();
            if (part && c.Channel(1) > 0) others = true;
            if (seen.empty() || seen.back() != v) seen.push_back(v);
            return false;
        }));
        CHECK(std::chrono::steady_clock::now() - begin > std::chrono::milliseconds(1800));
        CHECK(seen.size() > 10);
        CHECK(std::is_sorted(seen.begin(), seen.end()));
        CHECK_FALSE(others);
        last = seen.back();
    }
    CHECK(last == 40);
}
