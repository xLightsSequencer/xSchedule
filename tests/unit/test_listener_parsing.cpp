// Parsing of packets that arrive from the network or a serial port (OSC, MQTT, Art-Net, serial DMX): malformed or truncated input must never read
// outside what was received.

#include <catch2/catch_test_macros.hpp>

#include "OSCPacket.h"
#include "events/EventPing.h"
#include "events/ListenerARTNet.h"
#include "events/ListenerMQTT.h"
#include "events/ListenerSerial.h"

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
    return OSCPacket(b.data(), (int)b.size(), nullptr, 50);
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
        auto p = OSCPacket(nullptr, 0, nullptr, 50);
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

namespace {
// feeds an OpenDMXFrames and keeps the frames it gives
struct OpenDMXLine {
    OpenDMXFrames frames;
    OpenDMXFrames::Time now = std::chrono::steady_clock::now();
    std::vector<Bytes> seen;

    void Read(const uint8_t* data, size_t size) {
        frames.Add(data, size, now, [this](const uint8_t* channels, size_t count) { seen.emplace_back(channels, channels + count); });
    }
    void Send(const Bytes& b, size_t piece = 50) {
        for (size_t i = 0; i < b.size(); i += piece) {
            Read(b.data() + i, std::min(piece, b.size() - i));
            now += std::chrono::milliseconds(2);
        }
    }
    // the port is read every 2 ms and gives nothing
    void Quiet(int ms) {
        for (int i = 0; i < ms; i += 2) {
            now += std::chrono::milliseconds(2);
            Read(nullptr, 0);
        }
    }
};
// a start code and this many channels, every tenth of them 0
Bytes OpenDMX(size_t channels, uint8_t add = 0) {
    Bytes b(channels + 1);
    for (size_t i = 1; i < b.size(); i++) b[i] = i % 10 == 0 ? 0 : (uint8_t)(i % 100 + 1 + add);
    return b;
}
Bytes Channels(const Bytes& frame) {
    return Bytes(frame.begin() + 1, frame.end());
}
} // namespace

TEST_CASE("OpenDMX frames", "[serial]") {
    OpenDMXLine line;
    const Bytes full = OpenDMX(512);

    SECTION("a frame in pieces of any size") {
        for (size_t piece : { 1, 7, 50, 62, 512, 513 }) {
            CAPTURE(piece);
            line.seen.clear();
            line.Send(full, piece);
            CHECK(line.seen == std::vector<Bytes>{ Channels(full) });
            line.Quiet(30);
            CHECK(line.seen.size() == 1); // and only once
        }
    }
    SECTION("frames straight after each other") {
        Bytes b = full;
        const Bytes second = OpenDMX(512, 50);
        b.insert(b.end(), second.begin(), second.end());
        line.Send(b);
        CHECK(line.seen == std::vector<Bytes>{ Channels(full), Channels(second) });
    }
    SECTION("a sender with fewer channels: the silence ends its frame") {
        const Bytes few = OpenDMX(24);
        for (int i = 1; i <= 3; i++) {
            line.Send(few, 10);
            CHECK(line.seen.size() == (size_t)i - 1);
            line.Quiet(24);
            REQUIRE(line.seen.size() == (size_t)i);
            CHECK(line.seen.back() == Channels(few));
        }
    }
    SECTION("a frame cut short does not shift the next one") {
        line.Send(Bytes(full.begin(), full.begin() + 200));
        line.Quiet(30);
        line.seen.clear();
        line.Send(full);
        CHECK(line.seen == std::vector<Bytes>{ Channels(full) });
    }
    SECTION("an adapter that pauses in the middle of a frame") {
        line.Send(Bytes(full.begin(), full.begin() + 124));
        line.Quiet(16); // what an FTDI chip holds back
        CHECK(line.seen.empty());
        line.Send(Bytes(full.begin() + 124, full.begin() + 248));
        line.Quiet(30); // longer: what has arrived is passed on, and the rest still belongs to it
        line.Send(Bytes(full.begin() + 248, full.end()));
        CHECK(line.seen.back() == Channels(full));
    }
    SECTION("a block of frames cut in the middle of one, at a channel that is 0") {
        Bytes b;
        for (int i = 0; i < 4; i++) b.insert(b.end(), full.begin(), full.end());
        const size_t cut = 3 * 513 + 100;
        REQUIRE(b[cut] == 0);
        line.Send(Bytes(b.begin(), b.begin() + cut), 513);
        line.Quiet(100);
        line.seen.clear();
        line.Send(Bytes(b.begin() + cut, b.end()), 513);
        CHECK(line.seen == std::vector<Bytes>{ Channels(full) });
    }
    SECTION("reads held up in the middle of a frame are no silence") {
        line.Send(Bytes(full.begin(), full.begin() + 100));
        line.now += std::chrono::milliseconds(200);
        line.Send(Bytes(full.begin() + 100, full.end())); // starts with channel 100, which is 0
        CHECK(line.seen == std::vector<Bytes>{ Channels(full) });
    }
    SECTION("nothing before the first start code counts") {
        Bytes b{ 5, 6, 7 };
        b.insert(b.end(), full.begin(), full.end());
        line.Send(b);
        CHECK(line.seen == std::vector<Bytes>{ Channels(full) });
    }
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
