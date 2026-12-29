// Where a step is and how long it lasts: step length, moving the position, audio delay, pause and suspend.

#include <catch2/catch_test_macros.hpp>

#include "PlayList/DelayedAudio.h"
#include "PlayList/PlayListStep.h"
#include "PlayList/StepClock.h"

#include <list>
#include <memory>
#include <vector>

namespace {

struct FakeItem {
    size_t duration;
    bool restOfStep = false;
    size_t durationFromFrames = 0; // as an ESEQ item: only known once the frame time is
    bool GetRestOfStep() const { return restOfStep; }
    size_t GetDurationMS() const { return duration; }
    size_t GetDurationMS(size_t) const { return durationFromFrames != 0 ? durationFromFrames : duration; }
};

size_t Length(const std::vector<FakeItem>& items) {
    std::list<const FakeItem*> list;
    for (const auto& it : items) list.push_back(&it);
    return PlayListStep::LongestItem(list, 50);
}

// a sound of 60 s, with the parts of AudioManager that DelayedAudio uses
struct FakeAudio {
    long pos = 0;
    bool playing = false;
    long LengthMS() const { return 60000; }
    long Tell() const { return pos; }
    void Play() { playing = true; }
    void Play(long at, long) { pos = at; playing = true; }
    void Pause() { playing = false; }
    void Seek(long at) { pos = at; }
    void Pass(long ms) { if (playing) pos += ms; }
};

} // namespace

TEST_CASE("A step is as long as its longest item", "[playlist][length]") {
    CHECK(Length({ { 1000 }, { 4000 }, { 0 } }) == 4000);
    CHECK(Length({}) == 50);
    CHECK(Length({ { 0 } }) == 50);
    CHECK(Length({ { 0, false, 7000 } }) == 7000);
}

TEST_CASE("An item for the rest of the step doesn't set the step's length", "[playlist][length]") {
    // the fade still has the length the step had when the text took 4 s
    CHECK(Length({ { 1000 }, { 4000, true } }) == 1000);
    CHECK(Length({ { 4000, true } }) == 50);
    CHECK(Length({ { 0, false, 7000 }, { 4000, true } }) == 7000);
}

TEST_CASE("A step far from where it should be jumps, forward as well as back", "[playlist][sync]") {
    CHECK(PlayListStep::IsFarOut(50000, 20));
    CHECK(PlayListStep::IsFarOut(-50000, 20));
    CHECK_FALSE(PlayListStep::IsFarOut(30, 20));
    CHECK_FALSE(PlayListStep::IsFarOut(-30, 20));
    // no jitter allowed, as for "Set step position ms": any difference is a jump
    CHECK(PlayListStep::IsFarOut(-1, 0));
}

TEST_CASE("A small correction goes to the next frame start in the direction of the master", "[playlist][sync]") {
    CHECK(PlayListStep::CorrectedFrame(20000, -60, 50) == 401);
    CHECK(PlayListStep::CorrectedFrame(20050, 30, 50) == 400);
    CHECK(PlayListStep::CorrectedFrame(20049, 30, 50) == 400); // to the start of the frame it is in, less than a frame past the master
    // behind, but in the same frame as the master: with sound the position is not a whole number of frames
    CHECK(PlayListStep::CorrectedFrame(20005, -44, 50) == 401);
    CHECK(PlayListStep::CorrectedFrame(30, 25, 50) == 0);
    CHECK(PlayListStep::CorrectedFrame(0, 25, 50) == 0);
}

TEST_CASE("A separate sound follows a jump closely, and otherwise only when it is clearly off", "[playlist][sync]") {
    // a jump: to within a frame, which is how exact the lights are
    CHECK(PlayListStep::SoundTolerance(true, 20, 50) == 50);
    CHECK(PlayListStep::SoundTolerance(true, 0, 25) == 25);
    CHECK(PlayListStep::SoundTolerance(true, 100, 50) == 100);
    // no jump: moving a sound can be heard, also when no jitter is accepted
    CHECK(PlayListStep::SoundTolerance(false, 20, 50) == 200);
    CHECK(PlayListStep::SoundTolerance(false, 0, 50) == 200);
    CHECK(PlayListStep::SoundTolerance(false, 500, 50) == 500);
}

