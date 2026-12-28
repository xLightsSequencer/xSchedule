// Copyright, licence: see the xLights project (https://github.com/xLightsSequencer/xLights)

#include <catch2/catch_test_macros.hpp>

#include "PlayList/PolledFileText.h"
#include "support/TempDir.h"

#include <cstdio>
#include <functional>
#include <chrono>
#include <thread>
#include <vector>

// issue #113: the Text item's File Read read its file on every frame, on the main thread
TEST_CASE("File text is read at most once a second, off the calling thread", "[text][file]") {
    int reads = 0;
    std::string contents = "first";
    std::vector<std::function<void()>> pending; // reads launched but not yet run
    PolledFileText ft([&](const std::string&) { ++reads; return contents; },
                      [&](std::function<void()> work) { pending.push_back(std::move(work)); });

    // nothing is read on the calling thread: the text is empty until the read runs
    CHECK(ft.Get("a.txt", 0) == "");
    REQUIRE(pending.size() == 1);
    CHECK(reads == 0);
    // while a read is in progress no other is started
    CHECK(ft.Get("a.txt", 2000) == "");
    CHECK(pending.size() == 1);

    pending[0]();
    pending.clear();
    CHECK(reads == 1);
    CHECK(ft.Get("a.txt", 2010) == "first");
    REQUIRE(pending.size() == 1); // over a second since the last read started
    contents = "second";
    pending[0]();
    pending.clear();

    // the frames in the next second use the text already read
    for (long long ms = 2020; ms < 3010; ms += 50) {
        CHECK(ft.Get("a.txt", ms) == "second");
    }
    CHECK(pending.empty());
    CHECK(reads == 2);

    SECTION("a new step reads the file again at once") {
        ft.Reset();
        CHECK(ft.Get("a.txt", 2100) == "second");
        CHECK(pending.size() == 1);
    }
    SECTION("another file is read at once, and the old text is not shown for it") {
        CHECK(ft.Get("b.txt", 2100) == "");
        REQUIRE(pending.size() == 1);
        SECTION("a read of the old file finishing late is dropped") {
            PolledFileText ft2([&](const std::string& p) { return p; },
                               [&](std::function<void()> work) { pending.push_back(std::move(work)); });
            pending.clear();
            ft2.Get("old.txt", 0);
            ft2.Get("new.txt", 10); // the old read is still running, so no new one starts yet
            REQUIRE(pending.size() == 1);
            pending[0]();
            CHECK(ft2.Get("new.txt", 20) == ""); // the old file's text is not shown for the new one
        }
    }
}

TEST_CASE("File text joins the file's lines and trims it", "[text][file]") {
    TempDir dir;
    const auto path = dir.File("playing.txt");
    FILE* f = std::fopen(path.c_str(), "wb");
    REQUIRE(f != nullptr);
    std::fputs("  Now playing:\r\n Jingle Bells \n\n", f);
    std::fclose(f);

    CHECK(PolledFileText::ReadFile(path) == "Now playing: Jingle Bells");
    std::remove(path.c_str());
    CHECK(PolledFileText::ReadFile(path) == "");
}

TEST_CASE("File text read on a real worker thread arrives", "[text][file]") {
    PolledFileText ft([](const std::string&) { return std::string("done"); });
    std::string text;
    for (int i = 0; i < 2000 && text.empty(); ++i) { // 10 seconds, which only a broken build needs
        text = ft.Get("x", 0);
        if (text.empty()) std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    CHECK(text == "done");
}
