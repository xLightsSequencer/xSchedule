// The SMS plugin: every message is handled once, also after a restart, and the filters use what is in their files and
// what the profanity service says. The answers of all services are made up: nothing is ever sent.

#include <catch2/catch_test_macros.hpp>

#include <nlohmann/json.hpp>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "support/TempDir.h"
#include "xSMSDaemon/Bandwidth.h"
#include "xSMSDaemon/SMSService.h"
#include "xSMSDaemon/Twilio.h"
#include "xSMSDaemon/voip_ms.h"

namespace {
const std::string CLEAN = "false";

// a service without its thread, so that nothing depends on time
class QuietService : public SMSService {
public:
    std::string profanityAnswer = CLEAN;
    std::vector<std::string> asked;

    explicit QuietService(SMSDaemonOptions* options) : SMSService(options) {}
    ~QuietService() override { StopThread(); }
    std::string GetServiceName() const override { return "Quiet"; }
    bool RetrieveMessages() override { return false; }
    bool SendSMS(const std::string&, const std::string&) override { return true; }
    std::string AskProfanityService(const std::string& url) override {
        asked.push_back(url);
        return profanityAnswer;
    }
    // true if it was put on the list
    bool Receive(SMSMessage msg) { return AddMessage(msg); }
    std::vector<std::string> Shown() {
        std::vector<std::string> res;
        for (const auto& m : GetMessages()) res.push_back(m._message);
        return res;
    }
};

SMSMessage Text(const std::string& from, const std::string& text, int ageMins = 1) {
    static const wxDateTime now = wxDateTime::Now().MakeGMT();
    SMSMessage msg;
    msg._timestamp = now - wxTimeSpan::Minutes(ageMins);
    msg._from = from;
    msg._rawMessage = text;
    return msg;
}

void AddWord(SMSDaemonOptions& options, const std::string& name) {
    auto* word = new MagicWord();
    word->SetMagicWord(name);
    word->SetCommand("Play");
    options.AddMagicWord(word);
}

struct ShowDir {
    TempDir dir;
    ShowDir() { SMSMessage::SetShowDir(dir.path.string()); }
    ~ShowDir() { SMSMessage::SetShowDir(""); }
    void Write(const std::string& name, const std::string& text) { std::ofstream(dir.path / name, std::ios::binary) << text; }
    std::string Read(const std::string& name) {
        std::ifstream in(dir.path / name, std::ios::binary);
        return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
    }
};
}

TEST_CASE("Two visitors can send the same SMS in the same second", "[sms]") {
    SMSDaemonOptions options;
    QuietService service(&options);
    CHECK(service.Receive(Text("+1001", "hello")));
    CHECK(service.Receive(Text("+1002", "hello")));
    CHECK_FALSE(service.Receive(Text("+1001", "hello"))); // retrieved again
    CHECK(service.GetMessages().size() == 2);
}

