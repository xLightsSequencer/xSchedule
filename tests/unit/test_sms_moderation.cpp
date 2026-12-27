// Which SMS messages are accepted, and the replies to them. Nothing is ever sent.

#include <catch2/catch_test_macros.hpp>

#include <nlohmann/json.hpp>

#include <wx/xml/xml.h>

#include <atomic>
#include <chrono>
#include <fstream>
#include <string>
#include <thread>
#include <vector>

#include "support/TempDir.h"
#include "xSMSDaemon/SMSService.h"

#if !__has_include("test_sms_plugin.cpp") // which has its own
#include "xSMSDaemon/xSMSDaemonApp.h"

p_xSchedule_Action xSMSDaemonApp::GetAction() {
    return [](const char*, const wchar_t*, const char*, char* buffer, size_t bufferSize) {
        if (bufferSize > 0) buffer[0] = 0;
        return true;
    };
}
#endif

namespace {
class CountingService : public SMSService {
public:
    std::atomic<int> sent{ 0 };

    explicit CountingService(SMSDaemonOptions* options) : SMSService(options) {}
    ~CountingService() override { StopThread(); }
    std::string GetServiceName() const override { return "Counting"; }
    bool RetrieveMessages() override { return false; }
    bool SendSMS(const std::string&, const std::string&) override {
        ++sent;
        return true;
    }
    // the replies sent up to now, also when they are sent by another thread
    int Sent(int expected) {
        for (int i = 0; i < 1000 && sent < expected; ++i) {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(50));
        return sent;
    }
};

SMSMessage Text(const std::string& text) {
    SMSMessage msg;
    msg._timestamp = wxDateTime::Now().MakeGMT();
    msg._from = "+1001";
    msg._rawMessage = text;
    return msg;
}

// the text as a service sends it with \uXXXX, on its way through the plugin
std::string Escaped(const std::string& text) {
    std::string json = "{\"t\":" + nlohmann::json(text).dump(-1, ' ', true) + "}";
    SMSService::ProtectUnicodeEscapes(json);
    return nlohmann::json::parse(json)["t"].get<std::string>();
}

// the lists in a show folder
struct Lists {
    TempDir dir;
    Lists(const std::vector<std::string>& blacklist, const std::vector<std::string>& whitelist) {
        Write("Blacklist.txt", blacklist);
        Write("Whitelist.txt", whitelist);
        SMSMessage::SetShowDir(dir.path.string());
    }
    ~Lists() { SMSMessage::SetShowDir(""); }
    void Write(const std::string& name, const std::vector<std::string>& lines) {
        std::ofstream file(dir.path / name, std::ios::binary);
        for (const auto& line : lines) file << line << "\n";
    }
};

void CheckBlacklist(const std::vector<std::string>& messages, bool passes) {
    for (const auto& text : messages) {
        CAPTURE(text);
        CHECK(Text(text).PassesBlacklist() == passes);
        CHECK(Text(Escaped(text)).PassesBlacklist() == passes);
    }
}

void CheckWhitelist(const std::vector<std::string>& messages, bool passes) {
    for (const auto& text : messages) {
        CAPTURE(text);
        CHECK(Text(text).PassesWhitelist() == passes);
        CHECK(Text(Escaped(text)).PassesWhitelist() == passes);
    }
}

#define SMILE "\xF0\x9F\x98\x80"   // U+1F600
#define ANGRY "\xF0\x9F\x98\xA1"   // U+1F621
#define HEART "\xE2\x9D\xA4"       // U+2764
#define EMOJI "\xEF\xB8\x8F"       // U+FE0F, after a heart
#define JOINER "\xE2\x80\x8D"      // U+200D
#define APOSTROPHE "\xE2\x80\x99"  // U+2019
#define E_ACUTE "\xC3\xA9"
}

TEST_CASE("The SMS success response is sent once", "[sms]") {
    SMSDaemonOptions options;
    options.SetSuccessMessage("Thanks");
    CountingService service(&options);
    auto msg = Text("hello");

    SECTION("on arrival without moderation") {
        service.AddMessage(msg);
        CHECK(service.Sent(1) == 1);
    }
    SECTION("when it is allowed with moderation") {
        options.SetManualModeration(true);
        service.AddMessage(msg);
        CHECK(service.Sent(0) == 0);
        REQUIRE(service.Moderate(msg.GetId(), true));
        CHECK(service.Sent(1) == 1);
        // hiding it and allowing it again
        REQUIRE(service.Moderate(msg.GetId(), false));
        REQUIRE(service.Moderate(msg.GetId(), true));
        CHECK(service.Sent(1) == 1);
    }
    SECTION("the reject response doesn't wait for moderation") {
        options.SetManualModeration(true);
        options.SetRejectMessage("Sorry");
        options.SetAcceptOneWordOnly(true);
        auto two = Text("two words");
        service.AddMessage(two);
        CHECK(service.Sent(1) == 1);
    }
}

