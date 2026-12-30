// Parsing of packets that arrive from the network or a serial port (OSC, MQTT, E1.31, Art-Net, serial DMX): malformed or truncated input must never read
// outside what was received.

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "MQTTPacket.h"
#include "OSCPacket.h"
#include "events/EventPing.h"
#include "ScheduleOptions.h"
#include "events/ListenerARTNet.h"
#include "events/ListenerE131.h"
#include "events/ListenerMQTT.h"
#include "events/ListenerSerial.h"

#include <algorithm>
#include <chrono>
#include <cstring>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace {
using Bytes = std::vector<uint8_t>;

// OSC strings are NUL terminated and padded to a multiple of 4
void AddOSCString(Bytes& b, const std::string& s) {
    b.insert(b.end(), s.begin(), s.end());
    b.push_back(0);
    while (b.size() % 4 != 0) b.push_back(0);
}

void AddOSCInt(Bytes& b, int32_t v) {
    uint32_t u = (uint32_t)v;
    b.push_back((u >> 24) & 0xFF);
    b.push_back((u >> 16) & 0xFF);
    b.push_back((u >> 8) & 0xFF);
    b.push_back(u & 0xFF);
}

OSCPacket Parse(Bytes b) {
    // not a /Timecode/ path, so the options are never used
    return OSCPacket(b.data(), (int)b.size(), nullptr);
}
} // namespace

TEST_CASE("OSC packet arguments", "[osc]") {
    Bytes b;
    AddOSCString(b, "/test");
    AddOSCString(b, ",isi");
    AddOSCInt(b, 42);
    AddOSCString(b, "abc");
    AddOSCInt(b, -7);

    auto p = Parse(b);
    REQUIRE(p.IsOk());
    CHECK(p.GetPath() == "/test");
    CHECK(p.GetP1() == "42");
    CHECK(p.GetP2() == "abc");
    CHECK(p.GetP3() == "-7");
}

TEST_CASE("OSC string argument whose length is a multiple of 4", "[osc]") {
    // "abcd" takes 8 bytes with its terminator: skipping only 4 shifted every later argument
    Bytes b;
    AddOSCString(b, "/test");
    AddOSCString(b, ",si");
    AddOSCString(b, "abcd");
    AddOSCInt(b, 5);

    auto p = Parse(b);
    REQUIRE(p.IsOk());
    CHECK(p.GetP1() == "abcd");
    CHECK(p.GetP2() == "5");
}

TEST_CASE("OSC packets that are truncated or malformed", "[osc]") {
    SECTION("path without a terminator") {
        Bytes b{ '/', 'a', 'b', 'c' };
        auto p = Parse(b);
        CHECK_FALSE(p.IsOk());
        CHECK(p.GetP1() == "");
    }
    SECTION("more type tags than arguments") {
        Bytes b;
        AddOSCString(b, "/test");
        AddOSCString(b, ",iii");
        AddOSCInt(b, 1);
        auto p = Parse(b);
        REQUIRE(p.IsOk());
        CHECK(p.GetP1() == "1");
        CHECK(p.GetP2() == "");
        CHECK(p.GetP3() == "");
    }
    SECTION("type tags not terminated") {
        Bytes b;
        AddOSCString(b, "/test");
        for (int i = 0; i < 64; i++) b.push_back('s');
        auto p = Parse(b);
        CHECK(p.GetP1() == "");
    }
    SECTION("string argument not terminated") {
        Bytes b;
        AddOSCString(b, "/test");
        AddOSCString(b, ",s");
        for (int i = 0; i < 16; i++) b.push_back('x');
        auto p = Parse(b);
        CHECK(p.GetP1() == "");
    }
    SECTION("no type tags") {
        Bytes b;
        AddOSCString(b, "/test");
        auto p = Parse(b);
        REQUIRE(p.IsOk());
        CHECK(p.GetP1() == "");
    }
    SECTION("unknown argument type") {
        Bytes b;
        AddOSCString(b, "/test");
        AddOSCString(b, ",bi");
        AddOSCInt(b, 4);
        AddOSCInt(b, 9);
        auto p = Parse(b);
        CHECK(p.GetP2() == "");
    }
    SECTION("empty packet") {
        auto p = OSCPacket(nullptr, 0, nullptr);
        CHECK_FALSE(p.IsOk());
        CHECK(p.GetP1() == "");
    }
}

TEST_CASE("OSC packets built for sending read back", "[osc]") {
    OSCPacket p("/out", (int32_t)123);
    REQUIRE(p.IsOk());
    p.AddParameter(OSCTYPE::OSCSTRING, "abcd");
    p.AddParameter(OSCTYPE::OSCINT, "9");

    Bytes b(p.GetBuffer(), p.GetBuffer() + p.GetBuffSize());
    auto r = Parse(b);
    CHECK(r.GetP1() == "123");
    CHECK(r.GetP2() == "abcd");
    CHECK(r.GetP3() == "9");
}

