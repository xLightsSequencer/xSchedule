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

// Maps the part of a request URI below a served directory onto a file inside that directory.
//
// rootDir     the absolute directory being served
// requestPath the raw (still percent-encoded) URI path relative to rootDir, e.g. "/js/core.js?x=1"
//
// Returns the absolute path (UTF-8) of the file, or "" when the request is malformed or names
// anything outside rootDir ("..", encoded "%2e%2e", backslashes, drive letters, the root itself).
// Whether the file exists is left to the caller.
std::string HttpResolvePath(const std::string& rootDir, const std::string& requestPath);

// Parses the query string of a request URI ("/xScheduleQuery?Query=GetPlayListSteps&Parameters=a%26b") into
// its parameters. The query is split at "&" and at the first "=" of each pair before the keys and values are
// percent-decoded, so an encoded "&" or "=" stays part of the value. A "+" is kept as is, a "%" not followed by
// two hex digits is kept literally, and pairs without "=" are ignored. Keys and values are UTF-8.
std::map<std::string, std::string> HttpParseQuery(const std::string& uri);
