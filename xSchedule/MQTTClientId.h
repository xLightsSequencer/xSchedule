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

#include <cstdio>
#include <random>
#include <string>

// The client id for a new connection to an MQTT broker. A broker ends a connection when another one comes with the same
// id, and the ids that xSchedule fills in itself are the same everywhere. So those get 8 random characters at the end;
// with the longest one that makes 22, and every broker has to accept 23. An id that the user chose stays as it is.
inline std::string MQTTConnectionClientId(const std::string& clientId) {
    if (clientId != "xSchedule" && clientId != "xScheduleEvent") {
        return clientId;
    }
    char random[9];
    snprintf(random, sizeof(random), "%08x", (unsigned int)std::random_device{}());
    return clientId + random;
}
