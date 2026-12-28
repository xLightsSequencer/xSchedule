// Entries of the SMS word lists that a message has to match: phrases, accented letters, and words a visitor hides.
// Nothing is ever sent.

#include <catch2/catch_test_macros.hpp>

#include <nlohmann/json.hpp>

#include <wx/xml/xml.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

#include "support/TempDir.h"
#include "xSMSDaemon/SMSService.h"

namespace {
class SilentService : public SMSService {
public:
    explicit SilentService(SMSDaemonOptions* options) : SMSService(options) {}
    ~SilentService() override { StopThread(); }
    std::string GetServiceName() const override { return "Silent"; }
    bool RetrieveMessages() override { return false; }
    bool SendSMS(const std::string&, const std::string&) override { return true; }
};

// the message as it is shown, or "(refused)"
std::string Shown(SMSDaemonOptions& options, const std::string& text) {
    SilentService service(&options);
    SMSMessage msg;
    msg._timestamp = wxDateTime::Now().MakeGMT();
    msg._from = "+1001";
    msg._rawMessage = text;
    service.AddMessage(msg);
    const auto messages = service.GetMessages();
    return messages.empty() ? "(refused)" : messages.front()._message;
}

// the text as a service sends it with \uXXXX
std::string Escaped(const std::string& text) {
    std::string json = "{\"t\":" + nlohmann::json(text).dump(-1, ' ', true) + "}";
    SMSService::ProtectUnicodeEscapes(json);
    return nlohmann::json::parse(json)["t"].get<std::string>();
}

const std::filesystem::path INSTALLED = std::filesystem::path(XS_SRC) / "xSMSDaemon";

std::vector<std::string> Entries(const std::string& name) {
    std::ifstream file(INSTALLED / name, std::ios::binary);
    std::vector<std::string> res;
    for (std::string line; std::getline(file, line);) {
        line.erase(line.find_last_not_of(" \r") + 1);
        if (!line.empty()) res.push_back(line);
    }
    return res;
}

struct Options : SMSDaemonOptions {
    Options(bool blacklist, bool whitelist) {
        SetUseLocalBlacklist(blacklist);
        SetUseLocalWhitelist(whitelist);
    }
};

struct ListFolder {
    TempDir dir;
    ListFolder(const std::vector<std::string>& blacklist, const std::vector<std::string>& whitelist) {
        Write("Blacklist.txt", blacklist);
        Write("Whitelist.txt", whitelist);
        SMSMessage::SetShowDir(dir.path.string());
    }
    ~ListFolder() { SMSMessage::SetShowDir(""); }
    void Write(const std::string& name, const std::vector<std::string>& lines) {
        std::ofstream file(dir.path / name, std::ios::binary);
        for (const auto& line : lines) file << line << "\n";
    }
};

void CheckRefused(SMSDaemonOptions& options, const std::vector<std::string>& messages) {
    for (const auto& text : messages) {
        CAPTURE(text);
        CHECK(Shown(options, text) == "(refused)");
        CHECK(Shown(options, Escaped(text)) == "(refused)");
    }
}

void CheckShown(SMSDaemonOptions& options, const std::vector<std::string>& messages) {
    for (const auto& text : messages) {
        CAPTURE(text);
        CHECK(Shown(options, text) == text);
        CHECK(Shown(options, Escaped(text)) == Escaped(text));
    }
}

#define E_ACUTE "\xC3\xA9"
#define E_ACUTE_CAPITAL "\xC3\x89"
#define JOINER "\xE2\x80\x8D"     // U+200D
#define NON_JOINER "\xE2\x80\x8C" // U+200C
#define MAN "\xF0\x9F\x91\xA8"    // U+1F468
#define WOMAN "\xF0\x9F\x91\xA9"  // U+1F469
#define BOLD_H "\xF0\x9D\x90\xA1" // U+1D421
#define BOLD_I "\xF0\x9D\x90\xA2" // U+1D422
}

