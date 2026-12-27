#include "SMSMessage.h"

#include <wx/stdpaths.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

std::set<std::string> SMSMessage::_phoneBlacklist;
std::set<std::string> SMSMessage::_blacklist;
std::set<std::string> SMSMessage::_whitelist;
std::string SMSMessage::_showDir;
int SMSMessage::__nextId = 1;

void SMSMessage::SetShowDir(const std::string& showDir)
{
    if (showDir == _showDir) return;
    _showDir = showDir;
    // load them again from the new folder the next time they are needed
    _blacklist.clear();
    _phoneBlacklist.clear();
    _whitelist.clear();
}

wxFileName SMSMessage::FindList(const std::string& name)
{
    // the plugin runs inside xSchedule, so this is xSchedule's program folder
    const wxString exeDir = wxFileName(wxStandardPaths::Get().GetExecutablePath()).GetPath();

    std::vector<wxString> folders;
    if (!_showDir.empty()) folders.push_back(_showDir); // the user's own copy, kept with the show
    folders.push_back(exeDir);                          // Windows: installed next to xSchedule.exe
    folders.push_back(exeDir + wxFileName::GetPathSeparator() + ".." + wxFileName::GetPathSeparator() + "share" + wxFileName::GetPathSeparator() + "xSchedule"); // Linux: make install and the AppImage
    folders.push_back(wxGetCwd());                      // where older versions looked

    for (const auto& folder : folders) {
        wxFileName fn(folder, name);
        if (fn.FileExists()) {
            fn.Normalize(wxPATH_NORM_DOTS | wxPATH_NORM_ABSOLUTE);
            spdlog::info("SMS list {} loaded from {}.", name, fn.GetFullPath().ToStdString());
            return fn;
        }
    }

    std::string searched;
    for (const auto& folder : folders) {
        if (!searched.empty()) searched += ", ";
        searched += folder.ToStdString();
    }
    spdlog::error("SMS list {} not found. Looked in: {}.", name, searched);
    return wxFileName();
}

