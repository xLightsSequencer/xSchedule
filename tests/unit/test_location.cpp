// Sun times and the show's location: sunrise, sunset, dawn and dusk, nearest city and saving the location.

#include <catch2/catch_test_macros.hpp>

#include "City.h"
#include "Holidays.h"

#include <wx/xml/xml.h>

#ifdef _WIN32
#include <windows.h>
#endif

#include <cmath>
#include <cstdlib>
#include <ctime>
#include <memory>
#include <string>

namespace {
// "hh:mm" UTC to minutes
int Mins(const char* hhmm) {
    return ((hhmm[0] - '0') * 10 + (hhmm[1] - '0')) * 60 + (hhmm[3] - '0') * 10 + (hhmm[4] - '0');
}

// minutes from b to a, the short way round midnight
int Diff(double aHours, int bMins) {
    int d = (int)std::lround(aHours * 60.0) - bMins;
    d = ((d % 1440) + 1440) % 1440;
    return d > 720 ? d - 1440 : d;
}

int DayOfYear(int day, int month, int year) {
    return wxDateTime(day, (wxDateTime::Month)(month - 1), year).GetDayOfYear();
}

using Sun = City::SunEvent;

#ifdef _WIN32
// The system time zone's offset from UTC, in minutes, at local noon on a date. On Windows
// a TZ variable doesn't give wx's local time conversion daylight saving, so the test
// checks against the zone the machine (and xSchedule's users) actually run in.
int SystemOffsetAtNoon(int year, int month, int day) {
    SYSTEMTIME local{};
    local.wYear = (WORD)year;
    local.wMonth = (WORD)month;
    local.wDay = (WORD)day;
    local.wHour = 12;
    SYSTEMTIME utc{};
    TzSpecificLocalTimeToSystemTime(nullptr, &local, &utc);
    FILETIME l, u;
    SystemTimeToFileTime(&local, &l);
    SystemTimeToFileTime(&utc, &u);
    const auto ticks = [](const FILETIME& f) { return (long long)(((unsigned long long)f.dwHighDateTime << 32) | f.dwLowDateTime); };
    return (int)((ticks(l) - ticks(u)) / (10000000LL * 60));
}
#else
// Sets the process time zone to US Eastern for a test, and puts it back after.
class TimeZoneGuard {
    std::string _old;
    bool _had = false;

    static void Set(const char* tz) {
        if (tz == nullptr) {
            unsetenv("TZ");
        } else {
            setenv("TZ", tz, 1);
        }
        tzset();
    }

public:
    TimeZoneGuard() {
        const char* old = std::getenv("TZ");
        _had = old != nullptr;
        if (_had) _old = old;
        Set("EST5EDT,M3.2.0,M11.1.0");
    }
    ~TimeZoneGuard() {
        Set(_had ? _old.c_str() : nullptr);
    }
};
#endif

std::unique_ptr<wxXmlNode> Options(std::initializer_list<std::pair<const char*, const char*>> attrs) {
    auto n = std::make_unique<wxXmlNode>(nullptr, wxXML_ELEMENT_NODE, "Options");
    for (const auto& [k, v] : attrs) {
        n->AddAttribute(k, v);
    }
    return n;
}
} // namespace

TEST_CASE("Sun times match published values", "[location][sun]") {
    // published times in UTC (USNO / NOAA solar calculator); the algorithm is good to a minute or two
    struct Case {
        const char* name;
        double latitude;
        double longitude;
        int day, month, year;
        const char* dawn;
        const char* sunrise;
        const char* sunset;
        const char* dusk;
    };
    const Case cases[] = {
        { "London midsummer", 51.5074, -0.1278, 21, 6, 2026, "02:55", "03:43", "20:22", "21:09" },
        { "New York midsummer", 40.7128, -74.0060, 21, 6, 2026, "08:52", "09:25", "00:31", "01:04" },
        { "New York midwinter", 40.7128, -74.0060, 21, 12, 2026, "11:46", "12:17", "21:32", "22:03" },
        { "Sydney midsummer", -33.8688, 151.2093, 21, 12, 2026, "18:11", "18:41", "09:05", "09:35" },
        { "Sydney midwinter", -33.8688, 151.2093, 21, 6, 2026, "20:32", "21:00", "06:54", "07:22" },
    };
    for (const auto& c : cases) {
        INFO(c.name);
        const int doy = DayOfYear(c.day, c.month, c.year);
        CHECK(std::abs(Diff(City::GetSunTimeUTC(c.latitude, c.longitude, doy, Sun::Dawn), Mins(c.dawn))) <= 2);
        CHECK(std::abs(Diff(City::GetSunTimeUTC(c.latitude, c.longitude, doy, Sun::Sunrise), Mins(c.sunrise))) <= 2);
        CHECK(std::abs(Diff(City::GetSunTimeUTC(c.latitude, c.longitude, doy, Sun::Sunset), Mins(c.sunset))) <= 2);
        CHECK(std::abs(Diff(City::GetSunTimeUTC(c.latitude, c.longitude, doy, Sun::Dusk), Mins(c.dusk))) <= 2);
    }
}

