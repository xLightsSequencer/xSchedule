/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "LocalIPOverride.h"

#include "../xlights/src-core/outputs/ControllerEthernet.h"
#include "../xlights/src-core/outputs/Output.h"
#include "../xlights/src-core/outputs/OutputManager.h"

void LocalIPOverride::Set(OutputManager& outputManager, const std::string& ip) {
    if (ip == "" && !_active) {
        return;
    }

    if (!_active) {
        _global = outputManager.GetGlobalForceLocalIP();
    }
    outputManager.SetGlobalForceLocalIP(ip == "" ? _global : ip);

    for (const auto& it : outputManager.GetControllers()) {
        auto* controller = dynamic_cast<ControllerEthernet*>(it);
        if (controller == nullptr) {
            continue;
        }
        if (ip == "") {
            controller->SetForceLocalIP(_controllers[controller]);
            for (const auto& output : controller->GetOutputs()) {
                output->SetForceLocalIP(_outputs[output]);
            }
        } else {
            if (!_active) {
                _controllers[controller] = controller->GetControllerForceLocalIP();
                for (const auto& output : controller->GetOutputs()) {
                    _outputs[output] = output->GetForceLocalIP();
                }
            }
            controller->SetForceLocalIP(""); // its own would go before the global one
        }
    }

    _active = ip != "";
    if (!_active) {
        _controllers.clear();
        _outputs.clear();
    }
}
