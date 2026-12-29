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
inline std::string MIDIDeviceNamePart(const std::string& device) {
    return device.substr(0, device.rfind(' '));
}
inline int MIDIDeviceNumberPart(const std::string& device) {
    return (int)std::strtol(device.substr(device.rfind(' ') + 1).c_str(), nullptr, 10);
}

// Returns what the saved device is called among devices (named the same way) now, or "" when it isn't there.
inline std::string FindMIDIDeviceName(const std::string& saved, const std::list<std::string>& devices) {
    if (saved.empty()) return "";

    // Windows, before 2026.08: a name with an accent was saved as nothing ("Output  [MMSystem] 2"), so only the
    // number is left to go by
    const bool nameless = saved.find("put  [") != std::string::npos;

    std::string found;
    for (const auto& device : devices) {
        if (MIDIDeviceNamePart(device) == MIDIDeviceNamePart(saved) || nameless) {
            // of two devices with the same name take the one with the saved number, or the first when that is gone:
            // the names can't tell which of them it was
            if (MIDIDeviceNumberPart(device) == MIDIDeviceNumberPart(saved)) return device;
            if (found.empty() && !nameless) found = device;
        }
    }
    return found;
}

// Returns the number the saved device has among devices now, or -1 when it isn't there.
inline int FindMIDIDevice(const std::string& saved, const std::list<std::string>& devices) {
    const std::string device = FindMIDIDeviceName(saved, devices);
    return device.empty() ? -1 : MIDIDeviceNumberPart(device);
}

// The name to select in a list of devices: the one the saved device has now, or the saved one when it isn't there
inline std::string CurrentMIDIDeviceName(const std::string& saved, const std::list<std::string>& devices) {
    const std::string device = FindMIDIDeviceName(saved, devices);
    return device.empty() ? saved : device;
}
