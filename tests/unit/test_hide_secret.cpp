// The SMS plugin logs what its service answers without the password (issue #224).

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <string>

#include "xSMSDaemon/HideSecret.h"
#include "xSMSDaemon/SMSMessage.h"

TEST_CASE("Nothing is logged of an answer that repeats the address of Voip.ms", "[sms][hide_secret]") {
    // the password as it is, or in any encoding
    const std::string pw = GENERATE(as<std::string>{}, "Winter2026\\dx", "Winter2026\"dx", "Winter2026%5Cdx", "Winter2026%255Cdx", "Winter2026&quot;dx", "Winter2026\\u0022dx");
    const std::string name = GENERATE(as<std::string>{}, "api_password", "API_Password");

    const std::string page = HideSecret(" <html>https://voip.ms/api/v1/rest.php?api_username=me&" + name + "=" + pw + "&method=getSMS</html>", {});
    CHECK(page.find("Winter") == std::string::npos);
    CHECK(page.find("a web page of ") != std::string::npos); // the log still says that something else answered

    const std::string json = HideSecret("{\"url\":\"https://voip.ms/api/v1/rest.php?" + name + "=" + pw, {});
    CHECK(json.find("Winter") == std::string::npos);
    CHECK(json.find("an answer of ") != std::string::npos);
}

TEST_CASE("The secret is replaced in other answers", "[sms][hide_secret]") {
    const std::string pw = "S&a?b#c@d%41 +\"T";
    CHECK(HideSecret("<" + pw + "> and " + SMSUrlEncode(pw) + ".", { SMSUrlEncode(pw), pw }) == "<********> and ********.");
    // written in an address it holds itself
    CHECK(HideSecret("100%25", { SMSUrlEncode("%"), "%" }) == "100********");
}

TEST_CASE("A login is replaced as it is sent", "[sms][hide_secret]") {
    // the example of RFC 7617
    CHECK(BasicLogin("Aladdin", "open sesame") == "QWxhZGRpbjpvcGVuIHNlc2FtZQ==");
    CHECK(HideSecret("Authorization: Basic QWxhZGRpbjpvcGVuIHNlc2FtZQ==\nAladdin:open sesame", { BasicLogin("Aladdin", "open sesame"), "open sesame" }) ==
          "Authorization: Basic ********\nAladdin:********");
}

TEST_CASE("Ordinary answers are logged as they are", "[sms][hide_secret]") {
    const std::string answer = GENERATE(as<std::string>{}, "", "{\"status\":\"invalid_credentials\"}", "{\"status\":\"success\",\"sms\":[{\"message\":\"100% \\u0026 <b>\"}]}",
                                        "<html>502 Bad Gateway</html>", "Fr\xC3\xB6hliche \xF0\x9F\x8E\x84", std::string("a\0b", 3));
    CHECK(HideSecret(answer, { "SECRET-PW", BasicLogin("me", "SECRET-PW") }) == answer);
    CHECK(HideSecret(answer, { "" }) == answer);
}
