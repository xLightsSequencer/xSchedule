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
#include <list>
#include <cmath>
#include <optional>
#include <wx/datetime.h>

#include "../xlights/src-core/utils/UtilFunctions.h"
#include "../xlights/src-ui-wx/shared/utils/wxUtilities.h"

#include <log.h>

class wxXmlNode;

class City
{
    static std::list<City> _cities;

public:
    float _latitude;
    float _longitude;
    std::string _city;
    std::string _country;
    std::string _state;
    float _timeZone;

    City(std::string country, std::string city, std::string state, float latitude, float longitude, float timezone)
    {
        _latitude = latitude;
        _longitude = longitude;
        _city = city;
        _country = country;
        _state = state;
        _timeZone = timezone;
    }

    static void Test()
    {
        City* city = GetCity("Sydney");
        wxDateTime date = wxDateTime::Now();
        date.SetDay(1);
        date.SetMonth(wxDateTime::Jan);
        date.SetYear(2018);
        for (int m = 0; m < 12; m++)
        {
            date.SetMonth((wxDateTime::Month)m);
            wxDateTime sunrise = city->GetSunrise(date);
            wxDateTime sunset = city->GetSunset(date);
            spdlog::debug("Date {} Sunrise {:02d}:{:02d} Sunset {:02d}:{:02d}", date.FormatISODate().ToStdString(), sunrise.GetHour(), sunrise.GetMinute(), sunset.GetHour(), sunset.GetMinute());
        }
    }

    static City* GetCity(std::string city)
    {
        for (auto it = City::_cities.begin(); it != City::_cities.end(); ++it)
        {
            if (it->_city == city)
            {
                return &(*it);
            }
        }

        return nullptr;
    }

    static std::list<std::string> GetCities()
    {
        std::list<std::string> res;

        for (auto it = _cities.begin(); it != _cities.end(); ++it)
        {
            res.push_back(it->_city);
        }
        return res;
    }

    static bool GetCityLocation(std::string city, float& latitude, float& longitude)
    {
        for (auto it = City::_cities.begin(); it != City::_cities.end(); ++it)
        {
            if (it->_city == city)
            {
                latitude = it->_latitude;
                longitude = it->_longitude;
                return true;
            }
        }

        latitude = 0;
        longitude = 0;
        return false;
    }

    enum class SunEvent { Dawn, Sunrise, Sunset, Dusk };

    // Time of the event in UTC, in hours [0, 24), on the given day of the year. Dawn and dusk are civil twilight
    // (the sun 6 degrees below the horizon). When the sun doesn't get that high or low that day (polar day or night,
    // or a summer night that never gets dark enough for dusk) this gives solar noon or midnight instead.
    static double GetSunTimeUTC(double latitude, double longitude, int dayOfYear, SunEvent event);

    // Whether the sun stays above (true) or below (false) the event's height all day (polar day or night, or a summer
    // night that never gets dark enough for dusk); no value when it crosses it that day.
    static std::optional<bool> SunStaysAbove(double latitude, double longitude, int dayOfYear, SunEvent event);

    // This computer's offset from UTC in minutes at local noon on the date, so it follows daylight saving.
    static int GetUTCOffsetMinutes(const wxDateTime& date);

    // Local time of the event on the date (the date with the time of day set).
    static wxDateTime GetSunTime(double latitude, double longitude, const wxDateTime& date, SunEvent event);

    // The listed city closest to a location.
    static const City* GetNearestCity(double latitude, double longitude);

    wxDateTime GetSunrise(const wxDateTime& date) const
    {
        return GetSunTime(_latitude, _longitude, date, SunEvent::Sunrise);
    }

    wxDateTime GetSunset(const wxDateTime& date) const
    {
        return GetSunTime(_latitude, _longitude, date, SunEvent::Sunset);
    }

    static bool GetDefaultCityLocation(float timezone, float& latitude, float& longitude)
    {
        for (auto it = City::_cities.begin(); it != City::_cities.end(); ++it)
        {
            if (it->_timeZone == timezone)
            {
                latitude = it->_latitude;
                longitude = it->_longitude;
                return true;
            }
        }

        latitude = 0;
        longitude = 0;
        return false;
    }
};

// Where the show is, for sunrise, sunset, dawn and dusk: one of the listed cities, or a latitude and longitude the
// user entered. Saved in the show's Options; a custom location also saves the nearest city so older versions,
// which only read the city, get something close.
struct ShowLocation
{
    std::string city = "Sydney";
    bool custom = false;
    double latitude = 0;
    double longitude = 0;

    void Load(const wxXmlNode* node);
    void Save(wxXmlNode* node) const;

    // the latitude and longitude to use; false when the city isn't a listed one
    bool Resolve(double& lat, double& lon) const;
    // the listed city: the nearest one for a custom location
    std::string GetCity() const;

    static bool IsValid(double lat, double lon);
    // a coordinate as decimal degrees, without trailing zeros
    static std::string FormatCoordinate(double degrees);
    // decimal degrees in any locale: "40.7128" or "40,7128"
    static bool ParseCoordinate(const std::string& text, double& degrees);

    bool operator==(const ShowLocation& other) const = default;
};
