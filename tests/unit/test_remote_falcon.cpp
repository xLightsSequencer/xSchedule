// The Remote Falcon plugin: when it asks Remote Falcon again, whether viewer control should be on, what happens to a
// request that xSchedule did not take, and the thread that makes its web calls. No web calls are made here.

#include <catch2/catch_test_macros.hpp>

#include "RemoteFalcon/RemoteFalconOptions.h"
#include "RemoteFalcon/RemoteFalconState.h"
#include "RemoteFalcon/RemoteFalconWorker.h"

#include <wx/config.h>
#include <wx/fileconf.h>
#include <wx/sstream.h>

#include <future>
#include <stdexcept>
#include <string>
#include <thread>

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
        q.Answered(attempt, false, now);
        CHECK_FALSE(q.IsDue(now + pause - 1ms));
        CHECK(q.IsDue(now + pause));
        now += pause;
    }

    q.Answered(q.Asked(), true, now);
    CHECK(q.IsDone());
    CHECK_FALSE(q.IsDue(now + 24h));
}

TEST_CASE("Remote Falcon question: only the answer to the latest attempt counts", "[remotefalcon]")
{
    RemoteFalconQuestion q;
    const auto first = q.Asked();
    const auto second = q.Asked();
    q.Answered(first, true, T0);
    CHECK_FALSE(q.IsDone());
    CHECK_FALSE(q.IsDue(T0 + 1h)); // the second is still under way
    q.Answered(second, false, T0);
    CHECK(q.IsDue(T0 + 3s));
}

TEST_CASE("Remote Falcon question: a restart starts with a short pause", "[remotefalcon]")
{
    RemoteFalconQuestion q;
    for (int i = 0; i < 4; ++i) {
        q.Answered(q.Asked(), false, T0);
    }
    q.ResetPause();
    const auto attempt = q.Asked();
    CHECK(q.IsLatest(attempt));
    CHECK_FALSE(q.IsLatest(attempt - 1));
    q.Answered(attempt, false, T0);
    CHECK(q.IsDue(T0 + 3s));
}

TEST_CASE("Remote Falcon viewer control follows what is playing", "[remotefalcon]")
{
    RemoteFalconViewerControl v;
    v.Answered(v.Asked(true), true, T0); // the plugin starts

    CHECK_FALSE(v.GetNext(true, true, T0 + 1h).has_value());
    CHECK(v.GetNext(true, false, T0) == false);
    v.Answered(v.Asked(false), true, T0);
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
    v.Answered(attempt, false, T0);
    CHECK_FALSE(v.GetNext(true, true, T0 + 2s).has_value());
    CHECK(v.GetNext(true, true, T0 + 3s) == true);
    CHECK(v.GetRetry(T0 + 3s) == true);
    // a change does not wait for the pause to end
    CHECK(v.GetNext(true, false, T0 + 1s) == false);
}

