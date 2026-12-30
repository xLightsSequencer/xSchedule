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

#include <cstdio>
#include <string>

// Text from outside (a request, a message that repeats a name from it) for use inside a JSON string. JSONSafe from
// xLights only does the quotation marks and backslashes: a line break in it makes the JSON unreadable.
inline std::string JSONEscape(const std::string& s) {
    std::string res;
    for (const char c : s) {
        if (c == '\\' || c == '"') {
            res += '\\';
            res += c;
        } else if ((unsigned char)c < 0x20) {
            char code[8];
            snprintf(code, sizeof(code), "\\u%04x", (unsigned int)c);
            res += code;
        } else {
            res += c;
        }
    }
    return res;
}
