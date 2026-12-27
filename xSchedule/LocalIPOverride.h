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

#include <map>
#include <string>

class Controller;
class Output;
class OutputManager;

// The Local IP chosen in Options replaces the local IPs set in xLights, for every controller. The replaced ones are kept
// here, so clearing the option puts them back without loading the controllers again: the pinger points to the
// controllers, and the frame buffer has room for their channels only.
class LocalIPOverride {
    bool _active = false;
    std::string _global;
    std::map<const Controller*, std::string> _controllers;
    std::map<const Output*, std::string> _outputs; // not always the controller's: loading doesn't pass it on

public:
    // a blank ip puts back the local IPs from xLights
    void Set(OutputManager& outputManager, const std::string& ip);
};
