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
#include <condition_variable>
#include <mutex>
#include <string>
#include <utility>

// A call that a plugin makes on one of its own threads, handed to the main thread to run. Shared by both sides, so that
// a caller that gives up waiting never leaves the main thread writing into memory the caller has released.
class PluginThreadCall
{
public:
    enum class OUTCOME {
        DONE,
        NOT_STARTED,  // the caller gave up first: the main thread will not run the call any more
        STILL_RUNNING // the main thread has begun, but not finished: what the call asks for will happen
    };

    // What the plugin is told when it gets no result. Remote Falcon goes by these: a request that never runs is offered
    // again, one that is still running is not.
    static constexpr const char* NOT_STARTED_MESSAGE = "xSchedule is busy.";
    static constexpr const char* STILL_RUNNING_MESSAGE = "xSchedule is still running the command.";

    static const char* GetMessageFor(OUTCOME outcome)
    {
        switch (outcome) {
        case OUTCOME::NOT_STARTED: return NOT_STARTED_MESSAGE;
        case OUTCOME::STILL_RUNNING: return STILL_RUNNING_MESSAGE;
        case OUTCOME::DONE: break;
        }
        return "";
    }

    // On the main thread, before running the call. Returns false if the caller has given up.
    bool Start()
    {
        std::lock_guard<std::mutex> l(_lock);
        if (_abandoned) return false;
        _started = true;
        return true;
    }

    void Finish(bool result, std::string response)
    {
        std::lock_guard<std::mutex> l(_lock);
        _response = std::move(response);
        _result = result;
        _done = true;
        _cv.notify_all();
    }

    // On the plugin's thread. giveUp() is asked now and then and ends the wait at once. It must end also when the call has
    // been started: the main thread may be waiting for this thread.
    template <class GiveUp>
    OUTCOME Wait(std::chrono::steady_clock::duration limit, GiveUp giveUp, bool& result, std::string& response)
    {
        const auto end = std::chrono::steady_clock::now() + limit;
        std::unique_lock<std::mutex> l(_lock);
        while (!_done && !giveUp() && std::chrono::steady_clock::now() < end) {
            _cv.wait_for(l, std::chrono::milliseconds(50));
        }
        if (_done) {
            result = _result;
            response = _response;
            return OUTCOME::DONE;
        }
        _abandoned = true;
        return _started ? OUTCOME::STILL_RUNNING : OUTCOME::NOT_STARTED;
    }

private:
    std::mutex _lock;
    std::condition_variable _cv;
    bool _started = false;
    bool _done = false;
    bool _abandoned = false;
    bool _result = false;
    std::string _response;
};
