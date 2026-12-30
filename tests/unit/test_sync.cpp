// What sync masters send and what remotes do with it: OSC, FPP, Art-Net timecode and MIDI timecode.

#include <catch2/catch_test_macros.hpp>

#include "MIDIQuarterFrames.h"
#include "OSCPacket.h"
#include "RemoteSync.h"
#include "ScheduleOptions.h"
#include "StepTimecode.h"
#include "events/ListenerARTNet.h"

#include <cmath>
#include <cstdlib>
#include <functional>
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
    CHECK(RemoteSync::PositionForProgress(0.5f, 0) == 0); // a step without a length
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
        // the listener logs this one, so that the format can be put right
        CHECK(Receive(OSCPacket("/Timecode/A", 0.5f), options).IsWrongKindOfNumber() == !isFloat);
        CHECK(Receive(OSCPacket("/Timecode/A", (int32_t)5), options).IsWrongKindOfNumber() == isFloat);
        CHECK_FALSE(Receive(text, options).IsWrongKindOfNumber());
    };
    auto belowZero = [&](bool isFloat) {
        if (isFloat) {
            for (float f : { -0.001f, -0.999f, -1.001f, -2.0f, -3.0f, -1000.0f }) CHECK_FALSE(Receive(OSCPacket("/Timecode/A", f), options).IsSync());
            OSCPacket nan("/Timecode/A", 0.0f);
            nan.GetBuffer()[nan.GetBuffSize() - 4] = 0x7F;
            nan.GetBuffer()[nan.GetBuffSize() - 3] = 0xC0;
            CHECK_FALSE(Receive(nan, options).IsSync());
        } else {
            for (int32_t i : { -4, -5000, std::numeric_limits<int32_t>::min() }) CHECK_FALSE(Receive(OSCPacket("/Timecode/A", i), options).IsSync());
        }
    };
    for (OSCTIME time : { OSCTIME::TIME_SECONDS, OSCTIME::TIME_MILLISECONDS }) {
        CAPTURE((int)time);
        Use(options, time);
        ignored(time == OSCTIME::TIME_SECONDS);
        belowZero(time == OSCTIME::TIME_SECONDS);
    }
    for (OSCFRAME frame : { OSCFRAME::FRAME_DEFAULT, OSCFRAME::FRAME_24, OSCFRAME::FRAME_25, OSCFRAME::FRAME_2997, OSCFRAME::FRAME_30, OSCFRAME::FRAME_60, OSCFRAME::FRAME_PROGRESS }) {
        CAPTURE((int)frame);
        Use(options, frame);
        ignored(frame == OSCFRAME::FRAME_PROGRESS);
        belowZero(frame == OSCFRAME::FRAME_PROGRESS);
        CHECK_FALSE(Receive(OSCPacket("/Timecode/A", (int32_t)-2), options).IsSync());
        CHECK_FALSE(Receive(OSCPacket("/Timecode/A", (int32_t)-3), options).IsSync());
    }

    // only in milliseconds: pause and resume
    Use(options, OSCTIME::TIME_MILLISECONDS);
    CHECK(RemoteSync::IsPause(Receive(OSCPacket("/Timecode/A", (int32_t)-2), options).GetMS()));
    CHECK(RemoteSync::IsResume(Receive(OSCPacket("/Timecode/A", (int32_t)-3), options).GetMS()));
}

TEST_CASE("An OSC remote stops at -1 in every format", "[osc][sync]") {
    OSCOptions options;
    auto stops = [&](bool isTime, OSCTIME time, OSCFRAME frame) {
        CAPTURE(isTime, (int)time, (int)frame);
        // the kind of number the master chooses
        auto p = OSCPacket::IsDecimal(isTime, time, frame) ? Receive(OSCPacket("/Timecode/Song 1", -1.0f), options)
                                                           : Receive(OSCPacket("/Timecode/Song 1", (int32_t)-1), options);
        REQUIRE(p.IsSync());
        CHECK(p.GetStepName() == "Song 1");
        CHECK(RemoteSync::IsStop(p.GetMS()));
        // these would be used instead
        CHECK(p.GetFrame() < 0);
        CHECK(p.GetProgress() < 0);
    };
    for (OSCTIME time : { OSCTIME::TIME_SECONDS, OSCTIME::TIME_MILLISECONDS }) {
        Use(options, time);
        stops(true, time, OSCFRAME::FRAME_DEFAULT);
    }
    for (OSCFRAME frame : { OSCFRAME::FRAME_DEFAULT, OSCFRAME::FRAME_24, OSCFRAME::FRAME_25, OSCFRAME::FRAME_2997, OSCFRAME::FRAME_30, OSCFRAME::FRAME_60, OSCFRAME::FRAME_PROGRESS }) {
        Use(options, frame);
        stops(false, OSCTIME::TIME_SECONDS, frame);
    }
}