TEST_CASE("Every entry of the SMS lists that come with xSchedule matches itself", "[sms][lists]") {
    SMSMessage::SetShowDir(INSTALLED.string());
    std::vector<std::string> missed;

    Options black(true, false);
    const auto blacklist = Entries("Blacklist.txt");
    REQUIRE(blacklist.size() > 2000);
    for (const auto& entry : blacklist) {
        if (Shown(black, entry) != "(refused)") missed.push_back("blacklist: " + entry);
    }

    Options white(false, true);
    const auto whitelist = Entries("Whitelist.txt");
    REQUIRE(whitelist.size() > 20000);
    size_t checked = 0;
    for (size_t i = 0; i < whitelist.size(); ++i) {
        const auto& entry = whitelist[i];
        const bool isPlain = std::all_of(entry.begin(), entry.end(), [](unsigned char c) { return c < 0x80 && wxIsalpha(c); });
        if (isPlain && i % 50 != 0) continue; // they are all alike
        ++checked;
        if (Shown(white, entry) == "(refused)") missed.push_back("whitelist: " + entry);
    }
    CHECK(checked > 500);
    CHECK(missed == std::vector<std::string>{});
    SMSMessage::SetShowDir("");
}

TEST_CASE("The SMS blacklist finds an entry of more than one word", "[sms][lists]") {
    ListFolder lists({ "bad phrase", "Bad-Word", "b_d_d", "a$$", "x.y.z.", "#", "it's bad" }, {});
    Options options(true, false);
    CheckRefused(options, { "bad phrase", "a Bad Phrase!", "bad  phrase", "bad\nphrase", "(bad phrase)", "bad\xC2\xA0phrase", "bad-word", "no bad-word here", "b_d_d", "a$$", "kick a$$!", "x.y.z.",
                            "say x.y.z. now", "#", "a # b", "it\xE2\x80\x99s bad" });
    // the entry has to start and end where a word does
    CheckShown(options, { "bad phrases", "abad phrase", "bad", "phrase", "phrase bad", "bad good phrase", "bad word", "badword", "a$$et", "a", "a $5 tree", "we are #1", "x.y.z", "bad phrase's", "x.y" });
}

TEST_CASE("Any white space around an entry of the SMS lists is left out", "[sms][lists]") {
    const std::string space = "\xC2\xA0"; // a no-break space, which web pages have
    ListFolder lists({ "badword" + space, space + " bad phrase " + space + "\t" }, { "hello" + space });
    Options black(true, false), white(false, true);
    CheckRefused(black, { "badword", "a badword here", "bad phrase", "a bad phrase here" });
    CheckShown(white, { "hello" });
}

TEST_CASE("The SMS whitelist accepts an entry of more than one word", "[sms][lists]") {
    ListFolder lists({}, { "La Verne", "Anna", "Anna Maria", "Anna Maria Lopez", "Jean-Fran\xC3\xA7ois", "hello" });
    Options options(false, true);
    CheckShown(options, { "La Verne", "hello la verne!", "la  verne", "La Verne hello La Verne", "anna maria lopez", "Anna Maria Anna", "jean-fran\xC3\xA7ois", "La Verne\xF0\x9F\x98\x80" });
    CheckRefused(options, { "la", "verne", "verne la", "la vernes", "la verne maria", "maria", "La Verne other", "xla verne", "jean", "fran\xC3\xA7ois" });
}

TEST_CASE("Capital and small letters are the same in the SMS lists, also with accents", "[sms][lists]") {
    // e acute, n tilde, o slash, s caron, z caron, u horn, a circumflex dot below, Greek, Cyrillic
    const std::vector<std::pair<std::string, std::string>> words = {
        { E_ACUTE_CAPITAL "clat", E_ACUTE "clat" }, { "ZO" E_ACUTE_CAPITAL, "zo" E_ACUTE }, { "NI\xC3\x91O", "ni\xC3\xB1o" }, { "S\xC3\x98N", "s\xC3\xB8n" }, { "\xC5\xA0IME", "\xC5\xA1ime" },
        { "\xC5\xBDIVA", "\xC5\xBEiva" }, { "T\xC6\xAF", "t\xC6\xB0" }, { "\xE1\xBA\xACN", "\xE1\xBA\xADn" }, { "\xCE\x86\xCE\x9D\xCE\x9D\xCE\x91\xCE\xA3", "\xCE\xAC\xCE\xBD\xCE\xBD\xCE\xB1\xCF\x82" },
        { "\xD0\x9F\xD0\x9B\xD0\x9E\xD0\xA5\xD0\x9E", "\xD0\xBF\xD0\xBB\xD0\xBE\xD1\x85\xD0\xBE" }, { "\xD0\x81\xD0\x96", "\xD1\x91\xD0\xB6" }
    };
    for (const auto& [capital, small] : words) {
        CAPTURE(capital, small);
        for (const auto& entry : { capital, small }) {
            ListFolder lists({ entry }, { entry });
            Options black(true, false), white(false, true);
            CheckRefused(black, { capital, small });
            CheckShown(white, { capital, small });
        }
    }
    ListFolder lists({ "zo" E_ACUTE }, {});
    Options options(true, false);
    CheckShown(options, { "zoe", "zo\xC3\xA8", "\xC3\x97 \xC3\xB7" }); // another accent, the times and divided by signs
}

