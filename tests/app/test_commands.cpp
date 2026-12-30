// Every command and query of the API, idle and while a show plays.
#include "support/Show.h"
#include "CommandManager.h"
#include "nlohmann/json.hpp"

namespace {
// a name with everything that has to be escaped in JSON
const std::string ODD = "O &quot;d\\d&quot; Días, 2";

std::string Lists() {
    return Show::List("P", Show::Step("A", Show::Delay(3)) + Show::Step("B", Show::Delay(3)) + Show::Step("C", Show::Delay(3)) + Show::Sched("Night")) +
           Show::List("E", Show::Step("E1", Show::Delay(0.5)) + Show::Step("E2", Show::Delay(0.5))) +
           Show::List(ODD, Show::Step(ODD, Show::Delay(3)));
}
std::string Parameter(const std::string& command, PARMTYPE t) {
    switch (t) {
    case PARMTYPE::PLAYLIST: return "P";
    case PARMTYPE::STEP: return "B";
    case PARMTYPE::SCHEDULE: return "Night";
    case PARMTYPE::INTEGER: return "3";
    default: break;
    }
    if (command == "PressButton") return "Stop";
    if (command == "Set mode") return "standalone";
    if (command == "Start test mode") return "Alternate";
    return "x";
}

// `state` gets the program ready for the next command
void UseEveryCommand(const std::function<void(Show&)>& state) {
    CommandManager all;
    Show s(Lists());
    for (auto c : all.GetCommands()) {
        const std::string name = c->_command;
        if (name == "Close xSchedule" || name == "Change show folder" || name == "Bring to foreground") continue;
        CAPTURE(name);
        std::string p;
        for (size_t i = 0; i < c->_parmtype.size() && (int)i < c->_parms; ++i) {
            p += (i ? "," : "") + Parameter(name, c->_parmtype[i]);
        }
        if (name == "Run command at end of current step") p = "Set volume to,50";
        state(s);
        s.Run(0.05);
        s.Do(name, p);
        s.Run(0.05);
        s.SM()->SetTestMode(false);
        CHECK(nlohmann::json::accept(s.Query("GetPlayingStatus")));
    }
    CHECK(s.dialogs.seen.empty());
}
}  // namespace

// one test for each, so that they can run at the same time
TEST_CASE("every command can be used while nothing plays", "[commands]") {
    UseEveryCommand([](Show& s) { s.Do("Stop all now"); });
}
TEST_CASE("every command can be used during a playlist", "[commands]") {
    UseEveryCommand([](Show& s) { s.Do("Play specified playlist looped", "P"); });
}
TEST_CASE("every command can be used during a schedule", "[commands]") {
    UseEveryCommand([](Show& s) {
        s.Do("Stop");
        s.Do("Restart all schedules");
    });
}
TEST_CASE("every command can be used with songs in the queue", "[commands]") {
    UseEveryCommand([](Show& s) { s.Do("Enqueue playlist step", "P,A"); });
}

TEST_CASE("a mistake in a command changes nothing and is told", "[commands]") {
    Show s(Lists());
    REQUIRE(s.Do("Set mode", "remote_osc"));
    CHECK_FALSE(s.Do("Set mode", "remote_oscc"));
    int mode = 0;
    REMOTEMODE remote = REMOTEMODE::DISABLED;
    s.SM()->GetMode(mode, remote);
    CHECK(remote == REMOTEMODE::OSCSLAVE);
    REQUIRE(s.Do("Set brightness to n%", "50"));
    CHECK_FALSE(s.Do("Set brightness to n%", "-"));
    CHECK(s.SM()->GetBrightness() == 50);
}

TEST_CASE("every query answers with valid JSON", "[commands]") {
    Show s(Lists(), Show::Options("", "<Button Label=\"" + ODD + "\" Command=\"Stop\"/>"));
    SECTION("nothing plays") {
        s.Do("Stop all now");
    }
    SECTION("a playlist with an odd name plays") {
        REQUIRE(s.Do("Play specified playlist", "O \"d\\d\" Días\\, 2"));
        REQUIRE(s.Until([&] { return s.Running() != ""; }));
    }
    SECTION("songs are queued") {
        REQUIRE(s.Do("Enqueue playlist step", "P,A"));
        REQUIRE(s.Do("Enqueue playlist step", "P,B"));
        s.Run(0.2);
    }
    SECTION("event playlists play") {
        REQUIRE(s.Do("Run event playlist step looped", "E,E1"));
        REQUIRE(s.Do("Run event playlist step looped", "P,A"));
        s.Run(0.2);
    }
    SECTION("overlays are set") {
        s.Do("Set pixel range", "1,10,#FF0000,Overwrite");
    }
    const std::vector<std::pair<std::string, std::string>> queries = {
        { "GetPlaylists", "" }, { "GetPlaylistSteps", "P" }, { "GetPlaylistSteps", "O \"d\\d\" Días, 2" }, { "GetPlaylistSteps", "nope" },
        { "GetMatrices", "" }, { "GetPlayingEffects", "" }, { "GetQueuedSteps", "" }, { "GetNextScheduledPlaylist", "" },
        { "GetPlaylistSchedules", "P" }, { "GetPlaylistSchedules", "nope" }, { "GetPlaylistSchedule", "P,Night" }, { "GetPlaylistSchedule", "P,nope" },
        { "GetPlayingStatus", "" }, { "GetRangesSet", "" }, { "GetButtons", "" }, { "GetCalendar", "2026-12-01,2026-12-05" },
        { "GetNightPlan", "2026-12-01" }, { "GetMatrix", "nope" },
    };
    for (const auto& [q, p] : queries) {
        const std::string r = s.Query(q, p);
        CAPTURE(q, p, r);
        if (p != "nope" && p != "P,nope") CHECK(r != "");
        if (r != "") CHECK(nlohmann::json::accept(r));
    }
}