TEST_CASE("An FPP remote goes to the master's time, whatever its own frame rate", "[fpp][sync]") {
    // 44 s into a sequence with 25 ms frames, on a remote whose copy has 50 ms frames
    CHECK(RemoteSync::PositionForFPPSync(44.0f, 1760, 50) == 44000);
    CHECK(RemoteSync::PositionForFPPSync(44.0f, 1760, 25) == 44000);
    CHECK(RemoteSync::PositionForFPPSync(3600.025f, 144001, 50) == 3600025);
    CHECK(RemoteSync::PositionForFPPSync(0.0f, 0, 50) == 0);

    // no usable seconds: the frame number is all there is
    const float nan = std::numeric_limits<float>::quiet_NaN();
    for (float none : { 0.0f, -1.0f, nan }) CHECK(RemoteSync::PositionForFPPSync(none, 800, 25) == 20000);

    CHECK(RemoteSync::PositionForFPPSync(std::numeric_limits<float>::infinity(), 1, 50) == RemoteSync::MAX_POSITION_MS);
    CHECK(RemoteSync::PositionForFPPSync(0.0f, 0xFFFFFFFF, 50) == RemoteSync::MAX_POSITION_MS);
}

TEST_CASE("MIDI timecode has room for 32 step numbers", "[midi][sync]") {
    CHECK(StepTimecode::FitsMIDI(0, 0));
    CHECK(StepTimecode::FitsMIDI(31, 0));
    CHECK_FALSE(StepTimecode::FitsMIDI(32, 0));
    // whole hours of the offset take room as well
    CHECK(StepTimecode::FitsMIDI(29, 2 * StepTimecode::HOUR_MS));
    CHECK_FALSE(StepTimecode::FitsMIDI(30, 2 * StepTimecode::HOUR_MS));
}

TEST_CASE("OSC timecode with more than one number uses the first", "[osc][sync]") {
    OSCOptions options;
    Use(options, OSCTIME::TIME_MILLISECONDS);
    OSCPacket sent("/Timecode/A", (int32_t)20000);
    for (int args = 2; args <= 9; args++) { // the type tags take more room from the third on
        CAPTURE(args);
        sent.AddParameter(OSCTYPE::OSCINT, "7");
        auto p = Receive(sent, options);
        REQUIRE(p.IsSync());
        CHECK(p.GetMS() == 20000);
    }
    // cut off before the number
    CHECK_FALSE(OSCPacket(sent.GetBuffer(), sent.GetBuffSize() - 9 * 4, &options).IsSync());
}

TEST_CASE("OSC times too large for the program stay a time", "[osc][sync]") {
    OSCOptions options;
    Use(options, OSCTIME::TIME_SECONDS);
    for (float s : { 3.0e9f, std::numeric_limits<float>::infinity() }) {
        CHECK(Receive(OSCPacket("/Timecode/A", 1.0f), options).GetMS() == 1000);
        OSCPacket sent("/Timecode/A");
        sent.AddParameter(OSCTYPE::OSCFLOAT, std::to_string(s));
        CHECK(Receive(sent, options).GetMS() == RemoteSync::MAX_POSITION_MS);
    }
    Use(options, OSCFRAME::FRAME_24);
    CHECK(Receive(OSCPacket("/Timecode/A", (int32_t)2000000000), options).GetMS() == RemoteSync::MAX_POSITION_MS);
    CHECK(RemoteSync::PositionForFrame(2000000000, 50) == RemoteSync::MAX_POSITION_MS);
}

TEST_CASE("A remote passes on every new step at once and the same step now and then", "[sync]") {
    // plays part of a step at 40 packets a second, returns how many are passed on
    std::string lastStep;
    long lastMS = -1;
    auto pass = [&](const std::string& step, long ms) {
        if (!RemoteSync::IsDue(step, ms, lastStep, lastMS)) return false;
        lastStep = step;
        lastMS = ms;
        return true;
    };
    auto play = [&](const std::string& step, const std::function<long(int)>& position, int packets = 200) {
        int passed = 0;
        for (int i = 0; i < packets; i++) passed += pass(step, position(i));
        return passed;
    };
    const auto time = [](int i) { return (long)i * 25; };
    // 5 s of a step the remote doesn't have, in the formats where the remote works the position out
    const auto frames = [](int i) { return RemoteSync::PositionForFrame(i, RemoteSync::UNKNOWN_STEP_FRAME_MS); };
    const auto progress = [](int i) { return RemoteSync::PositionForProgress(i * 25 / 180000.0f, RemoteSync::UNKNOWN_STEP_LENGTH_MS); };

    CHECK(play("Known", time) == 10);
    CHECK(play("Unknown", frames) <= 20);
    CHECK(play("Unknown 2", frames) <= 20);
    CHECK(play("Unknown", progress) <= 11);
    CHECK(play("Unknown 2", progress) <= 11);
    for (int i = 1; i < 200; i++) {
        CHECK(frames(i) > frames(i - 1));
        CHECK(progress(i) > progress(i - 1));
    }

    // the next step starts with its first packet, wherever that is
    lastStep = "Unknown";
    lastMS = 0;
    CHECK(pass("Known", 75));
    CHECK_FALSE(pass("Known", 100));
    CHECK(pass("Other", 125));
    CHECK(pass("Known", 150));
    CHECK(pass("Known", 651));
    CHECK(pass("Known", 200)); // back

    // timecode names no step
    lastStep.clear();
    lastMS = -1;
    CHECK(play("", time) == 10);
    CHECK(pass("", -1));
    CHECK(pass("", 5000));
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
