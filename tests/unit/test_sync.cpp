// What sync masters send and what remotes do with it: OSC, FPP, Art-Net timecode and MIDI timecode.

#include <catch2/catch_test_macros.hpp>

#include "MIDIQuarterFrames.h"
#include "OSCPacket.h"
#include "RemoteSync.h"
#include "ScheduleOptions.h"
#include "events/ListenerARTNet.h"

#include <cmath>
#include <cstdlib>
#include <limits>
#include <string>
#include <vector>

// ScheduleOptions.cpp needs most of the application, so the tests don't link it. These definitions take the place of its
// OSCOptions: the defaults, and a format given by its number instead of its name in the dialog.
OSCOptions::OSCOptions() {
    _masterPath = "/Timecode/%STEPNAME%";
    _remotePath = "/Timecode/%STEPNAME%";
    _time = OSCTIME::TIME_SECONDS;
    _frame = OSCFRAME::FRAME_DEFAULT;
    _time_not_frames = true;
    _serverport = 9000;
    _clientport = 9000;
    _changeCount = 0;
    _lastSavedChangeCount = 0;
}

OSCFRAME OSCOptions::EncodeFrame(std::string frame) const {
    return static_cast<OSCFRAME>(std::strtol(frame.c_str(), nullptr, 10));
}

OSCTIME OSCOptions::EncodeTime(std::string time) const {
    return static_cast<OSCTIME>(std::strtol(time.c_str(), nullptr, 10));
}

namespace {
constexpr long STOP = 0xFFFFFFFF; // as the listeners pass it
constexpr long PAUSE = 0xFFFFFFFE;
constexpr long RESUME = 0xFFFFFFFD;

void Use(OSCOptions& options, OSCTIME time) {
    options.SetTime();
    options.SetTime(std::to_string((int)time));
}

void Use(OSCOptions& options, OSCFRAME frame) {
    options.SetFrames();
    options.SetFrame(std::to_string((int)frame));
}

// a packet as the OSC master sends it, read by the remote
OSCPacket Receive(const OSCPacket& sent, OSCOptions& options) {
    return OSCPacket(sent.GetBuffer(), sent.GetBuffSize(), &options);
}
} // namespace

TEST_CASE("OSC remote reads the numbers its master sends", "[osc][sync]") {
    OSCOptions options;

    SECTION("the bytes are big endian, as OSC has them") {
        Use(options, OSCTIME::TIME_MILLISECONDS);
        std::vector<uint8_t> b{ '/', 'T', 'i', 'm', 'e', 'c', 'o', 'd', 'e', '/', 'A', 0, ',', 'i', 0, 0, 0x00, 0x00, 0x4E, 0x20 };
        OSCPacket p(b.data(), (int)b.size(), &options);
        REQUIRE(p.IsSync());
        CHECK(p.GetStepName() == "A");
        CHECK(p.GetMS() == 20000);
        CHECK(p.GetFrame() < 0);
        CHECK(p.GetProgress() < 0);
    }
    SECTION("seconds") {
        Use(options, OSCTIME::TIME_SECONDS);
        auto p = Receive(OSCPacket("/Timecode/Song 1", 20.5f), options);
        REQUIRE(p.IsSync());
        CHECK(p.GetStepName() == "Song 1");
        CHECK(p.GetMS() == 20500);
    }
    SECTION("frames") {
        struct Format { OSCFRAME format; int32_t frame; };
        for (const Format& f : { Format{ OSCFRAME::FRAME_24, 480 }, Format{ OSCFRAME::FRAME_25, 500 }, Format{ OSCFRAME::FRAME_30, 600 }, Format{ OSCFRAME::FRAME_60, 1200 } }) {
            CAPTURE(f.frame);
            Use(options, f.format);
            auto p = Receive(OSCPacket("/Timecode/A", f.frame), options);
            CHECK(p.GetMS() == 20000);
            CHECK(p.GetFrame() < 0);
        }
        Use(options, OSCFRAME::FRAME_2997);
        CHECK(std::abs(Receive(OSCPacket("/Timecode/A", (int32_t)599), options).GetMS() - 20000) < 40);
    }
    SECTION("frames at the step's own rate") {
        Use(options, OSCFRAME::FRAME_DEFAULT);
        for (int frameMS : { 50, 25, 33 }) {
            CAPTURE(frameMS);
            // 20 seconds into the step, as the master sends it
            auto p = Receive(OSCPacket("/Timecode/A", (int32_t)(20000 / frameMS)), options);
            REQUIRE(p.IsSync());
            CHECK(p.GetProgress() < 0);
            const long ms = RemoteSync::PositionForFrame(p.GetFrame(), frameMS);
            CHECK(ms <= 20000);
            CHECK(ms > 20000 - frameMS);
        }
        CHECK(RemoteSync::PositionForFrame(800, 25) == 20000);
        CHECK(RemoteSync::PositionForFrame(0, 25) == 0);
        CHECK_FALSE(Receive(OSCPacket("/Timecode/A", (int32_t)-1), options).IsSync());
    }
    SECTION("the timing item path") {
        options.SetRemotePath("/Timecode/%TIMINGITEM%");
        auto p = Receive(OSCPacket("/Timecode/carol", 1.0f), options);
        REQUIRE(p.IsSync());
        CHECK(p.GetStepName() == "");
        CHECK(p.GetTimingName() == "carol");
    }
}

