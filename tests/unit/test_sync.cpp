// What sync masters send and what remotes do with it: Art-Net timecode and MIDI timecode.

#include <catch2/catch_test_macros.hpp>

#include "MIDIQuarterFrames.h"
#include "events/ListenerARTNet.h"

#include <vector>

TEST_CASE("Art-Net timecode is all zeros only for a stop", "[artnet][sync]") {
    std::vector<uint8_t> packet(19, 0);
    CHECK(IsArtNetTimecodeStop(packet.data()));

    // the first frame of a playlist
    KeepArtNetTimecodePlaying(packet.data());
    CHECK_FALSE(IsArtNetTimecodeStop(packet.data()));
    CHECK(packet[14] == 1);

    // any other time goes out as it is
    for (int at = 14; at <= 17; at++) {
        CAPTURE(at);
        std::vector<uint8_t> other(19, 0);
        other[at] = 2;
        const auto before = other;
        CHECK_FALSE(IsArtNetTimecodeStop(other.data()));
        KeepArtNetTimecodePlaying(other.data());
        CHECK(other == before);
    }

    // the frame rate at byte 18 is not part of the time
    std::vector<uint8_t> rate(19, 0);
    rate[18] = 3;
    CHECK(IsArtNetTimecodeStop(rate.data()));
}

namespace {
struct Timecode {
    int hours = 0, mins = 0, secs = 0, frames = 0, bits = 0;
    // takes in one message, as a MIDI timecode remote does
    void Add(uint8_t data) {
        const int v = data & 0x0F;
        switch (data >> 4) {
        case 0: frames = (frames & 0xF0) + v; break;
        case 1: frames = (frames & 0x0F) + (v << 4); break;
        case 2: secs = (secs & 0xF0) + v; break;
        case 3: secs = (secs & 0x0F) + (v << 4); break;
        case 4: mins = (mins & 0xF0) + v; break;
        case 5: mins = (mins & 0x0F) + (v << 4); break;
        case 6: hours = (hours & 0xF0) + v; break;
        case 7: hours = (hours & 0x0F) + ((v & 1) << 4); bits = v & 6; break;
        }
    }
    bool operator==(const Timecode&) const = default;
};
} // namespace

TEST_CASE("MIDI timecode is one moment in time", "[midi][sync]") {
    MIDIQuarterFrames q;
    Timecode got;
    auto send = [&](int h, int m, int s, int f) {
        for (uint8_t b : q.Next(h, m, s, f, 6)) got.Add(b);
    };

    SECTION("nothing changes in between") {
        send(17, 45, 38, 28);
        send(17, 45, 38, 29);
        CHECK(got == Timecode{ 17, 45, 38, 28, 6 });
    }
    SECTION("the minute changes in between") {
        send(0, 0, 59, 23);
        send(0, 1, 0, 0);
        CHECK(got == Timecode{ 0, 0, 59, 23, 6 });
        send(0, 1, 0, 1);
        send(0, 1, 0, 2);
        CHECK(got == Timecode{ 0, 1, 0, 1, 6 });
    }
    SECTION("the hour changes in between") {
        send(0, 59, 59, 23);
        send(1, 0, 0, 0);
        CHECK(got == Timecode{ 0, 59, 59, 23, 6 });
    }
    SECTION("a jump starts with the frames and seconds again") {
        send(0, 0, 10, 0);
        q.Restart();
        send(0, 2, 20, 5);
        send(0, 2, 20, 6);
        CHECK(got == Timecode{ 0, 2, 20, 5, 6 });
    }
}