TEST_CASE("Dawn comes before sunrise and dusk after sunset", "[location][sun]") {
    // London: every event is on the same UTC day all year
    for (int month = 1; month <= 12; ++month) {
        INFO("month " << month);
        const int doy = DayOfYear(15, month, 2026);
        const double dawn = City::GetSunTimeUTC(51.5074, -0.1278, doy, Sun::Dawn);
        const double sunrise = City::GetSunTimeUTC(51.5074, -0.1278, doy, Sun::Sunrise);
        const double sunset = City::GetSunTimeUTC(51.5074, -0.1278, doy, Sun::Sunset);
        const double dusk = City::GetSunTimeUTC(51.5074, -0.1278, doy, Sun::Dusk);
        CHECK(dawn < sunrise);
        CHECK(sunrise < sunset);
        CHECK(sunset < dusk);
        // civil twilight lasts roughly half an hour to an hour at this latitude
        CHECK(sunrise - dawn > 0.4);
        CHECK(sunrise - dawn < 1.3);
        CHECK(dusk - sunset > 0.4);
        CHECK(dusk - sunset < 1.3);
    }
}

TEST_CASE("Polar day and night give solar noon or midnight", "[location][sun]") {
    // Tromso, 69.65N 18.96E: solar noon is about 10:43 UTC
    const double lat = 69.65;
    const double lon = 18.96;
    const int noon = Mins("10:43");
    const int midnight = Mins("22:43");

    SECTION("polar night: the sun never rises, so sunrise and sunset are solar noon") {
        const int doy = DayOfYear(21, 12, 2026);
        CHECK(std::abs(Diff(City::GetSunTimeUTC(lat, lon, doy, Sun::Sunrise), noon)) <= 5);
        CHECK(std::abs(Diff(City::GetSunTimeUTC(lat, lon, doy, Sun::Sunset), noon)) <= 5);
        // it still gets light enough for civil twilight
        CHECK(Diff(City::GetSunTimeUTC(lat, lon, doy, Sun::Dawn), noon) < -30);
        CHECK(Diff(City::GetSunTimeUTC(lat, lon, doy, Sun::Dusk), noon) > 30);
    }
    SECTION("midnight sun: the sun never sets, so every event is solar midnight") {
        const int doy = DayOfYear(21, 6, 2026);
        for (Sun e : { Sun::Dawn, Sun::Sunrise, Sun::Sunset, Sun::Dusk }) {
            CHECK(std::abs(Diff(City::GetSunTimeUTC(lat, lon, doy, e), midnight)) <= 5);
        }
    }
    SECTION("local times stay on the day, never hour 24") {
        for (int month = 1; month <= 12; ++month) {
            const wxDateTime date(15, (wxDateTime::Month)(month - 1), 2026, 9, 30);
            for (Sun e : { Sun::Dawn, Sun::Sunrise, Sun::Sunset, Sun::Dusk }) {
                for (double latitude : { 69.65, -77.85, 89.9 }) {
                    const wxDateTime t = City::GetSunTime(latitude, lon, date, e);
                    REQUIRE(t.IsValid());
                    CHECK(t.IsSameDate(date));
                    CHECK(t.GetHour() < 24);
                }
            }
        }
    }
}

TEST_CASE("Local sun times follow daylight saving", "[location][sun]") {
#ifdef _WIN32
    const int winter = SystemOffsetAtNoon(2026, 1, 15);
    const int summer = SystemOffsetAtNoon(2026, 7, 15);
    CHECK(City::GetUTCOffsetMinutes(wxDateTime(15, wxDateTime::Jan, 2026)) == winter);
    CHECK(City::GetUTCOffsetMinutes(wxDateTime(15, wxDateTime::Jul, 2026)) == summer);
    if (winter != -5 * 60 || summer != -4 * 60) {
        SKIP("New York local times need the machine to be on US Eastern time");
    }
#else
    TimeZoneGuard eastern;

    CHECK(City::GetUTCOffsetMinutes(wxDateTime(15, wxDateTime::Jan, 2026)) == -5 * 60);
    CHECK(City::GetUTCOffsetMinutes(wxDateTime(15, wxDateTime::Jul, 2026)) == -4 * 60);
#endif

    // New York: 05:25 EDT sunrise and 20:31 EDT sunset at midsummer, 07:17 EST sunrise at midwinter
    auto closeTo = [](const wxDateTime& t, int hour, int minute) {
        return std::abs((t.GetHour() * 60 + t.GetMinute()) - (hour * 60 + minute)) <= 2;
    };
    const wxDateTime june(21, wxDateTime::Jun, 2026, 15, 0);
    const wxDateTime december(21, wxDateTime::Dec, 2026, 15, 0);
    CHECK(closeTo(City::GetSunTime(40.7128, -74.0060, june, Sun::Sunrise), 5, 25));
    CHECK(closeTo(City::GetSunTime(40.7128, -74.0060, june, Sun::Sunset), 20, 31));
    CHECK(closeTo(City::GetSunTime(40.7128, -74.0060, december, Sun::Sunrise), 7, 17));
    CHECK(closeTo(City::GetSunTime(40.7128, -74.0060, december, Sun::Dawn), 6, 46));
}

