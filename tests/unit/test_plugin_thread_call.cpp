// A call that a plugin makes on its own thread and the main thread runs: whether it still runs when the plugin stops waiting.

#include <catch2/catch_test_macros.hpp>

#include "PluginThreadCall.h"

#include <string>
#include <thread>

using namespace std::chrono_literals;
using OUTCOME = PluginThreadCall::OUTCOME;

static OUTCOME Wait(PluginThreadCall& call, std::chrono::steady_clock::duration limit, bool giveUp, bool& result, std::string& response)
{
    return call.Wait(limit, [giveUp]() { return giveUp; }, result, response);
}

TEST_CASE("Plugin thread call: the result reaches the plugin", "[plugins]")
{
    PluginThreadCall call;
    bool result = false;
    std::string response;
    std::thread main([&] { if (call.Start()) call.Finish(true, "ok"); });
    CHECK(Wait(call, 10s, false, result, response) == OUTCOME::DONE);
    main.join();
    CHECK(result);
    CHECK(response == "ok");
}

TEST_CASE("Plugin thread call: a call that had not begun when the plugin gave up never runs", "[plugins]")
{
    PluginThreadCall call;
    bool result = false;
    std::string response;
    CHECK(Wait(call, 0ms, false, result, response) == OUTCOME::NOT_STARTED);
    CHECK_FALSE(call.Start());
}

TEST_CASE("Plugin thread call: a call that is under way is not reported as one that never runs", "[plugins]")
{
    PluginThreadCall call;
    bool result = false;
    std::string response;
    REQUIRE(call.Start());
    SECTION("when the time is up") { CHECK(Wait(call, 0ms, false, result, response) == OUTCOME::STILL_RUNNING); }
    // the main thread may be waiting for the plugin's thread, so it must not wait for the end of the call
    SECTION("when plugins are being stopped") { CHECK(Wait(call, 1h, true, result, response) == OUTCOME::STILL_RUNNING); }
    call.Finish(true, "too late");
    CHECK(response.empty());
}

TEST_CASE("Plugin thread call: the plugin is told whether the call still runs", "[plugins]")
{
    CHECK(std::string(PluginThreadCall::GetMessageFor(OUTCOME::NOT_STARTED)) == PluginThreadCall::NOT_STARTED_MESSAGE);
    CHECK(std::string(PluginThreadCall::GetMessageFor(OUTCOME::STILL_RUNNING)) == PluginThreadCall::STILL_RUNNING_MESSAGE);
    CHECK(std::string(PluginThreadCall::GetMessageFor(OUTCOME::DONE)).empty());
}
