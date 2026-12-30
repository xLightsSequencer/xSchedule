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

#include <string>

class wxXmlNode;

// The start channel of an xLights model, in a form OutputManager::DecodeStartChannel() understands. xLights also lets a
// model start at another one ("@Tree:1") or after it (">Tree:1"): those are followed to a controller, universe or
// channel. root is the root of xlights_rgbeffects.xml. When it can't be worked out the start channel is returned as it
// is, and then DecodeStartChannel() gives 0.
std::string GetModelStartChannel(const wxXmlNode* root, const wxXmlNode* model);

// How many channels a model has, 0 for the kinds of models whose size isn't simply in the layout file
long GetModelChannels(const wxXmlNode* model);
