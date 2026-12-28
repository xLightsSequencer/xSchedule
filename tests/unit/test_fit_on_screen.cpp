// Windows that open no larger than the screen and wholly on it (issue #257).

#include <catch2/catch_test_macros.hpp>

#include "WindowGeometry.h"

TEST_CASE("A window opens no larger than the screen and wholly on it", "[window]") {
    const wxRect screen(0, 0, 1366, 720);

    SECTION("one that fits stays where it is") {
        CHECK(FitOnScreen(wxRect(100, 50, 800, 600), screen) == wxRect(100, 50, 800, 600));
    }
    SECTION("a taller one is as high as the screen") {
        CHECK(FitOnScreen(wxRect(200, 100, 975, 918), screen) == wxRect(200, 0, 975, 720));
    }
    SECTION("a wider one is as wide as the screen") {
        CHECK(FitOnScreen(wxRect(-40, 100, 1446, 600), screen) == wxRect(0, 100, 1366, 600));
    }
    SECTION("one over an edge moves back") {
        CHECK(FitOnScreen(wxRect(900, 400, 800, 600), screen) == wxRect(566, 120, 800, 600));
        CHECK(FitOnScreen(wxRect(-300, -20, 800, 600), screen) == wxRect(0, 0, 800, 600));
    }
}

TEST_CASE("A window opens on the screen it belongs to when that isn't the first", "[window]") {
    // to the left of the main screen, with the taskbar at the top
    const wxRect screen(-1920, 40, 1920, 1040);
    CHECK(FitOnScreen(wxRect(-1000, 200, 800, 600), screen) == wxRect(-1000, 200, 800, 600));
    CHECK(FitOnScreen(wxRect(-400, 0, 800, 600), screen) == wxRect(-800, 40, 800, 600));
    CHECK(FitOnScreen(wxRect(0, 0, 3000, 2000), screen) == screen);
}
