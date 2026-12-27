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
#include <chrono>
#include <condition_variable>
#include <deque>
#include <exception>
#include <functional>
#include <mutex>
#include <thread>
#include <utility>
#include <vector>

#include <log.h>

enum class CALL_KIND {
    CK_NORMAL,
    CK_BACKGROUND, // lets the other calls that are waiting go first
    CK_KEEP,       // still made when the time given to Finish() is up
    CK_KEEP_LAST   // the same, but only the last one of these
};

// Runs the plugin's calls to Remote Falcon one after the other, in the order they were given, on one thread of its own.
// The main thread, which also makes the frames for the lights, never waits for it except in Finish().
class RemoteFalconWorker
{
public:
    using Clock = std::chrono::steady_clock;

    RemoteFalconWorker() = default;
    RemoteFalconWorker(const RemoteFalconWorker&) = delete;
    RemoteFalconWorker& operator=(const RemoteFalconWorker&) = delete;
    ~RemoteFalconWorker()
    {
        {
            std::lock_guard<std::mutex> l(_lock);
            _calls.clear();
        }
        Finish(Clock::duration::zero());
    }

    // A call with a delay lets the calls behind it go first until its time has come
    void Post(std::function<void()> call, CALL_KIND kind = CALL_KIND::CK_NORMAL, Clock::duration delay = Clock::duration::zero())
    {
        std::lock_guard<std::mutex> l(_lock);
        _calls.push_back({ _finishing ? Clock::time_point::min() : Clock::now() + delay, kind, std::move(call) });
        if (!_started) {
            _thread = std::thread([this]() { Run(); });
            _started = true;
        }
        _wake.notify_all();
    }

    // makes the calls that are waiting for their time now
    void Hurry()
    {
        std::lock_guard<std::mutex> l(_lock);
        for (auto& it : _calls) {
            it.due = Clock::time_point::min();
        }
        _wake.notify_all();
    }

    // Makes the calls that are left and ends the thread. When the time is up, only the calls to keep are still made.
    void Finish(Clock::duration limit)
    {
        {
            std::lock_guard<std::mutex> l(_lock);
            if (!_started) return;
            _finishing = true;
            _giveUp = Clock::now() + limit;
        }
        Hurry();
        _thread.join();
        std::lock_guard<std::mutex> l(_lock);
        _started = false;
        _finishing = false;
    }

private:
    struct Call {
        Clock::time_point due;
        CALL_KIND kind;
        std::function<void()> call;
    };

    void DropLateCalls()
    {
        bool last = true;
        for (auto it = _calls.end(); it != _calls.begin();) {
            --it;
            if (it->kind == CALL_KIND::CK_KEEP) continue;
            if (it->kind == CALL_KIND::CK_KEEP_LAST && std::exchange(last, false)) continue;
            it = _calls.erase(it);
        }
    }

    void Run()
    {
        std::unique_lock<std::mutex> l(_lock);
        for (;;) {
            if (_finishing && Clock::now() >= _giveUp) {
                DropLateCalls();
            }
            if (_calls.empty()) {
                if (_finishing) return;
                _wake.wait(l);
                continue;
            }

            const auto now = Clock::now();
            auto next = std::find_if(_calls.begin(), _calls.end(), [now](const Call& c) { return c.due <= now && c.kind != CALL_KIND::CK_BACKGROUND; });
            if (next == _calls.end()) {
                next = std::find_if(_calls.begin(), _calls.end(), [now](const Call& c) { return c.due <= now; });
            }
            if (next == _calls.end()) {
                const auto due = std::min_element(_calls.begin(), _calls.end(), [](const Call& a, const Call& b) { return a.due < b.due; })->due;
                _wake.wait_until(l, due);
                continue;
            }

            auto call = std::move(next->call);
            _calls.erase(next);
            l.unlock();
            try {
                call();
            } catch (const std::exception& ex) {
                spdlog::error("Remote Falcon call failed: {}", ex.what());
            }
            call = nullptr;
            l.lock();
        }
    }

    std::mutex _lock;
    std::condition_variable _wake;
    std::deque<Call> _calls;
    std::thread _thread;
    Clock::time_point _giveUp;
    bool _started = false;
    bool _finishing = false;
};

// What the worker thread has for the window. The window empties it on the main thread; once the window is gone nobody
// does, so nothing the worker leaves here can touch a window that no longer exists.
class RemoteFalconMailbox
{
public:
    void Put(std::function<void()> item)
    {
        std::lock_guard<std::mutex> l(_lock);
        _items.push_back(std::move(item));
    }

    std::vector<std::function<void()>> Take()
    {
        std::lock_guard<std::mutex> l(_lock);
        return std::exchange(_items, {});
    }

private:
    std::mutex _lock;
    std::vector<std::function<void()>> _items;
};
