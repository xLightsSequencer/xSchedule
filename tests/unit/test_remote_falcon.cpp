// The Remote Falcon plugin: when it asks Remote Falcon again, whether viewer control should be on, and the thread that
// makes its web calls. No web calls are made here.

#include <catch2/catch_test_macros.hpp>

#include "RemoteFalcon/RemoteFalconState.h"
#include "RemoteFalcon/RemoteFalconWorker.h"

#include <atomic>
#include <future>
#include <stdexcept>
#include <string>

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

static const Clock::time_point T0 = Clock::time_point(1h);

TEST_CASE("Remote Falcon question: asked again, with growing pauses, until it is answered", "[remotefalcon]")
{
    RemoteFalconQuestion q;
    CHECK_FALSE(q.IsDue(T0)); // never asked

    auto now = T0;
    for (auto pause : { 3s, 6s, 12s, 24s, 30s, 30s }) {
        const auto attempt = q.Asked();
        CHECK_FALSE(q.IsDue(now + 1h)); // not while the answer is still to come
        q.Answered(attempt, ANSWER_KIND::AK_NONE, now);
        CHECK_FALSE(q.IsDue(now + pause - 1ms));
        CHECK(q.IsDue(now + pause));
        now += pause;
    }

    q.Answered(q.Asked(), ANSWER_KIND::AK_DONE, now);
    CHECK(q.IsDone());
    CHECK_FALSE(q.IsDue(now + 24h));
}

TEST_CASE("Remote Falcon question: only the answer to the latest attempt counts", "[remotefalcon]")
{
    RemoteFalconQuestion q;
    const auto first = q.Asked();
    const auto second = q.Asked();
    q.Answered(first, ANSWER_KIND::AK_DONE, T0);
    CHECK_FALSE(q.IsDone());
    CHECK_FALSE(q.IsDue(T0 + 1h)); // the second is still under way
    q.Answered(second, ANSWER_KIND::AK_NONE, T0);
    CHECK(q.IsDue(T0 + 3s));
}

TEST_CASE("Remote Falcon question: a refusal is not repeated, and a restart starts with a short pause", "[remotefalcon]")
{
    RemoteFalconQuestion q;
    q.Answered(q.Asked(), ANSWER_KIND::AK_REFUSED, T0);
    CHECK_FALSE(q.IsDone());
    CHECK_FALSE(q.IsDue(T0 + 24h));

    for (int i = 0; i < 4; ++i) {
        q.Answered(q.Asked(), ANSWER_KIND::AK_NONE, T0);
    }
    q.ResetPause();
    const auto attempt = q.Asked();
    CHECK(q.IsLatest(attempt));
    CHECK_FALSE(q.IsLatest(attempt - 1));
    q.Answered(attempt, ANSWER_KIND::AK_NONE, T0);
    CHECK(q.IsDue(T0 + 3s));
}

TEST_CASE("Remote Falcon viewer control follows what is playing", "[remotefalcon]")
{
    RemoteFalconViewerControl v;
    v.Answered(v.Asked(true), ANSWER_KIND::AK_DONE, T0); // the plugin starts

    CHECK_FALSE(v.GetNext(true, true, T0 + 1h).has_value());
    CHECK(v.GetNext(true, false, T0) == false);
    v.Answered(v.Asked(false), ANSWER_KIND::AK_DONE, T0);
    CHECK_FALSE(v.GetNext(true, false, T0 + 1h).has_value());
    CHECK(v.GetNext(true, true, T0) == true);

    // the option is off: the plugin leaves it alone
    CHECK_FALSE(v.GetNext(false, true, T0 + 1h).has_value());
}

TEST_CASE("Remote Falcon viewer control is asked for again when there was no answer", "[remotefalcon]")
{
    RemoteFalconViewerControl v;
    const auto attempt = v.Asked(true);
    CHECK_FALSE(v.GetNext(true, true, T0 + 1h).has_value()); // still waiting for the answer
    v.Answered(attempt, ANSWER_KIND::AK_NONE, T0);
    CHECK_FALSE(v.GetNext(true, true, T0 + 2s).has_value());
    CHECK(v.GetNext(true, true, T0 + 3s) == true);
    CHECK(v.GetRetry(T0 + 3s) == true);
    // a change does not wait for the pause to end
    CHECK(v.GetNext(true, false, T0 + 1s) == false);
}

TEST_CASE("Remote Falcon viewer control stays off after the stop command", "[remotefalcon]")
{
    RemoteFalconViewerControl v;
    v.Answered(v.Asked(true), ANSWER_KIND::AK_DONE, T0);

    v.SetCommand(false);
    v.Answered(v.Asked(false), ANSWER_KIND::AK_DONE, T0);
    CHECK(v.IsStoppedByCommand());
    CHECK_FALSE(v.GetNext(true, true, T0 + 1h).has_value()); // a playlist that allows requests is playing

    SECTION("until the start command")
    {
        v.SetCommand(true);
        v.Answered(v.Asked(true), ANSWER_KIND::AK_DONE, T0);
        CHECK_FALSE(v.GetNext(true, true, T0 + 1h).has_value());
        CHECK(v.GetNext(true, false, T0) == false); // and follows what is playing again
    }
    SECTION("until the plugin is started again")
    {
        v.ClearCommand();
        CHECK(v.GetNext(true, true, T0) == true);
    }
    SECTION("also when the plugin does not turn it on and off itself")
    {
        CHECK_FALSE(v.GetNext(false, true, T0 + 1h).has_value());
    }
}