TEST_CASE("A comma between words in an SMS message becomes a space", "[sms][lists]") {
    SMSDaemonOptions options;
    CHECK(Shown(options, "hi,bad,word") == "hi bad word");
    CHECK(Shown(options, "hi, there") == "hi there");
    CHECK(Shown(options, "hi,,there,") == "hi there");
    CHECK(Shown(options, ",hi ,there") == "hi there");
    CHECK(Shown(options, "1,000 lights") == "1000 lights");
    CHECK(Shown(options, "wow!,nice") == "wow!nice");
    CHECK(Shown(options, "caf" E_ACUTE "," E_ACUTE "t" E_ACUTE) == "caf" E_ACUTE " " E_ACUTE "t" E_ACUTE);
    CHECK(Shown(options, Escaped("caf" E_ACUTE "," E_ACUTE "t" E_ACUTE)) == Escaped("caf" E_ACUTE " " E_ACUTE "t" E_ACUTE));
    // the last digit of the code is not a digit of the message, and the code of an emoji is not a word
    CHECK(Shown(options, "caf" E_ACUTE ",5 euro") == "caf" E_ACUTE " 5 euro");
    CHECK(Shown(options, Escaped("caf" E_ACUTE ",5 euro")) == Escaped("caf" E_ACUTE " 5 euro"));
    CHECK(Shown(options, "wow" MAN ",nice") == "wow" MAN "nice");
    CHECK(Shown(options, Escaped("wow" MAN ",nice")) == Escaped("wow" MAN "nice"));
    // a bold letter takes two codes, as an emoji does, but is a part of a word
    CHECK(Shown(options, BOLD_H "," BOLD_I) == BOLD_H " " BOLD_I);
    CHECK(Shown(options, Escaped(BOLD_H "," BOLD_I)) == Escaped(BOLD_H " " BOLD_I));
    // a comma is not a part of a code that a visitor types
    CHECK(Shown(options, "!!u!!00,62") == "!!u!!0062");
    CHECK(Shown(options, "!!u!!1,23 there") == "!!u!!123 there");

    // what was refused before still is, also where the comma hid it
    ListFolder lists({ "badword" }, {});
    Options black(true, false);
    CheckRefused(black, { "hi,badword", "bad,word", "badword,hi", "b,adword, hi" });
    CHECK(Shown(black, "hi,bad,word") == "hi bad word");
}

TEST_CASE("A zero width joiner doesn't hide a word from the SMS blacklist", "[sms][lists]") {
    ListFolder lists({ "badword", "b!dword", "bad phrase", MAN, "\xD9\x85\xDB\x8C\xE2\x80\x8C\xD8\xAE" }, {});
    Options options(true, false);
    CheckRefused(options, { "bad" JOINER "word", "b" NON_JOINER "adword", "bad" NON_JOINER JOINER JOINER "word!", "b!dw" JOINER "ord", "bad phr" JOINER "ase", MAN,
                            "\xD9\x85\xDB\x8C\xE2\x80\x8C\xD8\xAE" }); // a Persian word with one in it
    CheckShown(options, { MAN JOINER WOMAN, WOMAN JOINER MAN, "good" JOINER "word" });
}

TEST_CASE("An SMS message is not cut into a word of the blacklist", "[sms][lists]") {
    ListFolder lists({ "badword", "bad phrase" }, {});
    Options options(true, false);
    options.SetMaxMessageLength(7);
    CHECK(Shown(options, "badwordy") == "(refused)");
    CHECK(Shown(options, "goodwordy") == "goodwor");
    options.SetMaxMessageLength(10);
    CHECK(Shown(options, "bad phrases") == "(refused)");
    CHECK(Shown(options, "bad person here") == "bad person");

    options.SetMaxMessageLength(7);
    options.SetUseLocalBlacklist(false);
    CHECK(Shown(options, "badwordy") == "badword");
}
