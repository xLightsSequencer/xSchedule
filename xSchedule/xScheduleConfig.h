#pragma once

/***************************************************************
 * This source file is part of xSchedule
 **************************************************************/

#include <list>
#include <string>

// Reads a setting from xLights' own configuration (not xSchedule's).
//
// From 2026.xx xLights stores its settings in a JSON file (settings.json in the
// platform AppData dir) rather than in wxConfig. Settings are looked up there
// first, falling back to the legacy wxConfig("xLights") store for users still
// running an older xLights.
std::string ReadXLightsSetting(const std::string& key, const std::string& def = "");

// The media folders set up in xLights (its "MediaDir" setting, '|' separated), without duplicates.
std::list<std::string> GetXLightsMediaDirs();

// True when the two paths name the same folder. xLights writes show folders with forward slashes and they can
// differ from xSchedule's in a trailing separator (or case on Windows) and still be the same folder.
bool IsSameFolder(const std::string& a, const std::string& b);