TEST_CASE("Nearest listed city", "[location]") {
    REQUIRE(City::GetNearestCity(51.48, 0.0) != nullptr);
    CHECK(City::GetNearestCity(51.48, 0.0)->_city == "London");          // Greenwich
    CHECK(City::GetNearestCity(40.73, -73.99)->_city == "New York");
    CHECK(City::GetNearestCity(-33.75, 150.69)->_city == "Sydney");      // Penrith
    CHECK(City::GetNearestCity(-41.29, 174.78)->_city == "Auckland");    // Wellington
    CHECK(City::GetNearestCity(64.15, -21.94)->_city == "Glasgow");      // Reykjavik
    // across the date line: Fiji is nearer Auckland than anywhere in America
    CHECK(City::GetNearestCity(-18.14, 178.44)->_city == "Auckland");

    // holidays for a custom location come from the nearest city's country
    CHECK(Holidays::CountryForCity(City::GetNearestCity(53.35, -6.26)->_city) == "GB");  // Dublin: Belfast
    CHECK(Holidays::CountryForCity(City::GetNearestCity(48.21, 16.37)->_city) == "DE");  // Vienna: Munich
}

TEST_CASE("Location in the show file", "[location]") {
    SECTION("a file from before custom locations") {
        auto n = Options({ { "City", "London" } });
        ShowLocation l;
        l.Load(n.get());
        CHECK_FALSE(l.custom);
        CHECK(l.city == "London");
        double lat = 0;
        double lon = 0;
        CHECK(l.Resolve(lat, lon));
        CHECK(std::abs(lat - 51.514125) < 1e-4);
        CHECK(std::abs(lon - -0.093689) < 1e-4);
    }
    SECTION("no city is Sydney; an unknown city has no location") {
        auto n = Options({});
        ShowLocation l;
        l.Load(n.get());
        CHECK(l.city == "Sydney");
        auto u = Options({ { "City", "Atlantis" } });
        l.Load(u.get());
        double lat = 0;
        double lon = 0;
        CHECK_FALSE(l.Resolve(lat, lon));
    }
    SECTION("a custom location saves the nearest city for older versions") {
        ShowLocation l;
        l.custom = true;
        l.latitude = 53.349805;
        l.longitude = -6.26031;
        wxXmlNode n(nullptr, wxXML_ELEMENT_NODE, "Options");
        l.Save(&n);
        CHECK(n.GetAttribute("City") == "Belfast");
        CHECK(n.GetAttribute("Latitude") == "53.349805");
        CHECK(n.GetAttribute("Longitude") == "-6.26031");

        ShowLocation back;
        back.Load(&n);
        CHECK(back.custom);
        CHECK(back.city == "Belfast");
        CHECK(std::abs(back.latitude - l.latitude) < 1e-6);
        CHECK(std::abs(back.longitude - l.longitude) < 1e-6);
        double lat = 0;
        double lon = 0;
        CHECK(back.Resolve(lat, lon));
        CHECK(lat == back.latitude);
        CHECK(back.GetCity() == "Belfast");
    }
    SECTION("a listed city saves no coordinates") {
        ShowLocation l;
        l.city = "Berlin";
        wxXmlNode n(nullptr, wxXML_ELEMENT_NODE, "Options");
        l.Save(&n);
        CHECK(n.GetAttribute("City") == "Berlin");
        CHECK_FALSE(n.HasAttribute("Latitude"));
        CHECK_FALSE(n.HasAttribute("Longitude"));
    }
    SECTION("coordinates out of range, or half missing, are ignored") {
        const std::pair<const char*, const char*> bad[] = { { "95", "2" }, { "48.8", "-181" }, { "48.8", nullptr }, { "north", "2" } };
        for (const auto& [lat, lon] : bad) {
            auto n = Options({ { "City", "Paris" }, { "Latitude", lat } });
            if (lon != nullptr) n->AddAttribute("Longitude", lon);
            ShowLocation l;
            l.Load(n.get());
            CHECK_FALSE(l.custom);
            CHECK(l.city == "Paris");
        }
    }
}

TEST_CASE("Coordinates as typed", "[location]") {
    double d = 0;
    CHECK(ShowLocation::ParseCoordinate("40.7128", d));
    CHECK(d == 40.7128);
    CHECK(ShowLocation::ParseCoordinate(" -74,0060 ", d));  // a comma for the decimal point
    CHECK(d == -74.006);
    CHECK_FALSE(ShowLocation::ParseCoordinate("", d));
    CHECK_FALSE(ShowLocation::ParseCoordinate("40.7N", d));
    CHECK_FALSE(ShowLocation::ParseCoordinate("nan", d));

    CHECK(ShowLocation::IsValid(-90, 180));
    CHECK_FALSE(ShowLocation::IsValid(90.5, 0));
    CHECK_FALSE(ShowLocation::IsValid(0, -180.5));

    CHECK(ShowLocation::FormatCoordinate(40.0) == "40");
    CHECK(ShowLocation::FormatCoordinate(-74.006) == "-74.006");
    CHECK(ShowLocation::FormatCoordinate(-0.0000001) == "0");
}