namespace {

// the character at pos of a UTF-8 text, and moves pos past it; a byte that isn't UTF-8 is taken as Latin-1
char32_t NextCharacter(const std::string& text, size_t& pos)
{
    const auto first = (unsigned char)text[pos++];
    const size_t more = first >= 0xF0 ? 3 : first >= 0xE0 ? 2 : first >= 0xC0 ? 1 : 0;
    if (more == 0 || pos + more > text.size()) return first;
    char32_t res = first & (0x3F >> more);
    for (size_t i = 0; i < more; ++i) {
        const auto c = (unsigned char)text[pos + i];
        if ((c & 0xC0) != 0x80) return first;
        res = (res << 6) | (c & 0x3F);
    }
    pos += more;
    return res;
}

void AppendCharacter(std::string& text, char32_t c)
{
    if (c < 0x80) {
        text += (char)c;
    } else if (c < 0x800) {
        text += (char)(0xC0 | (c >> 6));
        text += (char)(0x80 | (c & 0x3F));
    } else if (c < 0x10000) {
        text += (char)(0xE0 | (c >> 12));
        text += (char)(0x80 | ((c >> 6) & 0x3F));
        text += (char)(0x80 | (c & 0x3F));
    } else {
        text += (char)(0xF0 | (c >> 18));
        text += (char)(0x80 | ((c >> 12) & 0x3F));
        text += (char)(0x80 | ((c >> 6) & 0x3F));
        text += (char)(0x80 | (c & 0x3F));
    }
}

// The message as UTF-8, with the characters the service sent as \uXXXX, which are kept as !!u!!XXXX (see
// SMSService::ProtectUnicodeEscapes), as they are shown. An emoji takes two of those. It reads them exactly as
// SMSService::AddMessage does, which also takes what a visitor typed, such as !!U!!0062 or, next to a real one, \u0062.
std::string WithoutEscapes(std::string text)
{
    if (!Contains(text, "!!u!!") && !Contains(text, "!!U!!")) return text;
    Replace(text, "!!u!!", "\\u");
    Replace(text, "!!U!!", "\\u");

    std::string res;
    char32_t half = 0;
    bool backslash = false;
    for (size_t pos = 0; pos < text.size();) {
        char32_t c = NextCharacter(text, pos);
        if (!backslash && c == '\\') {
            backslash = true;
            continue;
        }
        if (backslash && c == 'u') {
            backslash = false;
            std::string digits;
            while (digits.size() < 4 && pos < text.size()) {
                digits += (char)NextCharacter(text, pos);
            }
            if (digits.size() < 4) break;
            unsigned int value = 0;
            sscanf(digits.c_str(), "%x", &value);
            c = value & 0xFFFF;
            if (c >= 0xD800 && c < 0xDC00) {
                half = c;
                continue;
            }
            if (c >= 0xDC00 && c < 0xE000) {
                if (half == 0) continue;
                c = 0x10000 + ((half - 0xD800) << 10) + (c - 0xDC00);
            }
        } else if (backslash) {
            res += '\\';
        }
        AppendCharacter(res, c);
        half = 0;
    }
    return res;
}

// Punctuation, symbols and emoji. Not the apostrophe, nor other marks used inside words of some languages, such as the
// middle dot (Catalan) and the zero width joiners (Persian, Hindi).
bool IsPunctuation(char32_t c)
{
    if (c < 0x80) return !(c >= '0' && c <= '9') && !(c >= 'A' && c <= 'Z') && !(c >= 'a' && c <= 'z') && c != '\'';
    static const std::pair<char32_t, char32_t> ranges[] = {
        { 0x80, 0xA9 }, { 0xAB, 0xB1 }, { 0xB4, 0xB4 }, { 0xB6, 0xB6 }, { 0xB8, 0xB8 }, { 0xBB, 0xBF }, { 0xD7, 0xD7 }, { 0xF7, 0xF7 },
        { 0x060C, 0x060C }, { 0x061B, 0x061B }, { 0x061F, 0x061F }, { 0x06D4, 0x06D4 }, { 0x0964, 0x0965 }, // Arabic, Hindi
        { 0x2000, 0x200B }, { 0x200E, 0x2018 }, { 0x201A, 0x206F },                                         // dashes, quotes
        { 0x20A0, 0x2BFF },                                                                                 // currency, symbols, older emoji
        { 0x3000, 0x3003 }, { 0x3008, 0x3020 }, { 0x3030, 0x3030 },                                         // Chinese, Japanese
        { 0xD800, 0xDFFF }, { 0xFE00, 0xFE1F }, { 0xFE30, 0xFE6F }, { 0xFEFF, 0xFEFF },
        { 0xFF01, 0xFF0F }, { 0xFF1A, 0xFF20 }, { 0xFF3B, 0xFF40 }, { 0xFF5B, 0xFF65 }, { 0xFFE0, 0xFFFF },
        { 0x1F000, 0x1FBFF }, { 0xE0000, 0xE007F } // emoji
    };
    return std::any_of(std::begin(ranges), std::end(ranges), [c](const auto& r) { return c >= r.first && c <= r.second; });
}

// Symbols that are letters, which can spell a word: circled or squared ones, Roman numerals, those of flags.
bool IsLetterSymbol(char32_t c)
{
    return (c >= 0x2100 && c <= 0x214F) || (c >= 0x2160 && c <= 0x2188) || (c >= 0x249C && c <= 0x24E9) || (c >= 0x1F110 && c <= 0x1F189) || (c >= 0x1F1E6 && c <= 0x1F1FF);
}

// the parts of a text between the characters separator says yes to
template <typename F>
std::vector<std::string> Split(const std::string& text, F separator)
{
    std::vector<std::string> res;
    std::string part;
    for (size_t pos = 0; pos < text.size();) {
        const size_t start = pos;
        if (!separator(NextCharacter(text, pos))) {
            part += text.substr(start, pos - start);
        } else if (!part.empty()) {
            res.push_back(part);
            part.clear();
        }
    }
    if (!part.empty()) res.push_back(part);
    return res;
}

// the words of a text; an apostrophe or joiner only belongs to a word when it is inside it
template <typename F>
std::vector<std::string> Words(const std::string& text, F separator)
{
    static const std::vector<std::string> marks = { "'", "\xE2\x80\x99", "\xE2\x80\x8C", "\xE2\x80\x8D" }; // ', U+2019, U+200C, U+200D
    std::vector<std::string> res;
    for (auto word : Split(text, separator)) {
        for (bool found = true; found;) {
            found = false;
            for (const auto& mark : marks) {
                if (word.starts_with(mark)) {
                    word.erase(0, mark.size());
                    found = true;
                }
                if (word.ends_with(mark)) {
                    word.erase(word.size() - mark.size());
                    found = true;
                }
            }
        }
        if (!word.empty()) res.push_back(word);
    }
    return res;
}

bool IsListed(const std::set<std::string>& list, const std::string& word)
{
    if (list.contains(Lower(word)) || list.contains(wxString::FromUTF8(word).Lower().utf8_string())) return true;
    // phones type a curly apostrophe
    std::string straight = word;
    Replace(straight, "\xE2\x80\x99", "'");
    return straight != word && list.contains(Lower(straight));
}

// the characters that always split a message into words, and can't be part of an entry in the lists
constexpr const char* BLACKLIST_SEPARATORS = " ,;:.)([]\\/<>-_*&^%$#~`\"?";
constexpr const char* WHITELIST_SEPARATORS = " ,;:.!|)([]\\/<>-_*&^%$#@~`\"?";

std::vector<std::string> SplitAt(const std::string& text, const char* separators)
{
    return Split(text, [separators](char32_t c) { return c != 0 && c < 0x80 && strchr(separators, (char)c) != nullptr; });
}

// Whether a word goes on before pos, or from there. An apostrophe or joiner only belongs to it when a letter or digit
// follows.
bool IsInWord(const std::string& text, size_t pos, bool before)
{
    while (before ? pos > 0 : pos < text.size()) {
        if (before) {
            --pos;
            while (pos > 0 && ((unsigned char)text[pos] & 0xC0) == 0x80) {
                --pos;
            }
        }
        size_t next = pos;
        const char32_t c = NextCharacter(text, next);
        if (c != '\'' && c != 0x2019 && c != 0x200C && c != 0x200D) return !IsPunctuation(c);
        if (!before) pos = next;
    }
    return false;
}

// An entry of the list that holds punctuation itself, such as "b!tch" or an emoji, wherever it is in the text: a word as
// a whole word, an emoji not as a part of another one.
bool HasEntryWithPunctuation(const std::set<std::string>& list, const std::string& text)
{
    static const std::string joiner = "\xE2\x80\x8D", variation = "\xEF\xB8\x8F"; // U+200D, U+FE0F: "show as an emoji"
    std::string plain = Lower(text);
    Replace(plain, variation, "");
    for (std::string entry : list) {
        const auto words = Words(entry, IsPunctuation);
        if (words.size() == 1 && words[0] == entry) continue;
        Replace(entry, variation, "");
        if (entry.empty() || entry.find_first_of(BLACKLIST_SEPARATORS) != std::string::npos) continue;
        const bool isSymbol = words.empty();
        if (isSymbol && (unsigned char)entry[0] < 0x80) continue; // "=" is only found by itself
        for (size_t pos = plain.find(entry); pos != std::string::npos; pos = plain.find(entry, pos + 1)) {
            const size_t end = pos + entry.size();
            const bool isPart = isSymbol ? plain.compare(end, joiner.size(), joiner) == 0 || (pos >= joiner.size() && plain.compare(pos - joiner.size(), joiner.size(), joiner) == 0)
                                         : IsInWord(plain, pos, true) || IsInWord(plain, end, false);
            if (!isPart) return true;
        }
    }
    return false;
}

} // namespace

