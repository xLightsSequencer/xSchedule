/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "BranchCondition.h"

#include <cctype>
#include <cstdio>
#include <cstdlib>

namespace BranchCondition {

int ParseTimeOfDay(const std::string& time)
{
    // trim surrounding spaces, then expect H:MM or HH:MM
    size_t first = time.find_first_not_of(" \t");
    size_t last = time.find_last_not_of(" \t");
    if (first == std::string::npos) {
        return -1;
    }
    const std::string t = time.substr(first, last - first + 1);
    size_t colon = t.find(':');
    if (colon < 1 || colon > 2 || t.size() != colon + 3) {
        return -1;
    }
    for (size_t i = 0; i < t.size(); ++i) {
        if (i != colon && !std::isdigit((unsigned char)t[i])) {
            return -1;
        }
    }
    int h = (int)std::strtol(t.substr(0, colon).c_str(), nullptr, 10);
    int m = (int)std::strtol(t.substr(colon + 1).c_str(), nullptr, 10);
    if (h > 23 || m > 59) {
        return -1;
    }
    return h * 60 + m;
}

std::string FormatTimeOfDay(int minutes)
{
    if (minutes < 0 || minutes >= 24 * 60) {
        minutes = 0;
    }
    char buf[8];
    std::snprintf(buf, sizeof(buf), "%02d:%02d", minutes / 60, minutes % 60);
    return buf;
}

bool IsInTimeWindow(int minuteOfDay, int start, int end)
{
    if (start < 0 || end < 0) {
        return false;
    }
    if (start == end) {
        return true;
    }
    if (start < end) {
        return minuteOfDay >= start && minuteOfDay < end;
    }
    return minuteOfDay >= start || minuteOfDay < end;
}

bool IsNthLoop(int loop, int every, int from)
{
    if (every < 1) {
        every = 1;
    }
    if (from < 1) {
        from = 1;
    }
    return loop >= from && (loop - from) % every == 0;
}

} // namespace BranchCondition