TEST_CASE("Remote Falcon viewer control stays off after the stop command", "[remotefalcon]")
{
    RemoteFalconViewerControl v;
    v.Answered(v.Asked(true), true, T0);

    v.SetCommand(false);
    v.Answered(v.Asked(false), true, T0);
    CHECK(v.IsStoppedByCommand());
    CHECK_FALSE(v.GetNext(true, true, T0 + 1h).has_value()); // a playlist that allows requests is playing

    SECTION("until the start command")
    {
        v.SetCommand(true);
        v.Answered(v.Asked(true), true, T0);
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

TEST_CASE("Remote Falcon viewer control: another account is told, whatever the last one was told", "[remotefalcon]")
{
    RemoteFalconViewerControl v;
    v.SetCommand(false);
    const auto attempt = v.Asked(false);
    SECTION("the last account has answered") { v.Answered(attempt, true, T0); }
    SECTION("the last account has not answered") { v.Answered(attempt, false, T0); }
    SECTION("the last account answers later") {}
    v.ChangeAccount();
    CHECK_FALSE(v.GetRetry(T0 + 1h).has_value()); // what the last account was asked is no use for this one
    CHECK(v.GetNext(true, true, T0) == false);    // the stop command still holds
    const auto next = v.Asked(false);
    v.Answered(attempt, true, T0);
    v.Answered(next, false, T0);
    CHECK(v.GetNext(true, true, T0 + 3s) == false);
}

TEST_CASE("Remote Falcon errors: the same one is logged once until it goes well again", "[remotefalcon]")
{
    RemoteFalconErrors e;
    CHECK_FALSE(e.IsFailing("mode"));
    CHECK(e.IsNew("mode", "HTTP 403"));
    CHECK(e.IsFailing("mode"));
    CHECK_FALSE(e.IsNew("mode", "HTTP 403"));
    CHECK(e.IsNew("playlist", "HTTP 403")); // each question on its own
    CHECK(e.IsNew("mode", "HTTP 404"));
    CHECK_FALSE(e.IsNew("mode", "HTTP 404"));

    CHECK(e.WentWell("mode"));       // worth a line in the log ...
    CHECK_FALSE(e.WentWell("mode")); // ... but only the first time
    CHECK_FALSE(e.IsFailing("mode"));
    CHECK(e.IsFailing("playlist"));
    CHECK(e.IsNew("mode", "HTTP 404"));
    e.Clear();
    CHECK(e.IsNew("playlist", "HTTP 403"));
}

TEST_CASE("Remote Falcon request: one that xSchedule did not take is kept for the same account and playlist", "[remotefalcon]")
{
    RemoteFalconKeptRequest kept;
    CHECK_FALSE(kept.Take("token", "Main").has_value());
    CHECK_FALSE(kept.Drop().has_value());

    kept.Keep("token", "Main", "Song");
    CHECK(kept.Take("token", "Main") == "Song");
    CHECK_FALSE(kept.Take("token", "Main").has_value()); // only once, unless it is kept again

    kept.Keep("token", "Main", "Song");
    CHECK_FALSE(kept.Take("other", "Main").has_value());
    CHECK_FALSE(kept.Take("token", "Second").has_value());
    CHECK(kept.Drop() == "Song");
    CHECK_FALSE(kept.Take("token", "Main").has_value());
}

TEST_CASE("Remote Falcon request: only one that xSchedule will not play is offered again", "[remotefalcon]")
{
    auto failed = [](const std::string& message) { return GetRequestResult("{\"result\":\"failed\",\"command\":\"Enqueue playlist step\",\"message\":\"" + message + "\"}"); };
    CHECK(GetRequestResult("{\"result\":\"ok\"}") == REQUEST_RESULT::RR_TAKEN);
    CHECK(failed("Unknown step.") == REQUEST_RESULT::RR_REFUSED);
    // what PluginManager says when a call from a plugin's thread has no result
    CHECK(failed(PluginThreadCall::GetMessageFor(PluginThreadCall::OUTCOME::NOT_STARTED)) == REQUEST_RESULT::RR_NOT_ASKED);
    CHECK(failed(PluginThreadCall::GetMessageFor(PluginThreadCall::OUTCOME::STILL_RUNNING)) == REQUEST_RESULT::RR_TAKEN);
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

TEST_CASE("Remote Falcon worker: Finish waits for the call that is under way", "[remotefalcon]")
{
    std::promise<void> begun;
    bool ended = false; // no atomic needed: Finish() has joined the thread before it is read
    RemoteFalconWorker w;
    w.Post([&] {
        begun.set_value();
        std::this_thread::sleep_for(100ms);
        ended = true;
    });
    REQUIRE(begun.get_future().wait_for(10s) == std::future_status::ready);
    w.Finish(0ms);
    CHECK(ended);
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

TEST_CASE("Remote Falcon worker: when the time is up, Finish only makes the call to keep", "[remotefalcon]")
{
    std::string order;
    RemoteFalconWorker w;
    // holds up the others until Finish() has begun, and with it until its time is up
    w.Post([&] {
        const auto end = Clock::now() + 10s;
        while (!w.IsFinishing() && Clock::now() < end) {
            std::this_thread::sleep_for(1ms);
        }
    });
    auto post = [&](char c, CALL_KIND kind) { w.Post([&order, c] { order += c; }, kind); };
    post('a', CALL_KIND::CK_NORMAL);
    post('b', CALL_KIND::CK_KEEP_LAST);
    post('c', CALL_KIND::CK_BACKGROUND);
    post('d', CALL_KIND::CK_KEEP_LAST);
    post('e', CALL_KIND::CK_NORMAL);
    w.Finish(0ms);
    CHECK(order == "d");
}

namespace {
// the plugin's settings, in memory
struct Settings {
    wxStringInputStream empty{ "" };
    wxFileConfig config{ empty };
    wxConfigBase* before = wxConfigBase::Set(&config);
    ~Settings() { wxConfigBase::Set(before); }
};
}

TEST_CASE("Remote Falcon playlist: the choice is kept by name", "[remotefalcon]")
{
    Settings settings;
    RemoteFalconOptions options;
    options.SetToken("t");
    CHECK_FALSE(options.IsValid());
    options.SetPlaylist("Requests", 1);
    options.Save();

    RemoteFalconOptions again;
    again.Load();
    CHECK(again.IsValid());
    CHECK(again.GetPlaylistName() == "Requests");
    // after a restart the number is another playlist's
    CHECK_FALSE(again.NamePlaylist({ { "Requests", 0 }, { "Main", 1 } }));
    CHECK(again.GetPlaylistName() == "Requests");
}

TEST_CASE("Remote Falcon playlist: the number an older version saved is turned into a name", "[remotefalcon]")
{
    Settings settings;
    settings.config.Write("RemoteFalconToken", "t");
    settings.config.Write("RemoteFalconPlaylist", 1);
    RemoteFalconOptions options;
    options.Load();
    CHECK(options.IsValid());
    CHECK(options.HasPlaylist());
    CHECK(options.GetPlaylistName() == "");
    CHECK_FALSE(options.NamePlaylist({ { "Main", 5 } })); // it is gone, and no other one is taken
    CHECK(options.GetPlaylistName() == "");
    CHECK(options.NamePlaylist({ { "Main", 0 }, { "Requests", 1 } }));
    CHECK(options.GetPlaylistName() == "Requests");
}

TEST_CASE("Remote Falcon playlist: a rename is followed", "[remotefalcon]")
{
    RemoteFalconOptions options;
    options.SetPlaylist("Requests", 1);
    options.SetPlayDuring("|Main|Requests|");
    RemoteFalconPlaylistNames names;
    CHECK(names.Update({ { "Main", 0 }, { "Requests", 1 } }).empty());
    CHECK(names.Has("Requests"));
    CHECK_FALSE(options.RenamePlaylists(names.Update({ { "Main", 0 }, { "Requests", 1 } })));

    // two that swap their names
    CHECK(options.RenamePlaylists(names.Update({ { "Requests", 0 }, { "Main", 1 }, { "New", 2 } })));
    CHECK(options.GetPlaylistName() == "Main");
    CHECK(options.GetPlayDuring() == "|Requests|Main|");

    // the show is loaded again: other numbers, the same names
    CHECK_FALSE(options.RenamePlaylists(names.Update({ { "Requests", 10 }, { "Main", 11 } })));
    CHECK(options.GetPlaylistName() == "Main");
    CHECK(names.Has("Main"));

    // another one than the chosen one, and then the chosen one is deleted
    CHECK(options.RenamePlaylists(names.Update({ { "Requests 2026", 10 }, { "Main", 11 } })));
    CHECK(options.GetPlaylistName() == "Main");
    CHECK(options.GetPlayDuring() == "|Requests 2026|Main|");
    CHECK_FALSE(options.RenamePlaylists(names.Update({ { "Requests 2026", 10 } })));
    CHECK_FALSE(names.Has("Main"));

    // all playlists
    RemoteFalconOptions all;
    all.SetPlaylist("Main", 0);
    CHECK(all.RenamePlaylists({ { "Main", "Show" } }));
    CHECK(all.GetPlayDuring() == "");
    CHECK(all.GetPlaylistName() == "Show");
}
