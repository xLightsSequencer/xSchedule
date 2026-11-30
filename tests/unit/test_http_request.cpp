// The web server buffers each connection until a whole request (headers plus Content-Length bytes) has arrived.

#include <catch2/catch_test_macros.hpp>

#include "wxHTTPServer/wxhttpserver.h"

#include <string>

namespace {

const size_t MAX = 1024 * 1024;

HttpRequestScan Scan(const std::string& data, size_t maxSize = MAX)
{
    size_t scanFrom = 0;
    return HttpScanRequest(data, scanFrom, maxSize);
}

} // namespace

TEST_CASE("A GET is complete once its headers end", "[web]") {
    std::string get = "GET /xScheduleQuery?Query=GetPlayLists HTTP/1.1\r\nHost: x\r\n\r\n";
    auto r = Scan(get);
    CHECK(r.result == HttpRequestScan::Complete);
    CHECK(r.length == get.size());

    // bare LF line endings
    std::string lf = "GET / HTTP/1.1\nHost: x\n\n";
    r = Scan(lf);
    CHECK(r.result == HttpRequestScan::Complete);
    CHECK(r.length == lf.size());

    // a second pipelined request is left for later
    r = Scan(get + get);
    CHECK(r.result == HttpRequestScan::Complete);
    CHECK(r.length == get.size());
}

TEST_CASE("Headers split across reads wait for the rest", "[web]") {
    std::string get = "GET / HTTP/1.1\r\nHost: x\r\n\r\n";
    size_t scanFrom = 0;
    for (size_t n = 1; n < get.size(); ++n) {
        auto r = HttpScanRequest(get.substr(0, n), scanFrom, MAX);
        REQUIRE(r.result == HttpRequestScan::Incomplete);
        CHECK(r.length == 0);
    }
    auto r = HttpScanRequest(get, scanFrom, MAX);
    CHECK(r.result == HttpRequestScan::Complete);
    CHECK(r.length == get.size());
}

TEST_CASE("A POST body is waited for up to its Content-Length", "[web]") {
    std::string head = "POST /xScheduleStash?Command=Store&Key=k HTTP/1.1\r\nHost: x\r\ncontent-LENGTH:  10 \r\n\r\n";
    auto r = Scan(head + "01234");
    CHECK(r.result == HttpRequestScan::Incomplete);
    CHECK(r.length == head.size() + 10);

    r = Scan(head + "0123456789");
    CHECK(r.result == HttpRequestScan::Complete);
    CHECK(r.length == head.size() + 10);

    r = Scan(head + "0123456789GET / HTTP/1.1\r\n\r\n");
    CHECK(r.result == HttpRequestScan::Complete);
    CHECK(r.length == head.size() + 10);
}

TEST_CASE("A POST without Content-Length takes everything received", "[web]") {
    std::string post = "POST /x HTTP/1.1\r\nHost: x\r\n\r\nbody";
    auto r = Scan(post);
    CHECK(r.result == HttpRequestScan::Complete);
    CHECK(r.length == post.size());
}

TEST_CASE("Oversized or malformed requests are refused", "[web]") {
    CHECK(Scan("POST /x HTTP/1.1\r\nContent-Length: 2000000\r\n\r\n").result == HttpRequestScan::TooLarge);
    CHECK(Scan("POST /x HTTP/1.1\r\nContent-Length: 99999999999999999999999999\r\n\r\n").result == HttpRequestScan::TooLarge);
    CHECK(Scan("POST /x HTTP/1.1\r\nContent-Length: 100\r\n\r\n", 120).result == HttpRequestScan::TooLarge);
    CHECK(Scan("GET /" + std::string(200, 'a'), 100).result == HttpRequestScan::TooLarge);

    CHECK(Scan("POST /x HTTP/1.1\r\nContent-Length: -1\r\n\r\n").result == HttpRequestScan::BadRequest);
    CHECK(Scan("POST /x HTTP/1.1\r\nContent-Length: 12abc\r\n\r\n").result == HttpRequestScan::BadRequest);
    CHECK(Scan("POST /x HTTP/1.1\r\nContent-Length:\r\n\r\n").result == HttpRequestScan::BadRequest);
    CHECK(Scan("POST /x HTTP/1.1\r\nContent-Length: 1\r\nContent-Length: 2\r\n\r\nab").result == HttpRequestScan::BadRequest);
    // the same length twice is allowed
    CHECK(Scan("POST /x HTTP/1.1\r\nContent-Length: 2\r\nContent-Length: 2\r\n\r\nab").result == HttpRequestScan::Complete);
}
