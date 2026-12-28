// Loading the audio of the next song on a background thread, and letting go of it again.

#include <catch2/catch_test_macros.hpp>

#include "PlayList/AudioPreload.h"
#include "PlayList/PlayList.h"

#include "media/AudioManager.h"

#include <wx/filefn.h>
#include <wx/filename.h>

#include <chrono>
#include <condition_variable>
#include <list>
#include <map>
#include <memory>
#include <mutex>
#include <string>

// AudioManager normally decodes the file with FFmpeg and plays it with SDL. The tests don't link it; these definitions
// stand in for it and count the songs that are decoded and held.
namespace {
struct Decoder {
    std::mutex lock;
    std::condition_variable changed;
    std::map<std::string, int> decoded; // finished decodes by file
    int decoding = 0;                   // decodes going on now
    int held = 0;                       // AudioManagers that exist
    bool blocked = false;               // decodes don't finish while this is set

    void Block(bool block) {
        std::unique_lock<std::mutex> l(lock);
        blocked = block;
        changed.notify_all();
    }
    // waits for the worker; false after 20 seconds, which only a broken build needs
    template <typename Condition>
    bool WaitFor(Condition condition) {
        std::unique_lock<std::mutex> l(lock);
        return changed.wait_for(l, std::chrono::seconds(20), condition);
    }
    // the worker can need a moment to delete a song that nobody wants any more
    bool HeldBecomes(int count) {
        return WaitFor([&] { return held == count; });
    }
    int Decoded(const std::string& file) {
        std::unique_lock<std::mutex> l(lock);
        return decoded[file];
    }
};
Decoder g_decoder;

// decodes don't finish while this exists; also when a check fails, or the worker could never stop
struct SlowDecode {
    SlowDecode() { g_decoder.Block(true); }
    ~SlowDecode() { g_decoder.Block(false); }
};

struct TempSong {
    std::string file = wxFileName::CreateTempFileName("xspreload").ToStdString();
    // the system can hand out the name of a deleted song again, so its count starts over
    TempSong() {
        std::unique_lock<std::mutex> l(g_decoder.lock);
        g_decoder.decoded.erase(file);
    }
    ~TempSong() { wxRemoveFile(file); }
};
} // namespace

xLightsVamp::xLightsVamp() {}
xLightsVamp::~xLightsVamp() {}

AudioManager::AudioManager(const std::string& audio_file, int, const std::string& device) :
    _audio_file(audio_file), _device(device) {
    std::unique_lock<std::mutex> l(g_decoder.lock);
    ++g_decoder.decoding;
    g_decoder.changed.notify_all();
    g_decoder.changed.wait(l, [] { return !g_decoder.blocked; });
    --g_decoder.decoding;
    ++g_decoder.decoded[audio_file];
    ++g_decoder.held;
    _ok = true;
    g_decoder.changed.notify_all();
}

AudioManager::~AudioManager() {
    std::unique_lock<std::mutex> l(g_decoder.lock);
    --g_decoder.held;
    g_decoder.changed.notify_all();
}

TEST_CASE("A song loaded ahead is handed over instead of being decoded again", "[preload]") {
    TempSong song;
    AudioPreload preload;
    preload.Start(song.file, "");
    preload.Start(song.file, ""); // asking again for the same song changes nothing
    REQUIRE(g_decoder.WaitFor([&] { return g_decoder.decoded[song.file] == 1; }));

    std::unique_ptr<AudioManager> audio(preload.TakeOrCreate(song.file, ""));
    REQUIRE(audio != nullptr);
    CHECK(audio->FileName() == song.file);
    CHECK(g_decoder.Decoded(song.file) == 1);
    CHECK(g_decoder.HeldBecomes(1));

    // it is handed over once: a second request decodes the song
    std::unique_ptr<AudioManager> again(preload.TakeOrCreate(song.file, ""));
    CHECK(again != audio);
    CHECK(g_decoder.Decoded(song.file) == 2);
    again.reset();
    audio.reset();
    CHECK(g_decoder.HeldBecomes(0));
}

TEST_CASE("Another song than the one loaded ahead is decoded, and the loaded one let go", "[preload]") {
    TempSong expected, chosen;
    AudioPreload preload;
    preload.Start(expected.file, "");
    REQUIRE(g_decoder.WaitFor([&] { return g_decoder.decoded[expected.file] == 1; }));

    std::unique_ptr<AudioManager> audio(preload.TakeOrCreate(chosen.file, ""));
    CHECK(audio->FileName() == chosen.file);
    CHECK(g_decoder.HeldBecomes(1));
    audio.reset();
}

