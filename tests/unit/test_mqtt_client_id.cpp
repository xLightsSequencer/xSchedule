// A broker ends a connection when another one comes with the same client id, so the ids xSchedule fills in itself must differ for every connection.

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <cctype>
#include <set>
#include <string>

#include "MQTTClientId.h"

TEST_CASE("MQTT connections with a default client id each get their own", "[mqtt]") {
    std::set<std::string> ids;
    for (const std::string id : { "xSchedule", "xScheduleEvent" }) {
        for (int i = 0; i < 20; ++i) {
            const std::string used = MQTTConnectionClientId(id);
            INFO(used);
            CHECK(ids.insert(used).second);
            CHECK(used.rfind(id, 0) == 0);
            // what every broker has to accept (MQTT 3.1.1, 3.1.3.1)
            CHECK(used.size() <= 23);
            CHECK(std::all_of(used.begin(), used.end(), [](unsigned char c) { return std::isalnum(c) != 0; }));
        }
    }
}

TEST_CASE("A client id that the user chose is used as it is", "[mqtt]") {
    for (const std::string id : { "", "porch", "xSchedule2", "xschedule", "a client id that is longer than 23 characters" }) {
        CHECK(MQTTConnectionClientId(id) == id);
    }
}
