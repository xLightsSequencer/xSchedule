// Show backups: a copy of xlights.xschedule is kept in <show>/xScheduleBackups before each save.

#include <catch2/catch_test_macros.hpp>

#include "ShowBackups.h"

#include <wx/datetime.h>
#include <wx/utils.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

namespace fs = std::filesystem;

namespace {

const std::string SHOW = "xlights.xschedule";

std::string ReadAll(const fs::path& file) {
    std::ifstream in(file, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

void WriteAll(const fs::path& file, const std::string& content) {
    std::ofstream out(file, std::ios::binary | std::ios::trunc);
    out << content;
}

wxDateTime At(int day, int hour, int min, int sec) {
    return wxDateTime((wxDateTime::wxDateTime_t)day, wxDateTime::Dec, 2026, (wxDateTime::wxDateTime_t)hour, (wxDateTime::wxDateTime_t)min, (wxDateTime::wxDateTime_t)sec);
}

// a fresh, empty show folder that is removed afterwards
struct TempShow {
    fs::path dir;
    TempShow() {
        // ctest runs test cases in parallel as separate processes, often in the same millisecond: the process id
        // and a counter keep each folder to itself
        static int count = 0;
        dir = fs::temp_directory_path() / ("xschedule_backups_" + std::to_string(wxGetProcessId()) + "_" + std::to_string(++count) + "_" +
                                           std::to_string(wxDateTime::UNow().GetValue().GetValue()));
        std::error_code ec;
        fs::remove_all(dir, ec);
        fs::create_directories(dir);
    }
    ~TempShow() {
        std::error_code ec;
        fs::remove_all(dir, ec);
    }
    std::string Dir() const { return dir.string(); }
    fs::path Backups() const { return fs::path(ShowBackups::Folder(Dir())); }
};

} // namespace

TEST_CASE("Backup names carry the time they were taken", "[backups]") {
    CHECK(ShowBackups::NameFor(SHOW, At(16, 14, 30, 12)) == "xlights_2026-12-16_143012.xschedule");
    CHECK(ShowBackups::NameFor(SHOW, At(16, 14, 30, 12), 2) == "xlights_2026-12-16_143012_2.xschedule");

    wxDateTime when;
    int count = 0;
    REQUIRE(ShowBackups::ParseName(SHOW, "xlights_2026-12-16_143012.xschedule", when, count));
    CHECK(when == At(16, 14, 30, 12));
    CHECK(count == 1);
    REQUIRE(ShowBackups::ParseName(SHOW, "xlights_2026-12-16_143012_12.xschedule", when, count));
    CHECK(count == 12);

    // only our own names
    CHECK_FALSE(ShowBackups::ParseName(SHOW, "xlights.xschedule", when, count));
    CHECK_FALSE(ShowBackups::ParseName(SHOW, "xlights_old.xschedule", when, count));
    CHECK_FALSE(ShowBackups::ParseName(SHOW, "xlights_2026-12-16_143012.xschedule.bak", when, count));
    CHECK_FALSE(ShowBackups::ParseName(SHOW, "xlights_2026-12-16_143012.xscheduleAb12Cd", when, count));
    CHECK_FALSE(ShowBackups::ParseName(SHOW, "other_2026-12-16_143012.xschedule", when, count));
    CHECK_FALSE(ShowBackups::ParseName(SHOW, "xlights_2026-13-16_143012.xschedule", when, count));
    CHECK_FALSE(ShowBackups::ParseName(SHOW, "xlights_2026-02-30_143012.xschedule", when, count));
    CHECK_FALSE(ShowBackups::ParseName(SHOW, "xlights_2026-12-16_143012_.xschedule", when, count));
    CHECK_FALSE(ShowBackups::ParseName(SHOW, "xlights_2026-12-16_143012_x.xschedule", when, count));
}

TEST_CASE("Taking, listing and pruning backups", "[backups]") {
    TempShow t;
    std::string error;

    // no show file yet: nothing to keep, and no folder is made
    CHECK(ShowBackups::Take(t.Dir(), SHOW, At(1, 10, 0, 0), error));
    CHECK_FALSE(fs::exists(t.Backups()));
    CHECK(ShowBackups::List(t.Dir(), SHOW).empty());

    WriteAll(t.dir / SHOW, "v1");
    REQUIRE(ShowBackups::Take(t.Dir(), SHOW, At(1, 10, 0, 0), error));
    auto list = ShowBackups::List(t.Dir(), SHOW);
    REQUIRE(list.size() == 1);
    CHECK(fs::path(list[0].file).filename() == "xlights_2026-12-01_100000.xschedule");
    CHECK(ReadAll(list[0].file) == "v1");
    CHECK(list[0].when == At(1, 10, 0, 0));
    CHECK(list[0].size == 2);

    // the same show again is not kept twice
    CHECK(ShowBackups::Take(t.Dir(), SHOW, At(1, 11, 0, 0), error));
    CHECK(ShowBackups::List(t.Dir(), SHOW).size() == 1);

    // a change in the same second gets its own name, and lists as the newer
    WriteAll(t.dir / SHOW, "v2");
    REQUIRE(ShowBackups::Take(t.Dir(), SHOW, At(1, 10, 0, 0), error));
    list = ShowBackups::List(t.Dir(), SHOW);
    REQUIRE(list.size() == 2);
    CHECK(fs::path(list[0].file).filename() == "xlights_2026-12-01_100000_2.xschedule");
    CHECK(ReadAll(list[0].file) == "v2");

    // other files in the folder are not listed and never removed
    WriteAll(t.Backups() / "notes.txt", "keep me");
    WriteAll(t.Backups() / "xlights_old.xschedule", "keep me");
    CHECK(ShowBackups::List(t.Dir(), SHOW).size() == 2);

    for (int i = 0; i < 60; ++i) {
        WriteAll(t.dir / SHOW, "change " + std::to_string(i));
        REQUIRE(ShowBackups::Take(t.Dir(), SHOW, At(2, 12, i / 60, i % 60), error));
    }
    list = ShowBackups::List(t.Dir(), SHOW);
    REQUIRE(list.size() == ShowBackups::KEEP);
    CHECK(ReadAll(list.front().file) == "change 59");
    CHECK(ReadAll(list.back().file) == "change 10");
    CHECK(fs::exists(t.Backups() / "notes.txt"));
    CHECK(fs::exists(t.Backups() / "xlights_old.xschedule"));

    CHECK(ShowBackups::Prune(t.Dir(), SHOW, 5) == ShowBackups::KEEP - 5);
    list = ShowBackups::List(t.Dir(), SHOW);
    REQUIRE(list.size() == 5);
    CHECK(ReadAll(list.back().file) == "change 55");
    CHECK(fs::exists(t.Backups() / "notes.txt"));
}

TEST_CASE("A show that can't be saved is kept as the newest backup", "[backups]") {
    TempShow t;
    std::string error;
    WriteAll(t.dir / SHOW, "on disk");
    REQUIRE(ShowBackups::Take(t.Dir(), SHOW, At(2, 12, 0, 0), error));
    REQUIRE(ShowBackups::Add(t.Dir(), SHOW, "unsaved", At(2, 12, 0, 0), error));
    CHECK(ReadAll(t.dir / SHOW) == "on disk");
    const auto list = ShowBackups::List(t.Dir(), SHOW);
    REQUIRE(list.size() == 2);
    CHECK(ReadAll(list.front().file) == "unsaved");

    // the same again is not kept twice, so it pushes no older backup out
    REQUIRE(ShowBackups::Add(t.Dir(), SHOW, "unsaved", At(2, 12, 5, 0), error));
    CHECK(ShowBackups::List(t.Dir(), SHOW).size() == 2);
    REQUIRE(ShowBackups::Add(t.Dir(), SHOW, "unsaved, changed", At(2, 12, 6, 0), error));
    CHECK(ShowBackups::List(t.Dir(), SHOW).size() == 3);

    // no show file at all
    TempShow empty;
    REQUIRE(ShowBackups::Add(empty.Dir(), SHOW, "unsaved", At(2, 12, 0, 0), error));
    CHECK(ShowBackups::List(empty.Dir(), SHOW).size() == 1);
}

TEST_CASE("Restoring a backup keeps the current show first", "[backups]") {
    TempShow t;
    std::string error;

    for (int i = 0; i < (int)ShowBackups::KEEP; ++i) {
        WriteAll(t.dir / SHOW, "change " + std::to_string(i));
        REQUIRE(ShowBackups::Take(t.Dir(), SHOW, At(2, 12, 0, i), error));
    }
    auto list = ShowBackups::List(t.Dir(), SHOW);
    REQUIRE(list.size() == ShowBackups::KEEP);

    // restoring the oldest: backing up the current show pushes it out, yet it is still restored
    WriteAll(t.dir / SHOW, "current");
    const std::string oldest = list.back().file;
    REQUIRE(ShowBackups::Restore(t.Dir(), SHOW, oldest, At(3, 9, 0, 0), error));
    CHECK(ReadAll(t.dir / SHOW) == "change 0");
    list = ShowBackups::List(t.Dir(), SHOW);
    CHECK(list.size() == ShowBackups::KEEP);
    CHECK(ReadAll(list.front().file) == "current");
    CHECK_FALSE(fs::exists(oldest));

    // a backup that has gone is reported, and the show is left as it is
    error.clear();
    CHECK_FALSE(ShowBackups::Restore(t.Dir(), SHOW, (t.Backups() / "gone.xschedule").string(), At(3, 9, 1, 0), error));
    CHECK_FALSE(error.empty());
    CHECK(ReadAll(t.dir / SHOW) == "change 0");
}

TEST_CASE("Backups show how many playlists and schedules they hold", "[backups]") {
    TempShow t;
    const fs::path file = t.dir / SHOW;
    WriteAll(file, "<?xml version=\"1.0\"?><xSchedule><Options/>"
                   "<PlayList Name=\"A\"><PlayListStep/><Schedule Name=\"s1\"/><Schedule Name=\"s2\"/></PlayList>"
                   "<PlayList Name=\"B\"/></xSchedule>");
    int playlists = -1;
    int schedules = -1;
    REQUIRE(ShowBackups::CountContents(file.string(), playlists, schedules));
    CHECK(playlists == 2);
    CHECK(schedules == 2);

    WriteAll(file, "not xml");
    CHECK_FALSE(ShowBackups::CountContents(file.string(), playlists, schedules));
}
