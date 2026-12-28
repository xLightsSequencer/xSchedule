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

#include <nlohmann/json.hpp>

#include <wx/string.h>

#include "xSchedulePlugin.h"

namespace PluginWebAnswer {

// the characters a plugin gets for its answer to a web request
constexpr size_t MAX_CHARS = 256 * 1024;

// A plugin that has more to say than fits cuts its answer off and may still report success. An answer that fills the
// buffer is taken as cut off. Older plugins took the size as bytes and used half of it.
inline bool IsCutOff(size_t length)
{
    return length >= MAX_CHARS - 1 || length == MAX_CHARS / 2 - 1;
}

// has the plugin answer a web request; an answer that was cut off is replaced by a "failed" one (issue #191)
inline bool Get(p_xSchedule_HandleWeb handleWeb, const std::string& action, const std::wstring& parms, const std::wstring& data, const std::wstring& reference, std::wstring& response)
{
    // The size is a count of wchar_t (see xSchedulePlugin.h). The buffer is zeroed and terminated in case the plugin
    // writes nothing or fills it.
    std::vector<wchar_t> resp(MAX_CHARS, 0);
    const bool res = handleWeb(action.c_str(), parms.c_str(), data.c_str(), reference.c_str(), resp.data(), MAX_CHARS);
    resp[MAX_CHARS - 1] = 0;
    response = std::wstring(resp.data());
    if (IsCutOff(response.size())) {
        const nlohmann::json failed = { { "result", "failed" },
                                        { "reference", wxString(reference).utf8_string() },
                                        { "message", "The plugin's answer is too long." } };
        response = wxString::FromUTF8(failed.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace)).ToStdWstring();
        return false;
    }
    return res;
}

} // namespace PluginWebAnswer
