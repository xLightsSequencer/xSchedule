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
#include <cstdint>
#include <string>

// What a remote does with a sync from its master.

namespace RemoteSync {

// Listeners pass a position in ms or one of three codes: 0xFFFFFFFF stop, 0xFFFFFFFE pause, 0xFFFFFFFD resume.
// They become -1, -2 and -3 where a long has 32 bits, or once they have been through an int.
inline bool IsStop(long ms) {
    return ms == -1 || (unsigned long)ms == 0xFFFFFFFFUL;
}

inline bool IsCode(long ms) {
    return (ms >= -3 && ms <= -1) || ((unsigned long)ms >= 0xFFFFFFFDUL && (unsigned long)ms <= 0xFFFFFFFFUL);
}

// A stop, pause or resume that names a step only counts while that step plays. Otherwise it is late, or the step
// has already ended: acting on it would start that step or stop the one that is playing.
inline bool IsCodeForAnotherStep(const std::string& step, const std::string& playing, long ms) {
    return IsCode(ms) && !step.empty() && step != playing;
}

// An FPP remote only follows sequences it has a step for: with no step name the position would be taken as timecode
// for the whole playlist. A stop that names no file still stops whatever plays.
inline bool FollowsFPPSync(const std::string& fseq, const std::string& step, long ms) {
    return !step.empty() || (fseq.empty() && IsStop(ms));
}

// Where a frame is in a step whose frames are this long
inline long PositionForFrame(int32_t frame, size_t frameMS) {
    return (long)((long long)frame * (long long)frameMS);
}

// Where a progress from 0 to 1 is in a step of this length
inline long PositionForProgress(float progress, size_t lengthMS) {
    if (!(progress > 0.0f)) return 0;
    if (progress >= 1.0f) return (long)lengthMS;
    return (long)((double)progress * (double)lengthMS);
}

} // namespace RemoteSync
