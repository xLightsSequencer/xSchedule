#pragma once

/***************************************************************
 * This source file is part of xSchedule
 **************************************************************/

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include <wx/colour.h>
#include <wx/string.h>

// The rules of the main window that need no window, so the unit tests can check them.
namespace MainWindowRules {

// ---- the user buttons under the lists

// How many columns fit in width. widths are those of the buttons with their borders, in order; a grid gives each
// column the width of its widest button.
inline int ButtonColumns(const std::vector<int>& widths, int width)
{
    for (size_t columns = widths.size(); columns > 1; --columns) {
        std::vector<int> column(columns, 0);
        for (size_t i = 0; i < widths.size(); ++i) {
            column[i % columns] = std::max(column[i % columns], widths[i]);
        }
        int needed = 0;
        for (int c : column) needed += c;
        if (needed <= width) return (int)columns;
    }
    return 1;
}

inline int ButtonRows(size_t buttons, int columns)
{
    return columns < 1 ? 0 : (int)((buttons + columns - 1) / columns);
}

// How many rows show at once, the others are scrolled to: as many as fit in room, but never fewer than least.
inline int VisibleButtonRows(int rows, int rowHeight, int room, int least = 2)
{
    const int fit = rowHeight < 1 ? rows : room / rowHeight;
    return std::min(rows, std::max(fit, least));
}

// ---- the coloured rows of the tree and the lists

const wxColour ROW_PLAYING(146, 244, 155);
const wxColour ROW_WAITING(244, 241, 146);
const wxColour ROW_STOPPED(0xe7, 0x74, 0x71);
const wxColour ROW_NO_AUDIO(244, 146, 155);

// The fills are light, for black text. Dark mode has white text, so it gets a darker shade of the same colour.
inline wxColour RowFill(const wxColour& light, bool dark)
{
    return dark ? light.ChangeLightness(45) : light;
}

// ---- copies

// The name of a copy: "Main Show (copy)", then "Main Show (copy 2)". Buttons and commands find a playlist by its name,
// whatever the case, so no other one may have it.
inline std::string CopyName(const std::string& name, const std::vector<std::string>& taken)
{
    std::string base = name;
    if (const size_t p = base.rfind(" (copy"); p != std::string::npos && p > 0 && base.back() == ')') {
        const std::string number = base.substr(p + 6, base.size() - p - 7);
        if (number.empty() || (number[0] == ' ' && number.size() > 1 && number.find_first_not_of("0123456789", 1) == std::string::npos)) base = base.substr(0, p);
    }
    for (int i = 1;; ++i) {
        const std::string res = base + (i == 1 ? std::string(" (copy)") : " (copy " + std::to_string(i) + ")");
        if (std::none_of(taken.begin(), taken.end(), [&](const std::string& it) { return wxString(it).Lower() == wxString(res).Lower(); })) return res;
    }
}

// ---- words

inline std::string DeleteQuestion(bool isPlayList, const std::string& name, size_t schedules, bool playing = false)
{
    const std::string end = playing ? "?\n\nIt is playing now, and will be stopped." : "?";
    if (!isPlayList) return "Delete the schedule '" + name + "'" + end;
    std::string res = "Delete the playlist '" + name + "'";
    if (schedules == 1) res += " and its schedule";
    if (schedules > 1) res += " and its " + std::to_string(schedules) + " schedules";
    return res + end;
}

// manual: -1 automatic, 0 switched off, 1 switched on. Says what a click does: it goes from automatic to off, on and back.
inline std::string LightsTooltip(bool on, int manual)
{
    if (manual == 0) return "Lights: off, shows play dark. Click to switch them on.";
    if (manual == 1) return on ? "Lights: always on. Click for automatic." : "Lights: switched on, but nothing is sent now. Click for automatic.";
    return on ? "Lights: automatic, on now. Click to switch them off." : "Lights: automatic, off until a show plays. Click to keep them off.";
}

// What the command "Toggle output to lights" makes of manual. on: data goes out now. automatic: it would without a choice
// by hand. Goes back to automatic whenever that gives what was asked for, so that switching the lights on and off again
// doesn't keep the next show dark.
inline int LightsAfterToggle(bool on, bool automatic)
{
    if (on != automatic) return -1;
    return on ? 0 : 1;
}

// ---- the IPs to monitor

using MonitoredIP = std::pair<std::string, std::string>; // address, description

// the addresses that are no longer monitored as they were: removed, or changed
inline std::vector<std::string> IPsGone(const std::vector<MonitoredIP>& before, const std::vector<MonitoredIP>& after)
{
    std::vector<std::string> res;
    for (const auto& it : before) {
        if (std::find(after.begin(), after.end(), it) == after.end()) res.push_back(it.first);
    }
    return res;
}

}