namespace {
Bytes Publish(const std::string& topic, const std::string& payload, int qos = 0) {
    Bytes body;
    body.push_back((topic.size() >> 8) & 0xFF);
    body.push_back(topic.size() & 0xFF);
    body.insert(body.end(), topic.begin(), topic.end());
    if (qos > 0) {
        body.push_back(0);
        body.push_back(1);
    }
    body.insert(body.end(), payload.begin(), payload.end());

    Bytes b{ (uint8_t)(0x30 | (qos << 1)) };
    size_t len = body.size();
    do {
        uint8_t byte = len & 0x7F;
        len >>= 7;
        if (len > 0) byte |= 0x80;
        b.push_back(byte);
    } while (len > 0);
    b.insert(b.end(), body.begin(), body.end());
    return b;
}
} // namespace

TEST_CASE("MQTT publish packets", "[mqtt]") {
    MQTTPacket p;

    SECTION("whole packet") {
        auto b = Publish("a/b", "hello");
        REQUIRE(ParseMQTTPacket(b.data(), b.size(), p) == MQTTParseResult::OK);
        CHECK(p.type == 3);
        CHECK(p.topic == "a/b");
        CHECK(p.payload == "hello");
        CHECK(p.length == b.size());
    }
    SECTION("QoS 1 packet id is not part of the payload") {
        auto b = Publish("t", "x", 1);
        REQUIRE(ParseMQTTPacket(b.data(), b.size(), p) == MQTTParseResult::OK);
        CHECK(p.payload == "x");
    }
    SECTION("two packets in one read") {
        auto b = Publish("one", "1");
        auto b2 = Publish("two", "2");
        b.insert(b.end(), b2.begin(), b2.end());
        REQUIRE(ParseMQTTPacket(b.data(), b.size(), p) == MQTTParseResult::OK);
        CHECK(p.topic == "one");
        REQUIRE(ParseMQTTPacket(b.data() + p.length, b.size() - p.length, p) == MQTTParseResult::OK);
        CHECK(p.topic == "two");
    }
    SECTION("long payload with a multi byte length") {
        auto b = Publish("t", std::string(300, 'z'));
        REQUIRE(ParseMQTTPacket(b.data(), b.size(), p) == MQTTParseResult::OK);
        CHECK(p.payload.size() == 300);
    }
    SECTION("packet split across reads waits for the rest") {
        auto b = Publish("topic", "payload");
        for (size_t n = 0; n < b.size(); n++) {
            CAPTURE(n);
            CHECK(ParseMQTTPacket(b.data(), n, p) == MQTTParseResult::INCOMPLETE);
        }
    }
    SECTION("topic length beyond the packet") {
        Bytes b{ 0x30, 0x04, 0xFF, 0xFF, 'a', 'b' };
        CHECK(ParseMQTTPacket(b.data(), b.size(), p) == MQTTParseResult::INVALID);
    }
    SECTION("remaining length longer than 4 bytes") {
        Bytes b{ 0x30, 0xFF, 0xFF, 0xFF, 0xFF, 0x01 };
        CHECK(ParseMQTTPacket(b.data(), b.size(), p) == MQTTParseResult::INVALID);
    }
    SECTION("oversized packet") {
        Bytes b{ 0x30, 0xFF, 0xFF, 0xFF, 0x7F };
        CHECK(ParseMQTTPacket(b.data(), b.size(), p) == MQTTParseResult::INVALID);
    }
    SECTION("other packet types are framed") {
        Bytes b{ 0x90, 0x03, 0x00, 0x01, 0x00 }; // SUBACK
        REQUIRE(ParseMQTTPacket(b.data(), b.size(), p) == MQTTParseResult::OK);
        CHECK(p.type == 9);
        CHECK(p.length == 5);
    }
}

TEST_CASE("MQTT packet lengths take as many bytes as they need", "[mqtt]") {
    struct Case { size_t body; Bytes length; };
    for (const auto& c : { Case{ 0, { 0x00 } }, Case{ 127, { 0x7F } }, Case{ 128, { 0x80, 0x01 } }, Case{ 16383, { 0xFF, 0x7F } }, Case{ 16384, { 0x80, 0x80, 0x01 } } }) {
        CAPTURE(c.body);
        const Bytes body(c.body, 'x');
        const auto b = MQTTPacketBuilder::MakePacket(0x90, body);
        Bytes expected{ 0x90 };
        expected.insert(expected.end(), c.length.begin(), c.length.end());
        expected.insert(expected.end(), body.begin(), body.end());
        CHECK(b == expected);

        // and it is read back the same way
        MQTTPacket p;
        REQUIRE(ParseMQTTPacket(b.data(), b.size(), p) == MQTTParseResult::OK);
        CHECK(p.length == b.size());
    }
}

