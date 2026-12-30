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

#include <cstddef>

// When a Run Command item runs its command: once each time its step starts, and again when the step is restarted.
// Not when a Run Command item did the restart: it, or two that restart each other, would go on forever.
// Only used on the main thread.
class RunCommandTrigger {
    inline static bool _inCommand = false;
    bool _ran = false;

public:
    // the command of a Run Command item is running
    class CommandScope {
        const bool _before = _inCommand;

    public:
        explicit CommandScope(bool fromRunCommandItem) {
            _inCommand = fromRunCommandItem;
        }
        ~CommandScope() {
            _inCommand = _before;
        }
        CommandScope(const CommandScope&) = delete;
        CommandScope& operator=(const CommandScope&) = delete;
    };

    void Start() {
        _ran = false;
    }
    void Restart() {
        if (!_inCommand) _ran = false;
    }
    // true once, when the delay has passed
    bool IsDue(size_t ms, size_t delay) {
        if (_ran || ms < delay) return false;
        _ran = true;
        return true;
    }
};
