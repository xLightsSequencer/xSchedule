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

#include <algorithm>
#include <list>
#include <string>
#include <utility>

// The commands to run when the step that plays ends, in the order they were asked for
class StepEndCommands {
    std::list<std::pair<std::string, std::string>> _commands; // each with its parameters

public:
    void Add(const std::string& command, const std::string& parameters) {
        _commands.emplace_back(command, parameters);
    }
    std::list<std::pair<std::string, std::string>> Take() {
        return std::exchange(_commands, {});
    }
    // true if one of them requests a song, which plays straight after the step
    bool IsQueuingSong() const {
        return std::any_of(_commands.begin(), _commands.end(), [](const auto& it) { return it.first == "Enqueue playlist step"; });
    }
};
