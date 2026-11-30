#pragma once

/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include <wx/string.h>

// The web API's stash stores each key as <show>/xScheduleData/<key>.dat, and the key comes straight from the
// request. Only accept a key that is a plain file name inside that folder: no path separators, drive or stream
// colons, NULs or control characters, characters Windows does not allow in names, no leading dot (so no "..")
// and no trailing dot or space (Windows strips those).
inline bool IsValidStashKey(const wxString& key) {
    if (key.empty() || key.length() > 128) {
        return false;
    }
    for (const auto& c : key) {
        const wxUniChar ch = c;
        if (ch < 0x20 || ch == 0x7f) {
            return false;
        }
        switch ((wxChar)ch.GetValue()) {
        case '/':
        case '\\':
        case ':':
        case '*':
        case '?':
        case '"':
        case '<':
        case '>':
        case '|':
            return false;
        default:
            break;
        }
    }
    if (key[0] == '.') {
        return false;
    }
    const wxUniChar last = key[key.length() - 1];
    if (last == '.' || last == ' ') {
        return false;
    }
    return true;
}
