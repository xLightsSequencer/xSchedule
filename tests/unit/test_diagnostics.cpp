// Diagnostics: thread names in the log, who sent a command, frame statistics.

#include <catch2/catch_test_macros.hpp>

#include "Diagnostics.h"

#include <spdlog/details/log_msg.h>
#include <spdlog/details/os.h>
#include <spdlog/formatter.h>

#include <string>
#include <thread>

namespace {

std::string Format(const std::string& pattern, size_t threadId) {
    auto formatter = Diagnostics::MakeFormatter(pattern);
    spdlog::details::log_msg msg("test", spdlog::level::info, "hello");
    msg.thread_id = threadId;
    spdlog::memory_buf_t out;
    formatter->format(msg, out);
    return std::string(out.data(), out.size());
}

} // namespace

TEST_CASE("Log lines name the thread that logged them", "[diagnostics]") {
    const size_t me = spdlog::details::os::thread_id();

    // a thread without a name shows its id
    CHECK(Format("[%N] %v", me) == "[" + std::to_string(me) + "] hello" + spdlog::details::os::default_eol);

    {
        Diagnostics::ThreadName name("listener MQTT");
        CHECK(Format("[%N] %v", me) == std::string("[listener MQTT] hello") + spdlog::details::os::default_eol);

        // only this thread is named
        size_t other = 0;
        std::thread([&other]() { other = spdlog::details::os::thread_id(); }).join();
        CHECK(Format("%N", other) == std::to_string(other) + spdlog::details::os::default_eol);
    }

    // the name goes with the scope
    CHECK(Format("%N", me) == std::to_string(me) + spdlog::details::os::default_eol);
}

TEST_CASE("Commands remember who sent them, per thread and nested", "[diagnostics]") {
    CHECK(Diagnostics::GetCommandSource().empty());
    {
        Diagnostics::CommandSource web("the web interface or API");
        CHECK(Diagnostics::GetCommandSource() == "the web interface or API");
        {
            Diagnostics::CommandSource event("event MQTT:Doorbell");
            CHECK(Diagnostics::GetCommandSource() == "event MQTT:Doorbell");

            std::string seen = "unset";
            std::thread([&seen]() { seen = Diagnostics::GetCommandSource(); }).join();
            CHECK(seen.empty());
        }
        CHECK(Diagnostics::GetCommandSource() == "the web interface or API");
    }
    CHECK(Diagnostics::GetCommandSource().empty());
}

TEST_CASE("Frame statistics are counted since they were last taken", "[diagnostics]") {
    Diagnostics::TakeFrameStats(); // start from nothing
    Diagnostics::FrameDone(2);
    Diagnostics::FrameDone(4);
    Diagnostics::FrameDone(12);
    CHECK(Diagnostics::TakeFrameStats() == "frames 3, average 6.0 ms, worst 12 ms, stalls 0");
    CHECK(Diagnostics::TakeFrameStats() == "frames 0, average 0.0 ms, worst 0 ms, stalls 0");
    Diagnostics::FramesPaused();
}

TEST_CASE("Process statistics read this process", "[diagnostics]") {
    const std::string stats = Diagnostics::ProcessStats();
    CHECK(stats.rfind("memory ", 0) == 0);
    CHECK(stats.find("threads ") != std::string::npos);
}

// issue #281
TEST_CASE("Addresses that CurlManager logs have no login or key", "[diagnostics]") {
    auto log = [](const std::string& logger, const std::string& text) {
        auto formatter = Diagnostics::MakeFormatter("%v");
        spdlog::details::log_msg msg(logger, spdlog::level::info, text);
        spdlog::memory_buf_t out;
        formatter->format(msg, out);
        const std::string res(out.data(), out.size());
        return res.substr(0, res.size() - std::string(spdlog::details::os::default_eol).size());
    };
    CHECK(log("curl", "Adding Synchronous CURL - URL: http://me:hush@host/a?api_key=1 2&x=3    Method: GET") ==
          "Adding Synchronous CURL - URL: http://me:***@host/a?***    Method: GET");
    CHECK(log("curl", "Curl request failed: 7 Couldn't connect to server    URL: http://me:hush@host/a?x=1") ==
          "Curl request failed: 7 Couldn't connect to server    URL: http://me:***@host/a?***");
    CHECK(log("curl", "Adding CURL - URL: http://host/a    Method: GET") == "Adding CURL - URL: http://host/a    Method: GET");
    // the other loggers write what they are given
    CHECK(log("xschedule", "Is it on?  Yes") == "Is it on?  Yes");
}
