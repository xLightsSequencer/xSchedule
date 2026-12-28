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

#include "../xlights/src-core/outputs/ControllerSerial.h"
#include "../xlights/src-core/outputs/SerialOutput.h"

#include <algorithm>
#include <list>
#include <string>

// Checking the serial controllers from the main thread, where nothing may wait
namespace SerialPing {

// A serial port on an FPP is pinged over the network, which waits up to 2 seconds for an answer: only the pinger's
// threads may call Ping() on it. Any other serial port is checked on the main thread.
inline bool IsOverNetwork(const ControllerSerial* serial) {
    return serial != nullptr && serial->GetModel() == "FPP";
}

// Whether the pinger has an entry for it. Without an address there is nothing to ping, and an inactive controller
// isn't pinged: an entry for it would only keep an FPP remote with the same address from being pinged.
inline bool HasPinger(const ControllerSerial* serial) {
    return IsOverNetwork(serial) && serial->IsActive() && !serial->GetIP().empty();
}

// An FPP can be in the show as a network controller and with several serial ports. Each is pinged (they can go through
// different proxies), but Ping events count failures per address, so only the first pinger of an address tells them.
template<typename PINGER>
bool TellsPingEvents(const std::string& ip, const std::list<PINGER*>& pingers) {
    return std::none_of(pingers.begin(), pingers.end(), [&ip](const PINGER* it) { return !it->IsInactive() && it->GetIP() == ip; });
}

// Whether a port is open while output is on. Ping() opens the port itself when it isn't, which some ports take
// seconds to do.
inline Output::PINGSTATE WhileOutputOn(const ControllerSerial* serial) {
    auto output = serial->GetSerialOutput();
    bool open = output != nullptr && !serial->GetPort().empty() && serial->IsActive() && output->IsEnabled() && output->IsOk();
    return open ? Output::PINGSTATE::PING_OPEN : Output::PINGSTATE::PING_ALLFAILED;
}

} // namespace SerialPing