TEST_CASE("After a restart an SMS is not handled again", "[sms]") {
    ShowDir show;
    SMSDaemonOptions options;
    options.Load(show.dir.path.string());
    options.SetSuccessMessage("Thanks");
    options.SetAcceptOneWordOnly(true);
    AddWord(options, "snow");
    const auto text = Text("+1001", "hello");
    const auto magic = Text("+1002", "snow");
    const auto rejected = Text("+1003", "two words");

    SECTION("magic words, rejected messages and replies") {
        {
            QuietService service(&options);
            CHECK(service.Receive(text));
            service.Receive(magic);
            service.Receive(rejected);
            REQUIRE(service.GetMessages().size() == 1);
            service.Display(service.GetMessages()[0]);
        }
        options.SetSuccessMessage(""); // nothing sends a reply here
        options.SetAcceptOneWordOnly(false);
        QuietService service(&options);
        CHECK(service.Receive(text)); // it is still shown
        REQUIRE(service.GetMessages().size() == 1);
        CHECK(service.GetMessages()[0]._displayCount == 1);
        // with these options and no magic word it would be shown if it were handled again
        while (!options.GetMagicWords().empty()) options.DeleteMagicWord(options.GetMagicWords().front()->GetId());
        CHECK_FALSE(service.Receive(magic));
        CHECK_FALSE(service.Receive(rejected));
        CHECK(service.Receive(Text("+1004", "snow")));
    }
    SECTION("they still count for the maximum per phone") {
        options.SetMaximumMessagesPerPhone(1);
        { QuietService(&options).Receive(magic); }
        QuietService service(&options);
        CHECK_FALSE(service.Receive(magic));
        CHECK_FALSE(service.Receive(Text("+1002", "hello")));
        CHECK(service.Receive(Text("+1001", "hello")));
    }
    SECTION("one that was over the maximum per phone still doesn't count") {
        options.SetAcceptOneWordOnly(false);
        options.SetSuccessMessage("");
        options.SetMaximumMessagesPerPhone(2);
        const auto one = Text("+1001", "one", 5), two = Text("+1001", "two", 4), three = Text("+1001", "three", 3);
        const auto newestFirst = { three, two, one }; // as the services give them
        {
            QuietService service(&options);
            CHECK(service.Receive(one));
            CHECK(service.Receive(two));
            CHECK_FALSE(service.Receive(three));
        }
        {
            QuietService service(&options);
            for (const auto& m : newestFirst) service.Receive(m);
            CHECK(service.Shown() == std::vector<std::string>{ "two", "one" });
        }
        // nor when the maximum is raised
        QuietService service(&options);
        for (const auto& m : newestFirst) service.Receive(m);
        options.SetMaximumMessagesPerPhone(3);
        for (const auto& m : newestFirst) service.Receive(m);
        CHECK(service.Receive(Text("+1001", "four", 2)));
        CHECK_FALSE(service.Receive(Text("+1001", "five", 1)));
    }
    SECTION("what was allowed stays allowed") {
        {
            QuietService service(&options);
            service.Receive(text);
            REQUIRE(service.Moderate(service.GetMessages()[0].GetId(), true));
        }
        const auto file = nlohmann::json::parse(show.Read("xSMSDaemon_handled.json"));
        REQUIRE(file["messages"].size() == 1);
        QuietService service(&options);
        service.Receive(text);
        REQUIRE(service.GetModeratedMessages().size() == 1);
        // hidden and allowed again: not the first time, so no second reply
        const int id = service.GetMessages()[0].GetId();
        REQUIRE(service.Moderate(id, false));
        REQUIRE(service.Moderate(id, true));
        CHECK_FALSE(service.GetMessages()[0].IsFirstModeratedOk());
    }
    SECTION("the file holds no phone number or text") {
        {
            QuietService service(&options);
            service.Receive(magic);
        }
        const std::string file = show.Read("xSMSDaemon_handled.json");
        CHECK(file.find("done") != std::string::npos);
        CHECK(file.find("1002") == std::string::npos);
        CHECK(file.find("snow") == std::string::npos);
    }
    SECTION("messages that are too old to come again are forgotten") {
        options.SetMaxMessageAge(3000);
        {
            QuietService service(&options);
            service.Receive(Text("+1005", "snow", 2000));
            service.Receive(magic);
        }
        CHECK(nlohmann::json::parse(show.Read("xSMSDaemon_handled.json"))["messages"].size() == 2);
        options.SetMaxMessageAge(10);
        { QuietService service(&options); }
        CHECK(nlohmann::json::parse(show.Read("xSMSDaemon_handled.json"))["messages"].size() == 1);
    }
    SECTION("a file that can't be read is replaced") {
        show.Write("xSMSDaemon_handled.json", "{\"messages\":{\"x\":");
        {
            QuietService service(&options);
            service.Receive(magic);
        }
        CHECK(nlohmann::json::parse(show.Read("xSMSDaemon_handled.json"))["messages"].size() == 1);
    }
}