TEST_CASE("Letting go of a song that is being decoded doesn't wait for it", "[preload]") {
    TempSong song, next;
    AudioPreload preload;
    auto slow = std::make_unique<SlowDecode>();
    preload.Start(song.file, "");
    REQUIRE(g_decoder.WaitFor([] { return g_decoder.decoding == 1; }));

    preload.Discard(); // would never return if it waited
    CHECK(g_decoder.Decoded(song.file) == 0);

    // songs that are asked for and dropped before their turn are not decoded at all
    TempSong skipped;
    preload.Start(skipped.file, "");
    preload.Start(next.file, "");

    slow.reset();
    REQUIRE(g_decoder.WaitFor([&] { return g_decoder.decoded[next.file] == 1 && g_decoder.held == 1; }));
    CHECK(g_decoder.Decoded(song.file) == 1);
    CHECK(g_decoder.Decoded(skipped.file) == 0);
    preload.Discard();
    CHECK(g_decoder.HeldBecomes(0));
}

TEST_CASE("A song that was let go can be loaded again", "[preload]") {
    TempSong song;
    AudioPreload preload;
    std::unique_ptr<SlowDecode> slow;

    SECTION("after it was loaded") {
        preload.Start(song.file, "");
        REQUIRE(g_decoder.WaitFor([&] { return g_decoder.decoded[song.file] == 1; }));
        preload.Discard();
        CHECK(g_decoder.HeldBecomes(0));
    }
    SECTION("while it is being decoded") {
        slow = std::make_unique<SlowDecode>();
        preload.Start(song.file, "");
        REQUIRE(g_decoder.WaitFor([] { return g_decoder.decoding == 1; }));
        preload.Discard();
    }

    preload.Start(song.file, "");
    slow.reset();
    REQUIRE(g_decoder.WaitFor([&] { return g_decoder.decoded[song.file] == 2 && g_decoder.held == 1; }));
    std::unique_ptr<AudioManager> audio(preload.TakeOrCreate(song.file, ""));
    CHECK(audio->FileName() == song.file);
    CHECK(g_decoder.Decoded(song.file) == 2);
    audio.reset();
    CHECK(g_decoder.HeldBecomes(0));
}

TEST_CASE("Two steps that play the same file load it each for themselves", "[preload]") {
    TempSong song;
    AudioPreload first, second;
    first.Start(song.file, "");
    second.Start(song.file, "");
    REQUIRE(g_decoder.WaitFor([&] { return g_decoder.decoded[song.file] == 2; }));

    first.Discard();
    CHECK(g_decoder.HeldBecomes(1));
    std::unique_ptr<AudioManager> audio(second.TakeOrCreate(song.file, ""));
    CHECK(g_decoder.Decoded(song.file) == 2); // the second one still had its own
    audio.reset();
    CHECK(g_decoder.HeldBecomes(0));
}

namespace {
// a playlist step with one song
struct SongStep {
    TempSong song;
    AudioPreload preload;
    void PreloadAudio() { preload.Start(song.file, ""); }
    void DiscardPreload() { preload.Discard(); }
};
} // namespace

TEST_CASE("Jumping around holds only the song of the last guess", "[playlist][preload]") {
    // issue #162: every song that was loaded for a wrong guess stayed in memory
    SongStep a, b, c, d;
    const std::list<SongStep*> steps{ &a, &b, &c, &d };
    auto guess = [&](SongStep* next) {
        PlayList::DiscardPreloadsExcept(steps, next);
        next->PreloadAudio();
    };

    guess(&b);
    REQUIRE(g_decoder.WaitFor([&] { return g_decoder.decoded[b.song.file] == 1; }));
    guess(&d);
    REQUIRE(g_decoder.WaitFor([&] { return g_decoder.decoded[d.song.file] == 1; }));
    CHECK(g_decoder.HeldBecomes(1));

    // the same guess again keeps what is loaded
    guess(&d);
    std::unique_ptr<AudioManager> playing(d.preload.TakeOrCreate(d.song.file, ""));
    CHECK(g_decoder.Decoded(d.song.file) == 1);

    // back to a song that was let go, and away again while it is being decoded
    {
        SlowDecode slow;
        guess(&b);
        REQUIRE(g_decoder.WaitFor([] { return g_decoder.decoding == 1; }));
        guess(&c);
    }
    REQUIRE(g_decoder.WaitFor([&] { return g_decoder.decoded[c.song.file] == 1; }));
    CHECK(g_decoder.HeldBecomes(2)); // the one playing and the last guess

    // stopped: nothing is kept
    playing.reset();
    PlayList::DiscardPreloadsExcept(steps, nullptr);
    CHECK(g_decoder.HeldBecomes(0));
}
