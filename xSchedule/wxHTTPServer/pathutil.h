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

// Maps the part of a request URI below a served directory onto a file inside that directory.
//
// rootDir     the absolute directory being served
// requestPath the raw (still percent-encoded) URI path relative to rootDir, e.g. "/js/core.js?x=1"
//
// Returns the absolute path (UTF-8) of the file, or "" when the request is malformed or names
// anything outside rootDir ("..", encoded "%2e%2e", backslashes, drive letters, the root itself).
// Whether the file exists is left to the caller.
std::string HttpResolvePath(const std::string& rootDir, const std::string& requestPath);
