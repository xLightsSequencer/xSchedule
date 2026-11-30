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

// Holidays a schedule's start or end date can follow. The ids are stored in show files and must
// never change; the names are only for display.

#include <wx/datetime.h>

#include <string>
#include <utility>
#include <vector>

namespace Holidays {

struct Holiday {
    std::string id;
    std::string name;
    std::string countries; // codes of the countries that keep it, space separated; empty for everywhere
};

const std::vector<Holiday>& All();

// The holiday's date in the given year (time 00:00), or an invalid date for an unknown id.
wxDateTime DateFor(const std::string& id, int year);
// The display name, or the id itself for an unknown id.
std::string NameFor(const std::string& id);

// (code, name) of the countries the holidays cover
const std::vector<std::pair<std::string, std::string>>& Countries();
// the code for a country as the city list names it ("United Kingdom" -> "GB"), or "" for one not covered
std::string CountryCode(const std::string& countryName);
std::string CountryName(const std::string& code);
// the code of the country a listed city (City.cpp) is in, or "" when unknown or not covered
std::string CountryForCity(const std::string& city);
// The country whose holidays to offer for a HolidayCountry option: "" (automatic) uses the city's country,
// "all" gives "" (every country), anything else is a country code.
std::string ResolveCountry(const std::string& option, const std::string& city);

// the country whose holidays are offered; "" offers every country's
void SetCountry(const std::string& code);
const std::string& GetCountry();
bool IsShown(const Holiday& holiday);

} // namespace Holidays
