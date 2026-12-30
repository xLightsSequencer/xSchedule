// The SMS plugin without its window. The only service used is the plugin's own "Test" service or one made here: nothing
// is ever sent.

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <nlohmann/json.hpp>

#include <wx/xml/xml.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cwchar>
#include <filesystem>
#include <fstream>
#include <functional>
#include <future>
#include <iterator>
#include <set>
#include <stdexcept>
#include <thread>
#include <utility>
#include <vector>

#include "PluginWebAnswer.h"
#include "support/TempDir.h"
#include "xSMSDaemon/SMSQueueAnswer.h"
#include "xSMSDaemon/SMSReplyQueue.h"
#include "xSMSDaemon/SMSService.h"
#include "xSMSDaemon/SMSText.h"
#include "xSMSDaemon/Twilio.h"
#include "xSMSDaemon/xSMSDaemonApp.h"

// the commands started by magic words
static std::vector<std::pair<std::string, std::wstring>> __commands;

static bool RecordCommand(const char* command, const wchar_t* parameters, const char*, char* buffer, size_t bufferSize) {
    __commands.push_back({ command, parameters });
    if (bufferSize > 0) buffer[0] = 0;
    return true;
}

p_xSchedule_Action xSMSDaemonApp::GetAction() {
    return RecordCommand;
}

