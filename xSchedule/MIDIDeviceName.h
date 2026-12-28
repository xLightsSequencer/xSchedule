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

#include <cstdlib>
#include <list>
#include <string>

// A MIDI device is saved as its name and its number, e.g. "Output USB MIDI [MMSystem] 2". The number changes when
// other devices are plugged in or out, so the name decides.
// Returns the number the saved device has among devices (named the same way) now, or -1 when it isn't there.
inline int FindMIDIDevice(const std::string& saved, const std::list<std::string>& devices) {
    auto name = [](const std::string& device) { return device.substr(0, device.rfind(' ')); };
    auto number = [](const std::string& device) { return (int)std::strtol(device.substr(device.rfind(' ') + 1).c_str(), nullptr, 10); };

    if (saved.empty()) return -1;

    // Windows, before 2026.08: a name with an accent was saved as nothing ("Output  [MMSystem] 2"), so only the
    // number is left to go by
    const bool nameless = saved.find("put  [") != std::string::npos;

    int found = -1;
    for (const auto& device : devices) {
        if (name(device) == name(saved) || nameless) {
            // of two devices with the same name take the one with the saved number, or the first when that is gone:
            // the names can't tell which of them it was
            if (number(device) == number(saved)) return number(device);
            if (found < 0 && !nameless) found = number(device);
        }
    }
    return found;
}
