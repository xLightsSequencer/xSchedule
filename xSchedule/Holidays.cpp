/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "Holidays.h"
#include "City.h"

#include <mutex>

namespace Holidays {

namespace {

enum class Rule {
    Fixed,      // month/day
    NthWeekday, // the nth weekday of the month; n = -1 is the last one
    OnOrBefore, // the weekday on or before month/day
    Easter      // Easter Sunday
};

// how a holiday's date is worked out each year: the rule, then offset days added
struct Definition {
    Holiday holiday;
    Rule rule;
    wxDateTime::Month month = wxDateTime::Inv_Month;
    int day = 0;
    wxDateTime::WeekDay weekday = wxDateTime::Inv_WeekDay;
    int n = 0;
    int offset = 0;
};

Definition Fixed(const char* id, const char* name, const char* countries, wxDateTime::Month month, int day) {
    return { { id, name, countries }, Rule::Fixed, month, day };
}

Definition Nth(const char* id, const char* name, const char* countries, wxDateTime::Month month, wxDateTime::WeekDay weekday, int n) {
    return { { id, name, countries }, Rule::NthWeekday, month, 0, weekday, n };
}

Definition OnOrBefore(const char* id, const char* name, const char* countries, wxDateTime::Month month, int day, wxDateTime::WeekDay weekday, int offset = 0) {
    return { { id, name, countries }, Rule::OnOrBefore, month, day, weekday, 0, offset };
}

Definition EasterPlus(const char* id, const char* name, const char* countries, int offset) {
    return { { id, name, countries }, Rule::Easter, wxDateTime::Inv_Month, 0, wxDateTime::Inv_WeekDay, 0, offset };
}

using wxDT = wxDateTime;

// in calendar order; ids are stored in show files so must never change
const std::vector<Definition>& Definitions() {
    static const std::vector<Definition> defs = {
        Fixed("newyearsday", "New Year's Day (Jan 1)", "", wxDT::Jan, 1),
        Fixed("epiphany", "Epiphany (Jan 6)", "", wxDT::Jan, 6),
        Nth("mlkday_us", "Martin Luther King Jr. Day (US, 3rd Mon in Jan)", "US", wxDT::Jan, wxDT::Mon, 3),
        Fixed("australiaday", "Australia Day (Jan 26)", "AU", wxDT::Jan, 26),
        Fixed("waitangiday", "Waitangi Day (NZ, Feb 6)", "NZ", wxDT::Feb, 6),
        Fixed("valentines", "Valentine's Day (Feb 14)", "", wxDT::Feb, 14),
        Nth("familyday_ca", "Family Day (Canada, 3rd Mon in Feb)", "CA", wxDT::Feb, wxDT::Mon, 3),
        Nth("presidentsday_us", "Presidents' Day (US, 3rd Mon in Feb)", "US", wxDT::Feb, wxDT::Mon, 3),
        Fixed("stpatricks", "St. Patrick's Day (Mar 17)", "", wxDT::Mar, 17),
        EasterPlus("mothering_uk", "Mothering Sunday (UK, Ireland, 3 weeks before Easter)", "GB IE", -21),
        EasterPlus("goodfriday", "Good Friday", "CA GB IE AU NZ DE ZA", -2),
        EasterPlus("easter", "Easter Sunday", "", 0),
        EasterPlus("eastermonday", "Easter Monday", "CA GB IE AU NZ DE FR BE", 1),
        Fixed("anzacday", "Anzac Day (Australia, NZ, Apr 25)", "AU NZ", wxDT::Apr, 25),
        Fixed("freedomday_za", "Freedom Day (South Africa, Apr 27)", "ZA", wxDT::Apr, 27),
        Nth("earlymay", "Early May bank holiday (UK, Ireland, 1st Mon in May)", "GB IE", wxDT::May, wxDT::Mon, 1),
        Nth("mothersday_us", "Mother's Day (2nd Sun in May)", "US CA AU NZ DE BE ZA", wxDT::May, wxDT::Sun, 2),
        EasterPlus("ascension", "Ascension Day (Easter + 39 days)", "DE FR BE", 39),
        OnOrBefore("victoriaday_ca", "Victoria Day (Canada, Mon before May 25)", "CA", wxDT::May, 24, wxDT::Mon),
        Nth("memorialday_us", "Memorial Day (US, last Mon in May)", "US", wxDT::May, wxDT::Mon, -1),
        Nth("springbank_uk", "Spring bank holiday (UK, last Mon in May)", "GB", wxDT::May, wxDT::Mon, -1),
        EasterPlus("whitsunday", "Whit Sunday (Pentecost)", "DE FR BE", 49),
        EasterPlus("whitmonday", "Whit Monday", "DE FR BE", 50),
        Nth("junebank_ie", "June bank holiday (Ireland, 1st Mon in Jun)", "IE", wxDT::Jun, wxDT::Mon, 1),
        Nth("kingsbirthday_au", "King's Birthday (Australia, 2nd Mon in Jun)", "AU", wxDT::Jun, wxDT::Mon, 2),
        Nth("fathersday_us", "Father's Day (3rd Sun in Jun)", "US CA GB IE FR ZA", wxDT::Jun, wxDT::Sun, 3),
        Fixed("juneteenth_us", "Juneteenth (US, Jun 19)", "US", wxDT::Jun, 19),
        Fixed("canadaday", "Canada Day (Jul 1)", "CA", wxDT::Jul, 1),
        Fixed("independenceday_us", "Independence Day (US, Jul 4)", "US", wxDT::Jul, 4),
        Fixed("bastilleday", "Bastille Day (France, Jul 14)", "FR", wxDT::Jul, 14),
        Fixed("nationalday_be", "Belgian National Day (Jul 21)", "BE", wxDT::Jul, 21),
        Nth("civicholiday_ca", "Civic Holiday (Canada, 1st Mon in Aug)", "CA", wxDT::Aug, wxDT::Mon, 1),
        Nth("augustbank_ie", "August bank holiday (Ireland, 1st Mon in Aug)", "IE", wxDT::Aug, wxDT::Mon, 1),
        Nth("summerbank_uk", "Summer bank holiday (UK, last Mon in Aug)", "GB", wxDT::Aug, wxDT::Mon, -1),
        Nth("laborday_us", "Labor Day (1st Mon in Sep)", "US CA", wxDT::Sep, wxDT::Mon, 1),
        Nth("fathersday_au", "Father's Day (Australia, NZ, 1st Sun in Sep)", "AU NZ", wxDT::Sep, wxDT::Sun, 1),
        Fixed("heritageday_za", "Heritage Day (South Africa, Sep 24)", "ZA", wxDT::Sep, 24),
        Fixed("germanunity", "German Unity Day (Oct 3)", "DE", wxDT::Oct, 3),
        Nth("thanksgiving_ca", "Thanksgiving (Canada, 2nd Mon in Oct)", "CA", wxDT::Oct, wxDT::Mon, 2),
        Nth("columbusday_us", "Columbus Day (US, 2nd Mon in Oct)", "US", wxDT::Oct, wxDT::Mon, 2),
        Nth("labourday_nz", "Labour Day (NZ, 4th Mon in Oct)", "NZ", wxDT::Oct, wxDT::Mon, 4),
        Nth("octoberbank_ie", "October bank holiday (Ireland, last Mon in Oct)", "IE", wxDT::Oct, wxDT::Mon, -1),
        Fixed("halloween", "Halloween (Oct 31)", "", wxDT::Oct, 31),
        Fixed("bonfirenight", "Bonfire Night (UK, NZ, Nov 5)", "GB NZ", wxDT::Nov, 5),
        Nth("remembrancesunday_uk", "Remembrance Sunday (UK, 2nd Sun in Nov)", "GB", wxDT::Nov, wxDT::Sun, 2),
        Fixed("veteransday_us", "Veterans Day (US, Nov 11)", "US", wxDT::Nov, 11),
        Fixed("remembranceday", "Remembrance Day (Nov 11)", "CA GB AU NZ", wxDT::Nov, 11),
        Fixed("armisticeday", "Armistice Day (France, Belgium, Nov 11)", "FR BE", wxDT::Nov, 11),
        Fixed("stmartin", "St. Martin's Day (Germany, Belgium, Nov 11)", "DE BE", wxDT::Nov, 11),
        Nth("thanksgiving_us", "Thanksgiving (US, 4th Thu in Nov)", "US", wxDT::Nov, wxDT::Thu, 4),
        // the fourth Sunday of Advent is the last Sunday on or before Christmas Eve
        OnOrBefore("advent1", "First Sunday of Advent", "", wxDT::Dec, 24, wxDT::Sun, -21),
        Fixed("stnicholas", "St. Nicholas Day (Germany, Belgium, Dec 6)", "DE BE", wxDT::Dec, 6),
        Fixed("reconciliationday_za", "Day of Reconciliation (South Africa, Dec 16)", "ZA", wxDT::Dec, 16),
        Fixed("christmaseve", "Christmas Eve (Dec 24)", "", wxDT::Dec, 24),
        Fixed("christmas", "Christmas Day (Dec 25)", "", wxDT::Dec, 25),
        Fixed("boxingday", "Boxing Day / St. Stephen's Day (Dec 26)", "CA GB IE AU NZ ZA DE BE", wxDT::Dec, 26),
        Fixed("newyearseve", "New Year's Eve (Dec 31)", "", wxDT::Dec, 31),
    };
    return defs;
}

// Gregorian Easter Sunday (anonymous Gregorian algorithm)
wxDateTime EasterSunday(int year) {
    const int a = year % 19;
    const int b = year / 100;
    const int c = year % 100;
    const int d = b / 4;
    const int e = b % 4;
    const int f = (b + 8) / 25;
    const int g = (b - f + 1) / 3;
    const int h = (19 * a + b - d - g + 15) % 30;
    const int i = c / 4;
    const int k = c % 4;
    const int l = (32 + 2 * e + 2 * i - h - k) % 7;
    const int m = (a + 11 * h + 22 * l) / 451;
    const int month = (h + l - 7 * m + 114) / 31; // 3 = March, 4 = April
    const int day = ((h + l - 7 * m + 114) % 31) + 1;
    return wxDateTime((wxDateTime::wxDateTime_t)day, (wxDateTime::Month)(month - 1), year);
}

wxDateTime Resolve(const Definition& def, int year) {
    wxDateTime d;
    switch (def.rule) {
    case Rule::Fixed:
        d = wxDateTime((wxDateTime::wxDateTime_t)def.day, def.month, year);
        break;
    case Rule::NthWeekday:
        d.SetToWeekDay(def.weekday, def.n, def.month, year);
        d = d.GetDateOnly();
        break;
    case Rule::OnOrBefore:
        d = wxDateTime((wxDateTime::wxDateTime_t)def.day, def.month, year);
        while (d.GetWeekDay() != def.weekday) {
            d -= wxDateSpan::Day();
        }
        break;
    case Rule::Easter:
        d = EasterSunday(year);
        break;
    }
    if (def.offset != 0) {
        d += wxDateSpan::Days(def.offset);
    }
    return d;
}

const Definition* Find(const std::string& id) {
    for (const auto& def : Definitions()) {
        if (def.holiday.id == id) return &def;
    }
    return nullptr;
}

// set from the options on the main thread, read by schedules that plugins can query from their own threads
std::mutex __countryLock;
std::string __country;

} // namespace

const std::vector<Holiday>& All() {
    static const std::vector<Holiday> holidays = [] {
        std::vector<Holiday> res;
        for (const auto& def : Definitions()) {
            res.push_back(def.holiday);
        }
        return res;
    }();
    return holidays;
}

wxDateTime DateFor(const std::string& id, int year) {
    const Definition* def = Find(id);
    if (def == nullptr || year < 1583 || year > 9999) return wxInvalidDateTime;
    return Resolve(*def, year);
}

std::string NameFor(const std::string& id) {
    const Definition* def = Find(id);
    return def == nullptr ? id : def->holiday.name;
}

const std::vector<std::pair<std::string, std::string>>& Countries() {
    static const std::vector<std::pair<std::string, std::string>> countries = {
        { "AU", "Australia" }, { "BE", "Belgium" }, { "CA", "Canada" }, { "FR", "France" }, { "DE", "Germany" },
        { "IE", "Ireland" }, { "NZ", "New Zealand" }, { "ZA", "South Africa" }, { "GB", "United Kingdom" }, { "US", "United States" },
    };
    return countries;
}

std::string CountryCode(const std::string& countryName) {
    for (const auto& c : Countries()) {
        if (c.second == countryName) return c.first;
    }
    return "";
}

std::string CountryName(const std::string& code) {
    for (const auto& c : Countries()) {
        if (c.first == code) return c.second;
    }
    return "";
}

std::string CountryForCity(const std::string& city) {
    const City* c = City::GetCity(city);
    return c == nullptr ? std::string() : CountryCode(c->_country);
}

std::string ResolveCountry(const std::string& option, const std::string& city) {
    if (option == "all") return "";
    if (option.empty()) return CountryForCity(city);
    return option;
}

void SetCountry(const std::string& code) {
    std::lock_guard<std::mutex> lock(__countryLock);
    __country = code;
}

std::string GetCountry() {
    std::lock_guard<std::mutex> lock(__countryLock);
    return __country;
}

bool IsShown(const Holiday& holiday) {
    const std::string country = GetCountry();
    if (country.empty() || holiday.countries.empty()) return true;
    return (" " + holiday.countries + " ").find(" " + country + " ") != std::string::npos;
}

} // namespace Holidays