TEST_CASE("MQTT connect packets", "[mqtt]") {
    using namespace MQTTPacketBuilder;

    SECTION("without a login") {
        CHECK(MakeConnect("me", "", "", 60) == Bytes{ 0x10, 14, 0, 4, 'M', 'Q', 'T', 'T', 4, 0x00, 0, 60, 0, 2, 'm', 'e' });
        // MQTT doesn't allow a password without a user name
        CHECK(MakeConnect("me", "", "pw", 60) == MakeConnect("me", "", "", 60));
    }
    SECTION("with a login") {
        CHECK(MakeConnect("me", "u", "pw", 300) == Bytes{ 0x10, 21, 0, 4, 'M', 'Q', 'T', 'T', 4, 0xC0, 0x01, 0x2C, 0, 2, 'm', 'e', 0, 1, 'u', 0, 2, 'p', 'w' });
    }
    SECTION("with a user name only, such as an access token") {
        CHECK(MakeConnect("me", "u", "", 60) == Bytes{ 0x10, 17, 0, 4, 'M', 'Q', 'T', 'T', 4, 0x80, 0, 60, 0, 2, 'm', 'e', 0, 1, 'u' });
    }
    SECTION("with a clean session") {
        CHECK(MakeConnect("me", "", "", 60, true) == Bytes{ 0x10, 14, 0, 4, 'M', 'Q', 'T', 'T', 4, 0x02, 0, 60, 0, 2, 'm', 'e' });
        CHECK(MakeConnect("me", "u", "pw", 300, true) == Bytes{ 0x10, 21, 0, 4, 'M', 'Q', 'T', 'T', 4, 0xC2, 0x01, 0x2C, 0, 2, 'm', 'e', 0, 1, 'u', 0, 2, 'p', 'w' });
    }
    SECTION("a long password moves nothing out of place") {
        // 101 characters is the last that fits a length of one byte with these names
        for (size_t len : { 101, 102, 150, 2000, 20000 }) {
            CAPTURE(len);
            const std::string password(len, 'p');
            const auto b = MakeConnect("xSchedule", "u", password, 60);
            MQTTPacket p;
            REQUIRE(ParseMQTTPacket(b.data(), b.size(), p) == MQTTParseResult::OK);
            CHECK(p.type == 1);
            CHECK(p.length == b.size());
            const Bytes name{ 0, 4, 'M', 'Q', 'T', 'T', 4 };
            const size_t body = 26 + len; // fixed parts 10, client id 2 + 9, user name 2 + 1, password 2 + len
            REQUIRE(b.size() > body);
            CHECK(std::equal(name.begin(), name.end(), b.end() - body));
            CHECK(std::string(b.end() - len, b.end()) == password);
        }
    }
}

TEST_CASE("MQTT subscribe packets", "[mqtt]") {
    CHECK(MQTTPacketBuilder::MakeSubscribe(0x1234, "a/b") == Bytes{ 0x82, 8, 0x12, 0x34, 0, 3, 'a', '/', 'b', 0 });

    const auto b = MQTTPacketBuilder::MakeSubscribe(1, std::string(200, 't'));
    MQTTPacket p;
    REQUIRE(ParseMQTTPacket(b.data(), b.size(), p) == MQTTParseResult::OK);
    CHECK(p.length == b.size());
}

TEST_CASE("MQTT unsubscribe packets", "[mqtt]") {
    CHECK(MQTTPacketBuilder::MakeUnsubscribe(0x1234, "a/b") == Bytes{ 0xA2, 7, 0x12, 0x34, 0, 3, 'a', '/', 'b' });
}

TEST_CASE("MQTT topics with + and #", "[mqtt]") {
    SECTION("messages") {
        CHECK(MQTTTopicMatches("house/tree/dim", "house/tree/dim"));
        CHECK_FALSE(MQTTTopicMatches("house/tree/dim", "house/tree"));
        CHECK_FALSE(MQTTTopicMatches("house/tree", "house/tree/dim"));
        CHECK_FALSE(MQTTTopicMatches("house/tree", "house/Tree"));
        CHECK_FALSE(MQTTTopicMatches("house", ""));

        CHECK(MQTTTopicMatches("house/+/dim", "house/tree/dim"));
        CHECK(MQTTTopicMatches("house/+/dim", "house//dim"));
        CHECK_FALSE(MQTTTopicMatches("house/+/dim", "house/tree/star/dim"));
        CHECK_FALSE(MQTTTopicMatches("house/+/dim", "house/tree/on"));
        CHECK_FALSE(MQTTTopicMatches("house/+", "house"));
        CHECK(MQTTTopicMatches("+", "house"));
        CHECK_FALSE(MQTTTopicMatches("+", "/house"));
        CHECK(MQTTTopicMatches("+/+", "/house"));

        CHECK(MQTTTopicMatches("#", "house/tree/dim"));
        CHECK(MQTTTopicMatches("house/#", "house/tree/dim"));
        CHECK(MQTTTopicMatches("house/#", "house"));
        CHECK(MQTTTopicMatches("+/tree/#", "house/tree"));
        CHECK_FALSE(MQTTTopicMatches("house/#", "houses/tree"));

        // the broker's own topics
        CHECK_FALSE(MQTTTopicMatches("#", "$SYS/uptime"));
        CHECK_FALSE(MQTTTopicMatches("+/uptime", "$SYS/uptime"));
        CHECK(MQTTTopicMatches("$SYS/#", "$SYS/uptime"));

        // not a level of their own: ordinary characters
        CHECK_FALSE(MQTTTopicMatches("house/tr+/dim", "house/tree/dim"));
        CHECK_FALSE(MQTTTopicMatches("house/#/dim", "house/tree/dim"));
    }
    SECTION("whether one topic covers another") {
        CHECK(MQTTTopicMatches("house/+/dim", "house/+/dim"));
        CHECK(MQTTTopicMatches("house/#", "house/+/dim"));
        CHECK(MQTTTopicMatches("house/#", "house/tree/#"));
        CHECK(MQTTTopicMatches("house/#", "house/#"));
        CHECK_FALSE(MQTTTopicMatches("house/+/dim", "house/#"));
        CHECK_FALSE(MQTTTopicMatches("house/+", "house/#"));
        CHECK_FALSE(MQTTTopicMatches("house/+/#", "house/#"));
        CHECK_FALSE(MQTTTopicMatches("house/tree/dim", "house/+/dim"));
    }
}

