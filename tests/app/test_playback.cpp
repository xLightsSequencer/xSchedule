// A show is loaded, played, and controlled the way buttons, the web page and plugins do it.
#include "support/Show.h"
#include <catch2/generators/catch_generators.hpp>

namespace {
std::string Songs(double seconds) {
    return Show::List("P", Show::Step("A", Show::Delay(seconds)) + Show::Step("B", Show::Delay(seconds)) + Show::Step("C", Show::Delay(seconds))) +
           Show::List("Q", Show::Step("Q1", Show::Delay(seconds)));
}
}  // namespace

TEST_CASE("a playlist plays its steps in order and stops at the end", "[playback]") {
    Show s(Songs(0.5));
    CHECK(s.Running() == "");
    REQUIRE(s.Do("Play specified playlist", "P"));
    CHECK(s.Played() == std::vector<std::string>{ "A", "B", "C" });
    CHECK(s.dialogs.seen.empty());
}

TEST_CASE("next, prior, restart and jump go to the right step", "[playback]") {
    Show s(Songs(100));
    REQUIRE(s.Do("Play specified playlist", "P"));
    REQUIRE(s.Until([&] { return s.Running() == "A"; }));
    REQUIRE(s.Do("Next step in current playlist"));
    CHECK(s.Running() == "B");
    REQUIRE(s.Do("Prior step in current playlist"));
    CHECK(s.Running() == "A");
    REQUIRE(s.Do("Jump to specified step in current playlist", "C"));
    CHECK(s.Running() == "C");
    REQUIRE(s.Until([&] { return s.Position() > 1000; }));
    REQUIRE(s.Do("Restart step in current playlist"));
    CHECK(s.Position() < 1000);
    REQUIRE(s.Do("Stop"));
    CHECK(s.Until([&] { return s.Running() == ""; }));
}

TEST_CASE("a playlist plays n times", "[playback]") {
    Show s(Songs(0.5));
    REQUIRE(s.Do("Play specified playlist n times", "Q,3"));
    int played = 0;
    size_t last = 0;
    CHECK(s.Until([&] {
        if (s.Running() == "") return played > 0;
        const size_t now = s.Position();
        if (played == 0 || now < last) ++played;
        last = now;
        return false;
    }));
    CHECK(played == 3);
}

TEST_CASE("a schedule plays, makes way for a playlist and carries on", "[playback]") {
    Show s(Show::List("P", Show::Step("A", Show::Delay(100)) + Show::Sched("Night")) + Show::List("Q", Show::Step("Q1", Show::Delay(0.5))));
    REQUIRE(s.Until([&] { return s.Running() == "A" && s.Position() > 1000; }));
    REQUIRE(s.Do("Play specified playlist now then resume", "Q"));
    CHECK(s.Until([&] { return s.Running() == "Q1"; }));
    CHECK(s.Until([&] { return s.Running() == "A"; }));
    CHECK(s.Position() > 1000);
}

TEST_CASE("restarting all schedules starts them from the beginning", "[playback]") {
    Show s(Show::List("P", Show::Step("A", Show::Delay(100)) + Show::Sched("Night")));
    REQUIRE(s.Until([&] { return s.Running() == "A" && s.Position() > 1000; }));
    REQUIRE(s.Do("Restart all schedules"));
    CHECK(s.Until([&] { return s.Running() == "A"; }));
    CHECK(s.Position() < 1000);
}

TEST_CASE("songs in the queue play once each and in order", "[playback]") {
    Show s(Songs(0.5));
    REQUIRE(s.Do("Enqueue playlist step", "P,B"));
    REQUIRE(s.Do("Enqueue playlist step", "P,A"));
    REQUIRE(s.Do("Enqueue playlist step", "Q,Q1"));
    CHECK(s.Played() == std::vector<std::string>{ "B", "A", "Q1" });
}

TEST_CASE("a playlist that is deleted while it plays ends", "[playback]") {
    const bool scheduled = GENERATE(false, true);
    CAPTURE(scheduled);
    // it loops, so it doesn't end by itself
    Show s(Show::List("P", Show::Step("A", Show::Delay(0.5)) + (scheduled ? Show::Sched("Night") : "")));
    if (!scheduled) REQUIRE(s.Do("Play specified playlist looped", "P"));
    REQUIRE(s.Until([&] { return s.Running() == "A"; }));
    if (scheduled) REQUIRE(s.Do("Toggle current playlist loop"));
    s.SM()->RemovePlayList(s.SM()->GetPlayList("P")); // as when it is deleted in the main window
    s.SM()->CheckSchedule();
    CHECK(s.Until([&] { return s.Running() == ""; }));
}

TEST_CASE("a playlist goes on after an item that cannot play", "[playback]") {
    const std::string item = GENERATE("<PLIFSEQ FSEQFile=\"/no/a.fseq\"/>", "<PLIFSEQ FSEQFile=\"/no/a.fseq\" AudioFile=\"/no/a.mp3\"/>", "<PLIFSEQVideo FSEQFile=\"/no/a.fseq\" VideoFile=\"/no/v.mp4\"/>",
                                      "<PLIAudio AudioFile=\"/no/a.mp3\"/>", "<PLIVideo VideoFile=\"/no/v.mp4\"/>", "<PLIESEQ ESEQFile=\"/no/a.eseq\"/>",
                                      "<PLIImage ImageFile=\"/no/i.png\" Duration=\"100\"/>", "<PLIProcess Command=\"/no/program\" Wait=\"TRUE\"/>", "<PLIPlugin Plugin=\"none\" Action=\"Stop\"/>",
                                      "<PLISERIAL CommPort=\"COM9\" Configuration=\"8N1\" Speed=\"9600\" Data=\"d\"/>", "<PLIRDS StationName=\"S\" CommPort=\"COM9\" Text=\"T\"/>",
                                      "<PLIFSEQ FSEQFile=\"@empty.fseq\"/>", "<PLIFSEQ FSEQFile=\"@junk.fseq\"/>", "<PLIFSEQ FSEQFile=\"@cut.fseq\"/>", "<PLIAudio AudioFile=\"@junk.mp3\"/>",
                                      "<PLIVideo VideoFile=\"@junk.mp4\"/>", "<PLIESEQ ESEQFile=\"@junk.eseq\"/>", "<PLIESEQ ESEQFile=\"@empty.eseq\"/>");
    CAPTURE(item);
    TempDir files;
    for (const char* type : { "fseq", "mp3", "mp4", "eseq" }) {
        files.Write(std::string("empty.") + type, "");
        files.Write(std::string("junk.") + type, std::string(5000, 'x'));
    }
    // the header promises 40 frames and the file ends in the third
    files.Write("cut.fseq", std::string("PSEQ\x1c\0\0\1\x1c\0\0\2\0\0\x28\0\0\0\x32\0\0\0\0\0\1\2\0\0", 28) + std::string(1200, '\1'));
    std::string xml = item;
    if (const auto at = xml.find('@'); at != std::string::npos) xml.replace(at, 1, files.path.string() + "/");

    Show s(Show::List("P", Show::Step("A", xml) + Show::Step("B", Show::Delay(100))));
    REQUIRE(s.Do("Play specified playlist", "P"));
    CHECK(s.Until([&] { return s.Running() == "B"; }));
    CHECK(s.dialogs.seen.empty());
}
