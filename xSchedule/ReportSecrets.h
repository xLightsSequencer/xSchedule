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

#include <set>
#include <string>
#include <vector>

// Keeps saved passwords out of a crash report. What gives a secret away is its name (password, token, secret, api key)
// or its place (user:password@host), not a list of our settings, so one with such a name that is added later is found as
// well. It is replaced by HIDDEN, so the maintainers can still open the show. In doubt, a bit too much is hidden.
//
// This runs in the crash handler: no logging, no locks, none of the schedule's objects, and nothing is thrown.
namespace ReportSecrets {

constexpr const char* HIDDEN = "***";

// whether a setting or parameter with this name holds a secret: Password, api_key, X-Auth-Token
bool IsSecretName(const std::string& name);

// text (an address, a command line, a message, a line of the log) without its secrets. hidden collects them.
std::string HideInText(const std::string& text, std::set<std::string>* hidden = nullptr);

// One line of the log with an address, such as those CurlManager writes. The part after the ? goes completely, as a key
// there can have any name. It ends where CurlManager writes something after an address, or with the line.
std::string HideAddresses(const std::string& line);

// Puts copies of showFiles without secrets into reportDir, and hides the secrets in logFile, which is there already.
// Secrets found in showFiles are hidden in the log wherever they are. Returns the files that may go into the report:
// one for which this fails is in leftOut instead, and no longer in reportDir. The files in showDir are only read.
std::vector<std::string> PrepareFiles(const std::string& showDir, const std::vector<std::string>& showFiles, const std::string& reportDir,
                                      const std::string& logFile, std::vector<std::string>& leftOut) noexcept;

} // namespace ReportSecrets