TEST_CASE("OSC remotes start again for settings that they use", "[osc]") {
    const OSCOptions before;
    OSCOptions now = before;
    now.SetIPAddress("127.0.0.1"); // these are for a master
    now.SetServerPort(9001);
    now.SetMasterPath("/x");
    CHECK(now.IsSameForRemote(before));

    SECTION("port") { now.SetClientPort(9002); }
    SECTION("path") { now.SetRemotePath("/Timecode/%TIMINGITEM%"); }
    SECTION("frames") { now.SetFrames(); }
    SECTION("kind of time") { now.SetTime(std::to_string((int)OSCTIME::TIME_MILLISECONDS)); }
    SECTION("kind of frame") { now.SetFrame(std::to_string((int)OSCFRAME::FRAME_PROGRESS)); }
    CHECK_FALSE(now.IsSameForRemote(before));
}

TEST_CASE("E1.31 packets with light levels", "[e131]") {
    auto packet = [](size_t channels) {
        Bytes b(126 + channels, 0);
        b[1] = 0x10;
        memcpy(&b[4], "ASC-E1.17", 9);
        const size_t length = channels + 110;
        b[16] = 0x70 | (uint8_t)(length >> 8);
        b[17] = (uint8_t)length;
        b[21] = 4;
        b[43] = 2;
        b[114] = 1;
        b[117] = 2;
        return b;
    };
    CHECK(E131LightLevels(packet(512).data(), 638) == 512);
    CHECK(E131LightLevels(packet(3).data(), 129) == 3);

    auto b = packet(512);
    SECTION("priorities for every address") { b[125] = 0xDD; }
    SECTION("text") { b[125] = 0x17; }
    SECTION("preview data") { b[112] = 0x80; }
    SECTION("the end of a stream") { b[112] = 0x40; }
    SECTION("a list of universes") { b[21] = 8; }
    SECTION("another protocol") { b[4] = 'X'; }
    SECTION("a length below the header's") { b[16] = 0x70; b[17] = 50; }
    CHECK(E131LightLevels(b.data(), (long)b.size()) == 0);

    // never more than what arrived; these options don't matter
    b = packet(512);
    b[112] = 0x20;
    CHECK(E131LightLevels(b.data(), 226) == 100);
    CHECK(E131LightLevels(b.data(), 126) == 0);
    CHECK(E131LightLevels(b.data(), 0) == 0);
    b.resize(1024);
    b[16] = 0x73;
    b[17] = 0xFF;
    CHECK(E131LightLevels(b.data(), (long)b.size()) == 512);
}

TEST_CASE("MQTT answers to the connect packet", "[mqtt]") {
    MQTTPacket p;
    Bytes b{ 0x20, 2, 0, 0 };
    REQUIRE(ParseMQTTPacket(b.data(), b.size(), p) == MQTTParseResult::OK);
    CHECK(p.type == 2);
    CHECK(p.returnCode == 0);
    b[3] = 5; // not authorised
    REQUIRE(ParseMQTTPacket(b.data(), b.size(), p) == MQTTParseResult::OK);
    CHECK(p.returnCode == 5);
    b = { 0x20, 1, 0 };
    CHECK(ParseMQTTPacket(b.data(), b.size(), p) == MQTTParseResult::INVALID);
}

TEST_CASE("MQTT keep alive", "[mqtt]") {
    using Timer = MQTTConnectionTimer;
    using namespace std::chrono_literals;
    const Timer::Time start = std::chrono::steady_clock::now();
    Timer t;
    CHECK_FALSE(t.IsPingDue(start + 1h)); // not connected
    t.Connected(start);

    CHECK(MQTTPacketBuilder::MakePing() == Bytes{ 0xC0, 0x00 });
    // the broker must hear from us within the time we promised
    CHECK(Timer::PING_AFTER + Timer::PING_TIMEOUT < Timer::KEEP_ALIVE);

    CHECK_FALSE(t.IsPingDue(start + 29s));
    CHECK(t.IsPingDue(start + 30s));
    // anything sent counts
    t.Sent(start + 20s);
    CHECK_FALSE(t.IsPingDue(start + 49s));
    CHECK(t.IsPingDue(start + 50s));

    t.PingSent(start + 50s);
    CHECK_FALSE(t.IsPingDue(start + 200s)); // one at a time
    CHECK_FALSE(t.IsPingOverdue(start + 59s));
    CHECK(t.IsPingOverdue(start + 60s));

    SECTION("an answer") {
        t.Heard();
        CHECK_FALSE(t.IsPingOverdue(start + 1h));
        CHECK_FALSE(t.IsPingDue(start + 79s));
        CHECK(t.IsPingDue(start + 80s));
    }
    SECTION("more packets don't put off the next ping") {
        t.Heard();
        t.Heard();
        CHECK(t.IsPingDue(start + 80s));
    }
    SECTION("no answer: a new connection starts afresh") {
        t.Lost(start + 60s);
        CHECK_FALSE(t.IsPingOverdue(start + 60s));
        t.Connected(start + 61s);
        CHECK_FALSE(t.IsPingOverdue(start + 1h));
        CHECK_FALSE(t.IsPingDue(start + 90s));
    }
}

