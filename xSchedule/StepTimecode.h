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

// Song#:MM:SS timecode: the hours carry the step's number in the playlist instead of time. Whole hours of the timecode
// offset move that number, as they move the time in ordinary timecode: the master adds them and a remote takes them off,
// so both agree on the step. The rest of the offset applies to the minutes and seconds.

namespace StepTimecode {

constexpr long HOUR_MS = 3600000;

// the hours a master sends for a step
inline long HoursForStep(long step, long offsetMS) {
    return step + offsetMS / HOUR_MS;
}

// MIDI timecode has 5 bits for the hours: a remote takes the 33rd step for the first one
constexpr long MIDI_HOURS = 32;

inline bool FitsMIDI(long step, long offsetMS) {
    const long hours = HoursForStep(step, offsetMS);
    return hours >= 0 && hours < MIDI_HOURS;
}

// the step the hours a remote receives stand for; negative before the first step
inline long StepForHours(long hours, long offsetMS) {
    return hours - offsetMS / HOUR_MS;
}

// the part of the offset in the minutes, seconds and frames
inline long OffsetWithinStep(long offsetMS) {
    return offsetMS % HOUR_MS;
}

} // namespace StepTimecode
