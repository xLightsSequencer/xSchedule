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
#include <list>

#include <log.h>

// The playlists that play along with the show, or by themselves while no show plays: the background and the events.
// PL is PlayList, or a stand-in for it in the unit tests.
namespace BackgroundAndEvents {

// one frame of the background, which starts again whenever it ends
template <typename PL>
void FrameBackground(PL* background, uint8_t* buffer, size_t size, bool outputframe) {
    if (background == nullptr) return;

    if (!background->IsRunning()) {
        background->Start(true);
        spdlog::debug("Background playlist started. {}.", background->GetNameNoTime());
    }
    background->Frame(buffer, size, outputframe);
}

// one frame of each event; those that have ended are deleted
template <typename PL>
void FrameEvents(std::list<PL*>& events, uint8_t* buffer, size_t size, bool outputframe) {
    auto it = events.begin();
    while (it != events.end()) {
        if ((*it)->Frame(buffer, size, outputframe)) {
            (*it)->Stop();
            delete *it;
            it = events.erase(it);
        } else {
            ++it;
        }
    }
}

// One frame of what plays while no show does. sendBackground is the option for the background only: an event was asked
// for, so it always plays. Returns false if there was nothing to play.
template <typename PL>
bool FrameWithoutShow(PL* background, bool sendBackground, std::list<PL*>& events, uint8_t* buffer, size_t size, bool outputframe) {
    if (!sendBackground) background = nullptr;
    if (background == nullptr && events.empty()) return false;

    FrameBackground(background, buffer, size, outputframe);
    FrameEvents(events, buffer, size, outputframe);
    return true;
}

// The background is a copy, which doesn't follow changes to the playlist it was made from. This finds that playlist;
// null if it was deleted.
template <typename PL>
PL* Original(const PL* background, const std::list<PL*>& playlists) {
    if (background == nullptr) return nullptr;

    for (const auto& it : playlists) {
        if (it->GetId() == background->GetId()) return it;
    }
    return nullptr;
}

} // namespace BackgroundAndEvents