TEST_CASE("The last frame of a step", "[playlist][length]") {
    CHECK(PlayListStep::LastFrameMS(180000, 50) == 179950);
    CHECK(PlayListStep::LastFrameMS(180010, 50) == 180000); // a part of a frame at the end
    CHECK(PlayListStep::LastFrameMS(20, 50) == 0);
    CHECK(PlayListStep::LastFrameMS(0, 50) == 0);
    CHECK(PlayListStep::LastFrameMS(1000, 0) == 1000);
    // and the step ends there
    for (size_t length : { 180000, 180010, 180049, 20 }) {
        CHECK(PlayListStep::IsLastFrame(PlayListStep::LastFrameMS(length, 50), length, 50));
    }
}

TEST_CASE("The sound starts on the first frame at or after its delay", "[playlist][delay]") {
    FakeAudio audio;
    DelayedAudio sound;

    SECTION("without a delay it starts with the step") {
        sound.Start(audio, 0);
        CHECK(audio.playing);
    }
    SECTION("on the frame of the delay") {
        sound.Start(audio, 100);
        for (size_t ms : { 0, 50 }) sound.Frame(audio, ms, 100);
        CHECK_FALSE(audio.playing);
        sound.Frame(audio, 100, 100);
        CHECK(audio.playing);
        CHECK(audio.pos == 0);
        audio.Pass(50);
        sound.Frame(audio, 150, 100);
        CHECK(audio.pos == 50); // and is left alone after that
    }
    SECTION("a delay that is not a multiple of the frame time") {
        sound.Start(audio, 110);
        sound.Frame(audio, 100, 110);
        CHECK_FALSE(audio.playing);
        sound.Frame(audio, 150, 110);
        CHECK(audio.playing);
        CHECK(audio.pos == 40); // in time with the step
    }
    SECTION("frames skipped over the end of the delay") {
        sound.Start(audio, 1000);
        sound.Frame(audio, 950, 1000);
        sound.Frame(audio, 1400, 1000);
        CHECK(audio.playing);
        CHECK(audio.pos == 400);
    }
}

TEST_CASE("A sound that is over is not played again", "[playlist][sync]") {
    FakeAudio audio;
    DelayedAudio sound;
    sound.Start(audio, 0);
    audio.pos = audio.LengthMS();
    // a longer step goes on, and a remote gets its position at every sync
    for (size_t ms : { 60000, 60050, 100000, 100500 }) {
        sound.SetPosition(audio, ms, 0);
        CHECK(audio.pos == 60000);
    }
    sound.SetPosition(audio, 30000, 0);
    CHECK(audio.pos == 30000);
}

TEST_CASE("Resuming during the delay doesn't start the sound", "[playlist][delay]") {
    FakeAudio audio;
    DelayedAudio sound;
    sound.Start(audio, 3000);

    SECTION("suspended and resumed, as every scheduled playlist is") {
        sound.Suspend(audio, true);
        sound.Suspend(audio, false);
    }
    SECTION("paused and resumed") {
        sound.Pause(audio, true);
        sound.Pause(audio, false);
    }
    CHECK_FALSE(audio.playing);
    CHECK(sound.PositionMS(audio, 3000, 1500) == 1500);
    sound.Frame(audio, 3000, 3000);
    CHECK(audio.playing);
    CHECK(audio.pos == 0);
}

TEST_CASE("The position moves during and after the delay", "[playlist][delay]") {
    FakeAudio audio;
    DelayedAudio sound;
    sound.Start(audio, 3000);
    sound.Frame(audio, 1000, 3000);

    SECTION("forward past the end of the delay") {
        sound.SetPosition(audio, 11000, 3000);
        CHECK(sound.PositionMS(audio, 3000, 11000) == 11000);
        sound.Frame(audio, 11000, 3000);
        CHECK(audio.playing);
        CHECK(audio.pos == 8000);
        audio.Pass(500);
        CHECK(sound.PositionMS(audio, 3000, 0) == 11500);
    }
    SECTION("after the delay, it lands where it was asked to") {
        sound.Frame(audio, 3000, 3000);
        sound.SetPosition(audio, 10000, 3000);
        CHECK(audio.pos == 7000);
        CHECK(sound.PositionMS(audio, 3000, 0) == 10000);
        CHECK(audio.playing);
    }
    SECTION("back into the delay, it is silent until the delay is over again") {
        sound.Frame(audio, 3000, 3000);
        audio.Pass(5000);
        sound.SetPosition(audio, 2000, 3000);
        CHECK_FALSE(audio.playing);
        CHECK(sound.PositionMS(audio, 3000, 2000) == 2000);
        sound.Frame(audio, 3000, 3000);
        CHECK(audio.playing);
        CHECK(audio.pos == 0);
    }
    SECTION("past its end, it stops just before it and stays there") {
        sound.Frame(audio, 3000, 3000);
        sound.SetPosition(audio, 100000, 3000);
        CHECK(audio.pos == 59995);
        audio.Pass(5);
        sound.SetPosition(audio, 110000, 3000);
        CHECK(audio.pos == 60000);
    }
}

