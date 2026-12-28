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

// whether a message is shown after all steps in the plugin
bool IsShown(SMSDaemonOptions& options, const std::string& text) {
    CountingService service(&options);
    auto msg = Text(text);
    service.AddMessage(msg);
    return !service.GetMessages().empty();
}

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
#define DOT "\xC2\xB7"             // U+00B7
#define FILLER "\xE3\x85\xA4"      // U+3164
#define BLACK_FLAG "\xF0\x9F\x8F\xB4" // U+1F3F4, in front of the tags gbeng or gbsct and the end tag
#define TAG(c) "\xF3\xA0\x81" c
#define ENGLAND TAG("\xA7") TAG("\xA2") TAG("\xA5") TAG("\xAE") TAG("\xA7") TAG("\xBF")
#define SCOTLAND TAG("\xA7") TAG("\xA2") TAG("\xB3") TAG("\xA3") TAG("\xB4") TAG("\xBF")
#define SNOWMAN "\xE2\x98\x83"     // U+2603
#define BOM "\xEF\xBB\xBF"
#define FLAG "\xF0\x9F\x87\xA8\xF0\x9F\x87\xA6"         // Canada
#define FLAG_LISTED "\xF0\x9F\x87\xBA\xF0\x9F\x87\xB8"  // USA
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
    // between single quotes, but not with more letters after the apostrophe
    CheckBlacklist({ "'b!dword'", "'sh!+'", "\xE2\x80\x98" "b!dword" APOSTROPHE, "say 'b!dword', no", "''b!dword''", "b!dword" APOSTROPHE JOINER, "b!dword" JOINER SMILE }, false);
    CheckBlacklist({ "b!dword's", "b!dword" APOSTROPHE "s", "l'b!dword", "b!dword" JOINER "s" }, true);
    // the middle dot is a letter in some languages, but not at the end of a word
    CheckBlacklist({ "badword" DOT, DOT "badword", "b!dword" DOT, "badword" APOSTROPHE DOT }, false);
    CheckBlacklist({ "bad" DOT "word", "badword" DOT "s" }, true);
    // the end of the file is not an entry: these have nothing between two of the characters
    CheckBlacklist({ "hello. world", "wow... nice", "hello  world", "#lights", "bad phrases" }, true);
}

