// The rules of the main window (issue #257): user button rows, the coloured rows, its words, and where windows open.

#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <memory>

#include <wx/control.h>
#include <wx/filename.h>

#include "JsonConfig.h"
#include "MainWindowRules.h"
#include "WindowGeometry.h"

using namespace MainWindowRules;

TEST_CASE("User buttons use as many columns as fit", "[mainwindow]") {
    const std::vector<int> six = { 100, 80, 150, 90, 120, 180 };

    CHECK(ButtonColumns(six, 720) == 6);
    CHECK(ButtonColumns(six, 719) == 5);
    // a column is as wide as its widest button: 100 + 120 + 180 with three
    CHECK(ButtonColumns(six, 400) == 3);
    CHECK(ButtonColumns(six, 399) == 2);
    // never none, even when a button is wider than the window
    CHECK(ButtonColumns(six, 10) == 1);
    CHECK(ButtonColumns({}, 500) == 1);
}

TEST_CASE("No column of user buttons is ever cut off", "[mainwindow]") {
    std::vector<int> widths;
    for (int i = 0; i < 23; ++i) widths.push_back(80 + (i * 37) % 110);
    for (int width = 200; width < 4000; width += 7) {
        const int columns = ButtonColumns(widths, width);
        auto needed = [&](int n) {
            int res = 0;
            for (int c = 0; c < n; ++c) {
                int w = 0;
                for (size_t i = c; i < widths.size(); i += n) w = std::max(w, widths[i]);
                res += w;
            }
            return res;
        };
        REQUIRE((columns == 1 || needed(columns) <= width));
        // and one more doesn't fit
        REQUIRE((columns == (int)widths.size() || needed(columns + 1) > width));
    }
}

TEST_CASE("Rows of user buttons, and how many show before they scroll", "[mainwindow]") {
    CHECK(ButtonRows(6, 6) == 1);
    CHECK(ButtonRows(6, 5) == 2);
    CHECK(ButtonRows(23, 5) == 5);
    CHECK(ButtonRows(0, 5) == 0);

    CHECK(VisibleButtonRows(1, 36, 500) == 1);
    CHECK(VisibleButtonRows(5, 36, 180) == 5);
    CHECK(VisibleButtonRows(5, 36, 179) == 4);
    // two rows always show
    CHECK(VisibleButtonRows(5, 36, 0) == 2);
    CHECK(VisibleButtonRows(1, 36, -50) == 1);
    // or one, on a small screen
    CHECK(VisibleButtonRows(5, 36, -50, 1) == 1);
    CHECK(VisibleButtonRows(5, 36, 100, 1) == 2);
    CHECK(VisibleButtonRows(0, 0, 100) == 0);
}

static double Contrast(const wxColour& a, const wxColour& b) {
    auto luminance = [](const wxColour& c) {
        auto channel = [](int v) {
            const double s = v / 255.0;
            return s <= 0.03928 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4);
        };
        return 0.2126 * channel(c.Red()) + 0.7152 * channel(c.Green()) + 0.0722 * channel(c.Blue());
    };
    const double x = luminance(a), y = luminance(b);
    return (std::max(x, y) + 0.05) / (std::min(x, y) + 0.05);
}

TEST_CASE("Text on the coloured rows can be read in light and dark mode", "[mainwindow]") {
    for (const wxColour& fill : { ROW_PLAYING, ROW_WAITING, ROW_STOPPED, ROW_NO_AUDIO }) {
        CHECK(Contrast(wxColour(0, 0, 0), RowFill(fill, false)) >= 4.5);
        CHECK(Contrast(wxColour(255, 255, 255), RowFill(fill, true)) >= 4.5);
    }
    // the blue of the next schedule can't, so a coloured row doesn't use it
    CHECK(Contrast(wxColour(0x41, 0x69, 0xE1), RowFill(ROW_PLAYING, true)) < 4.5);
}

TEST_CASE("Deleting asks what exactly is deleted", "[mainwindow]") {
    CHECK(DeleteQuestion(true, "Main Show", 0) == "Delete the playlist 'Main Show'?");
    CHECK(DeleteQuestion(true, "Main Show", 1) == "Delete the playlist 'Main Show' and its schedule?");
    CHECK(DeleteQuestion(true, "Main Show", 3) == "Delete the playlist 'Main Show' and its 3 schedules?");
    CHECK(DeleteQuestion(false, "Every evening", 0) == "Delete the schedule 'Every evening'?");

    // and that it is playing (issue #264)
    CHECK(DeleteQuestion(true, "Main Show", 1, true) == "Delete the playlist 'Main Show' and its schedule?\n\nIt is playing now, and will be stopped.");
    CHECK(DeleteQuestion(false, "Every evening", 0, true) == "Delete the schedule 'Every evening'?\n\nIt is playing now, and will be stopped.");
}

TEST_CASE("The lights tooltip tells automatic from switched by hand", "[mainwindow]") {
    CHECK(LightsTooltip(true, -1).find("automatic, on") != std::string::npos);
    CHECK(LightsTooltip(false, -1).find("automatic, off") != std::string::npos);
    CHECK(LightsTooltip(true, 1).find("always on") != std::string::npos);
    CHECK(LightsTooltip(false, 0).find("shows play dark") != std::string::npos);
    CHECK(LightsTooltip(false, -1) != LightsTooltip(false, 0));
    CHECK(LightsTooltip(true, -1) != LightsTooltip(true, 1));
}

