// Parsing of packets that arrive from the network or a serial port (OSC, MQTT, Art-Net, serial DMX): malformed or truncated input must never read
// outside what was received.

#include <catch2/catch_test_macros.hpp>

#include "MQTTPacket.h"
#include "OSCPacket.h"
#include "events/EventPing.h"
#include "events/ListenerARTNet.h"
#include "events/ListenerMQTT.h"
#include "events/ListenerSerial.h"

#include <chrono>
#include <cstring>
#include <string>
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
        // user name and password are only sent together
        CHECK(MakeConnect("me", "u", "", 60) == MakeConnect("me", "", "", 60));
    }
    SECTION("with a login") {
        CHECK(MakeConnect("me", "u", "pw", 300) == Bytes{ 0x10, 21, 0, 4, 'M', 'Q', 'T', 'T', 4, 0xC0, 0x01, 0x2C, 0, 2, 'm', 'e', 0, 1, 'u', 0, 2, 'p', 'w' });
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
