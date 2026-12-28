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

// Keeps the sound of a playlist item where the step is: silent until the item's delay is over, playing after it.
//
// Until then the sound is loaded but not started, so its own position says nothing about where the step is, and
// nothing but the end of the delay may start it. Positions are those of the step, so they include the delay.
//
// Audio is an AudioManager (a template so it can be tested without a sound device).
class DelayedAudio {
public:
    // At the start of the step, or when it starts again (with the sound stopped).
    template <typename Audio>
    void Start(Audio& audio, size_t delay) {
        _paused = false;
        _suspended = false;
        _started = delay == 0;
        if (_started) {
            audio.Play(0, audio.LengthMS());
        } else {
            audio.Seek(0);
            audio.Pause(); // another sound may have the device running
        }
    }

    // On every frame. Frames can be skipped, and the delay need not be a multiple of the frame time.
    template <typename Audio>
    void Frame(Audio& audio, size_t stepMS, size_t delay) {
        if (_started || stepMS < delay) return;
        _started = true;
        Seek(audio, stepMS - delay);
        Apply(audio);
    }

    template <typename Audio>
    void SetPosition(Audio& audio, size_t stepMS, size_t delay) {
        if (stepMS < delay) {
            _started = false;
            audio.Pause();
        } else if (_started) {
            Seek(audio, stepMS - delay);
        } // otherwise the next frame starts it there
    }

    // Paused by the user and suspended behind another playlist can overlap: it plays when both are over.
    template <typename Audio>
    void Pause(Audio& audio, bool pause) {
        _paused = pause;
        Apply(audio);
    }
    template <typename Audio>
    void Suspend(Audio& audio, bool suspend) {
        _suspended = suspend;
        Apply(audio);
    }

    // The position of the step. countedMS is the position by counting frames, all there is during the delay.
    template <typename Audio>
    size_t PositionMS(const Audio& audio, size_t delay, size_t countedMS) const {
        return _started ? delay + audio.Tell() : countedMS;
    }

private:
    template <typename Audio>
    static void Seek(Audio& audio, size_t ms) {
        const long end = std::max(0L, (long)audio.LengthMS() - 5);
        // a sound that is over stays over
        if ((long)ms >= end && audio.Tell() >= end) return;
        audio.Seek(std::min((long)ms, end));
    }

    template <typename Audio>
    void Apply(Audio& audio) {
        if (!_started) return;
        if (_paused || _suspended) {
            audio.Pause();
        } else {
            audio.Play();
        }
    }

    bool _started = false;
    bool _paused = false;
    bool _suspended = false;
};
