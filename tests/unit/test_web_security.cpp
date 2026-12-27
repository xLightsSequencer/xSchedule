// Checks the web server uses to keep other sites and password guessers away from the API.

#include <catch2/catch_test_macros.hpp>

#include "wxHTTPServer/pathutil.h"

#include <chrono>
#include <string>

TEST_CASE("Requests without browser headers are not cross-site", "[web]") {
    CHECK_FALSE(HttpIsCrossSite("192.168.1.5", "", "", ""));
    CHECK_FALSE(HttpIsCrossSite("", "", "", ""));
}

TEST_CASE("A page from the same host is not cross-site", "[web]") {
    CHECK_FALSE(HttpIsCrossSite("192.168.1.5", "http://192.168.1.5", "", ""));
    CHECK_FALSE(HttpIsCrossSite("192.168.1.5:8080", "http://192.168.1.5:8080", "", ""));
    CHECK_FALSE(HttpIsCrossSite("Show-PC:80", "http://show-pc", "", ""));
    CHECK_FALSE(HttpIsCrossSite("192.168.1.5", "", "http://192.168.1.5/xScheduleWeb/index.html?x=1", ""));
    CHECK_FALSE(HttpIsCrossSite("[::1]:80", "http://[::1]", "", ""));
    CHECK_FALSE(HttpIsCrossSite("192.168.1.5", "http://192.168.1.5", "", "same-origin"));
}

TEST_CASE("Another port on the same host is allowed", "[web]") {
    CHECK_FALSE(HttpIsCrossSite("192.168.1.5", "http://192.168.1.5:8123", "", ""));
}

TEST_CASE("A page from another host is cross-site", "[web]") {
    CHECK(HttpIsCrossSite("192.168.1.5", "http://evil.example", "", ""));
    CHECK(HttpIsCrossSite("192.168.1.5", "", "http://evil.example/page.html", ""));
    CHECK(HttpIsCrossSite("192.168.1.5", "https://192.168.1.50", "", ""));
    // a host name that only starts like ours
    CHECK(HttpIsCrossSite("show", "http://show.evil.example", "", ""));
    // userinfo does not hide the real host
    CHECK(HttpIsCrossSite("192.168.1.5", "", "http://192.168.1.5@evil.example/", ""));
}

TEST_CASE("Origin wins over Referer", "[web]") {
    CHECK(HttpIsCrossSite("192.168.1.5", "http://evil.example", "http://192.168.1.5/", ""));
    CHECK_FALSE(HttpIsCrossSite("192.168.1.5", "http://192.168.1.5", "http://other.example/", ""));
}

TEST_CASE("Opaque and malformed origins are cross-site", "[web]") {
    CHECK(HttpIsCrossSite("192.168.1.5", "null", "", ""));
    CHECK(HttpIsCrossSite("192.168.1.5", "garbage", "", ""));
    // nothing to compare against
    CHECK(HttpIsCrossSite("", "http://192.168.1.5", "", ""));
}

TEST_CASE("Sec-Fetch-Site cross-site is refused whatever else is sent", "[web]") {
    CHECK(HttpIsCrossSite("192.168.1.5", "", "", "cross-site"));
    CHECK(HttpIsCrossSite("192.168.1.5", "", "", "Cross-Site"));
    CHECK_FALSE(HttpIsCrossSite("192.168.1.5", "", "", "none"));
}

TEST_CASE("Secure compare", "[web]") {
    CHECK(HttpSecureEquals("", ""));
    CHECK(HttpSecureEquals("abc123", "abc123"));
    CHECK_FALSE(HttpSecureEquals("abc123", "abc124"));
    CHECK_FALSE(HttpSecureEquals("abc", "abc1"));
    CHECK_FALSE(HttpSecureEquals("abc", ""));
}

TEST_CASE("Failed logins lock a client out for a while", "[web]") {
    using namespace std::chrono_literals;
    HttpLoginThrottle throttle(3, 30s);
    auto t = HttpLoginThrottle::Clock::time_point() + 1h;

    throttle.Failed("a", t);
    throttle.Failed("a", t);
    CHECK_FALSE(throttle.IsLockedOut("a", t));
    throttle.Failed("a", t);
    CHECK(throttle.IsLockedOut("a", t));
    CHECK(throttle.IsLockedOut("a", t + 29s));
    // other clients are not affected
    CHECK_FALSE(throttle.IsLockedOut("b", t));

    // after the lockout one more failure locks it out again straight away
    CHECK_FALSE(throttle.IsLockedOut("a", t + 31s));
    throttle.Failed("a", t + 31s);
    CHECK(throttle.IsLockedOut("a", t + 32s));

    // a good login clears it
    throttle.Succeeded("a");
    CHECK_FALSE(throttle.IsLockedOut("a", t + 32s));
    throttle.Failed("a", t + 33s);
    CHECK_FALSE(throttle.IsLockedOut("a", t + 33s));
}

TEST_CASE("Logins last while they are used, and end with a new password", "[web]") {
    using namespace std::chrono_literals;
    HttpLogins logins;
    logins.SetTimeout(30min);
    auto t = HttpLogins::Clock::time_point() + 1h;

    // no password: everybody is logged in
    CHECK(logins.IsLoggedIn("a", t));
    CHECK(logins.Use("a", t));

    logins.SetPassword("one");
    CHECK_FALSE(logins.IsLoggedIn("a", t)); // being there without a password was no login
    logins.Add("a", t);
    CHECK(logins.IsLoggedIn("a", t + 30min));
    CHECK_FALSE(logins.IsLoggedIn("b", t));

    // looking doesn't count as use, a request does
    CHECK(logins.Use("a", t + 20min));
    CHECK(logins.IsLoggedIn("a", t + 49min));
    CHECK_FALSE(logins.Use("a", t + 51min));

    logins.Add("a", t);
    CHECK_FALSE(logins.SetPassword("one")); // OK in the options without a change
    CHECK(logins.IsLoggedIn("a", t));
    CHECK(logins.SetPassword("two"));
    CHECK_FALSE(logins.IsLoggedIn("a", t));
    logins.SetPassword("one");
    CHECK_FALSE(logins.IsLoggedIn("a", t));

    // taking the password away and setting it again doesn't bring logins back
    logins.Add("a", t);
    logins.SetPassword("");
    CHECK(logins.IsLoggedIn("b", t));
    logins.SetPassword("one");
    CHECK_FALSE(logins.IsLoggedIn("a", t));

    logins.Add("a", t);
    CHECK(logins.Remove("a"));
    CHECK_FALSE(logins.Remove("a"));
    CHECK_FALSE(logins.IsLoggedIn("a", t));
}