TEST_CASE("MQTT waits longer and longer before connecting again", "[mqtt]") {
    using namespace std::chrono_literals;
    auto now = std::chrono::steady_clock::now();
    MQTTConnectionTimer t;
    // how long after the connection was lost it may be tried again
    auto lost = [&]() {
        t.Lost(now);
        auto wait = 0s;
        while (!t.MayConnect(now + wait)) wait += 1s;
        now += wait;
        return wait.count();
    };

    CHECK(t.MayConnect(now)); // straight away the first time
    for (int expected : { 1, 2, 4, 8, 16, 32, 60, 60 }) {
        CHECK(lost() == expected);
    }

    SECTION("a broker that takes the connection and drops it at once") {
        t.Connected(now);
        CHECK_FALSE(t.MayConnect(now + 1h));
        now += 1s;
        CHECK(lost() == 60);
    }
    SECTION("a connection that has worked") {
        t.Connected(now);
        now += 10s;
        CHECK(lost() == 1);
        CHECK(lost() == 2);
    }
}

namespace {
// an ArtDmx packet laid out as xLights' ArtNetOutput writes one
Bytes ArtDmx(int universe, uint8_t physical = 0) {
    Bytes b(18 + 512, 0);
    const char id[] = "Art-Net";
    memcpy(b.data(), id, sizeof(id));
    b[8] = 0x00;
    b[9] = 0x50; // OpDmx
    b[11] = 14;  // protocol version
    b[13] = physical;
    b[14] = universe & 0xFF;
    b[15] = (universe >> 8) & 0xFF;
    b[16] = 0x02; // length 512, high byte first
    b[17] = 0x00;
    return b;
}

// a serial DMX packet laid out as xLights' DMXOutput writes one: start code then the channels
Bytes SerialDMX(const Bytes& channels, uint8_t label = 6) {
    const size_t len = channels.size() + 1;
    Bytes b{ 0x7E, label, (uint8_t)(len & 0xFF), (uint8_t)(len >> 8), 0x00 };
    b.insert(b.end(), channels.begin(), channels.end());
    b.push_back(0xE7);
    return b;
}
} // namespace

TEST_CASE("Art-Net DMX universe", "[artnet]") {
    CHECK(ArtNetDmxUniverse(ArtDmx(0).data()) == 0);
    CHECK(ArtNetDmxUniverse(ArtDmx(1).data()) == 1);
    CHECK(ArtNetDmxUniverse(ArtDmx(255).data()) == 255);
    // Net 1, SubUni 0
    CHECK(ArtNetDmxUniverse(ArtDmx(256).data()) == 256);
    CHECK(ArtNetDmxUniverse(ArtDmx(32767).data()) == 32767);
    // the Physical port byte is not part of the universe
    CHECK(ArtNetDmxUniverse(ArtDmx(5, 3).data()) == 5);
}

TEST_CASE("Art-Net trigger", "[artnet]") {
    // laid out as the ARTNet Trigger playlist item sends one
    Bytes b(18 + 512, 0);
    memcpy(b.data(), "Art-Net", 8);
    b[9] = 0x99; // OpTrigger
    b[11] = 14;  // protocol version
    b[14] = 0x12;
    b[15] = 0x34;
    b[16] = 5;
    b[17] = 6;

    ArtNetTrigger t;
    REQUIRE(ParseArtNetTrigger(b.data(), (long)b.size(), t));
    CHECK(t.oem == 0x1234);
    CHECK(t.keys[0] == 5);
    CHECK(t.keys[1] == 6);
    CHECK(ParseArtNetTrigger(b.data(), 18, t));
    CHECK_FALSE(ParseArtNetTrigger(b.data(), 17, t));
}

TEST_CASE("Ping events match one controller", "[ping]") {
    const std::string ip = "192.168.1.5";
    const std::string name = "Mega Tree";

    // as saved now
    CHECK(IsPingEventFor("192.168.1.5", ip, name));
    CHECK(IsPingEventFor("fpp.local", "fpp.local", name));
    // as saved by older versions
    CHECK(IsPingEventFor("Mega Tree", ip, name));
    CHECK(IsPingEventFor("Mega Tree (Inactive)", ip, name));
    CHECK(IsPingEventFor("Mega Tree (Down)", ip, name));
    CHECK(IsPingEventFor("Mega Tree (Inactive) (Down)", ip, name));
    CHECK(IsPingEventFor("192.168.1.5 Mega Tree", ip, "Renamed"));
    CHECK(IsPingEventFor("fpp.local Mega Tree", "fpp.local", "Renamed"));

    // another controller whose address or name begins the same
    CHECK_FALSE(IsPingEventFor("192.168.1.50", ip, name));
    CHECK_FALSE(IsPingEventFor("192.168.1.50 Arch", ip, name));
    CHECK_FALSE(IsPingEventFor("fpp.local2 Arch", "fpp.local", name));
    CHECK_FALSE(IsPingEventFor("Mega Tree 2", ip, name));
    CHECK_FALSE(IsPingEventFor("Mega Tree 2 (Down)", ip, name));
    CHECK_FALSE(IsPingEventFor("Mega", ip, name));
    CHECK_FALSE(IsPingEventFor("tree left", "tree", "Right"));
    // nothing to go by
    CHECK_FALSE(IsPingEventFor("Mega Tree", "", ""));
    CHECK_FALSE(IsPingEventFor("", "", ""));
}

