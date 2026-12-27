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

// What PlayListItemText works out without drawing anything, kept apart so it can be tested.
namespace TextItemMath {
    // A remote moves its position back to stay in sync, with an FSEQ item only once it is more than twice "Ignore
    // Jitter" ahead. This covers that up to a setting of 1000 ms, its maximum, less one frame or so.
    constexpr size_t MAX_SYNC_STEP_BACK_MS = 2000;

    // How long the text has been moving at ms into the item. A text set while the item plays starts to move when it
    // first shows: setAt remembers that time. Just before it the text waits at its starting place, further
    // back it counts from the start of the item. Start and Restart of the item reset setAt, so a text set in the first
    // seconds only waits like that when the position is set back without either.
    inline size_t GetMovementTime(size_t ms, bool& newlySet, long& setAt) {
        if (newlySet) {
            newlySet = false;
            setAt = (long)ms;
        } else if (ms < (size_t)setAt) {
            if ((size_t)setAt - ms <= MAX_SYNC_STEP_BACK_MS) return 0;
            setAt = 0;
        }
        return ms - (size_t)setAt;
    }

    // A distance moved in pixels, brought back to 1 ... period once it is past period, as the text comes round again
    inline long long WrapDistance(long long distance, int period) {
        if (period <= 0 || distance <= period) return distance;
        return (distance - 1) % period + 1;
    }

    // hour (0-23) on a 12 hour clock: midnight and noon are 12
    inline int GetHour12(int hour) {
        return hour % 12 == 0 ? 12 : hour % 12;
    }

    inline const char* GetAMPM(int hour) {
        return hour >= 12 ? "PM" : "AM";
    }
}
