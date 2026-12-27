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

#include <wx/arrstr.h>
#include <wx/string.h>

#include <initializer_list>
#include <string>
#include <utility>

// A command's parameters are one text, separated by commas. A comma that belongs to a value, such as a song's name,
// is written \, (see API Documentation.txt).

namespace CommandParameters {

// a value as it is written between the commas
inline std::string Escape(const std::string& value) {
    std::string res;
    for (const char c : value) {
        if (c == ',') {
            res += '\\';
        }
        res += c;
    }
    return res;
}

// the same for a value somebody typed, who may have written a comma as \, already
inline std::string EscapeTyped(const std::string& value) {
    std::string res;
    for (const char c : value) {
        if (c == ',' && (res.empty() || res.back() != '\\')) {
            res += '\\';
        }
        res += c;
    }
    return res;
}

// values in the form Command::IsValid and ScheduleManager::Action split up again
inline std::string Join(std::initializer_list<std::string> values) {
    std::string res;
    bool first = true;
    for (const auto& v : values) {
        if (!first) {
            res += ',';
        }
        first = false;
        res += Escape(v);
    }
    return res;
}

// how many values wxSplit finds
inline size_t Count(const std::string& parameters) {
    size_t res = parameters.empty() ? 0 : 1;
    for (size_t i = 0; i < parameters.size(); ++i) {
        if (parameters[i] == ',' && (i == 0 || parameters[i - 1] != '\\')) {
            ++res;
        }
    }
    return res;
}

// The up to three parameters of an event, button or Run Command item. They are joined as typed, so several values
// typed in one box, or a comma already written \, keep working. When that gives more than the command takes
// (maxParameters), the commas can only be part of the values, such as a playlist's name typed with a comma.
inline std::string JoinEntered(const std::string& p1, const std::string& p2, const std::string& p3, size_t maxParameters) {
    std::string typed = p1;
    std::string escaped = EscapeTyped(p1);
    for (const auto& p : { p2, p3 }) {
        if (!p.empty()) {
            typed += "," + p;
            escaped += "," + EscapeTyped(p);
        }
    }
    if (Count(typed) <= maxParameters) {
        return typed;
    }
    return escaped;
}

// the value of a command that takes one parameter, without the escaping
inline wxString Single(const wxString& parameters) {
    const wxArrayString values = wxSplit(parameters, ',');
    return values.size() == 1 ? values[0] : parameters;
}

// "command,parameters": the parameters are kept as they are written, for the command to split up when it runs
inline std::pair<wxString, wxString> SplitCommand(const wxString& commandAndParameters) {
    return { commandAndParameters.BeforeFirst(','), commandAndParameters.AfterFirst(',') };
}

// "command|parameters", as sent at the end of a step: the parameters may hold a | of their own
inline std::pair<wxString, wxString> SplitAction(const wxString& action) {
    return { action.BeforeFirst('|'), action.AfterFirst('|') };
}

} // namespace CommandParameters
