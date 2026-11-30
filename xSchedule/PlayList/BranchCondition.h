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

// The tests a playlist branch step makes, kept free of wx and the playlist classes so they can be unit tested.

#include <cstdint>
#include <optional>
#include <string>

namespace BranchCondition {

// minutes after midnight for "H:MM" or "HH:MM" (24 hour), or -1 if it isn't a valid time
int ParseTimeOfDay(const std::string& time);

// "HH:MM" for minutes after midnight
std::string FormatTimeOfDay(int minutes);

// whether minuteOfDay is in the window from start up to (not including) end, which runs past midnight when end is
// before start. The same start and end means all day, as for schedules.
bool IsInTimeWindow(int minuteOfDay, int start, int end);

// whether pass `loop` of a playlist (counting from 1) is one of every `every` loops starting with loop `from`
bool IsNthLoop(int loop, int every, int from);

} // namespace BranchCondition

// A step or playlist a branch refers to. The id follows the target through renames while xSchedule runs; the name is
// what the show file keeps (ids are not saved) and is used when the id doesn't match anything.
struct BranchTarget {
    std::string name;
    std::optional<uint32_t> id;

    bool IsSet() const {
        return !name.empty() || id.has_value();
    }
    void Clear() {
        name.clear();
        id.reset();
    }
    bool operator==(const BranchTarget& other) const {
        return name == other.name && id == other.id;
    }
    bool operator!=(const BranchTarget& other) const {
        return !(*this == other);
    }
};