TEST_CASE("Toggle output to lights goes back to automatic when that gives the same", "[mainwindow]") {
    // while a show plays automatic means on, otherwise off
    CHECK(LightsAfterToggle(true, true) == 0);    // dark on purpose during a show
    CHECK(LightsAfterToggle(false, true) == -1);  // and back
    CHECK(LightsAfterToggle(false, false) == 1);  // on while nothing plays
    CHECK(LightsAfterToggle(true, false) == -1);  // and off again: the next show must have lights
}

TEST_CASE("IPs that are no longer monitored", "[mainwindow]") {
    const std::vector<MonitoredIP> before = { { "192.0.2.1", "Camera" }, { "192.0.2.2", "Gate" } };

    CHECK(IPsGone(before, before).empty());
    CHECK(IPsGone(before, { before[1] }) == std::vector<std::string>{ "192.0.2.1" });
    // a changed address or description starts again
    CHECK(IPsGone(before, { { "192.0.2.9", "Camera" }, before[1] }) == std::vector<std::string>{ "192.0.2.1" });
    CHECK(IPsGone(before, { before[0], { "192.0.2.2", "Back gate" } }) == std::vector<std::string>{ "192.0.2.2" });
    // an added one is not gone
    CHECK(IPsGone(before, { before[0], before[1], { "192.0.2.3", "" } }).empty());
}

TEST_CASE("An & in a user button's label shows, and the button is still found", "[mainwindow]") {
    for (const wxString name : { "Santa & Friends", "&Play", "A && B", "End &" }) {
        CHECK(wxControl::GetLabelText(wxControl::EscapeMnemonics(name)) == name);
    }
}

TEST_CASE("A window opens as large as it needs, and no larger than the screen", "[mainwindow]") {
    const wxSize need(600, 400), screen(1366, 728);
    CHECK(FitWindowSize(wxSize(1000, 700), need, screen) == wxSize(1000, 700));
    CHECK(FitWindowSize(wxSize(300, 200), need, screen) == need);
    CHECK(FitWindowSize(wxSize(2560, 1400), need, screen) == screen);
    CHECK(FitWindowSize(wxSize(2560, 1400), need, wxDefaultSize) == wxSize(2560, 1400));
    // the smallest size of a window is no larger than the screen either: 1366x768 at 150%, with the taskbar
    CHECK(FitWindowSize(wxSize(1185, 870), wxDefaultSize, wxSize(1366, 696)) == wxSize(1185, 696));
}

TEST_CASE("Saved window positions are read, and gone after a reset", "[mainwindow]") {
    const wxString file = wxFileName::CreateTempFileName("xsgeometry");
    std::unique_ptr<wxConfigBase> old(wxConfigBase::Set(new JsonConfig(file.ToStdString(), "xsgeometry")));
    wxConfigBase* config = wxConfigBase::Get();
    auto save = [&](const std::string& key, const wxRect& r) {
        config->Write(key + "X", (long)r.x);
        config->Write(key + "Y", (long)r.y);
        config->Write(key + "W", (long)r.width);
        config->Write(key + "H", (long)r.height);
    };
    wxRect r;
    bool dip = false;

    CHECK_FALSE(ReadWindowGeometry("new", "old", r, dip));

    save("old", wxRect(10, 20, 1200, 900));
    REQUIRE(ReadWindowGeometry("new", "old", r, dip));
    CHECK(r == wxRect(10, 20, 1200, 900));
    CHECK_FALSE(dip); // physical pixels

    save("new", wxRect(-30, 40, 800, 600));
    REQUIRE(ReadWindowGeometry("new", "old", r, dip));
    CHECK(r == wxRect(-30, 40, 800, 600));
    CHECK(dip);

    // a size of nothing is not a saved window
    save("new", wxRect(0, 0, 0, 600));
    REQUIRE(ReadWindowGeometry("new", "old", r, dip));
    CHECK_FALSE(dip);

    save("new", wxRect(-30, 40, 800, 600));
    DeleteWindowGeometry("new", "old");
    CHECK_FALSE(ReadWindowGeometry("new", "old", r, dip));

    delete wxConfigBase::Set(old.release());
    wxRemoveFile(file);
}

TEST_CASE("The copy of a playlist gets a name of its own", "[mainwindow]") {
    CHECK(CopyName("Main", { "Main" }) == "Main (copy)");
    CHECK(CopyName("Main", { "Main", "main (COPY)" }) == "Main (copy 2)"); // names are found whatever the case
    CHECK(CopyName("Main (copy)", { "Main", "Main (copy)" }) == "Main (copy 2)");
    CHECK(CopyName("Main (copy 2)", { "Main", "Main (copy)", "Main (copy 2)" }) == "Main (copy 3)");
    CHECK(CopyName("Main (copyright)", { "Main (copyright)" }) == "Main (copyright) (copy)");
    CHECK(CopyName("(copy)", { "(copy)" }) == "(copy) (copy)");
}
