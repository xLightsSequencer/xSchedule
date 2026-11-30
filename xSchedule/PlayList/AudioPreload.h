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

#include <memory>
#include <string>

class AudioManager;

// Decodes an audio file ahead of time on a background thread.
//
// AudioManager decodes the whole file when it is constructed. Doing that on the main thread, which also sends the
// light frames, held the show up at every song change. Items queue their audio here before they are started and
// pick the result up when they start. All preloads share a single worker thread, so at most one file is decoded in
// the background at a time.
class AudioPreload
{
public:
    struct Job;

    AudioPreload() = default;
    AudioPreload(const AudioPreload&) = delete;
    AudioPreload& operator=(const AudioPreload&) = delete;
    ~AudioPreload();

    // queue decoding of this file unless it is already queued/decoded
    void Start(const std::string& file, const std::string& device);

    // The preloaded audio if it is for this file (waiting for it if it is being decoded right now), otherwise a newly
    // created one. The caller owns the result.
    AudioManager* TakeOrCreate(const std::string& file, const std::string& device);

    // drop any preload without waiting for it
    void Discard();

private:
    std::shared_ptr<Job> _job;
};
