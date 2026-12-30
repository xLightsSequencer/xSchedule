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

#include "SyncManager.h"

#include <wx/arrstr.h>

#include <map>
#include <optional>
#include <string>

// The modes of the command "Set mode", such as Master_FPPUnicast|Test (see API Documentation.txt)

namespace CommandModes {

struct Modes {
    int mode = (int)SYNCMODE::STANDALONE;
    REMOTEMODE remote = REMOTEMODE::DISABLED;
    bool test = false;
};

// Nothing if one of the modes doesn't exist, which is then in unknown: a wrong command changes nothing.
inline std::optional<Modes> Parse(const std::string& parameters, std::string& unknown) {
    static const std::map<std::string, SYNCMODE> masters = {
        { "master_fppunicast", SYNCMODE::FPPUNICASTMASTER },
        { "master_fppunicastcsv", SYNCMODE::FPPUNICASTCSVMASTER },
        { "master_artnet", SYNCMODE::ARTNETMASTER },
        { "master_fppbroadcast", SYNCMODE::FPPBROADCASTMASTER },
        { "master_midi", SYNCMODE::MIDIMASTER },
        { "master_osc", SYNCMODE::OSCMASTER }
    };
    static const std::map<std::string, REMOTEMODE> remotes = {
        { "remote_fppunicast", REMOTEMODE::FPPSLAVE },
        { "remote_artnet", REMOTEMODE::ARTNETSLAVE },
        { "remote_fppbroadcast", REMOTEMODE::FPPSLAVE },
        { "remote_fpp", REMOTEMODE::FPPSLAVE },
        { "remote_fppcsv", REMOTEMODE::FPPCSVSLAVE },
        { "remote_midi", REMOTEMODE::MIDISLAVE },
        { "remote_smpte", REMOTEMODE::SMPTESLAVE },
        { "remote_osc", REMOTEMODE::OSCSLAVE }
    };

    Modes res;
    for (const auto& it : wxSplit(parameters, '|')) {
        const std::string name = it.Lower().Trim().Trim(false).ToStdString();
        if (const auto master = masters.find(name); master != masters.end()) {
            res.mode |= (int)master->second;
        } else if (const auto remote = remotes.find(name); remote != remotes.end()) {
            res.remote = remote->second;
        } else if (name == "test") {
            res.test = true;
        } else if (name != "standalone") {
            unknown = name;
            return std::nullopt;
        }
    }
    return res;
}

} // namespace CommandModes
