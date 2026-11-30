// The web server maps request paths onto files below the web root; nothing outside it may be reachable.

#include <catch2/catch_test_macros.hpp>

#include <wx/filename.h>

#include "wxHTTPServer/pathutil.h"

#include <string>

namespace {

#ifdef __WXMSW__
const std::string ROOT = "C:\\xSchedule\\xScheduleWeb";
const std::string SEP = "\\";
#else
const std::string ROOT = "/opt/xSchedule/xScheduleWeb";
const std::string SEP = "/";
#endif

std::string Under(const std::string& rel)
{
    std::string r = ROOT;
    for (char c : rel) {
        r += (c == '/') ? SEP[0] : c;
    }
    return r;
}

} // namespace

TEST_CASE("Web paths inside the root resolve to files in it", "[web]") {
    CHECK(HttpResolvePath(ROOT, "/index.html") == Under("/index.html"));
    CHECK(HttpResolvePath(ROOT, "/js/core.js") == Under("/js/core.js"));
    CHECK(HttpResolvePath(ROOT, "/js/core.js?v=3&x=../../etc") == Under("/js/core.js"));
    CHECK(HttpResolvePath(ROOT, "/js/core.js#frag") == Under("/js/core.js"));
    CHECK(HttpResolvePath(ROOT, "//js///core.js") == Under("/js/core.js"));
    CHECK(HttpResolvePath(ROOT, "/./js/./core.js") == Under("/js/core.js"));
    CHECK(HttpResolvePath(ROOT, "/js/../index.html") == Under("/index.html"));
    CHECK(HttpResolvePath(ROOT, "/pages/my%20page.html") == Under("/pages/my page.html"));
    CHECK(HttpResolvePath(ROOT, "/a.b/c.d.html") == Under("/a.b/c.d.html"));
    // a trailing separator on the root makes no difference
    CHECK(HttpResolvePath(ROOT + SEP, "/index.html") == Under("/index.html"));
}

TEST_CASE("Web paths that climb out of the root are refused", "[web]") {
    CHECK(HttpResolvePath(ROOT, "/../xSchedule").empty());
    CHECK(HttpResolvePath(ROOT, "/../../../../etc/passwd").empty());
    CHECK(HttpResolvePath(ROOT, "/js/../../secret.txt").empty());
    CHECK(HttpResolvePath(ROOT, "/..").empty());
    CHECK(HttpResolvePath(ROOT, "..").empty());
    // encoded dots and separators
    CHECK(HttpResolvePath(ROOT, "/%2e%2e/%2e%2e/etc/passwd").empty());
    CHECK(HttpResolvePath(ROOT, "/%2E%2E/secret").empty());
    CHECK(HttpResolvePath(ROOT, "/..%2fsecret").empty());
    CHECK(HttpResolvePath(ROOT, "/..%2Fsecret").empty());
    CHECK(HttpResolvePath(ROOT, "/..%5csecret").empty());
    // backslashes are separators too (they are on Windows)
    CHECK(HttpResolvePath(ROOT, "/..\\secret").empty());
    CHECK(HttpResolvePath(ROOT, "\\..\\..\\Windows\\win.ini").empty());
    // Windows trims trailing dots and spaces from names
    CHECK(HttpResolvePath(ROOT, "/.../secret").empty());
    CHECK(HttpResolvePath(ROOT, "/.. /secret").empty());
    CHECK(HttpResolvePath(ROOT, "/index.html.").empty());
    // drive letters and NTFS streams
    CHECK(HttpResolvePath(ROOT, "/C:/Windows/win.ini").empty());
    CHECK(HttpResolvePath(ROOT, "/index.html::$DATA").empty());
}

TEST_CASE("Malformed web paths are refused", "[web]") {
    CHECK(HttpResolvePath(ROOT, "").empty());
    CHECK(HttpResolvePath(ROOT, "/").empty());
    CHECK(HttpResolvePath(ROOT, "/?x=1").empty());
    CHECK(HttpResolvePath(ROOT, "/js/..").empty());
    CHECK(HttpResolvePath(ROOT, "/index.html%00.js").empty());
    CHECK(HttpResolvePath(ROOT, "/index%").empty());
    CHECK(HttpResolvePath(ROOT, "/index%2").empty());
    CHECK(HttpResolvePath(ROOT, "/index%zz").empty());
    CHECK(HttpResolvePath(ROOT, "/%ff%fe.html").empty()); // not UTF-8
    CHECK(HttpResolvePath("", "/index.html").empty());
}
