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

#include <cstdio>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

// The text of a file shown by an item on every frame (the Text item's File Read, issue #113). Frames are made on the
// main thread, and a file read there, on a slow or network drive, holds up the output to the lights. So the file is
// read on a worker thread, at most once per interval, and Get returns the text last read ("" until the first read
// finishes). A read finishing after the item has gone or moved to another file is dropped.
class PolledFileText
{
public:
    using Reader = std::function<std::string(const std::string& path)>;
    using Launcher = std::function<void(std::function<void()>)>;

    // the file's text, its lines joined without line breaks and trimmed, as the Text item has always shown it
    static std::string ReadFile(const std::string& path)
    {
        std::string text;
        if (FILE* f = std::fopen(path.c_str(), "rb"); f != nullptr) {
            char buf[4096];
            size_t n;
            while ((n = std::fread(buf, 1, sizeof(buf), f)) > 0) {
                for (size_t i = 0; i < n; ++i) {
                    if (buf[i] != '\r' && buf[i] != '\n') text += buf[i];
                }
            }
            std::fclose(f);
        }
        const char* ws = " \t\v\f";
        auto first = text.find_first_not_of(ws);
        if (first == std::string::npos) return "";
        return text.substr(first, text.find_last_not_of(ws) - first + 1);
    }

    static void RunDetached(std::function<void()> work)
    {
        std::thread(std::move(work)).detach();
    }

    explicit PolledFileText(Reader reader = ReadFile, Launcher launcher = RunDetached, long long intervalMS = 1000) :
        _reader(std::move(reader)), _launcher(std::move(launcher)), _intervalMS(intervalMS) {}

    // nowMS: any steady clock in milliseconds
    std::string Get(const std::string& path, long long nowMS)
    {
        std::lock_guard<std::mutex> lock(_state->lock);
        bool due = !_readStarted || nowMS - _lastReadMS >= _intervalMS;
        if (path != _state->path) {
            _state->path = path;
            _state->text = "";
            due = true;
        }
        if (due && !_state->reading) {
            _state->reading = true;
            _readStarted = true;
            _lastReadMS = nowMS;
            _launcher([state = _state, path, reader = _reader]() {
                std::string text = reader(path);
                std::lock_guard<std::mutex> lock(state->lock);
                if (state->path == path) state->text = std::move(text);
                state->reading = false;
            });
        }
        return _state->text;
    }

    // read again at the next Get (the step is starting again: the file may have changed)
    void Reset()
    {
        std::lock_guard<std::mutex> lock(_state->lock);
        _readStarted = false;
    }

private:
    struct State {
        std::mutex lock;
        std::string path;
        std::string text;
        bool reading = false;
    };
    // shared with a read in progress, so it may finish after this object has gone
    std::shared_ptr<State> _state = std::make_shared<State>();
    Reader _reader;
    Launcher _launcher;
    long long _intervalMS;
    long long _lastReadMS = 0;
    bool _readStarted = false;
};