TEST_CASE("The SMS whitelist accepts a word next to any punctuation or emoji", "[sms]") {
    Lists lists({}, { "goodword", "merry", "anna", "maria", "d'arc", "o" APOSTROPHE "brien", "zo" E_ACUTE, SMILE, FLAG_LISTED,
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
    // symbols that are letters, also those of flags, can spell a word
    CheckWhitelist({ "goodw\xE2\x93\x9E\xE2\x93\xA1\xE2\x93\x93", "merry \xE2\x93\x91\xE2\x93\x90\xE2\x93\x93",      // circled ord, bad
                     "merry \xF0\x9F\x84\xB1\xF0\x9F\x84\xB0\xF0\x9F\x84\xB3",                                  // squared BAD
                     "merry \xF0\x9F\x85\xB1\xF0\x9F\x85\xB0", "merry \xF0\x9F\x84\x91", "merry \xE2\x92\x9D",   // black squares, in brackets
                     "merry \xE2\x84\xAC", "merry \xE2\x85\xBE\xE2\x85\xB0\xE2\x85\xBC",                          // script B, Roman numerals dil
                     "merry \xF0\x9F\x87\xA7\xF0\x9F\x87\xA6\xF0\x9F\x87\xA9\xF0\x9F\x87\xA9", "merry" FLAG, // flag letters BADD
                     "merry\xF0\x9F\x86\x8E", "merry\xE2\x82\xB3\xE2\x82\xB4\xE2\x82\xB4", "merry \xC2\xA9" },                  // AB button, currency signs, (c)
                   false);
    CheckWhitelist({ "merry " FLAG_LISTED, FLAG_LISTED, "merry \xE2\x91\xA0" }, true); // circled 1
}

TEST_CASE("The SMS word lists don't see invisible characters", "[sms]") {
    Lists lists({ "badword", "b!dword", "aw" "\xE2\x80\x8B" "ful" }, { "goodword", "merry", "anna", SNOWMAN EMOJI });
    // soft hyphen, zero width space, right to left mark, word joiner, variation selector, byte order mark, tag, control character
    for (const std::string invisible : { "\xC2\xAD", "\xE2\x80\x8B", "\xE2\x80\x8F", "\xE2\x81\xA0", EMOJI, BOM, "\xF3\xA0\x81\x81", "\x01" }) {
        CheckBlacklist({ "bad" + invisible + "word", invisible + "badword", "b" + invisible + "!dword", "a" + invisible + "wful!" }, false);
        CheckBlacklist({ "good" + invisible + "word", invisible }, true);
        // shown as one word, which isn't in the list
        CheckWhitelist({ invisible, " " + invisible + " ", "merry" + invisible + "anna", "merry" + invisible + invisible + "anna goodword" }, false);
        CheckWhitelist({ "good" + invisible + "word", "merry" + invisible + " anna", SNOWMAN + invisible }, true);
    }
    CheckWhitelist({ SNOWMAN, SNOWMAN EMOJI, "merry " SNOWMAN EMOJI }, true);
    // a filler looks like a space
    CheckBlacklist({ "badword" FILLER, FILLER "badword" }, false);
    CheckWhitelist({ FILLER }, false);
}

TEST_CASE("The SMS word lists know the flags of England and Scotland apart", "[sms]") {
    Lists lists({ BLACK_FLAG ENGLAND, "badword" }, { BLACK_FLAG ENGLAND, "goodword" });
    CheckBlacklist({ BLACK_FLAG ENGLAND, "go" BLACK_FLAG ENGLAND BLACK_FLAG ENGLAND, "badword" BLACK_FLAG SCOTLAND, "bad" ENGLAND "word" }, false);
    CheckBlacklist({ BLACK_FLAG SCOTLAND, BLACK_FLAG }, true);
    CheckWhitelist({ BLACK_FLAG ENGLAND, "goodword " BLACK_FLAG ENGLAND }, true);
    CheckWhitelist({ BLACK_FLAG SCOTLAND, BLACK_FLAG }, false);

    Lists plain({ BLACK_FLAG }, {});
    CheckBlacklist({ BLACK_FLAG, BLACK_FLAG "!", BLACK_FLAG BLACK_FLAG ENGLAND }, false);
    CheckBlacklist({ BLACK_FLAG ENGLAND }, true);
}

TEST_CASE("The SMS word lists handle text that isn't UTF-8", "[sms]") {
    Lists lists({ "badword" }, { "goodword" });
    CHECK(Text("caf\xE9").PassesBlacklist());
    CHECK_FALSE(Text("caf\xE9 badword!").PassesBlacklist());
    CHECK_FALSE(Text("goodword caf\xE9").PassesWhitelist());
}

TEST_CASE("The SMS blacklist finds a word next to a comma", "[sms]") {
    Lists lists({ "badword" }, { "good", "word", "goodword" });
    SMSDaemonOptions options;

    options.SetUseLocalBlacklist(true);
    for (const std::string text : { "hi,badword", "badword,hi", "hi, badword", "bad,word", "hi,badword!", "hi,b\xD0\xB0" "d,badword" }) {
        CAPTURE(text);
        CHECK_FALSE(IsShown(options, text));
        CHECK_FALSE(IsShown(options, Escaped(text)));
    }
    for (const std::string text : { "hi,there", "hi, there", "1,000", "bad,words" }) {
        CAPTURE(text);
        CHECK(IsShown(options, text));
    }
    options.SetUseLocalBlacklist(false);

    // the text is shown with a space for the comma, so those are the words that have to be good
    options.SetUseLocalWhitelist(true);
    CHECK(IsShown(options, "good, word"));
    CHECK(IsShown(options, "word,good"));
    CHECK_FALSE(IsShown(options, "goo,d"));
}

TEST_CASE("The SMS word lists see escaped letters as they are shown", "[sms]") {
    Lists lists({ "badword", "ho" }, { "goodword" });
    // !!u!!XXXX typed by a visitor, and \uXXXX typed next to a real one
    for (const std::string text : { "!!u!!0062adword", "!!U!!0062adword", "!!U!!0062ADWORD", "!!u!!0x62adword", "!!u!!  62adword", "badword!!u!!00", "!!u!!00e9 \\u0062adword",
                                   "!!u!!9" E_ACUTE " badword", "!!u!!20" E_ACUTE "badword", "!!u!!9" E_ACUTE E_ACUTE E_ACUTE "badword",
                                   // the code splits the word up, or shows nothing and leaves the message as it came
                                   "\\badword !!u!!00e9", "!!u!! ho", "!!u!!.ho", "!!u!!ho" }) {
        CAPTURE(text);
        CHECK_FALSE(Text(text).PassesBlacklist());
    }
    CHECK(Text("!!u!!0063adword").PassesBlacklist());
    CHECK(Text("\\u0062adword").PassesBlacklist()); // shown like this
    CHECK(Text("ho!!u!!00ef").PassesBlacklist());   // hoi with two dots
    CheckWhitelist({ "goodword!!u!!0021" }, true);
    // nothing to show, so the message is shown as it came
    for (const std::string text : { "!!u!!sex", "!!u!!ass", "!!U!! x", "!!u!!", "!!u!!200b", "!!u!!0020", "!!u!!0000" }) {
        CAPTURE(text);
        CHECK_FALSE(Text(text).PassesWhitelist());
    }
}

TEST_CASE("The SMS lists can have spaces and Windows line ends", "[sms]") {
    Lists lists({ BOM "badword\r", "b!dword \r", "awful ", "\tterrible\t", "\r", " " }, { BOM "goodword\r", "merry ", "" });
    CheckBlacklist({ "badword", "b!dword", "awful", "so terrible!" }, false);
    CheckBlacklist({ "hello. world", "hello" }, true);
    CheckWhitelist({ "goodword", "goodword merry" }, true);
    CheckWhitelist({ "other", "goodword other" }, false);

    lists.Write("PhoneBlacklist.txt", { BOM "+1001 \r", "+1002\r" });
    CHECK_FALSE(Text("hello").PassesPhoneBlacklist());
}