TEST_CASE("Remote Falcon request: only one that xSchedule will not play stays in the queue", "[remotefalcon]")
{
    CHECK(GetRequestResult("{\"result\":\"ok\"}") == REQUEST_RESULT::RR_TAKEN);
    CHECK(GetRequestResult("{\"result\":\"failed\",\"command\":\"Enqueue playlist step\",\"message\":\"Unknown step\"}") == REQUEST_RESULT::RR_REFUSED);
    CHECK(GetRequestResult("{\"result\":\"failed\",\"command\":\"Enqueue playlist step\",\"message\":\"xSchedule is busy.\"}") == REQUEST_RESULT::RR_NOT_ASKED);
    // it plays, although xSchedule could not say so in time
    CHECK(GetRequestResult("{\"result\":\"failed\",\"command\":\"Enqueue playlist step\",\"message\":\"xSchedule is still running the command.\"}") == REQUEST_RESULT::RR_REFUSED);
    // these would come back for ever and hold up the requests behind them
    CHECK(GetRequestResult("") == REQUEST_RESULT::RR_REFUSED);
    CHECK(GetRequestResult("{\"result\":\"ok") == REQUEST_RESULT::RR_REFUSED);
    CHECK(GetRequestResult("[]") == REQUEST_RESULT::RR_REFUSED);
}

TEST_CASE("Remote Falcon worker: calls run in order and Post does not wait for them", "[remotefalcon]")
{
    std::string order;
    std::promise<void> release;
    auto released = release.get_future();

    RemoteFalconWorker w;
    w.Post([&] { released.wait(); order += 'a'; });
    w.Post([&] { order += 'b'; throw std::runtime_error("a failing call does not stop the next one"); });
    w.Post([&] { order += 'c'; });
    release.set_value(); // only reached if Post came back while the first call was still running
    w.Finish(10s);
    CHECK(order == "abc");

    // and it can be used again, as when the plugin is loaded again
    w.Post([&] { order += 'd'; });
    w.Finish(10s);
    CHECK(order == "abcd");
}

TEST_CASE("Remote Falcon worker: a delayed call lets others go first and Hurry wakes it", "[remotefalcon]")
{
    std::string order;
    std::promise<void> other, delayed;
    RemoteFalconWorker w;
    w.Post([&] { order += 'd'; delayed.set_value(); }, CALL_KIND::CK_NORMAL, 1h);
    w.Post([&] { order += 'a'; other.set_value(); });
    REQUIRE(other.get_future().wait_for(10s) == std::future_status::ready);

    w.Hurry();
    REQUIRE(delayed.get_future().wait_for(10s) == std::future_status::ready);
    w.Finish(10s);
    CHECK(order == "ad");
}

TEST_CASE("Remote Falcon worker: a delayed call runs by itself when its time has come", "[remotefalcon]")
{
    std::promise<Clock::time_point> ran;
    RemoteFalconWorker w;
    const auto start = Clock::now();
    w.Post([&] { ran.set_value(Clock::now()); }, CALL_KIND::CK_NORMAL, 50ms);
    auto f = ran.get_future();
    REQUIRE(f.wait_for(10s) == std::future_status::ready);
    CHECK(f.get() - start >= 50ms);
}

TEST_CASE("Remote Falcon worker: background calls let the others go first", "[remotefalcon]")
{
    std::string order;
    std::promise<void> release;
    auto released = release.get_future();
    RemoteFalconWorker w;
    w.Post([&] { released.wait(); });
    w.Post([&] { order += 'x'; }, CALL_KIND::CK_BACKGROUND);
    w.Post([&] { order += 'y'; }, CALL_KIND::CK_BACKGROUND);
    w.Post([&] { order += 'a'; });
    w.Post([&] { order += 'b'; }, CALL_KIND::CK_KEEP_LAST);
    release.set_value();
    w.Finish(10s);
    CHECK(order == "abxy");
}

TEST_CASE("Remote Falcon worker: when the time is up, Finish only makes the calls to keep", "[remotefalcon]")
{
    std::string order;
    RemoteFalconWorker w;
    // delayed, so that none of them can run before Finish() has been called
    auto post = [&](char c, CALL_KIND kind) { w.Post([&order, c] { order += c; }, kind, 1h); };
    post('a', CALL_KIND::CK_NORMAL);
    post('b', CALL_KIND::CK_KEEP_LAST);
    post('c', CALL_KIND::CK_KEEP);
    post('d', CALL_KIND::CK_BACKGROUND);
    post('e', CALL_KIND::CK_KEEP_LAST);
    post('f', CALL_KIND::CK_NORMAL);
    post('g', CALL_KIND::CK_KEEP);
    w.Finish(0ms);
    CHECK(order == "ceg");
}