TEST_CASE("Serial DMX packets", "[serial]") {
    using R = SerialDMXPacket::Result;
    const size_t capacity = 2048;

    SECTION("a full universe as xLights sends it") {
        Bytes channels(512);
        for (size_t i = 0; i < channels.size(); i++) channels[i] = (uint8_t)(i + 1);
        auto b = SerialDMX(channels);
        auto p = ParseSerialDMXPacket(b.data(), b.size(), capacity);
        REQUIRE(p.result == R::PACKET);
        CHECK(p.length == b.size());
        REQUIRE(p.channels == 512);
        CHECK(b[p.channelsAt] == 1);                      // channel 1
        CHECK(b[p.channelsAt + p.channels - 1] == (512 & 0xFF)); // channel 512, not the end byte
    }
    SECTION("a few channels") {
        auto b = SerialDMX({ 10, 20, 30 });
        auto p = ParseSerialDMXPacket(b.data(), b.size(), capacity);
        REQUIRE(p.result == R::PACKET);
        REQUIRE(p.channels == 3);
        CHECK(b[p.channelsAt] == 10);
        CHECK(b[p.channelsAt + 2] == 30);
    }
    SECTION("a received DMX packet has a status byte before the start code") {
        Bytes b{ 0x7E, 5, 5, 0, 0x00 /* status */, 0x00 /* start code */, 7, 8, 9, 0xE7 };
        auto p = ParseSerialDMXPacket(b.data(), b.size(), capacity);
        REQUIRE(p.result == R::PACKET);
        REQUIRE(p.channels == 3);
        CHECK(b[p.channelsAt] == 7);
    }
    SECTION("a packet split across reads waits for the rest") {
        auto b = SerialDMX(Bytes(100, 0x55));
        for (size_t n = 0; n < b.size(); n++) {
            CAPTURE(n);
            CHECK(ParseSerialDMXPacket(b.data(), n, capacity).result == R::INCOMPLETE);
        }
    }
    SECTION("two packets in one read") {
        auto b = SerialDMX({ 1, 2 });
        auto b2 = SerialDMX({ 3 });
        b.insert(b.end(), b2.begin(), b2.end());
        auto p = ParseSerialDMXPacket(b.data(), b.size(), capacity);
        REQUIRE(p.result == R::PACKET);
        CHECK(p.channels == 2);
        auto p2 = ParseSerialDMXPacket(b.data() + p.length, b.size() - p.length, capacity);
        REQUIRE(p2.result == R::PACKET);
        CHECK(p2.channels == 1);
        CHECK(b[p.length + p2.channelsAt] == 3);
    }
    SECTION("no end byte where the length says") {
        auto b = SerialDMX({ 1, 2, 3 });
        b.back() = 0x00;
        CHECK(ParseSerialDMXPacket(b.data(), b.size(), capacity).result == R::RESYNC);
    }
    SECTION("longer than the buffer can hold") {
        Bytes b{ 0x7E, 6, 0xFF, 0xFF, 0x00 };
        CHECK(ParseSerialDMXPacket(b.data(), b.size(), capacity).result == R::RESYNC);
    }
}

namespace {
// The line and the adapter: gives an OpenDMXFrames what a read every 2 ms would, and keeps the frames that come out
struct OpenDMXLine {
    OpenDMXFrames frames;
    OpenDMXFrames::Time now = std::chrono::steady_clock::now();
    std::vector<Bytes> seen;

    void Read(const uint8_t* data, size_t size) {
        frames.Add(data, size, now, [this](const uint8_t* channels, size_t count) { seen.emplace_back(channels, channels + count); });
    }
    void Quiet(int us) {
        for (; us > 0; us -= 2000) {
            now += std::chrono::microseconds(std::min(us, 2000));
            Read(nullptr, 0);
        }
    }
    // a byte takes 44 us; the adapter keeps them until it has this many, or all
    void Send(const Bytes& b, size_t piece = 62) {
        for (size_t i = 0; i < b.size(); i += piece) {
            const size_t size = std::min(piece, b.size() - i);
            Quiet((int)size * 44);
            Read(b.data() + i, size);
        }
    }
};
enum class BreakByte { NONE, BEFORE, AFTER }; // the frame

// the channels that are on, as { channel, value }
using Lit = std::vector<std::pair<size_t, uint8_t>>;
Bytes DMXChannels(size_t channels, const Lit& lit) {
    Bytes b(channels);
    for (const auto& [channel, value] : lit) b[channel - 1] = value;
    return b;
}
// what an adapter gives for a frame
Bytes OnTheLine(const Bytes& channels, BreakByte breakByte) {
    Bytes b(breakByte == BreakByte::BEFORE ? 2 : 1);
    b.insert(b.end(), channels.begin(), channels.end());
    if (breakByte == BreakByte::AFTER) b.push_back(0);
    return b;
}
Bytes operator*(const Bytes& b, int times) {
    Bytes res;
    for (int i = 0; i < times; i++) res.insert(res.end(), b.begin(), b.end());
    return res;
}
} // namespace

