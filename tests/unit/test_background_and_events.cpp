// The background playlist and the event playlists, which play along with the show or by themselves.

#include <catch2/catch_test_macros.hpp>

#include "PlayList/BackgroundAndEvents.h"

#include <list>
#include <string>

namespace {

// lights one channel for a number of frames
struct FakePlayList {
    int id;
    size_t channel;
    int length;
    int* deleted = nullptr;
    int at = -1; // -1 while it doesn't run
    int starts = 0;

    ~FakePlayList() {
        if (deleted != nullptr) ++*deleted;
    }
    int GetId() const { return id; }
    std::string GetNameNoTime() const { return "fake"; }
    bool IsRunning() const { return at >= 0; }
    void Start(bool) {
        at = 0;
        ++starts;
    }
    void Stop() { at = -1; }
    // like PlayList, it still lights its last frame when it says that it has ended
    bool Frame(uint8_t* buffer, size_t size, bool outputframe) {
        if (at >= length) return true;
        if (outputframe && channel < size) buffer[channel] = 255;
        return ++at >= length;
    }
};

} // namespace

TEST_CASE("Events play while no show does, whatever the background option says", "[events][background]") {
    // issue #239: the option to send the background decided about the events too
    for (bool sendBackground : { false, true }) {
        for (bool hasBackground : { false, true }) {
            INFO("send the background " << sendBackground << ", there is one " << hasBackground);
            FakePlayList glow{ 1, 0, 100 };
            int deleted = 0;
            std::list<FakePlayList*> events{ new FakePlayList{ 2, 1, 3, &deleted, 0 }, new FakePlayList{ 3, 2, 5, &deleted, 0 } };

            int first = 0, second = 0, background = 0;
            for (int frame = 0; frame < 10; ++frame) {
                uint8_t buffer[3] = {};
                const bool anything = !events.empty() || (sendBackground && hasBackground);
                CHECK(BackgroundAndEvents::FrameWithoutShow(hasBackground ? &glow : nullptr, sendBackground, events, buffer, sizeof(buffer), true) == anything);
                background += buffer[0] / 255;
                first += buffer[1] / 255;
                second += buffer[2] / 255;
            }

            CHECK(first == 3);
            CHECK(second == 5);
            CHECK(events.empty()); // each is let go of when it ends, and the others carry on
            CHECK(deleted == 2);
            CHECK(background == (sendBackground && hasBackground ? 10 : 0));
        }
    }
}

TEST_CASE("An event that ends in an extra frame is there for the next one, which turns its lights off", "[events][background]") {
    // Lights off shows the events. If nothing is sent while no show plays, only the end of an event sends a dark frame.
    int deleted = 0;
    std::list<FakePlayList*> events{ new FakePlayList{ 1, 0, 1, &deleted, 0 } };
    uint8_t lit[1] = {};
    CHECK(BackgroundAndEvents::FrameWithoutShow(static_cast<FakePlayList*>(nullptr), false, events, lit, sizeof(lit), true, true));
    CHECK(lit[0] == 255);
    CHECK(events.size() == 1);

    uint8_t dark[1] = {};
    BackgroundAndEvents::FrameEvents(events, dark, sizeof(dark), true);
    CHECK(dark[0] == 0);
    CHECK(events.empty());
    CHECK(deleted == 1);
}

TEST_CASE("The background starts again when it has ended", "[events][background]") {
    FakePlayList glow{ 1, 0, 2 };
    uint8_t buffer[1] = {};
    BackgroundAndEvents::FrameBackground(&glow, buffer, sizeof(buffer), true);
    CHECK(glow.starts == 1);
    CHECK(buffer[0] == 255);
    BackgroundAndEvents::FrameBackground(&glow, buffer, sizeof(buffer), true);
    CHECK(glow.starts == 1);
    glow.Stop();
    BackgroundAndEvents::FrameBackground(&glow, buffer, sizeof(buffer), true);
    CHECK(glow.starts == 2);

    BackgroundAndEvents::FrameBackground(static_cast<FakePlayList*>(nullptr), buffer, sizeof(buffer), true);
}

TEST_CASE("The background is saved under the name its playlist has now", "[background]") {
    // issue #247: the background is a copy, and kept the name from before the playlist was renamed
    struct Named {
        int id;
        std::string name;
        int GetId() const { return id; }
        std::string GetNameNoTime() const { return name; }
    };
    Named show{ 1, "Glow" }, renamed{ 2, "Night glow" }, copy{ 2, "Glow" };
    std::list<Named*> playlists{ &show, &renamed };

    // not the other playlist, which has the old name since
    REQUIRE(BackgroundAndEvents::Original(&copy, playlists) == &renamed);
    CHECK(BackgroundAndEvents::Original(&copy, playlists)->GetNameNoTime() == "Night glow");

    playlists.remove(&renamed);
    CHECK(BackgroundAndEvents::Original(&copy, playlists) == nullptr); // deleted
    CHECK(BackgroundAndEvents::Original(static_cast<Named*>(nullptr), playlists) == nullptr);
}
