// User button hotkeys (issue #105): which key presses fire a button. The key code is the wxEVT_CHAR_HOOK one,
// which is the uppercase letter for a letter key whether or not Shift is down.

#include <catch2/catch_test_macros.hpp>

#include "UserButton.h"

TEST_CASE("Hotkeys fire on a plain key press", "[hotkey]") {
    CHECK(HotkeyMatches('A', 'A', wxMOD_NONE));
    CHECK(HotkeyMatches('Z', 'Z', wxMOD_NONE));
    CHECK(HotkeyMatches('0', '0', wxMOD_NONE));
    CHECK(HotkeyMatches('9', '9', wxMOD_NONE));
    CHECK(HotkeyMatches(' ', WXK_SPACE, wxMOD_NONE));
    // Shift (or Caps Lock, which isn't a modifier) gives the same key code
    CHECK(HotkeyMatches('A', 'A', wxMOD_SHIFT));
    // a hotkey saved in lowercase by an older version still matches
    CHECK(HotkeyMatches('a', 'A', wxMOD_NONE));
}

TEST_CASE("Hotkeys don't fire on other keys", "[hotkey]") {
    CHECK_FALSE(HotkeyMatches('A', 'B', wxMOD_NONE));
    // the lowercase character is not a key code: on GTK the raw key code was, so letters needed Shift
    CHECK_FALSE(HotkeyMatches('A', 'a', wxMOD_NONE));
    // '~' is no hotkey
    CHECK_FALSE(HotkeyMatches('~', '~', wxMOD_NONE));
}

TEST_CASE("Hotkeys don't fire with Ctrl, Alt or Cmd", "[hotkey]") {
    CHECK_FALSE(HotkeyMatches('F', 'F', wxMOD_ALT));
    CHECK_FALSE(HotkeyMatches('C', 'C', wxMOD_CONTROL));
    CHECK_FALSE(HotkeyMatches('C', 'C', wxMOD_CONTROL | wxMOD_SHIFT));
    CHECK_FALSE(HotkeyMatches('A', 'A', wxMOD_META));
    CHECK_FALSE(HotkeyMatches('A', 'A', wxMOD_RAW_CONTROL));
}
