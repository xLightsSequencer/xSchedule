// Holidays: the dates schedules can follow, and which country's are offered.

#include <catch2/catch_test_macros.hpp>

#include "Holidays.h"

#include <set>
#include <string>

namespace {
std::string On(const std::string& id, int year) {
    wxDateTime d = Holidays::DateFor(id, year);
    return d.IsValid() ? d.Format("%Y-%m-%d").ToStdString() : std::string("invalid");
}
} // namespace

TEST_CASE("Easter and the holidays that follow it", "[holidays]") {
    CHECK(On("easter", 2000) == "2000-04-23");
    CHECK(On("easter", 2008) == "2008-03-23");
    CHECK(On("easter", 2019) == "2019-04-21");
    CHECK(On("easter", 2024) == "2024-03-31");
    CHECK(On("easter", 2025) == "2025-04-20");
    CHECK(On("easter", 2026) == "2026-04-05");
    CHECK(On("easter", 2027) == "2027-03-28");
    CHECK(On("easter", 2038) == "2038-04-25");

    CHECK(On("goodfriday", 2025) == "2025-04-18");
    CHECK(On("eastermonday", 2025) == "2025-04-21");
    CHECK(On("mothering_uk", 2025) == "2025-03-30");
    CHECK(On("ascension", 2025) == "2025-05-29");
    CHECK(On("whitsunday", 2025) == "2025-06-08");
    CHECK(On("whitmonday", 2025) == "2025-06-09");
    CHECK(On("goodfriday", 2024) == "2024-03-29"); // Easter in March
}

TEST_CASE("Nth weekday holidays", "[holidays]") {
    CHECK(On("thanksgiving_us", 2024) == "2024-11-28");
    CHECK(On("thanksgiving_us", 2025) == "2025-11-27");
    CHECK(On("thanksgiving_us", 2026) == "2026-11-26");
    CHECK(On("thanksgiving_us", 2027) == "2027-11-25");
    CHECK(On("memorialday_us", 2024) == "2024-05-27"); // last Monday
    CHECK(On("memorialday_us", 2026) == "2026-05-25");
    CHECK(On("laborday_us", 2025) == "2025-09-01");
    CHECK(On("mothersday_us", 2025) == "2025-05-11");
    CHECK(On("thanksgiving_ca", 2025) == "2025-10-13");
    CHECK(On("summerbank_uk", 2025) == "2025-08-25");
}

TEST_CASE("Weekday on or before a date", "[holidays]") {
    // Victoria Day: the Monday before 25 May
    CHECK(On("victoriaday_ca", 2024) == "2024-05-20");
    CHECK(On("victoriaday_ca", 2025) == "2025-05-19");
    CHECK(On("victoriaday_ca", 2027) == "2027-05-24"); // 24 May is itself a Monday
    // first Sunday of Advent: four Sundays before Christmas
    CHECK(On("advent1", 2023) == "2023-12-03");
    CHECK(On("advent1", 2024) == "2024-12-01");
    CHECK(On("advent1", 2025) == "2025-11-30");
    CHECK(On("advent1", 2026) == "2026-11-29");
}

TEST_CASE("Fixed date holidays", "[holidays]") {
    CHECK(On("christmas", 2026) == "2026-12-25");
    CHECK(On("newyearsday", 2027) == "2027-01-01");
    CHECK(On("halloween", 2026) == "2026-10-31");
    CHECK(On("independenceday_us", 2026) == "2026-07-04");
}

TEST_CASE("Unknown holidays", "[holidays]") {
    CHECK_FALSE(Holidays::DateFor("nosuchday", 2026).IsValid());
    CHECK(Holidays::NameFor("nosuchday") == "nosuchday");
    CHECK(Holidays::NameFor("christmas") == "Christmas Day (Dec 25)");
}

TEST_CASE("Every holiday has a unique id and a date", "[holidays]") {
    std::set<std::string> ids;
    for (const auto& h : Holidays::All()) {
        CAPTURE(h.id);
        CHECK(ids.insert(h.id).second);
        CHECK_FALSE(h.name.empty());
        for (int year : { 2024, 2025, 2026, 2027, 2030 }) {
            wxDateTime d = Holidays::DateFor(h.id, year);
            REQUIRE(d.IsValid());
            CHECK(d.GetYear() == year);
            CHECK(d.GetHour() == 0);
            CHECK(d.GetMinute() == 0);
        }
        // every country tag is one we can offer
        std::string tags = h.countries + " ";
        for (size_t start = 0, sp; (sp = tags.find(' ', start)) != std::string::npos; start = sp + 1) {
            if (sp > start) CHECK_FALSE(Holidays::CountryName(tags.substr(start, sp - start)).empty());
        }
    }
    // ids stored in show files written by the first version must still resolve
    for (const char* id : { "newyearsday", "epiphany", "valentines", "stpatricks", "easter", "mothersday_us", "memorialday_us",
                            "fathersday_us", "canadaday", "independenceday_us", "laborday_us", "thanksgiving_ca", "halloween",
                            "veteransday_us", "thanksgiving_us", "christmaseve", "christmas", "boxingday", "newyearseve" }) {
        CAPTURE(id);
        CHECK(Holidays::DateFor(id, 2026).IsValid());
    }
}

TEST_CASE("Holiday country", "[holidays]") {
    CHECK(Holidays::CountryCode("United Kingdom") == "GB");
    CHECK(Holidays::CountryName("US") == "United States");
    CHECK(Holidays::CountryForCity("London") == "GB");
    CHECK(Holidays::CountryForCity("Sydney") == "AU");
    CHECK(Holidays::CountryForCity("Nowhere") == "");

    CHECK(Holidays::ResolveCountry("", "Chicago") == "US");  // automatic: the location's country
    CHECK(Holidays::ResolveCountry("", "Nowhere") == "");    // unknown location: every country
    CHECK(Holidays::ResolveCountry("all", "Chicago") == "");
    CHECK(Holidays::ResolveCountry("DE", "Chicago") == "DE");

    auto find = [](const std::string& id) {
        for (const auto& h : Holidays::All()) {
            if (h.id == id) return h;
        }
        FAIL("no holiday " << id);
        return Holidays::Holiday();
    };

    Holidays::SetCountry("US");
    CHECK(Holidays::IsShown(find("thanksgiving_us")));
    CHECK_FALSE(Holidays::IsShown(find("thanksgiving_ca")));
    CHECK(Holidays::IsShown(find("christmas"))); // everywhere
    CHECK(Holidays::IsShown(find("laborday_us"))); // US and Canada

    Holidays::SetCountry("CA");
    CHECK(Holidays::IsShown(find("laborday_us")));
    CHECK_FALSE(Holidays::IsShown(find("thanksgiving_us")));

    Holidays::SetCountry("");
    CHECK(Holidays::IsShown(find("thanksgiving_ca")));
    CHECK(Holidays::IsShown(find("anzacday")));
}
