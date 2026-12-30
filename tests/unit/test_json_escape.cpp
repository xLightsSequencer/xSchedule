// Text from a request inside a JSON answer (issue #280).

#include <catch2/catch_test_macros.hpp>

#include "JSONEscape.h"

#include <nlohmann/json.hpp>

#include <string>

TEST_CASE("Any text can go into a JSON string", "[web]") {
    CHECK(JSONEscape("Main") == "Main");
    std::string all;
    for (char c = 1; c < 0x7F; ++c) all += c;
    all += "D\xC3\xA9";
    all += '\0';
    const std::string text = "{\"name\":\"" + JSONEscape(all) + "\"}";
    REQUIRE(nlohmann::json::accept(text));
    CHECK(nlohmann::json::parse(text)["name"].get<std::string>() == all);
}
