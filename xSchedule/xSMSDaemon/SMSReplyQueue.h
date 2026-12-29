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

#include <condition_variable>
#include <deque>
#include <exception>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include <log.h>

#include "SMSMessage.h"

// Sends the replies to visitors one after another, in the order they were added, on a thread of its own: sending one
// waits for the SMS service's answer, and a reply can be added on xSchedule's main thread, which makes the light
// frames (issue #187). The thread starts with the first reply.
class SMSReplyQueue
{
public:
    using Send = std::function<void(const SMSMessage& to, const std::string& reply)>;

    explicit SMSReplyQueue(Send send) : _send(std::move(send)) {}
    ~SMSReplyQueue() { Stop(); }
    SMSReplyQueue(const SMSReplyQueue&) = delete;
    SMSReplyQueue& operator=(const SMSReplyQueue&) = delete;

    void Add(const SMSMessage& to, const std::string& reply)
    {
        std::lock_guard<std::mutex> lock(_lock);
        _replies.emplace_back(to, reply);
        if (_stopping) return; // Stop() drops it
        if (!_thread.joinable()) {
            _thread = std::thread([this]() { Run(); });
        }
        _wake.notify_one();
    }

    // no new reply is sent from now on; doesn't wait
    void RequestStop()
    {
        std::lock_guard<std::mutex> lock(_lock);
        _stopping = true;
        _wake.notify_one();
    }

    // Waits for the reply that is being sent and drops the ones after it; returns how many those were, and in notSent
    // which messages they were for. A reply added later starts the thread again.
    size_t Stop(std::vector<SMSMessage>* notSent = nullptr)
    {
        RequestStop();
        if (_thread.joinable()) {
            _thread.join();
        }
        std::lock_guard<std::mutex> lock(_lock);
        const size_t dropped = _replies.size();
        if (notSent != nullptr) {
            for (const auto& it : _replies) {
                notSent->push_back(it.first);
            }
        }
        _replies.clear();
        _stopping = false;
        return dropped;
    }

private:
    void Run()
    {
        std::unique_lock<std::mutex> lock(_lock);
        while (true) {
            _wake.wait(lock, [this]() { return _stopping || !_replies.empty(); });
            if (_stopping) return;
            const auto reply = std::move(_replies.front());
            _replies.pop_front();
            lock.unlock();
            // an exception escaping a thread ends the process
            try {
                _send(reply.first, reply.second);
            } catch (const std::exception& e) {
                spdlog::error("Sending an SMS reply failed: {}", e.what());
            } catch (...) {
                spdlog::error("Sending an SMS reply failed.");
            }
            lock.lock();
        }
    }

    const Send _send;
    std::mutex _lock; // guards _replies and _stopping
    std::condition_variable _wake;
    std::deque<std::pair<SMSMessage, std::string>> _replies;
    bool _stopping = false;
    std::thread _thread;
};