bool SMSMessage::PassesBlacklist() const
{
    LoadBlackList();

    // with the commas too: "hi,badword" is shown as "hibadword"
    for (const auto& message : std::set<std::string>{ _rawMessage, _receivedMessage }) {
        const std::string text = WithoutEscapes(message);
        auto words = SplitAt(text, BLACKLIST_SEPARATORS);
        for (const auto& word : Words(text, IsPunctuation)) {
            words.push_back(word);
        }
        for (const auto& word : words) {
            if (IsListed(_blacklist, word)) {
                spdlog::debug("Blacklist failed on '{}'", word);
                return false;
            }
        }
        if (HasEntryWithPunctuation(_blacklist, text)) {
            spdlog::debug("Blacklist failed on '{}'", text);
            return false;
        }
    }
    return true;
}

bool SMSMessage::PassesWhitelist() const
{
    LoadWhiteList();

    const std::string text = WithoutEscapes(_rawMessage);
    bool hasWord = false, hasSymbol = false;
    for (const auto& part : SplitAt(text, WHITELIST_SEPARATORS)) {
        const auto words = Words(part, [](char32_t c) { return IsPunctuation(c) && !IsLetterSymbol(c); });
        if (!IsListed(_whitelist, part)) { // an entry can be an emoji
            for (const auto& word : words) {
                if (!IsListed(_whitelist, word)) {
                    spdlog::debug("Whitelist failed on '{}'", word);
                    return false;
                }
            }
            if (words.empty()) {
                hasSymbol = true;
                continue;
            }
        }
        hasWord = true;
    }
    // emoji that aren't in the list are fine next to a word, but not by themselves
    if (hasSymbol && !hasWord) {
        spdlog::debug("Whitelist failed on '{}'", text);
        return false;
    }
    return true;
}
