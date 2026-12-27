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
#include <optional>
#include <string>

#include <nlohmann/json.hpp>

// The plugin's decisions about what to ask Remote Falcon and when, without any web calls or windows.

enum class ANSWER_KIND {
    AK_NONE,    // nothing useful: no connection, or Remote Falcon has a problem of its own
    AK_DONE,
    AK_REFUSED  // asking again won't help, e.g. the token is wrong
};

// Something that is asked until Remote Falcon has answered it, with a growing pause between the attempts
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

    void Answered(unsigned attempt, ANSWER_KIND answer, Clock::time_point now)
    {
        if (!IsLatest(attempt)) return;
        _done = answer == ANSWER_KIND::AK_DONE;
        if (answer == ANSWER_KIND::AK_NONE) {
            _askAgain = now + _pause;
            _pause = std::min(_pause * 2, LONGEST_PAUSE);
        } else {
            _pause = FIRST_PAUSE;
        }
    }

    bool IsDone() const { return _done; }

    // true if the last attempt got no answer and it is time for the next one
    bool IsDue(Clock::time_point now) const { return _askAgain.has_value() && now >= *_askAgain; }

    void ResetPause() { _pause = FIRST_PAUSE; }

private:
    unsigned _attempt = 0;
    bool _done = false;
    std::chrono::seconds _pause = FIRST_PAUSE;
    std::optional<Clock::time_point> _askAgain;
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
    void Answered(unsigned attempt, ANSWER_KIND answer, Clock::time_point now) { _question.Answered(attempt, answer, now); }
    void ResetPause() { _question.ResetPause(); }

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

enum class REQUEST_RESULT {
    RR_TAKEN,    // xSchedule plays it
    RR_REFUSED,  // xSchedule can't play it, e.g. there is no such song, or did not say in time how it went
    RR_NOT_ASKED // xSchedule will never look at it: it was busy or is stopping its plugins
};

// answer is what xSchedule replied to the plugin's request to play something. Only a request that is certain not to be
// played may stay in Remote Falcon's queue: any other would play twice, or hold up the requests behind it.
inline REQUEST_RESULT GetRequestResult(const std::string& answer)
{
    const auto val = nlohmann::json::parse(answer, nullptr, false);
    if (!val.is_object()) return REQUEST_RESULT::RR_REFUSED;

    auto is = [&val](const char* key, const char* text) {
        auto it = val.find(key);
        return it != val.end() && it->is_string() && *it == text;
    };
    if (is("result", "ok")) return REQUEST_RESULT::RR_TAKEN;
    // PluginManager's Action() answers this for a call from a plugin's thread that was not run
    return is("message", "xSchedule is busy.") ? REQUEST_RESULT::RR_NOT_ASKED : REQUEST_RESULT::RR_REFUSED;
}
