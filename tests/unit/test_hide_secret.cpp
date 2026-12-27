// The SMS plugin's password is taken out of an answer of the SMS service before that is logged (issue #224).

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <nlohmann/json.hpp>

#include <string>

#include "xSMSDaemon/HideSecret.h"
#include "xSMSDaemon/SMSMessage.h"

namespace {
const std::string MASK = "********";
const std::string ADDRESS = "https://voip.ms/api/v1/rest.php?api_username=me&api_password=";
const std::string SPECIAL = "S&a?b#c@d%41 +\"<'/\\~T"; // "%41" is typed like this, it is not an A

std::string Hide(const std::string& written, const std::string& secret) {
    return HideSecret(ADDRESS + written + "&method=getSMS", secret);
}
const std::string HIDDEN = ADDRESS + MASK + "&method=getSMS";
}

TEST_CASE("The password is hidden in an answer that repeats the address", "[sms][hide_secret]") {
    CHECK(Hide("SECRET-PW", "SECRET-PW") == HIDDEN);
    CHECK(Hide(SMSUrlEncode(SPECIAL), SPECIAL) == HIDDEN);
    CHECK(HideSecret("SECRET", "SECRET") == MASK);
    CHECK(HideSecret("a SECRET, b SECRET, c secret", "SECRET") == "a " + MASK + ", b " + MASK + ", c secret");
}

TEST_CASE("The password is hidden however it is written", "[sms][hide_secret]") {
    CHECK(Hide(SPECIAL, SPECIAL) == HIDDEN); // as typed
    CHECK(Hide("S%26a%3fb%23c%40d%2541%20%2b%22%3c%27%2f%5c%7eT", SPECIAL) == HIDDEN); // lower case
    CHECK(Hide("S%26a%3Fb%23c%40d%2541+%2B%22%3C%27%2F%5C~T", SPECIAL) == HIDDEN); // + for a space
    CHECK(Hide("S%26a?b%23c@d%2541%20+%22%3C'/%5C~T", SPECIAL) == HIDDEN); // only what has to be encoded
    CHECK(Hide("%53ECRET", "SECRET") == HIDDEN); // also what doesn't
    CHECK(Hide("S&amp;a?b#c@d%41 +&quot;&lt;&#039;/\\~T", SPECIAL) == HIDDEN); // HTML
    CHECK(Hide("S&#38;a?b#c@d%41 +&#x22;&#x3C;&apos;/\\~T", SPECIAL) == HIDDEN);
    CHECK(Hide("S&a?b#c@d%41 +\\\"<'\\/\\\\~T", SPECIAL) == HIDDEN); // JSON
    CHECK(Hide("S\\u0026a?b#c@d%41 +\\u0022\\u003c\\u0027\\/\\u005C~T", SPECIAL) == HIDDEN);
    CHECK(Hide("S!!u!!0026a", "S&a") == HIDDEN); // as SMSService::ProtectUnicodeEscapes leaves it
}

TEST_CASE("The password is hidden in an address inside another one or in a page", "[sms][hide_secret]") {
    const std::string twice = SMSUrlEncode(SMSUrlEncode(SPECIAL));
    CHECK(Hide(twice, SPECIAL) == HIDDEN);
    CHECK(Hide(SMSUrlEncode(twice), SPECIAL) == HIDDEN);
    CHECK(Hide("S&amp;amp;a", "S&a") == HIDDEN);

    // a JSON answer with a page in it
    const std::string page = "<a href=\"" + ADDRESS + "S&amp;a&quot;b\">";
    CHECK(HideSecret(nlohmann::json(page).dump(), "S&a\"b").find("S&amp;a") == std::string::npos);
}

TEST_CASE("A password with letters outside ASCII is hidden", "[sms][hide_secret]") {
    const std::string pw = "caf\xC3\xA9-\xF0\x9F\x8E\x84";
    CHECK(Hide(pw, pw) == HIDDEN);
    CHECK(Hide(SMSUrlEncode(pw), pw) == HIDDEN);
    CHECK(Hide("caf\\u00e9-\\uD83C\\uDF84", pw) == HIDDEN);
    CHECK(Hide("caf&#233;-&#x1F384;", pw) == HIDDEN);
}

TEST_CASE("Nothing else in an answer changes", "[sms][hide_secret]") {
    const std::string answer = GENERATE(as<std::string>{},
        "", "{\"status\":\"invalid_credentials\"}", "100% sure & \\ok\\ + %zz %4 &#; &#x; &#xD800; &#99999999999; &bogus; \\u12 \\uD83C\\u0041 \\",
        "%", "&", "\\", "\\u", "&#", "%41%", std::string("a\0b", 3));
    CHECK(HideSecret(answer, "") == answer);
    CHECK(HideSecret(answer, "SECRET-PW") == answer);
}
