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

#include <chrono>

// Works out how many sequence frames to advance on each frame timer tick when there is no audio to follow.
//
// Simply counting ticks runs the sequence slow whenever the PC is busy and timer ticks are late or dropped.
// Instead this measures the real time between ticks. Normally a tick advances exactly one frame; timing jitter
// below one frame is absorbed so that frames are not doubled or skipped, but once the sequence falls a whole
// frame behind (or gets a whole frame ahead) of the clock it catches up.
class FrameClock {
public:
    using clock = std::chrono::steady_clock;

    // Forget the time of the last tick, e.g. after a pause, seek or restart.
    void Reset() {
        _running = false;
        _debtMS = 0;
    }

    // Returns the number of frames to advance for a tick happening at 'now'.
    long Tick(long msPerFrame, clock::time_point now = clock::now()) {
        if (msPerFrame <= 0) {
            return 1;
        }

        long elapsed = msPerFrame;
        if (_running) {
            elapsed = (long)std::chrono::duration_cast<std::chrono::milliseconds>(now - _last).count();
            // a long gap is the PC sleeping or a debugger, not the show running behind
            if (elapsed < 0 || elapsed > MAX_GAP_MS) {
                elapsed = msPerFrame;
            }
        }
        _last = now;
        _running = true;

        long frames = 1;
        _debtMS += elapsed - msPerFrame;
        if (_debtMS >= msPerFrame) {
            long extra = _debtMS / msPerFrame;
            frames += extra;
            _debtMS -= extra * msPerFrame;
        } else if (_debtMS <= -msPerFrame) {
            frames = 0;
            _debtMS += msPerFrame;
        }
        return frames;
    }

private:
    static constexpr long MAX_GAP_MS = 2000;

    clock::time_point _last{};
    bool _running = false;
    // how far (ms) the frame count is behind the clock; negative when ahead
    long _debtMS = 0;
};
