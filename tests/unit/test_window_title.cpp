// Window titles that say what is edited (issue #257).

#include <catch2/catch_test_macros.hpp>

#include "WindowGeometry.h"

TEST_CASE("A window title says what is edited", "[window]") {
    CHECK(EditTitle("Playlist", "Christmas") == "Playlist - Christmas");
    // a new one has no name yet
    CHECK(EditTitle("Playlist", "") == "Playlist");
}