TEST_CASE("A slash in the name of a step or timing item is part of the name", "[osc][sync]") {
    OSCOptions options;
    for (const std::string name : { "Ho/Ho", "A/B/C", "/Lead", "Trail/", "Dou//ble" }) {
        CAPTURE(name);
        options.SetRemotePath("/Timecode/%STEPNAME%");
        Use(options, OSCTIME::TIME_SECONDS);
        auto step = Receive(OSCPacket("/Timecode/" + name, 20.0f), options);
        REQUIRE(step.IsSync());
        CHECK(step.GetStepName() == name);
        CHECK(step.GetTimingName() == "");
        CHECK(step.GetMS() == 20000);

        options.SetRemotePath("/Timecode/%TIMINGITEM%");
        Use(options, OSCFRAME::FRAME_DEFAULT);
        auto item = Receive(OSCPacket("/Timecode/" + name, (int32_t)400), options);
        REQUIRE(item.IsSync());
        CHECK(item.GetStepName() == "");
        CHECK(item.GetTimingName() == name);
        CHECK(item.GetFrame() == 400);

        CHECK_FALSE(Receive(OSCPacket("/Timecode/" + name), options).IsSync()); // no number
    }
}

TEST_CASE("OSC progress is a part of the step", "[osc][sync]") {
    OSCOptions options;
    Use(options, OSCFRAME::FRAME_PROGRESS);

    auto half = Receive(OSCPacket("/Timecode/A", 0.5f), options);
    REQUIRE(half.IsSync());
    REQUIRE(half.GetProgress() == 0.5f);
    CHECK(RemoteSync::PositionForProgress(half.GetProgress(), 180000) == 90000);
    CHECK(Receive(OSCPacket("/Timecode/A", 0.0f), options).GetProgress() == 0.0f);

    // no usable progress: a whole number, or less than nothing
    CHECK_FALSE(Receive(OSCPacket("/Timecode/A", (int32_t)5), options).IsSync());
    CHECK_FALSE(Receive(OSCPacket("/Timecode/A", -0.25f), options).IsSync());

    CHECK(RemoteSync::PositionForProgress(0.0f, 180000) == 0);
    CHECK(RemoteSync::PositionForProgress(1.0f, 180000) == 180000);
    CHECK(RemoteSync::PositionForProgress(7.0f, 180000) == 180000);
    CHECK(RemoteSync::PositionForProgress(std::numeric_limits<float>::infinity(), 180000) == 180000);
    CHECK(RemoteSync::PositionForProgress(std::numeric_limits<float>::quiet_NaN(), 180000) == 0);
    CHECK(RemoteSync::PositionForProgress(0.5f, 0) == 0); // a step this remote doesn't have
}

TEST_CASE("OSC timecode without a usable number is ignored", "[osc][sync]") {
    // it used to be a sync to the start of the step, or to a time before it
    OSCOptions options;
    auto ignored = [&](bool isFloat) {
        CHECK_FALSE(Receive(OSCPacket("/Timecode/A"), options).IsSync());
        OSCPacket text("/Timecode/A");
        text.AddParameter(OSCTYPE::OSCSTRING, "12");
        CHECK_FALSE(Receive(text, options).IsSync());
        CHECK(Receive(OSCPacket("/Timecode/A", 0.5f), options).IsSync() == isFloat);
        CHECK(Receive(OSCPacket("/Timecode/A", (int32_t)5), options).IsSync() == !isFloat);
    };
    for (OSCTIME time : { OSCTIME::TIME_SECONDS, OSCTIME::TIME_MILLISECONDS }) {
        CAPTURE((int)time);
        Use(options, time);
        ignored(time == OSCTIME::TIME_SECONDS);
    }
    for (OSCFRAME frame : { OSCFRAME::FRAME_DEFAULT, OSCFRAME::FRAME_24, OSCFRAME::FRAME_25, OSCFRAME::FRAME_2997, OSCFRAME::FRAME_30, OSCFRAME::FRAME_60, OSCFRAME::FRAME_PROGRESS }) {
        CAPTURE((int)frame);
        Use(options, frame);
        ignored(frame == OSCFRAME::FRAME_PROGRESS);
    }
}

TEST_CASE("An FPP remote only follows sequences it has a step for", "[fpp][sync]") {
    CHECK(RemoteSync::FollowsFPPSync("a.fseq", "Song A", 12000));
    CHECK(RemoteSync::FollowsFPPSync("a.fseq", "Song A", STOP));
    CHECK_FALSE(RemoteSync::FollowsFPPSync("unknown.fseq", "", 0));
    CHECK_FALSE(RemoteSync::FollowsFPPSync("unknown.fseq", "", 12000));
    CHECK_FALSE(RemoteSync::FollowsFPPSync("unknown.fseq", "", STOP));
    // no file name at all: only a stop means something
    CHECK_FALSE(RemoteSync::FollowsFPPSync("", "", 12000));
    CHECK(RemoteSync::FollowsFPPSync("", "", STOP));
}

TEST_CASE("A stop for a step that is not playing is ignored", "[sync]") {
    // as the listeners pass them, and as they are after an event's int
    for (long code : { STOP, PAUSE, RESUME, -1L, -2L, -3L }) {
        CAPTURE(code);
        CHECK(RemoteSync::IsCodeForAnotherStep("Song A", "", code));
        CHECK(RemoteSync::IsCodeForAnotherStep("Song A", "Song B", code));
        CHECK_FALSE(RemoteSync::IsCodeForAnotherStep("Song A", "Song A", code));
        // timecode names no step
        CHECK_FALSE(RemoteSync::IsCodeForAnotherStep("", "Song B", code));
    }
    // a position starts the step
    CHECK_FALSE(RemoteSync::IsCodeForAnotherStep("Song A", "Song B", 0));
    CHECK_FALSE(RemoteSync::IsCodeForAnotherStep("Song A", "", 12000));
    CHECK_FALSE(RemoteSync::IsCodeForAnotherStep("Song A", "", -4));
}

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