TEST_CASE("OpenDMX frames with a silence between them", "[serial]") {
    const BreakByte breakByte = GENERATE(BreakByte::NONE, BreakByte::BEFORE, BreakByte::AFTER);
    const size_t piece = GENERATE(1, 7, 50, 62, 496, 600);
    CAPTURE((int)breakByte, piece);
    OpenDMXLine line;
    // the port is opened in the middle of a frame
    line.Send(Bytes(300, 9), piece);
    line.Quiet(25000);
    // channels 1 and 512 are on for a while, so it shows which 0 is the break
    for (int i = 0; i < OpenDMXFrames::CONFIRM; i++) {
        line.Send(OnTheLine(DMXChannels(512, { { 1, 5 }, { 512, 255 } }), breakByte), piece);
        line.Quiet(25000);
    }
    line.seen.clear();

    std::vector<Bytes> sent;
    for (const Lit& lit : std::vector<Lit>{ { { 1, 5 } }, { { 5, 200 }, { 300, 255 } }, {}, { { 100, 1 } }, { { 1, 255 }, { 512, 0 } } }) {
        sent.push_back(DMXChannels(512, lit));
        line.Send(OnTheLine(sent.back(), breakByte), piece);
        line.Quiet(25000);
        CHECK((line.seen == sent));
    }
    line.Quiet(100000);
    CHECK(line.seen.size() == sent.size()); // each only once
    CHECK(line.frames.LeftOut() == 0);

    // a frame without one of its bytes is left out, and so is what follows until it's clear again
    Bytes lost = OnTheLine(DMXChannels(512, { { 100, 255 } }), breakByte);
    lost.erase(lost.begin() + 50);
    line.Send(lost, piece);
    line.Quiet(25000);
    CHECK(line.seen.size() == sent.size());
    CHECK(line.frames.LeftOut() == lost.size());
}

// The bytes of "only channel 5 on" can be those of "only channel 4 on", so these give nothing
TEST_CASE("OpenDMX frames that can't be told apart give no events", "[serial]") {
    OpenDMXLine line;
    line.Quiet(30000);
    const auto send = [&line](const Bytes& b, int quiet, int times = 40) {
        for (int i = 0; i < times; i++) {
            line.Send(b);
            line.Quiet(quiet);
        }
    };

    SECTION("24 channels, channel 1 off, no break byte") {
        send(OnTheLine(DMXChannels(24, { { 5, 200 } }), BreakByte::NONE), 30000);
    }
    SECTION("24 channels without a visible pause") {
        send(OnTheLine(DMXChannels(24, { { 5, 200 } }), BreakByte::BEFORE), 10000, 200);
        line.Quiet(30000);
    }
    SECTION("256 channels without a pause") {
        send(OnTheLine(DMXChannels(256, { { 10, 200 } }), BreakByte::NONE) * 40, 30000, 1);
    }
    SECTION("256 channels without a pause, channel 1 on") {
        send(OnTheLine(DMXChannels(256, { { 1, 200 }, { 10, 200 } }), BreakByte::NONE) * 40, 30000, 1);
    }
    SECTION("the pause between two frames of 256 channels is missed once") {
        const Bytes b = OnTheLine(DMXChannels(256, { { 10, 200 } }), BreakByte::NONE);
        send(b, 30000, 3);
        send(b * 2, 30000, 1);
        send(b, 30000, 3);
    }
    SECTION("the pause between two frames of 256 channels is missed again and again") {
        send(OnTheLine(DMXChannels(256, { { 1, 200 }, { 10, 200 } }), BreakByte::NONE) * 2, 30000);
    }
    SECTION("the same with three frames of 170 channels") {
        send(OnTheLine(DMXChannels(170, { { 10, 200 } }), BreakByte::NONE) * 3, 30000);
    }
    SECTION("a silence in the middle of a frame, where a channel is 0") {
        const Bytes b = OnTheLine(DMXChannels(512, { { 1, 200 }, { 100, 200 } }), BreakByte::AFTER);
        for (int i = 0; i < 40; i++) {
            line.Send(Bytes(b.begin(), b.begin() + 62));
            line.Quiet(30000);
            line.Send(Bytes(b.begin() + 62, b.end()));
            line.Quiet(30000);
        }
    }
    SECTION("frames of 512 channels without a pause") {
        send(OnTheLine(DMXChannels(512, { { 1, 200 }, { 100, 200 } }), BreakByte::BEFORE) * 40, 30000, 1);
    }
    SECTION("a break byte, and channels 1 and 512 were never on: it can be before or after the frame") {
        send(OnTheLine(DMXChannels(512, { { 5, 200 } }), BreakByte::AFTER), 30000);
        CHECK(line.frames.LeftOut() == 40 * 514);
    }
    SECTION("another start code") {
        Bytes text = OnTheLine(DMXChannels(512, { { 1, 200 } }), BreakByte::NONE);
        text[0] = 0x17;
        send(text, 30000);
    }
    CHECK(line.seen.empty());
}

