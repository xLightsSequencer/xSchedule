// A command that changes the show folder saves unsaved changes, but not over a show file something else has written
// to since it was loaded (issue #127).

#include <catch2/catch_test_macros.hpp>

#include "ShowFileStamp.h"

#include <wx/utils.h>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

namespace fs = std::filesystem;

namespace {
struct TempFile {
    fs::path path = fs::temp_directory_path() / ("xschedule_stamp_" + std::to_string(wxGetProcessId()) + ".xschedule");
    TempFile() { Remove(); }
    ~TempFile() { Remove(); }
    void Write(const std::string& content) { std::ofstream(path, std::ios::binary | std::ios::trunc) << content; }
    void Remove() {
        std::error_code ec;
        fs::remove(path, ec);
    }
    void MakeOlder(int seconds) { fs::last_write_time(path, fs::last_write_time(path) - std::chrono::seconds(seconds)); }
};
} // namespace

TEST_CASE("A show file written by something else is noticed", "[save]") {
    TempFile file;
    file.Write("<xSchedule/>");
    file.MakeOlder(60);
    ShowFileStamp stamp(file.path.string());
    CHECK_FALSE(stamp.ChangedSince());

    SECTION("another size") {
        file.Write("<xSchedule></xSchedule>");
        CHECK(stamp.ChangedSince());
    }
    SECTION("the same size, written later") {
        file.Write("<xScheduLe/>");
        CHECK(stamp.ChangedSince());
        CHECK_FALSE(ShowFileStamp(file.path.string()).ChangedSince());
    }
    SECTION("an older copy put back") {
        file.MakeOlder(3600);
        CHECK(stamp.ChangedSince());
    }
    SECTION("a time rounded by a network drive") {
        file.MakeOlder(1);
        CHECK_FALSE(stamp.ChangedSince());
    }
    SECTION("gone: there is nothing to keep") {
        file.Remove();
        CHECK_FALSE(stamp.ChangedSince());
    }
}

TEST_CASE("A new show has no show file until it is saved", "[save]") {
    TempFile file;
    ShowFileStamp stamp(file.path.string());
    CHECK_FALSE(stamp.ChangedSince());
    file.Write("<xSchedule/>"); // copied in by someone
    CHECK(stamp.ChangedSince());
    CHECK_FALSE(ShowFileStamp().ChangedSince());
}
