/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "ModelStartChannel.h"
#include "MatrixMapper.h"
#include "RGBEffects.h"

#include <wx/xml/xml.h>

#include <algorithm>
#include <cstdint>
#include <cstdlib>

namespace {

const wxXmlNode* FindModel(const wxXmlNode* root, const std::string& name) {
    if (root == nullptr) return nullptr;
    for (const wxXmlNode* n = root->GetChildren(); n != nullptr; n = n->GetNext()) {
        if (n->GetName() != "models") continue;
        for (const wxXmlNode* m = n->GetChildren(); m != nullptr; m = m->GetNext()) {
            if (m->GetName() == "model" && m->GetAttribute("name") == name) return m;
        }
    }
    return nullptr;
}

// Channels of one node, or of a whole string that shows one colour. The same rules as xLights' Model::GetNodeChannelCount.
long GetNodeChannels(const std::string& stringType) {
    if (stringType.rfind("Single Color", 0) == 0 || stringType.rfind("Strobes", 0) == 0 || stringType == "Node Single Color") return 1;
    if (stringType == "RGBWW Nodes") return 5;
    if (stringType == "4 Channel RGBW" || stringType == "4 Channel WRGB") return 4;
    if (stringType.size() > 3 && (stringType[0] == 'W' || stringType[3] == 'W')) return 4;
    return 3;
}

// The lights of a string all show one colour, so the string has the channels of a single node
bool IsSingleNode(const std::string& stringType) {
    return stringType != "Node Single Color" && stringType.find(" Nodes") == std::string::npos;
}

std::string Follow(const wxXmlNode* root, const wxXmlNode* model, int depth) {
    const std::string start = model->GetAttribute("StartChannel", "1").Trim().Trim(false).ToStdString();
    if (start.empty() || (start[0] != '@' && start[0] != '>' && start[0] != '<')) return start;

    // models that start at each other would go round for ever
    if (depth > 100) return "";

    const size_t colon = start.find(':');
    if (colon == std::string::npos) return "";
    const wxXmlNode* other = FindModel(root, wxString(start.substr(1, colon - 1)).Trim().Trim(false).ToStdString());
    if (other == nullptr) return "";

    long offset = std::strtol(start.c_str() + colon + 1, nullptr, 10) - 1;
    if (start[0] != '@') {
        // strings with start channels of their own don't have to follow each other
        const long channels = other->GetAttribute("Advanced", "0") == "1" ? 0 : GetModelChannels(other);
        if (channels < 1) return "";
        offset += channels;
    }

    // every form ends in a channel number: 5, 2:5, #3:5, #10.0.0.1:3:5 and !Controller:5
    const std::string base = Follow(root, other, depth + 1);
    if (base.empty()) return "";
    const size_t number = base.rfind(':') == std::string::npos ? 0 : base.rfind(':') + 1;
    const long channel = std::strtol(base.c_str() + number, nullptr, 10);
    if (channel < 1 || channel + offset < 1) return "";
    return base.substr(0, number) + std::to_string(channel + offset);
}

} // namespace

long GetModelChannels(const wxXmlNode* model) {
    auto number = [model](const char* name, const char* legacyName, long def) {
        wxString value;
        if ((!model->GetAttribute(name, &value) || value.empty()) && (!model->GetAttribute(legacyName, &value) || value.empty())) return def;
        return std::strtol(value.ToStdString().c_str(), nullptr, 10);
    };

    const std::string displayAs = model->GetAttribute("DisplayAs").ToStdString();
    const std::string stringType = model->GetAttribute("StringType", "RGB Nodes").ToStdString();
    if (stringType == "Superstring") return 0;

    long strings = 0;
    long nodes = 0;
    if (displayAs == "Custom") {
        // each node number is a node, also when the model is made of single colour lights
        long highest = 0;
        for (const auto& layer : MatrixMapper::ParseCustomModelDataFromXml(model)) {
            for (const auto& row : layer) {
                for (const int n : row) highest = std::max<long>(highest, n);
            }
        }
        return highest * GetNodeChannels(stringType);
    } else if (displayAs.rfind("Dmx", 0) == 0) {
        return std::max(0L, number("DmxChannelCount", "parm1", 0));
    } else if (displayAs == "Arches" && !IsSingleNode(stringType)) {
        strings = number("NumArches", "parm1", 1);
        nodes = number("NodesPerArch", "parm2", 1);
    } else if (displayAs == "Window Frame") {
        strings = 1;
        nodes = number("TopNodes", "parm1", 0) + 2 * number("SideNodes", "parm2", 0) + number("BottomNodes", "parm3", 0);
    } else if (displayAs == "Matrix" || displayAs == "Horiz Matrix" || displayAs == "Vert Matrix" || displayAs.rfind("Tree", 0) == 0 ||
               displayAs == "Sphere" || displayAs == "Star" || displayAs == "Circle" || displayAs == "Icicles" || displayAs == "Single Line" || displayAs == "Wreath") {
        strings = number("NumStrings", "parm1", 1);
        nodes = number("NodesPerString", "parm2", 0);
    }
    if (strings < 1 || nodes < 1) return 0;
    return strings * (IsSingleNode(stringType) ? 1 : nodes) * GetNodeChannels(stringType);
}

std::string GetModelStartChannel(const wxXmlNode* root, const wxXmlNode* model) {
    const std::string start = Follow(root, model, 0);
    return start.empty() ? model->GetAttribute("StartChannel", "1").ToStdString() : start;
}
