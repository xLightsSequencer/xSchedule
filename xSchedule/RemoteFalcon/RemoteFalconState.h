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
#include <map>
#include <optional>
#include <string>
#include <utility>

#include <nlohmann/json.hpp>

#include "../PluginThreadCall.h"
#include "RemoteFalconOptions.h"

// The plugin's decisions about what to ask Remote Falcon and when, without any web calls or windows.

// Something that is asked until Remote Falcon has answered it, with a growing pause between the attempts. An error is not
// an answer, whatever its code: it can come from a firewall or a router's login page, so the asking never ends for good.
class RemoteFalconQuestion
{
public:
    using Clock = std::chrono::steady_clock;
    static constexpr std::chrono::seconds FIRST_PAUSE{ 3 };
    static constexpr std::chrono::seconds LONGEST_PAUSE{ 30 };

    // returns the number to hand in with the answer: only the answer to the latest attempt counts
    unsigned Asked()
    {
        _askAgain.reset();
        _done = false;
        return ++_attempt;
    }

    bool IsLatest(unsigned attempt) const { return attempt == _attempt; }

    void Answered(unsigned attempt, bool done, Clock::time_point now)
    {
        if (!IsLatest(attempt)) return;
        _done = done;
        if (_done) {
            _pause = FIRST_PAUSE;
        } else {
            _askAgain = now + _pause;
            _pause = std::min(_pause * 2, LONGEST_PAUSE);
        }
    }

    bool IsDone() const { return _done; }

    // true if the last attempt got no answer and it is time for the next one
    bool IsDue(Clock::time_point now) const { return _askAgain.has_value() && now >= *_askAgain; }

    void ResetPause() { _pause = FIRST_PAUSE; }

    // as if it was never asked; an answer that is still to come does not count
    void Forget()
    {
        Asked();
        ResetPause();
    }

private:
    unsigned _attempt = 0;
    bool _done = false;
    std::chrono::seconds _pause = FIRST_PAUSE;
    std::optional<Clock::time_point> _askAgain;
};

// The names of xSchedule's playlists. They get new numbers whenever xSchedule starts or loads a show, so options
// hold names, and the numbers only tell which playlist was renamed in the meantime.
class RemoteFalconPlaylistNames
{
public:
    // returns the playlists that were renamed since the last time: old name -> new name
    std::map<std::string, std::string> Update(const RemoteFalconPlaylists& playlists)
    {
        std::map<int, std::string> names;
        std::map<std::string, std::string> renamed;
        for (const auto& [name, id] : playlists) {
            names[id] = name;
            if (const auto it = _names.find(id); it != _names.end() && it->second != name) {
                renamed[it->second] = name;
            }
        }
        _names = std::move(names);
        return renamed;
    }

    bool Has(const std::string& name) const
    {
        return std::any_of(_names.begin(), _names.end(), [&name](const auto& it) { return it.second == name; });
    }

private:
    std::map<int, std::string> _names;
};

// Whether viewer control should be on, and whether Remote Falcon has to be told
class RemoteFalconViewerControl
{
public:
    using Clock = RemoteFalconQuestion::Clock;

    // the viewer_control command; a stop holds until a start or until the plugin is started again
    void SetCommand(bool on) { _command = on; }
    void ClearCommand() { _command.reset(); }
    bool IsStoppedByCommand() const { return _command == false; }

    unsigned Asked(bool on)
    {
        _asked = on;
        return _question.Asked();
    }
    bool WasAsked(bool on) const { return _asked == on; }
    void Answered(unsigned attempt, bool done, Clock::time_point now) { _question.Answered(attempt, done, now); }
    void ResetPause() { _question.ResetPause(); }

    // another account has not been told anything yet; a command still holds
    void ChangeAccount()
    {
        _asked.reset();
        _question.Forget();
    }

    // What to tell Remote Falcon now, if anything. automatic: the plugin turns viewer control on and off itself;
    // requestsAllowed: what is playing allows requests.
    std::optional<bool> GetNext(bool automatic, bool requestsAllowed, Clock::time_point now) const
    {
        std::optional<bool> wanted = _command;
        if (automatic && !IsStoppedByCommand()) wanted = requestsAllowed;

        if (wanted.has_value() && wanted != _asked) return wanted;
        return GetRetry(now);
    }

    // what to tell Remote Falcon again because it has not answered
    std::optional<bool> GetRetry(Clock::time_point now) const { return _question.IsDue(now) ? _asked : std::nullopt; }

private:
    std::optional<bool> _command;
    std::optional<bool> _asked;
    RemoteFalconQuestion _question;
};

// Which errors are worth a line in the log: what is asked again and again would otherwise fill it with the same one
class RemoteFalconErrors
{
public:
    // what: what was asked. Returns false if that went wrong in the same way last time.
    bool IsNew(const std::string& what, const std::string& error) { return std::exchange(_errors[what], error) != error; }
    bool IsFailing(const std::string& what) const { return _errors.count(what) != 0; }
    // returns true if it went wrong last time
    bool WentWell(const std::string& what) { return _errors.erase(what) != 0; }
    void Clear() { _errors.clear(); }

private:
    std::map<std::string, std::string> _errors;
};

// The request that xSchedule still has to take. Remote Falcon forgets a request, or the votes for the winning song, as it
// hands it out, so one that xSchedule did not take must be offered again before the next one is fetched.
class RemoteFalconKeptRequest
{
public:
    void Keep(const std::string& token, const std::string& playlist, const std::string& name) { _request = { token, playlist, name }; }

    // the request to offer again, if there is one for this account and playlist
    std::optional<std::string> Take(const std::string& token, const std::string& playlist)
    {
        if (!_request.has_value() || _request->token != token || _request->playlist != playlist) return std::nullopt;
        return Drop();
    }

    // whichever account and playlist it is for
    std::optional<std::string> Drop()
    {
        auto request = std::exchange(_request, std::nullopt);
        return request.has_value() ? std::optional<std::string>(request->name) : std::nullopt;
    }

private:
    struct Request {
        std::string token;
        std::string playlist;
        std::string name;
    };
    std::optional<Request> _request;
};

enum class REQUEST_RESULT {
    RR_TAKEN,    // xSchedule plays it, or is still queueing it
    RR_REFUSED,  // xSchedule can't play it, e.g. there is no such song
    RR_NOT_ASKED // xSchedule will never look at it: it was busy or is stopping its plugins
};

// answer is what xSchedule replied to the plugin's request to play something. Only a request that is certain not to be
// played may be offered again: any other would play twice, or hold up the requests behind it.
inline REQUEST_RESULT GetRequestResult(const std::string& answer)
{
    const auto val = nlohmann::json::parse(answer, nullptr, false);
    if (!val.is_object()) return REQUEST_RESULT::RR_REFUSED;

    auto is = [&val](const char* key, const char* text) {
        auto it = val.find(key);
        return it != val.end() && it->is_string() && *it == text;
    };
    if (is("result", "ok") || is("message", PluginThreadCall::STILL_RUNNING_MESSAGE)) return REQUEST_RESULT::RR_TAKEN;
    return is("message", PluginThreadCall::NOT_STARTED_MESSAGE) ? REQUEST_RESULT::RR_NOT_ASKED : REQUEST_RESULT::RR_REFUSED;
}
