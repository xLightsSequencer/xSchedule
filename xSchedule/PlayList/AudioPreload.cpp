/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "AudioPreload.h"

#include <condition_variable>
#include <deque>
#include <mutex>
#include <thread>

#include "../../xlights/src-core/media/AudioManager.h"
#include "../../xlights/src-core/utils/AppCallbacks.h"
#include "utils/ExternalHooks.h"
#include "../Diagnostics.h"

#include <log.h>

struct AudioPreload::Job {
    enum class State {
        Queued,   // waiting for the worker
        Decoding, // the worker is decoding it
        Done,     // result is ready to be taken
        Finished  // taken or cancelled: the worker deletes anything it decodes for it
    };

    std::string file;
    std::string device;
    State state = State::Queued;
    AudioManager* result = nullptr;
};

namespace {
// One worker for all preloads: decodes are CPU and memory heavy, and a copied playlist with fast start audio can
// queue every song at once.
class PreloadWorker
{
    std::deque<std::shared_ptr<AudioPreload::Job>> _queue;
    std::thread _thread;
    bool _stop = false;

    void Run() {
        AppCallbacks::SetupThreadCrashHandler();

        std::unique_lock<std::mutex> lock(_lock);
        while (true) {
            _wake.wait(lock, [this]() { return _stop || !_queue.empty(); });
            if (_stop) {
                break;
            }

            auto job = _queue.front();
            _queue.pop_front();
            if (job->state != AudioPreload::Job::State::Queued) {
                continue;
            }
            job->state = AudioPreload::Job::State::Decoding;

            lock.unlock();
            spdlog::debug("Preloading audio '{}'.", job->file);
            AudioManager* am = new AudioManager(job->file, -1, job->device);
            lock.lock();

            if (job->state == AudioPreload::Job::State::Finished) {
                // nobody wants it any more
                lock.unlock();
                delete am;
                lock.lock();
            } else {
                job->result = am;
                job->state = AudioPreload::Job::State::Done;
            }
            _done.notify_all();
        }
    }

public:
    std::mutex _lock;
    std::condition_variable _wake;
    std::condition_variable _done;

    static PreloadWorker& Get() {
        static PreloadWorker worker;
        return worker;
    }

    ~PreloadWorker() {
        {
            std::unique_lock<std::mutex> lock(_lock);
            _stop = true;
            for (auto& it : _queue) {
                it->state = AudioPreload::Job::State::Finished;
            }
            _queue.clear();
        }
        _wake.notify_all();
        if (_thread.joinable()) {
            _thread.join();
        }
    }

    // call with _lock held
    void Queue(const std::shared_ptr<AudioPreload::Job>& job) {
        if (!_thread.joinable()) {
            _thread = std::thread([this]() {
                Diagnostics::ThreadName threadName("audio preload");
                Run();
            });
        }
        _queue.push_back(job);
        _wake.notify_all();
    }
};
} // namespace

AudioPreload::~AudioPreload() {
    Discard();
}

void AudioPreload::Start(const std::string& file, const std::string& device) {
    if (file.empty()) {
        return;
    }

    if (_job != nullptr) {
        std::unique_lock<std::mutex> lock(PreloadWorker::Get()._lock);
        if (_job->file == file && _job->device == device) {
            return;
        }
    }
    Discard();

    if (!FileExists(file)) {
        return;
    }

    auto job = std::make_shared<Job>();
    job->file = file;
    job->device = device;

    auto& worker = PreloadWorker::Get();
    std::unique_lock<std::mutex> lock(worker._lock);
    worker.Queue(job);
    _job = job;
}

AudioManager* AudioPreload::TakeOrCreate(const std::string& file, const std::string& device) {
    if (_job != nullptr) {
        auto& worker = PreloadWorker::Get();
        std::unique_lock<std::mutex> lock(worker._lock);
        if (_job->file == file && _job->device == device && _job->state != Job::State::Queued) {
            // being decoded or already done: wait for it rather than decoding it a second time
            worker._done.wait(lock, [this]() { return _job->state == Job::State::Done; });
            AudioManager* am = _job->result;
            _job->result = nullptr;
            _job->state = Job::State::Finished;
            _job.reset();
            return am;
        }
        lock.unlock();
        Discard();
    }

    // not preloaded (or not started yet: doing it here is no slower than waiting for the worker)
    return new AudioManager(file, -1, device);
}

void AudioPreload::Discard() {
    if (_job == nullptr) {
        return;
    }

    AudioManager* toDelete = nullptr;
    {
        std::unique_lock<std::mutex> lock(PreloadWorker::Get()._lock);
        toDelete = _job->result;
        _job->result = nullptr;
        _job->state = Job::State::Finished;
    }
    _job.reset();
    // Not handed to the worker: ~AudioManager stops the audio device when nothing plays on it, and the main thread
    // could be starting a song just then.
    delete toDelete;
}
