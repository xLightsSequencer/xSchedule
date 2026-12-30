// Runs the tests inside a real xScheduleApp with settings of its own, without sound and without a main loop:
// a test turns the loop itself (Show::Until).
#include <catch2/catch_session.hpp>

#include <wx/wx.h>

#include <cstdlib>
#include <filesystem>
#include <set>
#include <string>
#include <unistd.h>

#include "JsonConfig.h"
#include "xScheduleApp.h"
#include <log.h>
#include <spdlog/sinks/stdout_sinks.h>

namespace {
class TestApp : public xScheduleApp {
public:
    bool OnInit() override { return true; }
    void OnFatalException() override {}
    void OnUnhandledException() override {}
    bool OnExceptionInMainLoop() override { throw; }
    // released builds have asserts switched off: name each one once and carry on
    void OnAssertFailure(const wxChar* file, int line, const wxChar*, const wxChar* cond, const wxChar*) override {
        static std::set<std::string> seen;
        std::string at = wxString::Format("%s:%d %s", wxString(file).AfterLast('/'), line, cond).ToStdString();
        if (seen.insert(at).second) fprintf(stderr, "assert %s\n", at.c_str());
    }
};
}

int main(int argc, char** argv) {
    // ctest asks for the list of tests while building, without a display
    for (int i = 1; i < argc; ++i) {
        if (std::string(argv[i]).rfind("--list", 0) == 0) return Catch::Session().run(argc, argv);
    }

    setenv("SDL_AUDIODRIVER", "dummy", 1);
    wxApp::SetInstance(new TestApp());
    int ac = 1;
    char* av[] = { argv[0], nullptr };
    if (!wxEntryStart(ac, av)) {
        fprintf(stderr, "no display: use xvfb-run\n");
        return 1;
    }
    wxTheApp->SetAppName("xScheduleTests");
    auto settings = std::filesystem::temp_directory_path() / ("xsapp-settings-" + std::to_string(getpid()) + ".json");
    wxConfigBase::Set(new JsonConfig(settings, "xSchedule"));
    const char* lvl = std::getenv("XS_TEST_LOG");
    auto level = lvl != nullptr ? spdlog::level::from_str(lvl) : spdlog::level::off;
    spdlog::set_level(level);
    for (auto n : { "curl", "frame", "job" }) {  // the named loggers InitialiseLogging makes
        spdlog::stdout_logger_mt(n)->set_level(level);
    }
    int r = Catch::Session().run(argc, argv);
    delete wxConfigBase::Set(nullptr);
    std::error_code ec;
    std::filesystem::remove(settings, ec);
    wxEntryCleanup();
    return r;
}