namespace {
// half a minute over ageMins, as the clock can be set back or forward a little while a test runs
SMSMessage Text(const std::string& from, const std::string& text, int ageMins = 0) {
    SMSMessage msg;
    msg._timestamp = wxDateTime::Now().MakeGMT() - wxTimeSpan::Minutes(ageMins) - wxTimeSpan::Seconds(30);
    msg._from = from;
    msg._rawMessage = text;
    return msg;
}

// as the services do it for Timezone Adjust
SMSMessage Adjusted(SMSMessage msg, int mins) {
    msg.AdjustTime(mins);
    return msg;
}

void Receive(SMSService& service, SMSMessage msg) {
    service.AddMessage(msg);
}

template <typename F>
bool WaitFor(F&& done) {
    const auto giveUp = std::chrono::steady_clock::now() + std::chrono::seconds(10);
    while (!done() && std::chrono::steady_clock::now() < giveUp) {
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    return done();
}

MagicWord* Word(const std::string& name, const std::string& command, const std::string& p1 = "", const std::string& p2 = "") {
    auto* w = new MagicWord();
    w->SetMagicWord(name);
    w->SetCommand(command);
    w->SetP1(p1);
    w->SetP2(p2);
    return w;
}

// a service that counts, and never leaves this program
class CountingService : public SMSService {
public:
    std::atomic<int> retrieved{ 0 };
    std::mutex lock;
    std::vector<std::string> sent;
    std::thread::id sentOn;
    std::atomic_bool answers{ true }; // false: whatever is being sent waits
    enum Refuses { ACCEPTS, REFUSES, THROWS };
    std::atomic<Refuses> refuses{ ACCEPTS };
    std::atomic<int> refused{ 0 };

    explicit CountingService(SMSDaemonOptions* options) : SMSService(options) {}
    ~CountingService() override { StopThread(); }
    std::string GetServiceName() const override { return "Counting"; }
    bool RetrieveMessages() override {
        ++retrieved;
        return false;
    }
    bool SendSMS(const std::string& number, const std::string& message) override {
        WaitFor([this] { return answers.load(); });
        if (refuses != ACCEPTS) {
            const bool throws = refuses == THROWS;
            ++refused;
            if (throws) throw std::runtime_error("refused");
            return false;
        }
        std::lock_guard<std::mutex> l(lock);
        sent.push_back(number + " " + message);
        sentOn = std::this_thread::get_id();
        return true;
    }
    size_t Sent() {
        std::lock_guard<std::mutex> l(lock);
        return sent.size();
    }
};
}

TEST_CASE("The age of an SMS is its real age", "[sms]") {
    for (int age : { 0, 5, 59, 60, 90, 720, 1500 }) {
        CAPTURE(age);
        CHECK(Text("+1", "x", age).GetAgeMins() == age);
    }

    SMSDaemonOptions options;
    options.SetMaxMessageAge(120);
    TestService service(&options);
    Receive(service, Text("+1", "in time", 90));
    Receive(service, Text("+1", "too old", 130));
    REQUIRE(service.GetMessages().size() == 1);
    service.PrepareMessages(120);
    CHECK(service.GetMessages().size() == 1);
}

TEST_CASE("The maximum messages per phone number lets that many through", "[sms]") {
    SMSDaemonOptions options;
    for (int limit : { 1, 3 }) {
        CAPTURE(limit);
        options.SetMaximumMessagesPerPhone(limit);
        TestService service(&options);
        for (int i = 0; i < 6; ++i) {
            Receive(service, Text("+1001", "text " + std::to_string(i)));
        }
        CHECK(service.GetMessages().size() == (size_t)limit);
        Receive(service, Text("+1002", "another phone"));
        CHECK(service.GetMessages().size() == (size_t)limit + 1);
    }

    SECTION("a message that is retrieved again after a change of options isn't one more") {
        options.SetMaximumMessagesPerPhone(1);
        TestService service(&options);
        const auto msg = Text("+1001", "hello");
        Receive(service, msg);
        service.Reset(&options);
        Receive(service, msg);
        CHECK(service.GetMessages().size() == 1);
    }
    SECTION("the messages let through come back after a change of options, also when more were sent") {
        for (int limit : { 1, 3 }) {
            for (int newLimit : { limit, 5 }) {
                CAPTURE(limit, newLimit);
                options.SetMaximumMessagesPerPhone(limit);
                TestService service(&options);
                std::vector<SMSMessage> sent;
                for (int i = 0; i < 6; ++i) {
                    sent.push_back(Text("+1001", "text " + std::to_string(i)));
                }
                auto retrieve = [&] {
                    for (const auto& msg : sent) Receive(service, msg);
                };
                auto there = [&] {
                    std::vector<std::string> res;
                    for (const auto& msg : service.GetMessages()) res.push_back(msg._message);
                    return res;
                };
                retrieve();
                const auto before = there();
                REQUIRE(before.size() == (size_t)limit);
                options.SetMaximumMessagesPerPhone(newLimit);
                for (int i = 0; i < 2; ++i) {
                    service.Reset(&options);
                    retrieve();
                    CHECK(there() == before);
                }
                // new ones up to the limit
                for (int i = 0; i < 6; ++i) {
                    Receive(service, Text("+1001", "new " + std::to_string(i)));
                }
                CHECK(service.GetMessages().size() == (size_t)newLimit);
            }
        }
    }
    SECTION("a lower limit keeps only the ones processed first, and a higher one gives the others back") {
        const int high = GENERATE(5, 0); // 0 is no limit
        CAPTURE(high);
        options.SetMaximumMessagesPerPhone(high);
        TestService service(&options);
        std::vector<SMSMessage> sent;
        for (int i = 0; i < 6; ++i) {
            sent.push_back(Text("+1001", "text " + std::to_string(i)));
            Receive(service, sent.back());
        }
        REQUIRE(service.GetMessages().size() == (high == 0 ? 6 : 5));
        options.SetMaximumMessagesPerPhone(1);
        SECTION("in the order they were sent") {}
        SECTION("also when the service gives the newest first") {
            std::reverse(sent.begin(), sent.end());
        }
        for (int i = 0; i < 2; ++i) {
            service.Reset(&options);
            for (const auto& msg : sent) Receive(service, msg);
            const auto messages = service.GetMessages();
            CHECK(messages.size() == 1);
            CHECK((!messages.empty() && messages[0]._message == "text 0"));
        }
        options.SetMaximumMessagesPerPhone(high);
        service.Reset(&options);
        for (const auto& msg : sent) Receive(service, msg);
        std::set<std::string> back, expected{ "text 0", "text 1", "text 2", "text 3", "text 4" };
        if (high == 0) expected.insert("text 5");
        for (const auto& msg : service.GetMessages()) back.insert(msg._message);
        CHECK(back == expected);
    }
    SECTION("messages stay when Timezone Adjust is changed") {
        options.SetMaximumMessagesPerPhone(1);
        options.SetMaxMessageAge(0);
        TestService service(&options);
        const auto msg = Text("+1001", "hello");
        for (int mins : { 0, 60, -300 }) {
            CAPTURE(mins);
            Receive(service, Adjusted(msg, mins + 90)); // on its way when the setting was changed
            Receive(service, Adjusted(msg, mins));
            const auto messages = service.GetMessages();
            CHECK(messages.size() == 1);
            CHECK((!messages.empty() && messages[0]._timestamp == Adjusted(msg, mins)._timestamp));
            service.Reset(&options);
        }
    }
    SECTION("a magic word doesn't run again when Timezone Adjust is changed") {
        options.SetMaximumMessagesPerPhone(0);
        options.AddMagicWord(Word("snow", "Play"));
        TestService service(&options);
        const auto msg = Text("+1001", "snow", 9);
        __commands.clear();
        Receive(service, msg);
        SECTION("at once") {}
        SECTION("a while before it would have been too old") {
            options.SetTimezoneAdjust(60);
            options.SetMaxMessageAge(9); // as when it is a minute older
        }
        SECTION("after it was too old") {
            options.SetMaxMessageAge(9);
            Receive(service, Text("+1001", "hello"));
            options.SetTimezoneAdjust(60);
        }
        service.Reset(&options);
        Receive(service, Adjusted(msg, 60));
        CHECK(__commands.size() == 1);
    }
    SECTION("test messages aren't limited") {
        options.SetMaximumMessagesPerPhone(1);
        TestService service(&options);
        wxArrayString texts;
        for (int i = 0; i < 3; ++i) texts.Add("test " + std::to_string(i));
        service.AddTestMessages(texts);
        CHECK(service.GetMessages().size() == 3);
    }
    SECTION("a message that comes back with a higher maximum age isn't one more") {
        options.SetMaximumMessagesPerPhone(1);
        options.SetMaxMessageAge(10);
        TestService service(&options);
        auto msg = Text("+1001", "hello", 9);
        Receive(service, msg);
        REQUIRE(service.GetMessages().size() == 1);
        service.PrepareMessages(9); // as when it is a minute older
        REQUIRE(service.GetMessages().empty());
        options.SetMaxMessageAge(60);
        service.Reset(&options);
        Receive(service, msg);
        CHECK(service.GetMessages().size() == 1);
        Receive(service, Text("+1001", "one too many"));
        CHECK(service.GetMessages().size() == 1);
    }
    SECTION("no limit for a while doesn't give one more") {
        options.SetMaximumMessagesPerPhone(1);
        TestService service(&options);
        const auto first = Text("+1001", "first");
        Receive(service, first);
        for (int limit : { 0, 1 }) {
            options.SetMaximumMessagesPerPhone(limit);
            service.Reset(&options);
            Receive(service, first);
        }
        Receive(service, Text("+1001", "second"));
        CHECK(service.GetMessages().size() == 1);

        // the one that counts isn't retrieved again
        options.AddMagicWord(Word("snow", "Play"));
        Receive(service, Text("+1002", "snow"));
        const auto unlimited = Text("+1002", "hello");
        for (int limit : { 0, 1 }) {
            options.SetMaximumMessagesPerPhone(limit);
            service.Reset(&options);
            Receive(service, unlimited);
            CHECK(service.GetMessages().size() == (limit == 0 ? 1 : 0));
        }
    }
    SECTION("a message that isn't retrieved again after a change of options still counts") {
        options.SetMaximumMessagesPerPhone(2);
        options.SetMaxMessageAge(120);
        options.AddMagicWord(Word("snow", "Play"));
        TestService service(&options);
        SECTION("too old by now") {
            Receive(service, Text("+1001", "an old one", 90));
            SECTION("and taken off the list") {
                options.SetMaxMessageAge(60);
                service.PrepareMessages(60);
                REQUIRE(service.GetMessages().empty());
            }
            SECTION("and still on the list") {
                options.SetMaxMessageAge(60);
            }
        }
        SECTION("a magic word") {
            Receive(service, Text("+1001", "snow"));
        }
        const auto kept = Text("+1001", "hello");
        Receive(service, kept);
        for (int i = 0; i < 3; ++i) { // pressing OK more often doesn't help either
            service.Reset(&options);
            Receive(service, kept);
        }
        Receive(service, Text("+1001", "one too many"));
        const auto messages = service.GetMessages();
        CHECK(messages.size() == 1);
        CHECK((!messages.empty() && messages[0]._message == "hello"));
    }
    SECTION("a message that came in before there was a limit doesn't give one more") {
        options.SetMaximumMessagesPerPhone(0);
        TestService service(&options);
        const auto first = Text("+1001", "first");
        Receive(service, first);
        options.SetMaximumMessagesPerPhone(1);
        service.Reset(&options);
        Receive(service, first);
        Receive(service, Text("+1001", "second"));
        CHECK(service.GetMessages().size() == 1);
    }
    SECTION("messages of days ago are forgotten while there is no limit") {
        options.SetMaximumMessagesPerPhone(0);
        options.SetMaxMessageAge(0);
        TestService service(&options);
        Receive(service, Text("+1001", "days ago", 5000));
        Receive(service, Text("+1003", "20 hours ago", 1200)); // a higher Timezone Adjust can still bring it back
        options.SetMaxMessageAge(120);
        Receive(service, Text("+1002", "hello"));
        options.SetMaximumMessagesPerPhone(1);
        service.Reset(&options);
        Receive(service, Text("+1001", "today"));
        Receive(service, Text("+1003", "one too many"));
        const auto messages = service.GetMessages();
        CHECK(messages.size() == 1);
        CHECK((!messages.empty() && messages[0]._message == "today"));
    }
    SECTION("an empty message, which is looked at again at every retrieval, doesn't use up the limit") {
        options.SetMaximumMessagesPerPhone(1);
        for (bool reject : { false, true }) {
            CAPTURE(reject);
            options.SetRejectProfanity(reject);
            TestService service(&options);
            const auto empty = Text("+1001", "");
            for (int i = 0; i < 5; ++i) {
                Receive(service, empty);
            }
            Receive(service, Text("+1001", "hello"));
            CHECK(service.GetMessages().size() == 1);
        }
    }
    SECTION("0 is no limit") {
        options.SetMaximumMessagesPerPhone(0);
        TestService service(&options);
        for (int i = 0; i < 6; ++i) {
            Receive(service, Text("+1001", "text " + std::to_string(i)));
        }
        CHECK(service.GetMessages().size() == 6);
    }
}

TEST_CASE("SMS options are the same after saving and loading", "[sms]") {
    TempDir dir;
    const std::string folder = dir.path.string();

    SMSDaemonOptions options;
    options.SetMaximumMessagesPerPhone(3);
    options.AddMagicWord(Word("snow", "Play specified playlist", "Snow"));
    options.AddMagicWord(Word("stop", "Stop"));

    // what OK in Options does, a few times
    for (int i = 0; i < 3; ++i) {
        options.Save(folder);
        options.Load(folder);
        CHECK(options.GetMagicWords().size() == 2);
    }

    SMSDaemonOptions next;
    next.Load(folder);
    CHECK(next.GetMaximumMessagesPerPhone() == 3);
    CHECK(next.GetMagicWords().size() == 2);
    REQUIRE(next.FindMagicWord([] { auto m = Text("+1", ""); m._message = "Snow!"; return m; }()));

    SECTION("a folder that isn't there is reported and changes nothing") {
        next.SetPhone("+1001");
        CHECK_FALSE(next.Save(folder + "/nowhere"));
        CHECK(next.IsDirty());
        CHECK(next.GetPhone() == "+1001");
        CHECK(next.Save(folder));
        CHECK_FALSE(next.IsDirty());
    }
    SECTION("a deleted magic word no longer works") {
        next.DeleteMagicWord(next.GetMagicWords().front()->GetId());
        next.Save(folder);
        next.Load(folder);
        CHECK(next.GetMagicWords().size() == 1);
        TestService service(&next);
        __commands.clear();
        Receive(service, Text("+1", "snow"));
        CHECK(__commands.empty());
        Receive(service, Text("+1", "stop"));
        CHECK(__commands.size() == 1);
    }
    SECTION("a changed magic word replaces the old one") {
        MagicWord edited = *next.GetMagicWords().front();
        edited.SetP1("Ice");
        next.ChangeMagicWord(edited);
        CHECK(next.GetMagicWords().size() == 2);
        CHECK(next.GetMagicWords().front()->GetP1() == "Ice");
    }
    SECTION("the copies an older version wrote are dropped") {
        for (int i = 0; i < 3; ++i) {
            next.AddMagicWord(Word("snow", "Play specified playlist", "Snow"));
        }
        next.AddMagicWord(Word("snow", "Play specified playlist", "Another"));
        next.Save(folder);
        next.Load(folder);
        CHECK(next.GetMagicWords().size() == 3);
    }
}

TEST_CASE("Saving the SMS options replaces the old file instead of writing over it", "[sms]") {
    TempDir dir;
    const std::string folder = dir.path.string();
    const auto file = dir.path / "xSMSDaemon.xSMSDaemon";
    const auto old = dir.path / "old";

    SMSDaemonOptions options;
    options.SetToken("made-up-1");
    REQUIRE(options.Save(folder));
    // a second name for the same file: it shows what happens to the old one
    std::filesystem::create_hard_link(file, old);

    options.SetToken("made-up-2");
    REQUIRE(options.Save(folder));

    std::ifstream in(old, std::ios::binary);
    const std::string content{ std::istreambuf_iterator<char>(in), {} };
    CHECK(content.find("made-up-1") != std::string::npos);
    CHECK(content.find("made-up-2") == std::string::npos);

    SMSDaemonOptions next;
    next.Load(folder);
    CHECK(next.GetToken() == "made-up-2");
    // no temporary file stays behind
    CHECK(std::distance(std::filesystem::directory_iterator(dir.path), {}) == 2);
}

TEST_CASE("A magic word's parameters keep their accents", "[sms]") {
    SMSDaemonOptions options;
    options.AddMagicWord(Word("snow", "Play playlist step", "D\xC3\xA9" "cembre", "No\xC3\xABl"));
    TestService service(&options);
    __commands.clear();
    Receive(service, Text("+1", "snow"));
    REQUIRE(__commands.size() == 1);
    CHECK(__commands[0].first == "Play playlist step");
    CHECK(__commands[0].second == L"D\u00E9" L"cembre,No\u00EBl");
}

TEST_CASE("Text for the sign arrives as it was typed", "[sms]") {
    auto split = [](const std::string& item, const std::string& text) {
        const auto parts = wxSplit(wxString(SMSText::SetCurrentTextParameters(item, SMSText::ToWide(text))), ',');
        std::vector<std::wstring> res;
        for (const auto& p : parts) res.push_back(p.ToStdWstring());
        return res;
    };
    using V = std::vector<std::wstring>;
    CHECK(split("Sign", "Text us be nice") == V{ L"Sign", L"Text us be nice", L"" });
    CHECK(split("Sign", "Text us, be nice") == V{ L"Sign", L"Text us, be nice", L"" });
    CHECK(split("Sign", ",a,,b,") == V{ L"Sign", L",a,,b,", L"" });
    CHECK(split("Sign", "typed\\, that way") == V{ L"Sign", L"typed, that way", L"" });
    CHECK(split("Sign", "ends in \\") == V{ L"Sign", L"ends in \\ ", L"" });
    CHECK(split("Sign", "") == V{ L"Sign", L"", L"" });
    CHECK(split("N\xC3\xA9on, left", "D\xC3\xA9" "cembre") == V{ L"N\u00E9on, left", L"D\u00E9" L"cembre", L"" });
    CHECK(SMSText::ToWide("caf\xE9") == L"caf\u00E9"); // not UTF-8
}

TEST_CASE("A long SMS is cut after a number of whole characters", "[sms]") {
    CHECK(SMSText::Cut("abc", 3) == "abc");
    CHECK(SMSText::Cut("abcd", 3) == "abc");
    CHECK(SMSText::Cut("ab\xC3\xA9", 2) == "ab");
    CHECK(SMSText::Cut("ab\xC3\xA9", 3) == "ab\xC3\xA9");
    CHECK(SMSText::Cut("ab\xC3\xA9" "d", 3) == "ab\xC3\xA9");
    CHECK(SMSText::Cut("caf\xE9s", 4) == "caf\xE9"); // not UTF-8

    // letters the service sent as \uXXXX, and an emoji, which takes two of those
    const std::string e = "!!u!!00e9", smile = "!!u!!D83d!!u!!de00";
    const std::string text = e + "a" + smile + "!" + e + "\xC3\xA9";
    CHECK(SMSText::Cut(text, 1) == e);
    CHECK(SMSText::Cut(text, 2) == e + "a");
    CHECK(SMSText::Cut(text, 3) == e + "a" + smile);
    CHECK(SMSText::Cut(text, 4) == e + "a" + smile + "!");
    CHECK(SMSText::Cut(text, 5) == e + "a" + smile + "!" + e);
    CHECK(SMSText::Cut(text, 6) == text);
    CHECK(SMSText::Cut(text, 100) == text);
    for (const auto& odd : { std::string("!!u!!00"), std::string("!!u!!d83d"), std::string("!!"), std::string("\x80\x80") }) {
        CAPTURE(odd);
        CHECK(!SMSText::Cut(odd, 1).empty());
        CHECK(SMSText::Cut(odd, 100) == odd);
    }

    SMSDaemonOptions options;
    options.SetMaxMessageLength(10);
    options.SetUpperCase(true);
    TestService service(&options);
    Receive(service, Text("+1", "Joyeux No\xC3\xABl"));
    REQUIRE(service.GetMessages().size() == 1);
    const auto shown = SMSText::ToWide(service.GetMessages()[0]._message);
    CHECK(shown.substr(0, 9) == L"JOYEUX NO");
    CHECK((shown.substr(9) == L"\u00CB" || shown.substr(9) == L"\u00EB")); // whether it becomes a capital depends on the locale
}

TEST_CASE("A long SMS that starts with an emoji is shown", "[sms]") {
    SMSDaemonOptions options;
    options.SetMaxMessageLength(15);
    const std::string tree = "!!u!!d83c!!u!!df84";
    TestService service(&options);
    Receive(service, Text("+1", tree + " Merry Christmas"));
    REQUIRE(service.GetMessages().size() == 1);
    CHECK(service.GetMessages()[0]._message == tree + " Merry Christm");
    CHECK(service.GetMessages()[0]._wmessage == std::wstring{ wchar_t(0xD83C), wchar_t(0xDF84) } + L" Merry Christm");

    SECTION("and is short enough when oversized messages are ignored") {
        options.SetIgnoreOversizedMessages(true);
        Receive(service, Text("+1", tree));
        Receive(service, Text("+1", tree + " Merry Christm"));
        CHECK(service.GetMessages().size() == 3);
        Receive(service, Text("+1", tree + " Merry Christma"));
        CHECK(service.GetMessages().size() == 3);
    }
}

TEST_CASE("An SMS with both escaped and plain accented letters is read right", "[sms]") {
    SMSDaemonOptions options;
    TestService service(&options);
    Receive(service, Text("+1", "No\xC3\xABl !!u!!0026 D!!u!!00e9cembre"));
    REQUIRE(service.GetMessages().size() == 1);
    CHECK(service.GetMessages()[0]._wmessage == L"No\u00EBl & D\u00E9" L"cembre");
}

TEST_CASE("SMS replies are sent in order on another thread", "[sms]") {
    std::mutex lock;
    std::vector<std::string> sent;
    std::promise<void> release;
    auto released = release.get_future().share();
    std::atomic_bool started{ false };
    std::thread::id sentOn;

    SMSReplyQueue queue([&](const SMSMessage& to, const std::string& message) {
        started = true;
        released.wait();
        std::lock_guard<std::mutex> l(lock);
        sentOn = std::this_thread::get_id();
        sent.push_back(to._from + " " + message);
        if (message == "2") throw std::runtime_error("no connection"); // the ones after it are still sent
    });
    // before the queue is destroyed, which waits for the one being sent: also when a check below fails
    bool isReleased = false;
    auto letGo = [&] {
        if (!isReleased) release.set_value();
        isReleased = true;
    };
    struct AtEnd {
        std::function<void()> f;
        ~AtEnd() { f(); }
    } atEnd{ letGo };
    auto count = [&] {
        std::lock_guard<std::mutex> l(lock);
        return sent.size();
    };

    for (int i = 1; i <= 4; ++i) {
        queue.Add(Text("+1", ""), std::to_string(i)); // returns although the first is still being sent
    }
    CHECK(count() == 0);

    SECTION("all of them") {
        letGo();
        REQUIRE(WaitFor([&] { return count() == 4; }));
        CHECK(sent == std::vector<std::string>{ "+1 1", "+1 2", "+1 3", "+1 4" });
        CHECK(sentOn != std::this_thread::get_id());
        CHECK(queue.Stop() == 0);
    }
    SECTION("stopping finishes the one being sent and drops the others") {
        REQUIRE(WaitFor([&] { return started.load(); }));
        queue.RequestStop();
        queue.Add(Text("+1", ""), "5"); // too late
        letGo();
        CHECK(queue.Stop() == 4);
        CHECK(count() == 1);
        CHECK(sent == std::vector<std::string>{ "+1 1" });

        queue.Add(Text("+1", ""), "6"); // and it can be used again
        CHECK(WaitFor([&] { return count() == 2; }));
    }
}

TEST_CASE("Allowing an SMS queues the reply", "[sms]") {
    SMSDaemonOptions options;
    options.SetManualModeration(true);
    CountingService service(&options);
    service.Start();
    Receive(service, Text("+1001", "hello"));
    options.SetSuccessMessage("Thanks");
    REQUIRE(service.Moderate(service.GetMessages()[0].GetId(), true));
    REQUIRE(WaitFor([&] { return service.Sent() == 1; }));
    std::lock_guard<std::mutex> l(service.lock);
    CHECK(service.sentOn != std::this_thread::get_id());
    CHECK(service.sent[0] == "+1001 Thanks");
}

TEST_CASE("Ok in the SMS options keeps what happened to a message", "[sms]") {
    SMSDaemonOptions options;
    options.SetMaxMessageAge(120);
    options.SetMaxMsgAgeMinsForResponse(0);
    options.SetSuccessMessage("Thanks");
    CountingService service(&options);
    const auto msg = Text("+1001", "hello there", 5);
    // the message is retrieved again after each Ok
    auto ok = [&] {
        service.Reset(&options);
        Receive(service, msg);
    };
    auto allow = [&](bool allowed) {
        const auto messages = service.GetMessages();
        REQUIRE(messages.size() == 1);
        return service.Moderate(messages[0].GetId(), allowed);
    };
    auto replies = [&](size_t expected) {
        WaitFor([&] { return service.Sent() >= expected; });
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        return service.Sent();
    };

    SECTION("one reply, however often Ok is pressed") {
        Receive(service, msg);
        for (int i = 0; i < 3; ++i) {
            ok();
            CHECK(service.GetMessages().size() == 1);
        }
        CHECK(replies(1) == 1);
        // a new message with the same text gets its own
        Receive(service, Text("+1001", "hello there"));
        CHECK(replies(2) == 2);
    }
    SECTION("also when Ok is pressed twice before it is retrieved") {
        Receive(service, msg);
        service.Reset(&options);
        ok();
        CHECK(replies(1) == 1);
    }
    SECTION("also with another Timezone Adjust") {
        Receive(service, msg);
        options.SetTimezoneAdjust(60);
        service.Reset(&options);
        Receive(service, Adjusted(msg, 60));
        CHECK(service.GetMessages().size() == 1);
        CHECK(replies(1) == 1);
    }
    SECTION("also when it was too old for a while") {
        Receive(service, msg);
        service.PrepareMessages(4);
        REQUIRE(service.GetMessages().empty());
        ok();
        CHECK(service.GetMessages().size() == 1);
        CHECK(replies(1) == 1);
    }
    SECTION("also when it was over a lower limit for a while") {
        options.SetMaximumMessagesPerPhone(2);
        Receive(service, Text("+1001", "first"));
        Receive(service, msg);
        for (int limit : { 1, 2 }) {
            options.SetMaximumMessagesPerPhone(limit);
            ok();
            CHECK(service.GetMessages().size() == (size_t)limit - 1);
        }
        CHECK(replies(2) == 2);
    }
    SECTION("no Reject Response after the Success Response") {
        options.SetRejectMessage("Sorry");
        Receive(service, msg);
        options.SetAcceptOneWordOnly(true);
        ok();
        CHECK(service.GetMessages().empty());
        CHECK(replies(1) == 1);
    }
    SECTION("no reply is lost: it is sent when there wasn't one to send before") {
        options.SetSuccessMessage("");
        Receive(service, msg);
        options.SetSuccessMessage("Thanks");
        ok();
        ok();
        CHECK(replies(1) == 1);
    }
    SECTION("moderation") {
        options.SetManualModeration(true);
        Receive(service, msg);
        SECTION("an allowed message stays allowed") {
            REQUIRE(allow(true));
            ok();
            CHECK(service.GetModeratedMessages().size() == 1);
            CHECK(replies(1) == 1);
        }
        SECTION("one that was hidden again stays hidden") {
            REQUIRE(allow(true));
            REQUIRE(allow(false));
            ok();
            CHECK(service.GetModeratedMessages().empty());
            REQUIRE(allow(true));
            CHECK(replies(1) == 1);
        }
        SECTION("one that wasn't allowed still has to be") {
            ok();
            CHECK(service.GetModeratedMessages().empty());
            REQUIRE(allow(true));
            CHECK(replies(1) == 1);
        }
    }
    SECTION("moderation is turned on after the reply") {
        Receive(service, msg);
        options.SetManualModeration(true);
        ok();
        CHECK(service.GetModeratedMessages().empty());
        REQUIRE(allow(true));
        CHECK(replies(1) == 1);
    }
    SECTION("the number of times it was shown") {
        Receive(service, msg);
        service.Display(service.GetMessages()[0]);
        ok();
        REQUIRE(service.GetMessages().size() == 1);
        CHECK(service.GetMessages()[0]._displayCount == 1);
        CHECK_FALSE(service.IsDisplayed(service.GetMessages()[0].GetId())); // Options has cleared the sign
    }
    SECTION("a message of days ago is forgotten, one of 20 hours ago isn't") {
        for (int age : { 5000, 1200 }) {
            CAPTURE(age);
            const size_t before = service.Sent();
            const auto old = Text("+1002", "age " + std::to_string(age), age);
            options.SetMaxMessageAge(0);
            Receive(service, old);
            service.Reset(&options);
            options.SetMaxMessageAge(120);
            Receive(service, Text("+1001", "hello " + std::to_string(age))); // one more reply
            options.SetMaxMessageAge(0);
            Receive(service, old);
            const size_t expected = before + (age == 5000 ? 3 : 2);
            CHECK(replies(expected) == expected);
        }
    }
    SECTION("nothing is forgotten without a maximum age") {
        options.SetMaxMessageAge(0);
        const auto old = Text("+1002", "days ago", 5000);
        Receive(service, old);
        ok();
        Receive(service, old);
        CHECK(replies(2) == 2);
    }
    SECTION("somebody else's message with the same text and time gets its own reply") {
        Receive(service, msg);
        service.Reset(&options);
        auto other = msg;
        other._from = "+1002";
        Receive(service, other);
        CHECK(replies(2) == 2);
    }
}

TEST_CASE("An SMS reply that the service refused is sent again after Ok in the options", "[sms]") {
    SMSDaemonOptions options;
    options.SetMaxMsgAgeMinsForResponse(0);
    options.SetSuccessMessage("Thanks");
    CountingService service(&options);
    const bool throws = GENERATE(false, true);
    CAPTURE(throws);
    service.refuses = throws ? CountingService::THROWS : CountingService::REFUSES; // such as with a wrong phone number
    const auto msg = Text("+1001", "hello", 1);
    auto ok = [&] {
        service.Reset(&options);
        Receive(service, msg);
    };
    // the replies that were tried, once they are all handled
    auto tried = [&](int expected) {
        WaitFor([&] { return service.refused >= expected; });
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        return service.refused.load();
    };

    SECTION("once") {
        Receive(service, msg);
        CHECK(tried(1) == 1);
        // not at every retrieval
        for (int i = 0; i < 3; ++i) Receive(service, msg);
        CHECK(tried(1) == 1);
        ok();
        CHECK(tried(2) == 2);
        service.refuses = CountingService::ACCEPTS;
        for (int i = 0; i < 3; ++i) {
            ok();
            CHECK(WaitFor([&] { return service.Sent() == 1; }));
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        CHECK(service.Sent() == 1);
    }
    SECTION("also when Ok is pressed while it is being sent") {
        service.answers = false;
        Receive(service, msg);
        ok(); // still waiting: not a second time
        service.Reset(&options);
        service.answers = true;
        CHECK(tried(1) == 1);
        service.refuses = CountingService::ACCEPTS;
        Receive(service, msg);
        CHECK(WaitFor([&] { return service.Sent() == 1; }));
        CHECK(tried(1) == 1);
    }
    SECTION("with moderation, for a message that was allowed") {
        options.SetManualModeration(true);
        Receive(service, msg);
        CHECK(tried(0) == 0);
        REQUIRE(service.Moderate(service.GetMessages()[0].GetId(), true));
        REQUIRE(tried(1) == 1);
        service.refuses = CountingService::ACCEPTS;
        ok();
        CHECK(service.GetModeratedMessages().size() == 1);
        CHECK(WaitFor([&] { return service.Sent() == 1; }));
        ok();
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        CHECK(service.Sent() == 1);
    }
    SECTION("a reply that waited until the message was too old for one") {
        options.SetMaxMsgAgeMinsForResponse(10);
        service.refuses = CountingService::ACCEPTS;
        service.answers = false;
        Receive(service, Text("+1002", "first"));
        Receive(service, msg);
        options.SetMaxMsgAgeMinsForResponse(1);
        service.answers = true;
        CHECK(WaitFor([&] { return service.Sent() == 1; }));
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        options.SetMaxMsgAgeMinsForResponse(10);
        ok();
        CHECK(WaitFor([&] { return service.Sent() == 2; }));
    }
}

TEST_CASE("Twilio's answer tells whether it took an SMS reply", "[sms]") {
    CHECK(Twilio::IsAccepted(R"({"sid":"SM1","status":"queued","error_code":null})"));
    CHECK_FALSE(Twilio::IsAccepted(R"({"code":21606,"message":"The From phone number is not valid","status":400})"));
    CHECK_FALSE(Twilio::IsAccepted(""));
    CHECK_FALSE(Twilio::IsAccepted("<html>Bad gateway</html>"));
}

TEST_CASE("An SMS reply that waited too long isn't sent", "[sms]") {
    SMSDaemonOptions options;
    options.SetMaxMessageAge(0);
    options.SetMaxMsgAgeMinsForResponse(10);
    CountingService service(&options);
    service.answers = false;
    service.SendSuccessMessage(Text("+1001", "a"), "Thanks");
    const auto late = Text("+1002", "b", 7);
    service.SendSuccessMessage(late, "Thanks");
    service.SendRejectMessage(late, "Sorry");
    service.SendSuccessMessage(Text("+1003", "c"), "Thanks");
    // too old by now: with a lower limit, as waiting for the clock to pass 10 minutes goes wrong when it is set back
    options.SetMaxMsgAgeMinsForResponse(5);
    service.answers = true;
    REQUIRE(WaitFor([&] {
        std::lock_guard<std::mutex> l(service.lock);
        return !service.sent.empty() && service.sent.back() == "+1003 Thanks";
    }));
    std::lock_guard<std::mutex> l(service.lock);
    CHECK(service.sent == std::vector<std::string>{ "+1001 Thanks", "+1003 Thanks" });
}

TEST_CASE("SMS account settings can be read while they are changed", "[sms]") {
    TempDir dir;
    const std::string folder = dir.path.string();
    const std::string a(40, 'a'), b(90, 'b');
    SMSDaemonOptions options;
    auto set = [&](const std::string& text) {
        options.SetUser(text);
        options.SetSID(text);
        options.SetToken(text);
        options.SetPhone(text);
        options.SetSuccessMessage(text);
        options.SetRejectMessage(text);
    };
    set(a);
    options.Save(folder);
    CountingService service(&options);

    std::atomic_bool done{ false };
    std::atomic<int> wrong{ 0 };
    std::thread reader([&] { // as the threads that fetch messages and send replies do
        while (!done) {
            for (const auto& text : { service.GetUser(), service.GetSID(), service.GetToken(), service.GetPhone(),
                                      options.GetSuccessMessage().ToStdString(), options.GetRejectMessage().ToStdString() }) {
                if (text != a && text != b) ++wrong;
            }
        }
    });
    for (int i = 0; i < 1000; ++i) {
        for (int j = 0; j < 20; ++j) {
            set(j % 2 == 0 ? b : a);
        }
        if (i % 10 == 0) options.Load(folder);
    }
    done = true;
    reader.join();
    CHECK(wrong == 0);
}

TEST_CASE("A new retrieve interval is used at once", "[sms]") {
    SMSDaemonOptions options;
    options.SetRetrieveInterval(600);
    CountingService service(&options);
    service.Start();
    REQUIRE(WaitFor([&] { return service.retrieved == 1; }));
    options.SetRetrieveInterval(1);
    service.Reset(&options);
    CHECK(WaitFor([&] { return service.retrieved >= 2; }));
}

TEST_CASE("The SMS queue is always valid JSON", "[sms]") {
    const std::wstring start = L"{\"result\":\"ok\",\"reference\":\"r\",\"messages\":[";
    auto build = [&](int messages, size_t maxChars, int waitingFrom) {
        std::vector<SMSQueueAnswer::Message> list;
        for (int i = 0; i < messages; ++i) {
            list.push_back({ L"{\"id\":\"" + std::to_wstring(i) + L"\"}", i >= waitingFrom });
        }
        const auto res = SMSQueueAnswer::Build(start, list, maxChars);
        CHECK(res.size() <= maxChars);
        const auto text = wxString(res).utf8_string();
        CAPTURE(text);
        REQUIRE(nlohmann::json::accept(text));
        return nlohmann::json::parse(text);
    };

    CHECK(build(0, 4095, 0)["messages"].empty());
    const auto all = build(100, std::wstring::npos, 0);
    CHECK(all["messages"].size() == 100);
    CHECK_FALSE(all.contains("notlisted"));

    // the 4096 characters of an older xSchedule: the ones waiting to be allowed come first
    const auto some = build(1000, 4095, 990);
    const auto& list = some["messages"];
    CHECK(list.size() + std::stoul(some["notlisted"].get<std::string>()) == 1000);
    CHECK(list.size() > 200);
    CHECK(list.back()["id"] == "999");
    CHECK(list[list.size() - 10]["id"] == "990");
    CHECK(list[0]["id"] == "0");
}

namespace {
std::wstring __answer;

// as xSMSDaemon does it, and as it did it before
bool AnswerCutOff(const char*, const wchar_t*, const wchar_t*, const wchar_t*, wchar_t* response, size_t size) {
    wcsncpy(response, __answer.c_str(), size - 1);
    response[size - 1] = 0;
    return true;
}
bool AnswerCutOffHalf(const char*, const wchar_t*, const wchar_t*, const wchar_t*, wchar_t* response, size_t size) {
    wcsncpy(response, __answer.c_str(), (size / 2) - 1);
    return true;
}
bool AnswerNothing(const char*, const wchar_t*, const wchar_t*, const wchar_t*, wchar_t*, size_t) {
    return false;
}
}

TEST_CASE("A plugin's long answer to a web request arrives whole or not at all", "[sms][plugin]") {
    std::wstring res;
    for (auto plugin : { AnswerCutOff, AnswerCutOffHalf }) {
        for (size_t length : { 0, 10, 4095, 4096, 100000 }) {
            CAPTURE(length);
            __answer = std::wstring(length, L'x');
            CHECK(PluginWebAnswer::Get(plugin, "c", L"", L"", L"r", res));
            CHECK(res == __answer);
        }

        __answer = std::wstring(300000, L'x');
        CHECK_FALSE(PluginWebAnswer::Get(plugin, "c", L"", L"", L"a \"r\"\r\n\t\\", res));
        const auto json = nlohmann::json::parse(wxString(res).utf8_string());
        CHECK(json["result"] == "failed");
        CHECK(json["reference"] == "a \"r\"\r\n\t\\");
    }

    // the longest answer that isn't taken as cut off
    __answer = std::wstring(PluginWebAnswer::MAX_CHARS - 2, L'x');
    CHECK(PluginWebAnswer::Get(AnswerCutOff, "c", L"", L"", L"r", res));
    CHECK(res == __answer);
    __answer += L'x';
    CHECK_FALSE(PluginWebAnswer::Get(AnswerCutOff, "c", L"", L"", L"r", res));

    CHECK_FALSE(PluginWebAnswer::Get(AnswerNothing, "c", L"", L"", L"r", res));
    CHECK(res.empty());
}
