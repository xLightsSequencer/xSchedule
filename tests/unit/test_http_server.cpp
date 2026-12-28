#include <catch2/catch_test_macros.hpp>

#include <memory>

#include <wx/init.h>
#include <wx/socket.h>

#include "wxHTTPServer/wxhttpserver.h"

namespace {

struct TestServer : HttpServer
{
    // what the timer does every few seconds; no event loop runs here
    void Sweep()
    {
        wxTimer timer;
        wxTimerEvent event(timer);
        OnSweep(event);
    }
};

} // namespace

// issue #124
TEST_CASE("A web server port that is in use is tried again until it is free", "[web]") {
    wxInitializer init;
    REQUIRE(init.IsOk());
    REQUIRE(wxSocketBase::Initialize());
    {
        // another program has the port, on every address as the server does: Windows lets the two share it otherwise
        wxIPV4address address;
        address.AnyAddress();
        address.Service(0);
        auto other = std::make_unique<wxSocketServer>(address);
        REQUIRE(other->IsOk());
        REQUIRE(other->GetLocal(address));

        HttpContext context;
        context.Port = address.Service();
        TestServer server;
        CHECK_FALSE(server.Start(context));
        CHECK_FALSE(server.IsListening());
        server.Sweep();
        CHECK_FALSE(server.IsListening());

        other.reset();
        server.Sweep();
        CHECK(server.IsListening());

        CHECK(server.Stop());
        CHECK_FALSE(server.IsListening());
    }
    wxSocketBase::Shutdown();
}
