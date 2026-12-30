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
#include <cstddef>
#include <cstdint>
#include <limits>
#include <string>

// What a remote does with a sync from its master.

namespace RemoteSync {

// Listeners pass a position in ms or one of three codes: 0xFFFFFFFF stop, 0xFFFFFFFE pause, 0xFFFFFFFD resume.
// They become -1, -2 and -3 where a long has 32 bits, or once they have been through an int.
inline bool IsStop(long ms) {
    return ms == -1 || (unsigned long)ms == 0xFFFFFFFFUL;
}

inline bool IsPause(long ms) {
    return ms == -2 || (unsigned long)ms == 0xFFFFFFFEUL;
}

inline bool IsResume(long ms) {
    return ms == -3 || (unsigned long)ms == 0xFFFFFFFDUL;
}

inline bool IsCode(long ms) {
    return IsStop(ms) || IsPause(ms) || IsResume(ms);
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

// Masters send many times a second, which is more than a remote needs: a position is only passed on when it is for
// another step than the last one, goes back, or is this much further on.
constexpr long MIN_SYNC_INTERVAL_MS = 500;

inline bool IsDue(const std::string& step, long ms, const std::string& lastStep, long lastMS) {
    return step != lastStep || lastMS < 0 || lastMS >= ms || ms > lastMS + MIN_SYNC_INTERVAL_MS;
}

// A frame number or a progress for a step this remote doesn't have is worked out with these. The position doesn't
// matter then, but it has to go on: one that stays the same is always due.
constexpr size_t UNKNOWN_STEP_FRAME_MS = 50;
constexpr size_t UNKNOWN_STEP_LENGTH_MS = 180000;

// Longer than any step (12 days), with room to add the remote latency where a long has 32 bits
constexpr int32_t MAX_POSITION_MS = std::numeric_limits<int32_t>::max() / 2;

// Where a frame is in a step whose frames are this long
inline long PositionForFrame(int32_t frame, size_t frameMS) {
    return (long)std::min((long long)frame * (long long)frameMS, (long long)MAX_POSITION_MS);
}

// Where an FPP sync packet is in the song. Its frame number counts frames of the master's file, which may have another
// frame rate than this computer's copy, so the seconds are used when there are any, as FPP itself does.
inline long PositionForFPPSync(float seconds, uint32_t frame, size_t frameMS) {
    if (seconds > 0.0001f) {
        return (long)std::min((double)seconds * 1000.0 + 0.5, (double)MAX_POSITION_MS);
    }
    return PositionForFrame((int32_t)std::min(frame, (uint32_t)MAX_POSITION_MS), frameMS);
}

// Where a progress from 0 to 1 is in a step of this length
inline long PositionForProgress(float progress, size_t lengthMS) {
    if (!(progress > 0.0f)) return 0;
    if (progress >= 1.0f) return (long)lengthMS;
    return (long)((double)progress * (double)lengthMS);
}

} // namespace RemoteSync
