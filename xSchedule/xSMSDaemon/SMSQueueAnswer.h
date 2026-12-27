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

#include <string>
#include <vector>

// The answer to GetSMSQueue. xSchedule gives a plugin a limited number of characters for an answer (4096 before
// 2026.10), and cut off it would not be valid JSON (issue #191).
namespace SMSQueueAnswer {

struct Message {
    std::wstring json;    // the message as a JSON object
    bool waiting = false; // for somebody to allow it
};

// start, the messages and the end of the answer. When they don't all fit in maxChars, whole messages are left out,
// those waiting to be allowed last, and "notlisted" says how many.
inline std::wstring Build(const std::wstring& start, const std::vector<Message>& messages, size_t maxChars)
{
    const std::wstring end = L"]}";
    size_t size = start.size() + end.size();
    for (const auto& m : messages) {
        size += m.json.size() + 1;
    }

    std::vector<bool> listed(messages.size(), true);
    size_t notListed = 0;
    if (size > maxChars) {
        size_t used = start.size() + end.size() + 40; // 40: room for "notlisted"
        for (const bool waiting : { true, false }) {
            for (size_t i = 0; i < messages.size(); ++i) {
                if (messages[i].waiting != waiting) continue;
                if (used + messages[i].json.size() + 1 <= maxChars) {
                    used += messages[i].json.size() + 1;
                } else {
                    listed[i] = false;
                    ++notListed;
                }
            }
        }
    }

    std::wstring res = start;
    bool first = true;
    for (size_t i = 0; i < messages.size(); ++i) {
        if (!listed[i]) continue;
        if (!first) res += L",";
        first = false;
        res += messages[i].json;
    }
    if (notListed > 0) {
        return res + L"],\"notlisted\":\"" + std::to_wstring(notListed) + L"\"}";
    }
    return res + end;
}

} // namespace SMSQueueAnswer