TEST_CASE("The SMS blacklist finds a word next to any punctuation or emoji", "[sms]") {
    Lists lists({ "badword", "b!dword", "sh!+", "=", ANGRY, HEART EMOJI, E_ACUTE "lan", "children's", "d" APOSTROPHE "or", "bad phrase",
                  "\xD0\xBF\xD0\xBB\xD0\xBE\xD1\x85\xD0\xBE" }, {});

    CheckBlacklist({ "badword", "BadWord", "a badword.", "badword? yes", "badword!", "!badword", "hi!badword!!", "badword|x", "@badword", "badword" SMILE,
                     SMILE "badword", "badword" HEART EMOJI, "\xE2\x80\x9C" "badword\xE2\x80\x9D", "\xE2\x80\x98" "badword" APOSTROPHE, "'badword'",
                     "badword\xE2\x80\xA6", "no\xE2\x80\x94" "badword", "\xC2\xA1" "badword!", "\xC2\xAB" "badword\xC2\xBB", "badword+", "{badword}",
                     "badword\xEF\xBC\x81", "badword" JOINER },
                   false);
    // entries that hold punctuation, an apostrophe or other letters themselves
    CheckBlacklist({ "b!dword", "b!dword!", SMILE "b!dword", "sh!+", "sh!+!", "a = b", E_ACUTE "lan!", "children's!", "children" APOSTROPHE "s", "d" APOSTROPHE "or!",
                     "\xD0\xBF\xD0\xBB\xD0\xBE\xD1\x85\xD0\xBE!" },
                   false);
    CheckBlacklist({ ANGRY, "hi" ANGRY, SMILE ANGRY ANGRY, HEART EMOJI, HEART, "love" HEART "you" }, false);

    CheckBlacklist({ "hello", "badwords", "a badwordy one", "badword's", "badword" APOSTROPHE "s", "bad word", "b!dwords", "ab!dword", "children", "or", "a=b", "elan",
                     E_ACUTE "lans", "\xC3\xA9t" E_ACUTE, SMILE, "hi " SMILE "!", "\xD0\xBF\xD0\xBB\xD0\xBE\xD1\x85\xD0\xBE\xD0\xB9", ANGRY JOINER SMILE },
                   true);
    // the end of the file is not an entry: these have nothing between two of the characters
    CheckBlacklist({ "hello. world", "wow... nice", "hello  world", "#lights", "bad phrase" }, true);
}

TEST_CASE("The SMS whitelist accepts a word next to any punctuation or emoji", "[sms]") {
    Lists lists({}, { "goodword", "merry", "anna", "maria", "d'arc", "o" APOSTROPHE "brien", "zo" E_ACUTE, SMILE,
                      "\xE0\xA4\x95\xE0\xA4\xBE\xE0\xA4\xAE",                                       // Hindi, with a vowel sign
                      "\xD9\x85\xDB\x8C\xE2\x80\x8C\xD8\xAE\xD9\x88\xD8\xA7\xD9\x87\xD9\x85" });    // Persian, with a joiner inside

    CheckWhitelist({ "goodword", "GoodWord merry", "goodword!", "goodword. merry", "goodword" ANGRY, "goodword " ANGRY, ANGRY "goodword" HEART EMOJI,
                     "goodword" HEART "merry", "\xE2\x80\x9C" "goodword\xE2\x80\x9D", "'goodword'", "goodword\xE2\x80\xA6", "goodword\xE2\x80\x94merry", "goodword + merry",
                     "Anna-Maria", "D'Arc", "D" APOSTROPHE "Arc", "O" APOSTROPHE "Brien" ANGRY, "zo" E_ACUTE, "zo" E_ACUTE ANGRY, SMILE, "goodword " SMILE,
                     "\xE0\xA4\x95\xE0\xA4\xBE\xE0\xA4\xAE", "\xE0\xA4\x95\xE0\xA4\xBE\xE0\xA4\xAE!" ANGRY,
                     "\xD9\x85\xDB\x8C\xE2\x80\x8C\xD8\xAE\xD9\x88\xD8\xA7\xD9\x87\xD9\x85" ANGRY },
                   true);
    CheckWhitelist({ "other", "other!", "other" SMILE, "goodword other", "goodword" ANGRY "other", "goodwords", "goodword's", "arc", "d", "Anna-Other", "zo", "lan" E_ACUTE,
                     "\xE0\xA4\x95\xE0\xA4\xBE",                    // a part of the word
                     ANGRY, HEART EMOJI, ANGRY ANGRY, "\xE2\x80\xA6" }, // no word at all
                   false);
}
