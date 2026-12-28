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

// What was asked of a playlist while it plays, for the end of its step.
struct PlayListRequests {
    std::list<std::pair<std::string, std::string>> _commandsAtEndOfCurrentStep; // each with its parameters

    // commands for the end of the step run in the order they were asked for
    void AddCommand(const std::string& command, const std::string& parameters) {
        _commandsAtEndOfCurrentStep.emplace_back(command, parameters);
    }
    std::list<std::pair<std::string, std::string>> TakeCommands() {
        return std::exchange(_commandsAtEndOfCurrentStep, {});
    }
    // true if one of them requests a song, which plays straight after the step
    bool IsQueuingSong() const {
        return std::any_of(_commandsAtEndOfCurrentStep.begin(), _commandsAtEndOfCurrentStep.end(), [](const auto& it) { return it.first == "Enqueue playlist step"; });
    }
};