TEST_CASE("An SMS reply that was still waiting at a restart is sent after it", "[sms]") {
    struct SlowService : QuietService {
        std::mutex lock;
        std::vector<std::string> sent;
        std::atomic_bool isSlow{ true }, hasBegun{ false };
        using QuietService::QuietService;
        ~SlowService() override { StopThread(); }
        bool IsStopping() {
            bool looked = false;
            AddMessages(nlohmann::json{ 1 }, [&looked](const nlohmann::json&, SMSMessage&) {
                looked = true;
                return false;
            });
            return !looked;
        }
        bool SendSMS(const std::string& number, const std::string&) override {
            hasBegun = true;
            while (isSlow && !IsStopping()) std::this_thread::sleep_for(std::chrono::milliseconds(1));
            std::lock_guard<std::mutex> l(lock);
            sent.push_back(number);
            return true;
        }
        std::vector<std::string> Sent(size_t expected) {
            const auto giveUp = std::chrono::steady_clock::now() + std::chrono::seconds(20);
            for (;;) {
                {
                    std::lock_guard<std::mutex> l(lock);
                    if (sent.size() >= expected || std::chrono::steady_clock::now() > giveUp) return sent;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        }
    };
    ShowDir show;
    SMSDaemonOptions options;
    options.Load(show.dir.path.string());
    options.SetSuccessMessage("Thanks");
    options.SetRejectMessage("Sorry");
    options.SetAcceptOneWordOnly(true);
    const std::vector<SMSMessage> messages = { Text("+1001", "hello"), Text("+1002", "hello"), Text("+1003", "two words") };
    {
        SlowService service(&options);
        for (const auto& m : messages) service.Receive(m);
        service.SaveHandled(); // as after each retrieval
        const auto giveUp = std::chrono::steady_clock::now() + std::chrono::seconds(20);
        while (!service.hasBegun && std::chrono::steady_clock::now() < giveUp) std::this_thread::sleep_for(std::chrono::milliseconds(1));
        service.StopThread(); // finishes the first and drops the others
        CHECK(service.Sent(0) == std::vector<std::string>{ "+1001" });
    }
    SlowService service(&options);
    service.isSlow = false;
    for (const auto& m : messages) service.Receive(m);
    CHECK(service.Sent(2) == std::vector<std::string>{ "+1002", "+1003" });
}

TEST_CASE("An SMS reply that was dropped is not remembered as sent", "[sms]") {
    SMSReplyQueue queue([](const SMSMessage&, const std::string&) {});
    queue.RequestStop();
    queue.Add(Text("+1001", "hello"), "Thanks");
    std::vector<SMSMessage> notSent;
    CHECK(queue.Stop(&notSent) == 1);
    REQUIRE(notSent.size() == 1);
    CHECK(notSent[0]._from == "+1001");

    ShowDir show;
    SMSHandled handled(show.dir.path.string());
    auto msg = Text("+1001", "hello");
    msg._answered = true;
    handled.Set(msg, false);
    REQUIRE(handled.Find(msg) != nullptr);
    CHECK(handled.Find(msg)->answered);
    handled.Save();
    REQUIRE(SMSHandled(show.dir.path.string()).Find(msg) != nullptr);
    msg._answered = false;
    handled.Set(msg, false);
    CHECK(handled.Find(msg) == nullptr);
}

TEST_CASE("A magic word can have accented letters", "[sms]") {
    struct {
        const char *word, *text;
    } const pairs[] = {
        { "NO\xC3\x8BL", "no\xC3\xABl" }, // as UTF-8
        { "NO\xC3\x8BL", "No!!u!!00eb" "l!" }, // as the services send it
        { "no\xC3\xABl", "NO!!u!!00CBL" },
        { "let's go", "Let!!u!!2019s  go." }, // phones type a curly apostrophe
        { "\xF0\x9F\x8E\x84", "!!u!!d83c!!u!!df84" }, // an emoji
        { "snow", " SNOW! " }
    };
    for (const auto& p : pairs) {
        CAPTURE(p.word, p.text);
        for (const bool upperCase : { false, true }) {
            SMSDaemonOptions options;
            options.SetUpperCase(upperCase);
            AddWord(options, p.word);
            QuietService service(&options);
            CHECK_FALSE(service.Receive(Text("+1001", p.text)));
            CHECK(service.Receive(Text("+1002", "nol")));
        }
    }
}

TEST_CASE("Display in upper case knows accented letters", "[sms]") {
    CHECK(SMSMessage::InCapitals("joyeux no\xC3\xABl \xC3\xBF 1\xC3\xB7") == "JOYEUX NO\xC3\x8BL \xC5\xB8 1\xC3\xB7");
    CHECK(SMSMessage::InCapitals("\xD0\xB6\xD1\x91 \xCF\x83\xCF\x82 \xC5\x82\xC4\xB1 stra\xC3\x9F" "e") == "\xD0\x96\xD0\x81 \xCE\xA3\xCE\xA3 \xC5\x81\xC4\xB1 STRA\xC3\x9F" "E");
    CHECK(SMSMessage::InCapitals("\xE9t") == "\xE9T"); // not UTF-8

    SMSDaemonOptions options;
    options.SetUpperCase(true);
    QuietService service(&options);
    service.Receive(Text("+1001", "no!!u!!00ebl !!u!!d83c!!u!!df84"));
    REQUIRE(service.GetMessages().size() == 1);
    CHECK(service.GetMessages()[0]._wmessage == std::wstring{ L'N', L'O', (wchar_t)0xCB, L'L', L' ', (wchar_t)0xD83C, (wchar_t)0xDF84 });
}

TEST_CASE("An SMS that can't be read doesn't hold up the ones behind it", "[sms]") {
    SMSDaemonOptions options;
    options.SetMaxMessageAge(0);
    for (const std::string bad : { "null", "5", "\"one\"" }) {
        CAPTURE(bad);
        const size_t expected = bad == "\"one\"" ? 2 : 1;
        {
            Twilio service(&options);
            const std::string start = "{\"direction\":\"inbound\",\"date_created\":\"Sat, 10 Jun 2017 14:03:59 +0000\",\"from\":\"+1\",\"body\":";
            CHECK(service.AddAnswer("{\"messages\":[" + start + bad + "}," + start + "\"two\"}]}", ""));
            CHECK(service.GetMessages().size() == expected);
        }
        {
            Voip_ms service(&options);
            const std::string start = "{\"type\":\"1\",\"date\":\"2017-06-10 14:03:59\",\"contact\":\"1\",\"message\":";
            CHECK(service.AddAnswer("{\"status\":\"success\",\"sms\":[" + start + bad + "}," + start + "\"two\"}]}", ""));
            CHECK(service.GetMessages().size() == expected);
        }
        {
            Bandwidth service(&options);
            const std::string start = "{\"direction\":\"in\",\"time\":\"2017-06-10T14:03:59Z\",\"from\":\"+1\",\"text\":";
            CHECK(service.AddAnswer("[" + start + bad + "}," + start + "\"two\"}]", ""));
            CHECK(service.GetMessages().size() == expected);
        }
    }
}

TEST_CASE("A Bandwidth reply is valid JSON whatever is in it", "[sms]") {
    for (const std::string text : { "Thanks", "\"Ho ho ho\"", "One\nTwo", "a\\b", "No\xC3\xABl {phone}" }) {
        CAPTURE(text);
        const auto body = nlohmann::json::parse(Bandwidth::GetBody("+1001", "+1002", text), nullptr, false);
        REQUIRE(body.is_object());
        CHECK(body == nlohmann::json{ { "from", "+1001" }, { "to", "+1002" }, { "text", text } });
    }
}

TEST_CASE("A change of an SMS list file is used for the next message", "[sms][lists]") {
    ShowDir show;
    show.Write("PhoneBlacklist.txt", "+1001\n");
    show.Write("Blacklist.txt", "rude\n");
    show.Write("Whitelist.txt", "hello\n");
    CHECK_FALSE(Text("+1001", "hello").PassesPhoneBlacklist());
    CHECK(Text("+1002", "hello").PassesPhoneBlacklist());
    CHECK(Text("+1", "ruder").PassesBlacklist());
    CHECK_FALSE(Text("+1", "there").PassesWhitelist());

    show.Write("PhoneBlacklist.txt", "+1001\n+1002\n");
    show.Write("Blacklist.txt", "rude\nruder\n");
    show.Write("Whitelist.txt", "hello\nthere\n");
    CHECK_FALSE(Text("+1002", "hello").PassesPhoneBlacklist());
    CHECK_FALSE(Text("+1", "ruder").PassesBlacklist());
    CHECK(Text("+1", "there").PassesWhitelist());

    // gone for a moment, as while an editor saves it: it still holds
    std::filesystem::remove(show.dir.path / "PhoneBlacklist.txt");
    CHECK_FALSE(Text("+1002", "hello").PassesPhoneBlacklist());
    show.Write("PhoneBlacklist.txt", "");
    CHECK(Text("+1002", "hello").PassesPhoneBlacklist());
}

TEST_CASE("An SMS waits while the profanity service gives no answer", "[sms]") {
    SMSDaemonOptions options;
    options.SetUsePurgoMalum(true);
    options.SetMaximumMessagesPerPhone(1);
    QuietService service(&options);
    const auto msg = Text("+1001", "Tom & Jerry <3");

    for (const bool reject : { true, false }) {
        CAPTURE(reject);
        options.SetRejectProfanity(reject);
        for (const std::string answer : { "", "<html>Service unavailable</html>", "<PurgoMalum><error>Try again</error></PurgoMalum>" }) {
            CAPTURE(answer);
            service.profanityAnswer = answer;
            CHECK_FALSE(service.Receive(msg));
            CHECK(service.GetMessages().empty());
        }
    }
    CHECK(service.asked.size() == 6);

    SECTION("then it is shown") {
        options.SetRejectProfanity(true);
        service.profanityAnswer = "false\r\n";
        CHECK(service.Receive(msg));
        CHECK(service.Shown() == std::vector<std::string>{ "Tom & Jerry <3" });
    }
    SECTION("or shown as the service gives it back, without its XML codes") {
        service.profanityAnswer = "<?xml version=\"1.0\"?><PurgoMalum><result>Tom &amp; Jerry &lt;3 &amp;lt; ***</result></PurgoMalum>";
        CHECK(service.Receive(msg));
        CHECK(service.Shown() == std::vector<std::string>{ "Tom & Jerry <3 &lt; ***" });
    }
    SECTION("or refused, once") {
        options.SetRejectProfanity(true);
        service.profanityAnswer = "true";
        CHECK_FALSE(service.Receive(msg));
        CHECK_FALSE(service.Receive(msg));
        CHECK(service.asked.size() == 7);
    }
}

TEST_CASE("The profanity service is not asked about an SMS without text", "[sms]") {
    SMSDaemonOptions options;
    options.SetUsePurgoMalum(true);
    QuietService service(&options);
    service.profanityAnswer = "<PurgoMalum><error>No Input</error></PurgoMalum>";
    for (const bool reject : { true, false }) {
        CAPTURE(reject);
        options.SetRejectProfanity(reject);
        for (int i = 0; i < 3; ++i) CHECK_FALSE(service.Receive(Text("+1001", "", reject ? 1 : 2)));
    }
    CHECK(service.asked.empty());
}

TEST_CASE("While the profanity service can't be reached it is asked once in each retrieval", "[sms]") {
    SMSDaemonOptions options;
    options.SetUsePurgoMalum(true);
    options.SetRejectProfanity(true);
    QuietService service(&options);
    const auto retrieve = [&service] {
        return service.AddMessages(nlohmann::json{ "one", "two", "three" }, [](const nlohmann::json& text, SMSMessage& msg) {
            msg = Text("+1001", text.get<std::string>());
            return true;
        });
    };
    service.profanityAnswer = "";
    CHECK_FALSE(retrieve());
    CHECK(service.asked.size() == 1);
    CHECK_FALSE(retrieve());
    CHECK(service.asked.size() == 2);

    service.profanityAnswer = CLEAN;
    CHECK(retrieve());
    CHECK(service.GetMessages().size() == 3);
}
