#include <catch2/catch_test_macros.hpp>

#include <functional>
#include <memory>
#include <string>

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

namespace {

// one connection of the server and the client at its other end
struct TestConnection : HttpConnection
{
    TestConnection(HttpServer *server, wxSocketBase *socket, wxSocketBase &client) :
        HttpConnection(server, socket), _client(client)
    {
    }

    // what the client gets for this request; the handler below always answers "fine"
    std::string Answer(const std::string &request)
    {
        _closing = false;
        _pending = request;
        _headerScan = 0;
        _expected = 0;
        HandlePending();

        std::string answer;
        while (!wxString(answer).EndsWith("\r\n\r\nfine") && _client.WaitForRead(10, 0)) {
            char buffer[1024];
            _client.Read(buffer, sizeof(buffer));
            if (_client.LastReadCount() == 0) {
                break;
            }
            answer.append(buffer, _client.LastReadCount());
        }
        return answer;
    }
    bool IsClosing() const { return _closing; }
    size_t Pending() const { return _pending.size(); }

private:
    wxSocketBase &_client;
};

wxString __data;
wxString __uri;

bool TakeData(HttpConnection &connection, HttpRequest &request)
{
    __data = request.Data();
    __uri = request.URI();
    HttpResponse response(connection, request, HttpStatus::OK);
    response.MakeFromText("fine", "text/plain");
    connection.SendResponse(response);
    return true;
}

void WithConnection(const std::function<void(TestConnection &)> &test)
{
    wxInitializer init;
    REQUIRE(init.IsOk());
    REQUIRE(wxSocketBase::Initialize());
    {
        wxIPV4address address;
        address.LocalHost();
        address.Service(0);
        wxSocketServer listener(address);
        REQUIRE(listener.IsOk());
        REQUIRE(listener.GetLocal(address));
        wxSocketClient client(wxSOCKET_BLOCK);
        client.Connect(address, false);
        std::unique_ptr<wxSocketBase> socket(listener.WaitForAccept(10) ? listener.Accept(false) : nullptr);
        REQUIRE(socket != nullptr);
        REQUIRE(client.WaitOnConnect(10));

        HttpContext context;
        context.Port = 0;
        context.RequestHandler = TakeData;
        TestServer server; // only for its request handler
        server.Start(context);
        {
            TestConnection connection(&server, socket.get(), client);
            test(connection);
        }
        server.Stop();
    }
    wxSocketBase::Shutdown();
}

} // namespace

// issue #280
TEST_CASE("The connection closes after the answer when the client asks for it", "[web]") {
    WithConnection([](TestConnection &connection) {
        const std::string next = "GET /next HTTP/1.1\r\n\r\n";
        for (const std::string close : { "GET / HTTP/1.1\r\nConnection: close\r\n\r\n", "GET / HTTP/1.1\r\nconnection: TE, Close\r\n\r\n",
                                         "GET / HTTP/1.0\r\n\r\n", "POST / HTTP/1.0\r\nContent-Length: 2\r\n\r\nab" }) {
            INFO(close);
            const std::string answer = connection.Answer(close + next);
            CHECK(answer.find("200 OK") != std::string::npos);
            CHECK(answer.find("Connection: close\r\n") != std::string::npos);
            CHECK(connection.IsClosing());
            CHECK(connection.Pending() == 0);
            CHECK(__uri == "/");
        }
        for (const std::string open : { "GET / HTTP/1.1\r\n\r\n", "GET / HTTP/1.1\r\nConnection: keep-alive\r\n\r\n", "GET / HTTP/1.0\r\nConnection: Keep-Alive\r\n\r\n" }) {
            INFO(open);
            const std::string answer = connection.Answer(open);
            CHECK(answer.find("200 OK") != std::string::npos);
            CHECK(answer.find("Connection: close") == std::string::npos);
            CHECK_FALSE(connection.IsClosing());
        }
    });
}

// issue #280
TEST_CASE("What a client sends arrives as it was sent", "[web]") {
    WithConnection([](TestConnection &connection) {
        for (const std::string data : { "plain", "{\"a\":\"C:\\\\show\\\\\"}", "path\\\nnext", "tail\\", "two\n", "a\r\n\r\nb", "\n", "" }) {
            INFO(data);
            __data = "nothing";
            connection.Answer("POST /x\\ HTTP/1.1\r\nHost: a\\\r\nContent-Length: " + std::to_string(data.size()) + "\r\n\r\n" + data);
            CHECK(__data.ToStdString() == data);
            CHECK(__uri == "/x\\");
        }
        connection.Answer("POST / HTTP/1.1\nContent-Length: 3\n\na\nb");
        CHECK(__data == "a\nb");
    });
}
