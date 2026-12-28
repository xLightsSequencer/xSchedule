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
#include <cstdint>
#include <optional>

// The position of a playlist step that no item times: the time since it started, less the time it stood still.
// It stands still while it is paused by the user or suspended behind another playlist. The two can overlap: it goes
// on when both are over. All times are milliseconds of the same steady clock.
class StepClock {
public:
    // from the beginning, neither paused nor suspended
    void Start(int64_t now) {
        _start = now;
        _paused.reset();
        _suspended.reset();
    }
    bool IsPaused() const {
        return _paused.has_value();
    }
    void Pause(bool pause, int64_t now) {
        Hold(_paused, _suspended, pause, now);
    }
    void Suspend(bool suspend, int64_t now) {
        Hold(_suspended, _paused, suspend, now);
    }
    int64_t Position(int64_t now) const {
        return StoodStillAt(now) - _start;
    }
    void SetPosition(int64_t ms, int64_t now) {
        _start = StoodStillAt(now) - ms;
    }

private:
    int64_t StoodStillAt(int64_t now) const {
        return std::min(_paused.value_or(now), _suspended.value_or(now));
    }
    void Hold(std::optional<int64_t>& hold, std::optional<int64_t>& other, bool on, int64_t now) {
        if (on == hold.has_value()) return;
        if (on) {
            hold = now;
            return;
        }
        if (other.has_value()) {
            other = std::min(*other, *hold); // still standing where the first of the two stopped it
        } else {
            _start += now - *hold;
        }
        hold.reset();
    }

    int64_t _start = 0;
    std::optional<int64_t> _paused; // since when
    std::optional<int64_t> _suspended;
};
