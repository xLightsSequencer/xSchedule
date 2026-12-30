// Every command and query of the API, idle and while a show plays.
#include "support/Show.h"
#include "RunningSchedule.h"
#include "CommandManager.h"
#include "nlohmann/json.hpp"

namespace {
// a name with everything that has to be escaped in JSON
const std::string ODD = "O &quot;d\\d&quot; Días, 2";

std::string Lists() {
    return Show::List("P", Show::Step("A", Show::Delay(3)) + Show::Step("B", Show::Delay(3)) + Show::Step("C", Show::Delay(3)) + Show::Sched("Night")) +
           Show::List("E", Show::Step("E1", Show::Delay(0.5)) + Show::Step("E2", Show::Delay(0.5))) +
           Show::List("R", Show::Step("R1", "<PLIProcess Name=\"true\" Command=\"true\" Delay=\"0\"/>")) +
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

// `state` starts what plays during the next command. Looks for crashes, dialogs and a broken status. The commands for
// the selected playlist, step or schedule, for plugins and for a text are refused: there is none here.
void UseEveryCommand(const std::function<void(Show&)>& state) {
    CommandManager all;
    Show s(Lists(), Show::Options(), R"(<Controller Id="1" Name="C" Type="Null" ActiveState="Active"><network NetworkType="NULL" MaxChannels="3000"/></Controller>)");
    for (auto c : all.GetCommands()) {
        const std::string name = c->_command;
        if (name == "Close xSchedule" || name == "Change show folder" || name == "Bring to foreground") continue;
        CAPTURE(name);
        std::string p;
        for (size_t i = 0; i < c->_parmtype.size() && (int)i < c->_parms; ++i) {
            p += (i ? "," : "") + Parameter(name, c->_parmtype[i]);
        }
        if (name == "Run command at end of current step") p = "Set volume to,50";
        if (name == "Run process") p = "R,R1,true";
        if (name == "Set pixels") p = "1,Overwrite";
        if (name == "Set pixel range") p = "1,10,#010203,Overwrite";
        s.Do("Stop all now");
        REQUIRE(s.Until([&] { return s.Running() == ""; }));
        state(s);
        s.Run(0.05);
        const bool accepted = s.Do(name, p, name == "Set pixels" ? "AQID" : "");
        if (name == "Run process" || name.rfind("Set pixel", 0) == 0) CHECK(accepted);
        s.Run(0.05);
        s.SM()->SetTestMode(false);
        CHECK(nlohmann::json::accept(s.Query("GetPlayingStatus")));
    }
    CHECK(s.dialogs.seen.empty());
}
}  // namespace

// one test for each, so that they can run at the same time
TEST_CASE("every command can be used while nothing plays", "[commands]") {
    UseEveryCommand([](Show&) {});
}
TEST_CASE("every command can be used during a playlist", "[commands]") {
    UseEveryCommand([](Show& s) {
        s.Do("Play specified playlist looped", "P");
        REQUIRE(s.Until([&] { return s.Running() == "A"; }));
    });
}
TEST_CASE("every command can be used during a schedule", "[commands]") {
    UseEveryCommand([](Show& s) {
        s.Do("Activate all schedules");
        s.Do("Restart all schedules");
        REQUIRE(s.Until([&] { return s.Running() == "A" && s.SM()->GetRunningSchedule() != nullptr; }));
    });
}
TEST_CASE("every command can be used with songs in the queue", "[commands]") {
    UseEveryCommand([](Show& s) {
        s.Do("Enqueue playlist step", "P,A");
        REQUIRE(s.Until([&] { return s.Running() == "A" && s.SM()->IsQueuedPlaylistRunning(); }));
    });
}

TEST_CASE("a mistake in a command changes nothing and is told", "[commands]") {
    Show s(Lists(), Show::Options("", Show::Osc(FreePort(), FreePort())));
    REQUIRE(s.Do("Set mode", "remote_osc"));
    CHECK_FALSE(s.Do("Set mode", "remote_oscc"));
    CHECK(s.message.find("remote_oscc") != std::string::npos);
    int mode = 0;
    REMOTEMODE remote = REMOTEMODE::DISABLED;
    s.SM()->GetMode(mode, remote);
    CHECK(remote == REMOTEMODE::OSCSLAVE);
    REQUIRE(s.Do("Set brightness to n%", "50"));
    CHECK_FALSE(s.Do("Set brightness to n%", "-"));
    CHECK(s.message.find("'-'") != std::string::npos);
    CHECK(s.SM()->GetBrightness() == 50);
}

TEST_CASE("every query answers with valid JSON", "[commands]") {
    TempDir web; // looked for next to the program
    std::filesystem::create_directory(web.path / "pages");
    const std::string root = std::filesystem::relative(web.path, std::filesystem::read_symlink("/proc/self/exe").parent_path()).string();
    Show s(Lists(), Show::Options("WWWRoot=\"" + root + "\"", "<Button Label=\"" + ODD + "\" Command=\"Stop\"/>"));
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
        { "GetNightPlan", "2026-12-01" }, { "GetMatrix", "nope" }, { "ListWebFolders", "" },
    };
    for (const auto& [q, p] : queries) {
        const std::string r = s.Query(q, p);
        CAPTURE(q, p, r);
        if (p != "nope" && p != "P,nope") CHECK(r != "");
        if (r != "") CHECK(nlohmann::json::accept(r));
        if (q == "ListWebFolders") CHECK(r.find("pages") != std::string::npos);
    }
}
