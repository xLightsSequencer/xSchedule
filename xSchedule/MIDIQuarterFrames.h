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

#include <array>
#include <cstdint>

// One MIDI timecode takes 8 quarter frame messages, sent 4 at a time: first the frames and seconds, then the minutes
// and hours. Both halves carry the time of the first one. Otherwise a minute that changes in between gives a time that
// is a minute out.
class MIDIQuarterFrames {
    bool _firstHalf = true;
    int _hours = 0;
    int _mins = 0;

public:
    // start with the first half again
    void Restart() {
        _firstHalf = true;
    }

    // the data bytes of the next 4 messages
    std::array<uint8_t, 4> Next(int hours, int mins, int secs, int frames, uint8_t timeCodeBits) {
        const bool firstHalf = _firstHalf;
        _firstHalf = !_firstHalf;
        if (firstHalf) {
            _hours = hours;
            _mins = mins;
            return { (uint8_t)(frames & 0x0F),
                     (uint8_t)(0x10 + ((frames & 0xF0) >> 4)),
                     (uint8_t)(0x20 + (secs & 0x0F)),
                     (uint8_t)(0x30 + ((secs & 0xF0) >> 4)) };
        }
        return { (uint8_t)(0x40 + (_mins & 0x0F)),
                 (uint8_t)(0x50 + ((_mins & 0xF0) >> 4)),
                 (uint8_t)(0x60 + (_hours & 0x0F)),
                 (uint8_t)(0x70 + ((_hours & 0x10) >> 4) + timeCodeBits) };
    }
};
