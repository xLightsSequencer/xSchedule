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

// Limits on the numbers given to commands, worked out before they become the unsigned values the player uses

namespace CommandLimits {

// a frame interval override: 0 turns it off, anything else is kept between 15ms and 10s
inline long long FrameInterval(long long ms) {
    return ms == 0 ? 0 : std::clamp(ms, 15LL, 10000LL);
}

// where in a step a position from 0 (the start) to 255 (the end) is
inline long long StepPositionMS(long long position, long long stepLengthMS) {
    return std::clamp(position, 0LL, 255LL) * stepLengthMS / 255;
}

} // namespace CommandLimits
