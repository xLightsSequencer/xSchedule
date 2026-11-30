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

#include "Control.h"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <functional>
#include <string>

// Decides which FPP sync packets an FPP master sends for each frame: START when a file begins (or begins again),
// SYNC every so often while it plays, STOP once when it ends. The sequence and the media are tracked separately so
// audio and video only steps reach the remotes too. Each master keeps its own tracker: several FPP modes can be on
// at once.
class FPPSyncTracker {
public:
    static constexpr uint32_t MEDIA_SYNC_INTERVAL_MS = 500;
    static constexpr uint32_t SEQ_SYNC_INTERVAL_FRAMES = 16;
    static constexpr uint32_t SEQ_SYNC_INTERVAL_INITIAL_FRAMES = 4;
    static constexpr uint32_t SEQ_SYNC_INITIAL_NUMBER_OF_FRAMES = 32;

    // item, packet type (SYNC_PKT_*), position in the step, frame time
    using Sender = std::function<void(const std::string&, uint8_t, uint32_t, uint32_t)>;

    static bool IsSequence(const std::string& item) {
        if (item.size() < 5) return false;
        std::string ext = item.substr(item.size() - 5);
        std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c) { return (char)std::tolower(c); });
        return ext == ".fseq";
    }

    void Sync(uint32_t frameMS, uint32_t stepMS, const std::string& fseq, const std::string& media, uint32_t stepno, const Sender& send) {
        if (frameMS == 0) frameMS = 50;

        if (stepMS == 0xFFFFFFFF) {
            Stop(frameMS, send);
            return;
        }

        // A new step, or the same one starting over (looped, repeated, or the same file in the next step). FPP
        // ignores a START for a file it is already playing, so the remotes need a STOP first.
        bool restart = stepno != _lastStepNo || stepMS + frameMS < _lastStepMS;
        _lastStepMS = stepMS;
        _lastStepNo = stepno;

        Track(_seq, IsSequence(fseq) ? fseq : std::string(), stepMS, frameMS, restart, true, send);
        Track(_media, media, stepMS, frameMS, restart, false, send);
    }

    // stops whatever was last started, once
    void Stop(uint32_t frameMS, const Sender& send) {
        for (Tracked* t : { &_seq, &_media }) {
            if (!t->item.empty()) {
                send(t->item, SYNC_PKT_STOP, 0, frameMS);
                t->item.clear();
            }
            t->lastSyncMS = 0;
        }
        _lastStepMS = 0;
        _lastStepNo = 0xFFFFFFFF;
    }

private:
    struct Tracked {
        std::string item;
        uint32_t lastSyncMS = 0;
    };
    Tracked _seq;
    Tracked _media;
    uint32_t _lastStepMS = 0;
    uint32_t _lastStepNo = 0xFFFFFFFF;

    void Track(Tracked& tracked, const std::string& item, uint32_t stepMS, uint32_t frameMS, bool restart, bool isSeq, const Sender& send) {
        if (item != tracked.item || (restart && !item.empty())) {
            if (!tracked.item.empty()) {
                send(tracked.item, SYNC_PKT_STOP, 0, frameMS);
            }
            tracked.item = item;
            tracked.lastSyncMS = stepMS;
            if (!item.empty()) {
                // START carries the position (FPP 10 starts media there); joining part way in, older FPPs need a
                // SYNC as well to line up
                send(item, SYNC_PKT_START, stepMS, frameMS);
                if (stepMS != 0) {
                    send(item, SYNC_PKT_SYNC, stepMS, frameMS);
                }
            }
            return;
        }
        if (item.empty()) return;

        uint32_t interval = MEDIA_SYNC_INTERVAL_MS;
        if (isSeq) {
            interval = (stepMS <= SEQ_SYNC_INITIAL_NUMBER_OF_FRAMES * frameMS ? SEQ_SYNC_INTERVAL_INITIAL_FRAMES : SEQ_SYNC_INTERVAL_FRAMES) * frameMS;
        }
        if (stepMS < tracked.lastSyncMS || stepMS - tracked.lastSyncMS >= interval) {
            send(item, SYNC_PKT_SYNC, stepMS, frameMS);
            tracked.lastSyncMS = stepMS;
        }
    }
};
