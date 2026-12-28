// JsonConfig: xSchedule's settings in a JSON file instead of the registry (issue #38).

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "JsonConfig.h"
#include "settings/XLightsConfigAdapter.h"

#include <wx/datetime.h>
#include <wx/fileconf.h>
#include <wx/utils.h>

#include <algorithm>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <thread>

#ifdef __WXMSW__
#include <windows.h>
#endif

namespace fs = std::filesystem;
using nlohmann::json;

namespace {

std::string ReadAll(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

void WriteAll(const fs::path& file, const std::string& content) {
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out << content;
}

json FileJson(const fs::path& file) {
    return json::parse(ReadAll(file));
}

// a fresh, empty folder that is removed afterwards
struct TempDir {
    fs::path dir;
    TempDir() {
        // ctest runs test cases in parallel as separate processes, often in the same millisecond
        static int count = 0;
        dir = fs::temp_directory_path() / ("xschedule_jsonconfig_" + std::to_string(wxGetProcessId()) + "_" + std::to_string(++count) + "_" +
                                           std::to_string(wxDateTime::UNow().GetValue().GetValue()));
        std::error_code ec;
        fs::remove_all(dir, ec);
        fs::create_directories(dir);
    }
    ~TempDir() {
        std::error_code ec;
        fs::remove_all(dir, ec);
    }
    fs::path File() const { return dir / "settings.json"; }
};

// Makes writing to a file fail as on a full disk, although it can be opened. What is written stays in the stream's
// buffer at first, so with a small file it is closing the file that fails.
struct FailingWrites {
#ifdef __WXMSW__
    HANDLE handle;
    explicit FailingWrites(const fs::path& file) {
        // the contents are locked by another handle
        handle = ::CreateFileW(file.c_str(), GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, CREATE_ALWAYS, 0, nullptr);
        REQUIRE(handle != INVALID_HANDLE_VALUE);
        REQUIRE(::LockFile(handle, 0, 0, 1024 * 1024, 0));
    }
    ~FailingWrites() { ::CloseHandle(handle); }
#else
    explicit FailingWrites(const fs::path& file) { fs::create_symlink("/dev/full", file); }
#endif
};

std::set<std::string> Entries(wxConfigBase& c) {
    std::set<std::string> res;
    wxString name;
    long index = 0;
    for (bool more = c.GetFirstEntry(name, index); more; more = c.GetNextEntry(name, index)) {
        res.insert(name.ToStdString());
    }
    return res;
}

std::set<std::string> Groups(wxConfigBase& c) {
    std::set<std::string> res;
    wxString name;
    long index = 0;
    for (bool more = c.GetFirstGroup(name, index); more; more = c.GetNextGroup(name, index)) {
        res.insert(name.ToStdString());
    }
    return res;
}

} // namespace

TEST_CASE("Settings keep their type in the file and read back", "[config]") {
    TempDir tmp;
    {
        JsonConfig c(tmp.File(), "xSchedule");
        CHECK_FALSE(c.Load()); // no file yet
        c.Write("Name", wxString("My show"));
        c.Write("Count", 42L);
        c.Write("On", true);
        c.Write("Scale", 1.5);
        c.Write("Unicode", wxString::FromUTF8("Caf\xC3\xA9 \xE2\x9C\x93"));
    }

    // written straight away (no event loop here), with their types
    auto data = FileJson(tmp.File());
    CHECK(data["Name"] == "My show");
    CHECK(data["Count"].is_number_integer());
    CHECK(data["Count"] == 42);
    CHECK(data["On"] == true);
    CHECK(data["Scale"].is_number_float());

    JsonConfig c(tmp.File(), "xSchedule");
    REQUIRE(c.Load());
    CHECK(c.Read("Name", "") == "My show");
    CHECK(c.ReadLong("Count", 0) == 42);
    CHECK(c.ReadBool("On", false));
    CHECK_THAT(c.ReadDouble("Scale", 0.0), Catch::Matchers::WithinAbs(1.5, 1e-9));
    CHECK(c.Read("Unicode", "").utf8_string() == "Caf\xC3\xA9 \xE2\x9C\x93");
    CHECK(c.GetEntryType("Count") == wxConfigBase::Type_Integer);
    CHECK(c.GetEntryType("On") == wxConfigBase::Type_Boolean);
    CHECK(c.GetEntryType("Scale") == wxConfigBase::Type_Float);
    CHECK(c.GetEntryType("Name") == wxConfigBase::Type_String);
    CHECK(c.GetEntryType("Missing") == wxConfigBase::Type_Unknown);
    CHECK(c.ReadLong("Missing", 7) == 7);
    CHECK(c.Read("Missing", "def") == "def");
}

TEST_CASE("Values kept as text read as numbers and flags", "[config]") {
    TempDir tmp;
    WriteAll(tmp.File(), R"({"Long":"12","Double":"2.5","Flag":"1","Word":"true","Bad":"x12","Int":3})");
    JsonConfig c(tmp.File(), "xSchedule");
    REQUIRE(c.Load());
    CHECK(c.ReadLong("Long", 0) == 12);
    CHECK_THAT(c.ReadDouble("Double", 0.0), Catch::Matchers::WithinAbs(2.5, 1e-9));
    CHECK(c.ReadBool("Flag", false));
    CHECK(c.ReadBool("Word", false));
    CHECK(c.ReadLong("Bad", -1) == -1);
    CHECK(c.Read("Int", "") == "3");
    CHECK(c.ReadBool("Int", false));
}

TEST_CASE("Groups are JSON objects, reached by absolute and relative paths", "[config]") {
    TempDir tmp;
    JsonConfig c(tmp.File(), "xSchedule");
    c.Write("/tod/Tip", 3L);
    c.Write("/a/b/c", wxString("deep"));
    c.Write("Top", 1L);

    auto data = FileJson(tmp.File());
    CHECK(data["tod"]["Tip"] == 3);
    CHECK(data["a"]["b"]["c"] == "deep");

    c.SetPath("/a");
    CHECK(c.GetPath() == "/a");
    CHECK(c.Read("b/c", "") == "deep");
    CHECK(c.Read("../Top", "") == "1");
    CHECK(c.Read("/tod/Tip", "") == "3");
    c.SetPath("b");
    CHECK(c.GetPath() == "/a/b");
    CHECK(c.Read("c", "") == "deep");
    c.SetPath("/");
    CHECK(c.GetPath() == "");

    CHECK(Entries(c) == std::set<std::string>{ "Top" });
    CHECK(Groups(c) == std::set<std::string>{ "a", "tod" });
    CHECK(c.GetNumberOfEntries() == 1);
    CHECK(c.GetNumberOfEntries(true) == 3);
    CHECK(c.GetNumberOfGroups() == 2);
    CHECK(c.GetNumberOfGroups(true) == 3);
    CHECK(c.HasGroup("a"));
    CHECK(c.HasGroup("/a/b"));
    CHECK_FALSE(c.HasGroup("Top"));
    CHECK(c.HasEntry("Top"));
    CHECK(c.HasEntry("/a/b/c"));
    CHECK_FALSE(c.HasEntry("a"));
    // an entry can't take the name of a group
    CHECK_FALSE(c.Write("a", 1L));
}

TEST_CASE("Deleting and renaming", "[config]") {
    TempDir tmp;
    JsonConfig c(tmp.File(), "xSchedule");
    c.Write("/g/only", 1L);
    c.Write("/h/one", 1L);
    c.Write("/h/two", 2L);
    c.Write("Keep", 1L);
    c.Write("Old", 5L);

    // the last entry of a group takes the group with it
    CHECK(c.DeleteEntry("/g/only"));
    CHECK_FALSE(c.HasGroup("g"));
    CHECK(c.DeleteEntry("/h/one", false));
    CHECK(c.HasGroup("h"));
    CHECK_FALSE(c.DeleteEntry("Missing"));

    CHECK(c.RenameEntry("Old", "New"));
    CHECK(c.ReadLong("New", 0) == 5);
    CHECK_FALSE(c.HasEntry("Old"));
    CHECK_FALSE(c.RenameEntry("New", "Keep")); // taken
    CHECK(c.RenameGroup("h", "hh"));
    CHECK(c.ReadLong("/hh/two", 0) == 2);

    CHECK(c.DeleteGroup("hh"));
    CHECK_FALSE(c.HasGroup("hh"));
    CHECK(FileJson(tmp.File()) == json({ { "Keep", 1 }, { "New", 5 } }));

    // wiping leaves an empty file, so the next start doesn't import the registry again
    CHECK(c.DeleteAll());
    CHECK(FileJson(tmp.File()) == json::object());
    JsonConfig again(tmp.File(), "xSchedule");
    CHECK(again.Load());
}

TEST_CASE("Settings from an older version are imported with their groups and types", "[config]") {
    TempDir tmp;
    // stands in for the registry: wxConfig is wxRegConfig on Windows and wxFileConfig on Linux
    auto ini = tmp.dir / "legacy.ini";
    {
        wxFileConfig legacy("xSchedule", "", ini.string(), "", wxCONFIG_USE_LOCAL_FILE);
        legacy.Write("SchedulerLastDir", wxString("C:\\Show"));
        legacy.Write("SuppressDarkMode", true);
        legacy.Write("xsW", 800L);
        legacy.Write("/tod/Tip", 4L);
        legacy.Flush();
    }
    wxFileConfig legacy("xSchedule", "", ini.string(), "", wxCONFIG_USE_LOCAL_FILE);

    JsonConfig c(tmp.File(), "xSchedule");
    c.ImportFrom(legacy);
    CHECK(c.Save());

    JsonConfig loaded(tmp.File(), "xSchedule");
    REQUIRE(loaded.Load());
    CHECK(loaded.Read("SchedulerLastDir", "") == "C:\\Show");
    CHECK(loaded.ReadBool("SuppressDarkMode", false));
    CHECK(loaded.ReadLong("xsW", 0) == 800);
    CHECK(loaded.ReadLong("/tod/Tip", 0) == 4);
    // the source is left as it was
    CHECK(legacy.Read("SchedulerLastDir", "") == "C:\\Show");
}

TEST_CASE("A settings file that can't be read is kept aside", "[config]") {
    TempDir tmp;
    WriteAll(tmp.File(), "{ not json");
    JsonConfig c(tmp.File(), "xSchedule");
    CHECK_FALSE(c.Load());
    CHECK_FALSE(fs::exists(tmp.File()));
    CHECK(ReadAll(tmp.dir / "settings.json.bad") == "{ not json");
}

TEST_CASE("A settings file is kept when the new one can't be written", "[config]") {
#if !defined(__WXMSW__) && !defined(__linux__)
    SKIP("no way to make a write fail here");
#endif
    TempDir tmp;
    {
        JsonConfig c(tmp.File(), "xSchedule");
        c.Write("SchedulerLastDir", wxString("D:\\Show"));
    }
    const std::string before = ReadAll(tmp.File());
    const fs::path newFile = tmp.dir / "settings.json.tmp";
    JsonConfig c(tmp.File(), "xSchedule");
    REQUIRE(c.Load());
    {
        FailingWrites full(newFile);
        REQUIRE_FALSE(c.Save()); // the file could be a link to /dev/full now, which has no end
    }
    CHECK(ReadAll(tmp.File()) == before);
    CHECK_FALSE(fs::exists(newFile));
    {
        FailingWrites full(newFile);
        c.Write("SyncMode", 1L);
    }
    CHECK(ReadAll(tmp.File()) == before);

    // once there is room again, the change is saved too
    CHECK(c.Save());
    CHECK(FileJson(tmp.File()) == json{ { "SchedulerLastDir", "D:\\Show" }, { "SyncMode", 1 } });
}

TEST_CASE("A settings file that isn't there yet is created", "[config]") {
    TempDir tmp;
    JsonConfig c(tmp.dir / "new" / "settings.json", "xSchedule");
    CHECK_FALSE(c.Load());
    CHECK_FALSE(c.IsUnreadable());
    CHECK(c.Save());
    CHECK(fs::exists(tmp.dir / "new" / "settings.json"));
}

TEST_CASE("A settings file that can't be opened is never written over", "[config]") {
    TempDir tmp;
    {
        JsonConfig c(tmp.File(), "xSchedule");
        c.Write("SchedulerLastDir", wxString("D:\\Show"));
    }
    const std::string before = ReadAll(tmp.File());
    const fs::path bad = tmp.dir / "settings.json.bad";
    const fs::path aside = tmp.dir / "aside.json";

    // works on every platform and for every user: a folder in place of the file exists but can't be read
    fs::rename(tmp.File(), aside);
    fs::create_directory(tmp.File());
    auto release = [&] {
        fs::remove(tmp.File());
        fs::rename(aside, tmp.File());
    };
    JsonConfig c(tmp.File(), "xSchedule");

    SECTION("free again while it is still trying") {
        // it tries for a second; on a busy computer the other thread can be later than that, so there are more chances
        bool loaded = false;
        for (int i = 0; i < 5 && !loaded; ++i) {
            if (i > 0) {
                fs::rename(tmp.File(), aside);
                fs::create_directory(tmp.File());
            }
            std::thread other([&] {
                std::this_thread::sleep_for(std::chrono::milliseconds(300));
                release();
            });
            loaded = c.Load();
            other.join();
        }
        CHECK(loaded);
        CHECK(c.Read("SchedulerLastDir", "") == "D:\\Show");
        c.Write("xsVolume", 50L);
        CHECK(FileJson(tmp.File()) == json{ { "SchedulerLastDir", "D:\\Show" }, { "xsVolume", 50 } });
    }
    SECTION("only free later") {
        CHECK_FALSE(c.Load());
        CHECK(c.IsUnreadable());
        release();
        c.Write("xsVolume", 50L);
        CHECK_FALSE(c.Save());
        CHECK(c.ReadLong("xsVolume", 0) == 50); // still used until the program ends
        CHECK(ReadAll(tmp.File()) == before);

        SECTION("reading it again works") {
            CHECK(c.Load());
            CHECK(c.Read("SchedulerLastDir", "") == "D:\\Show");
            c.Write("xsVolume", 60L);
            CHECK(FileJson(tmp.File())["xsVolume"] == 60);
        }
        SECTION("wiping the settings is meant to replace it") {
            CHECK(c.DeleteAll());
            CHECK(FileJson(tmp.File()) == json::object());
        }
    }
    CHECK_FALSE(fs::exists(bad));
}

TEST_CASE("A large settings file is read to its end", "[config]") {
    TempDir tmp;
    const std::string text(100000, 'x');
    {
        JsonConfig c(tmp.File(), "xSchedule");
        c.Write("A", wxString(text));
        c.Write("Z", 7L);
    }
    JsonConfig c(tmp.File(), "xSchedule");
    CHECK(c.Load());
    CHECK(c.Read("A", "") == wxString(text));
    CHECK(c.ReadLong("Z", 0) == 7);
}

TEST_CASE("A plugin gets the default when xSchedule's settings file can't be read", "[config]") {
    TempDir tmp;
#if defined(_WIN32)
    const wxString variable = "APPDATA";
#elif defined(__APPLE__)
    const wxString variable = "HOME";
#else
    const wxString variable = "XDG_CONFIG_HOME";
#endif
    wxString before;
    const bool wasSet = wxGetEnv(variable, &before);
    wxSetEnv(variable, tmp.dir.string());
    const fs::path file = GetXScheduleSettingsFolder() / "settings.json";

    WriteAll(file, R"({"SuppressDarkMode":true,"SchedulerLastDir":"D:\\Show"})");
    CHECK(ReadXScheduleSettingBool("SuppressDarkMode", false));
    CHECK(ReadXScheduleSetting("SchedulerLastDir", "none") == "D:\\Show");

    // a folder in place of the file exists but can't be read
    fs::remove(file);
    fs::create_directory(file);
    // not the second a start may take; that would be every time, a busy computer isn't
    auto quickest = std::chrono::steady_clock::duration::max();
    for (int i = 0; i < 10 && quickest >= std::chrono::milliseconds(700); ++i) {
        const auto start = std::chrono::steady_clock::now();
        CHECK(ReadXScheduleSetting("SchedulerLastDir", "none") == "none");
        quickest = std::min(quickest, std::chrono::steady_clock::now() - start);
    }
    CHECK(quickest < std::chrono::milliseconds(700));

    if (wasSet) {
        wxSetEnv(variable, before);
    } else {
        wxUnsetEnv(variable);
    }
}

TEST_CASE("A settings.json from a pixelpropshop fork build is converted", "[config]") {
    TempDir tmp;
    WriteAll(tmp.File(), R"({"main":{"SchedulerLastDir":"D:\\Show","xsW":900},"tod":{"Tip":2},"bookmarks":{},"_meta":{"migrated":true}})");
    {
        JsonConfig c(tmp.File(), "xSchedule");
        REQUIRE(c.Load());
        CHECK(c.Read("SchedulerLastDir", "") == "D:\\Show");
        CHECK(c.ReadLong("xsW", 0) == 900);
        CHECK(c.ReadLong("/tod/Tip", 0) == 2);
        CHECK_FALSE(c.HasGroup("_meta"));
        CHECK_FALSE(c.HasGroup("bookmarks"));

        // saved in the new layout as soon as it is loaded, not only at the next change
        auto data = FileJson(tmp.File());
        CHECK(data["SchedulerLastDir"] == "D:\\Show");
        CHECK(data["tod"]["Tip"] == 2);
        CHECK_FALSE(data.contains("main"));
        CHECK_FALSE(data.contains("_meta"));
    }
}

TEST_CASE("The shared xLights config adapter reads and writes the installed JSON config", "[config]") {
    TempDir tmp;
    auto* c = new JsonConfig(tmp.File(), "xSchedule");
    delete wxConfigBase::Set(c);

    GetXLightsConfig()->Write("FromAdapter", 9L);
    GetXLightsTODConfig()->Write("Tip", 3L);
    CHECK(GetXLightsConfig()->ReadLong("FromAdapter", 0) == 9);

    auto data = FileJson(tmp.File());
    CHECK(data["FromAdapter"] == 9);
    CHECK(data["tod"]["Tip"] == 3);

    delete wxConfigBase::Set(nullptr);
}

TEST_CASE("The log file is xschedule_spdlog.log in the log folder", "[config][log]") {
    CHECK(GetLogFilePath() == GetLogFileFolder() / "xschedule_spdlog.log");
}

#if !defined(_WIN32) && !defined(__APPLE__)
namespace {
// sets an environment variable for one test and puts the old value back afterwards
struct ScopedEnv {
    std::string name;
    bool had;
    wxString old;
    ScopedEnv(const std::string& n, const char* value) : name(n), had(wxGetEnv(n, &old)) {
        if (value != nullptr) wxSetEnv(name, value); else wxUnsetEnv(name);
    }
    ~ScopedEnv() {
        if (had) wxSetEnv(name, old); else wxUnsetEnv(name);
    }
};
} // namespace

TEST_CASE("Linux keeps the log out of /tmp", "[config][log]") {
    // issue #46: /tmp is emptied at reboot, taking the log that would explain a bad night with it
    TempDir tmp;

    SECTION("in XDG_STATE_HOME when it is set, creating the folder") {
        ScopedEnv state("XDG_STATE_HOME", (tmp.dir / "state").string().c_str());
        CHECK(GetLogFileFolder() == tmp.dir / "state" / "xSchedule");
        CHECK(fs::is_directory(tmp.dir / "state" / "xSchedule"));
    }
    SECTION("in ~/.local/state otherwise") {
        ScopedEnv state("XDG_STATE_HOME", nullptr);
        ScopedEnv home("HOME", tmp.dir.string().c_str());
        CHECK(GetLogFileFolder() == tmp.dir / ".local" / "state" / "xSchedule");
        CHECK(fs::is_directory(tmp.dir / ".local" / "state" / "xSchedule"));
    }
}
#endif