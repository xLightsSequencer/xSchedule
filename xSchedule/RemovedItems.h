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

#include <wx/xml/xml.h>

#include <string>
#include <vector>

// Where a show file still has PJLink items. That type no longer exists: an empty projector item takes their place.
inline std::vector<std::string> FindPJLinkItems(const wxXmlNode* show) {
    std::vector<std::string> res;
    for (const wxXmlNode* playlist = show->GetChildren(); playlist != nullptr; playlist = playlist->GetNext()) {
        if (playlist->GetName() != "PlayList") continue;
        for (const wxXmlNode* step = playlist->GetChildren(); step != nullptr; step = step->GetNext()) {
            if (step->GetName() != "PlayListStep") continue;
            for (const wxXmlNode* item = step->GetChildren(); item != nullptr; item = item->GetNext()) {
                if (item->GetName() != "PLIPJLink") continue;
                const std::string name = step->GetAttribute("Name", "").ToStdString();
                res.push_back("playlist '" + playlist->GetAttribute("Name", "").ToStdString() + "', " + (name.empty() ? "a step without a name" : "step '" + name + "'"));
            }
        }
    }
    return res;
}

// What to tell the user about them, or "" when there are none. It has to fit in the status bar: the log has them all.
inline std::string PJLinkNotice(const std::vector<std::string>& items) {
    if (items.empty()) return "";
    std::string res = "PJLink items no longer exist: set up the projector item in " + items.front();
    if (items.size() > 1) res += " and " + std::to_string(items.size() - 1) + " more (see the log)";
    return res + ".";
}