TEST_CASE("OpenDMX frames held up on the way", "[serial]") {
    OpenDMXLine line;
    const Bytes channels = DMXChannels(512, { { 1, 200 }, { 100, 200 } });
    const Bytes b = OnTheLine(channels, BreakByte::AFTER);
    for (int i = 0; i < OpenDMXFrames::CONFIRM; i++) {
        line.Quiet(30000);
        line.Send(b);
    }
    line.Quiet(30000);
    line.seen.clear();

    SECTION("not read for a while in the middle of a frame: that is no silence") {
        line.Send(Bytes(b.begin(), b.begin() + 100));
        line.now += std::chrono::milliseconds(200);
        line.Read(b.data() + 100, b.size() - 100);
    }
    SECTION("not read for a while between frames: these are left out, the next one is not") {
        line.Read(b.data(), b.size());
        line.now += std::chrono::milliseconds(200);
        line.Read(b.data(), b.size());
        line.Quiet(30000);
        CHECK(line.seen.empty());
        line.Send(b);
    }
    SECTION("the 0 of the break is on the other side after all: starts again") {
        const Bytes other = OnTheLine(DMXChannels(512, { { 512, 200 } }), BreakByte::BEFORE);
        for (int i = 0; i < OpenDMXFrames::CONFIRM - 1; i++) {
            line.Send(other);
            line.Quiet(30000);
        }
        CHECK(line.seen.empty());
        line.Send(b); // and once more
        line.Quiet(30000);
        CHECK(line.seen.empty());
        return;
    }
    SECTION("the break comes by itself") {
        line.Send({ 0 });
        line.Quiet(30000);
        line.Send(b);
    }
    line.Quiet(30000);
    CHECK((line.seen == std::vector<Bytes>{ channels }));
}

// Whatever a sender and an adapter make of it, no event may see a value on another channel than it was sent on
TEST_CASE("OpenDMX frames never come out shifted", "[serial]") {
    std::mt19937 random(181); // the numbers it gives are the same everywhere, those of the std distributions aren't
    const auto below = [&random](int n) { return (int)(random() % (unsigned)n); };
    size_t good = 0, goodSent = 0;

    for (int sender = 0; sender < 300; sender++) {
        const int fewer[] = { 1, 24, 56, 170, 255, 256, 510, 1 + below(510) };
        const size_t channels = below(2) == 0 ? 512 : fewer[below(8)];
        const BreakByte breakByte = (BreakByte)below(3);
        const size_t piece = std::vector<size_t>{ 1 + (size_t)below(64), 62, 496, 600 }[below(4)];
        const int pause = std::vector<int>{ 0, 2400, 10700, 18000, 20000, 25000, 60000 }[below(7)];
        const int jitter = below(3) * 1500;
        const int losing = below(3) == 0 ? 10 : 0; // one in this many frames loses bytes
        const int holding = below(4) == 0 ? 20 : 0; // one in this many has a silence in the middle
        CAPTURE(sender, channels, (int)breakByte, piece, pause, jitter, losing, holding);

        OpenDMXLine line;
        if (below(2) == 0) line.Quiet(30000);
        Bytes values(channels);
        std::vector<Bytes> sent;
        for (int frame = 0; frame < 120; frame++) {
            // mostly dark, now and then a channel changes
            const size_t at = std::vector<size_t>{ 0, channels - 1, (size_t)below((int)channels) }[below(3)];
            if (below(4) == 0) values[at] = below(3) == 0 ? 0 : (uint8_t)(1 + below(255));
            sent.push_back(values);
            Bytes b = OnTheLine(values, breakByte);
            if (frame == 0) b.erase(b.begin(), b.begin() + below((int)b.size())); // starts in the middle
            if (losing > 0 && below(losing) == 0) {
                for (int i = 1 + below(3); i > 0 && !b.empty(); i--) b.erase(b.begin() + below((int)b.size()));
            }
            if (holding > 0 && below(holding) == 0) {
                const size_t cut = below((int)b.size() + 1);
                line.Send(Bytes(b.begin(), b.begin() + cut), piece);
                line.Quiet(30000);
                b.erase(b.begin(), b.begin() + cut);
            }
            const size_t before = line.seen.size();
            line.Send(b, piece);
            line.Quiet(pause + (jitter > 0 ? below(jitter) : 0));
            // a silence can end the frame before this one or this one
            for (size_t i = before; i < line.seen.size(); i++) {
                REQUIRE((line.seen[i] == sent.back() || (sent.size() > 1 && line.seen[i] == sent[sent.size() - 2])));
            }
        }
        if (channels == 512 && pause >= 25000 && losing == 0 && holding == 0) {
            good += line.seen.size();
            goodSent += sent.size();
        }
    }
    // and with 512 channels and a silence most frames do come out
    CHECK(goodSent > 1000);
    CHECK(good > goodSent / 2);
}