TEST_CASE("A sound that is paused and suspended plays when both are over", "[playlist][delay]") {
    FakeAudio audio;
    DelayedAudio sound;
    sound.Start(audio, 0);
    sound.Pause(audio, true);
    sound.Suspend(audio, true);
    CHECK_FALSE(audio.playing);

    SECTION("the other playlist ends first") {
        sound.Suspend(audio, false);
        CHECK_FALSE(audio.playing);
        sound.Pause(audio, false);
    }
    SECTION("resumed by the user first") {
        sound.Pause(audio, false);
        CHECK_FALSE(audio.playing);
        sound.Suspend(audio, false);
    }
    CHECK(audio.playing);

    // a step that starts again is neither
    sound.Pause(audio, true);
    sound.Start(audio, 0);
    CHECK(audio.playing);
}

TEST_CASE("A step stands still while it is paused or suspended", "[playlist][pause]") {
    StepClock clock;
    clock.Start(1000);
    CHECK(clock.Position(3000) == 2000);

    SECTION("paused") {
        clock.Pause(true, 3000);
        CHECK(clock.IsPaused());
        CHECK(clock.Position(9000) == 2000);
        clock.Pause(false, 9000);
        CHECK(clock.Position(9500) == 2500);
    }
    SECTION("paused, then suspended and resumed: it is still paused") {
        clock.Pause(true, 3000);
        clock.Suspend(true, 4000);
        clock.Suspend(false, 6000);
        CHECK(clock.IsPaused());
        CHECK(clock.Position(9000) == 2000);
        clock.Pause(false, 9000);
        CHECK(clock.Position(9500) == 2500);
    }
    SECTION("suspended, then paused, and resumed in that order") {
        clock.Suspend(true, 3000);
        clock.Pause(true, 4000);
        CHECK(clock.Position(5000) == 2000);
        clock.Suspend(false, 6000);
        CHECK(clock.Position(9000) == 2000);
        clock.Pause(false, 9000);
        CHECK(clock.Position(9500) == 2500);
    }
    SECTION("the position moves while it is paused") {
        clock.Pause(true, 3000);
        clock.SetPosition(12000, 5000);
        CHECK(clock.Position(6000) == 12000);
        clock.Pause(false, 9000);
        CHECK(clock.Position(9500) == 12500);
    }
    SECTION("pausing twice counts from the first time") {
        clock.Pause(true, 3000);
        clock.Pause(true, 5000);
        CHECK(clock.Position(6000) == 2000);
    }
    SECTION("a step that starts again is no longer paused") {
        clock.Pause(true, 3000);
        clock.Suspend(true, 3000);
        clock.Start(5000);
        CHECK_FALSE(clock.IsPaused());
        CHECK(clock.Position(5500) == 500);
    }
}

TEST_CASE("An item added to a step goes behind those of the same priority", "[position]") {
    struct Item {
        int priority;
        int GetPriority() const { return priority; }
    };
    Item items[] = { { 5 }, { 5 }, { 5 }, { 5 }, { 9 }, { 1 }, { 5 } };
    std::list<const Item*> step;

    // from the last address to the first, so that the order can't come from the addresses
    for (int i : { 3, 2, 1, 0 }) PlayListStep::InsertByPriority(step, &items[i]);
    CHECK(step == std::list<const Item*>{ &items[3], &items[2], &items[1], &items[0] });

    PlayListStep::InsertByPriority(step, &items[5]);
    PlayListStep::InsertByPriority(step, &items[4]);
    PlayListStep::InsertByPriority(step, &items[6]);
    CHECK(step == std::list<const Item*>{ &items[4], &items[3], &items[2], &items[1], &items[0], &items[6], &items[5] });
}
