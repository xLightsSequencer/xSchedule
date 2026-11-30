// The web API's query string parsing: values are split out before they are decoded, so names containing an
// encoded "&" or "=" reach xSchedule intact.

#include <catch2/catch_test_macros.hpp>

#include "wxHTTPServer/pathutil.h"

#include <string>

TEST_CASE("HttpParseQuery splits before decoding", "[web]")
{
    auto q = HttpParseQuery("/xScheduleQuery?Query=GetPlayListSteps&Parameters=a%22b%27%3Ci%3Ex%3C%2Fi%3E%26c&Reference=r");
    CHECK(q.size() == 3);
    CHECK(q["Query"] == "GetPlayListSteps");
    CHECK(q["Parameters"] == "a\"b'<i>x</i>&c");
    CHECK(q["Reference"] == "r");
}

TEST_CASE("HttpParseQuery keeps \"=\" in values", "[web]")
{
    auto q = HttpParseQuery("/xScheduleCommand?Command=Set%20x&Parameters=a=b%3Dc");
    CHECK(q["Command"] == "Set x");
    CHECK(q["Parameters"] == "a=b=c");
}

TEST_CASE("HttpParseQuery edge cases", "[web]")
{
    CHECK(HttpParseQuery("/xScheduleQuery").empty());
    CHECK(HttpParseQuery("/xScheduleQuery?").empty());

    auto q = HttpParseQuery("/x?flag&Empty=&Plus=a+b&Pct=50%&Bad=%zz&Utf=%C3%A9&Hash=p,1 #x");
    CHECK(q.count("flag") == 0); // no "=": ignored, as before
    CHECK(q["Empty"].empty());
    CHECK(q.count("Empty") == 1);
    CHECK(q["Plus"] == "a+b");      // "+" is not a space here
    CHECK(q["Pct"] == "50%");       // a stray "%" is kept
    CHECK(q["Bad"] == "%zz");
    CHECK(q["Utf"] == "\xC3\xA9");  // UTF-8 bytes
    CHECK(q["Hash"] == "p,1 #x");
}
