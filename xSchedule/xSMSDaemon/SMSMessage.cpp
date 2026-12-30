#include "SMSMessage.h"

#include <wx/stdpaths.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <utility>
#include <vector>

SMSMessage::List SMSMessage::_phoneBlacklist{ "PhoneBlacklist.txt" };
SMSMessage::List SMSMessage::_blacklist{ "Blacklist.txt" };
SMSMessage::List SMSMessage::_whitelist{ "Whitelist.txt" };
std::string SMSMessage::_showDir;
int SMSMessage::__nextId = 1;

void SMSMessage::SetShowDir(const std::string& showDir)
{
    if (showDir == _showDir) return;
    _showDir = showDir;
    // load them again from the new folder the next time they are needed
    for (auto* list : { &_blacklist, &_phoneBlacklist, &_whitelist }) {
        *list = List{ list->name };
    }
}

namespace {
std::vector<wxString> ListFolders(const std::string& showDir)
{
    // the plugin runs inside xSchedule, so this is xSchedule's program folder
    const wxString exeDir = wxFileName(wxStandardPaths::Get().GetExecutablePath()).GetPath();

    std::vector<wxString> folders;
    if (!showDir.empty()) folders.push_back(showDir); // the user's own copy, kept with the show
    folders.push_back(exeDir);                          // Windows: installed next to xSchedule.exe
    folders.push_back(exeDir + wxFileName::GetPathSeparator() + ".." + wxFileName::GetPathSeparator() + "share" + wxFileName::GetPathSeparator() + "xSchedule"); // Linux: make install and the AppImage
    folders.push_back(wxGetCwd());                      // where older versions looked
    return folders;
}
} // namespace

wxFileName SMSMessage::FindList(const std::string& name)
{
    for (const auto& folder : ListFolders(_showDir)) {
        wxFileName fn(folder, name);
        if (fn.FileExists()) {
            fn.Normalize(wxPATH_NORM_DOTS | wxPATH_NORM_ABSOLUTE);
            return fn;
        }
    }
    return wxFileName();
}

const std::set<std::string>& SMSMessage::GetEntries(List& list)
{
    const wxFileName fn = FindList(list.name);
    if (!fn.IsOk()) {
        // one that was there before can be on its way back, as when an editor saves it: until then it still holds
        if (!list.searched) {
            std::string searched;
            for (const auto& folder : ListFolders(_showDir)) {
                if (!searched.empty()) searched += ", ";
                searched += folder.ToStdString();
            }
            spdlog::error("SMS list {} not found. Looked in: {}.", list.name, searched);
        }
        list.searched = true;
        return list.entries;
    }
    list.searched = true;

    const std::string path = fn.GetFullPath().ToStdString();
    if (path == list.path && !list.stamp.ChangedSince()) return list.entries;

    const ShowFileStamp stamp(path); // before it is read, so that a change in the meantime is seen the next time
    std::set<std::string> entries;
    if (LoadList(entries, fn)) {
        list.entries = std::move(entries);
        list.path = path;
        list.stamp = stamp;
        spdlog::info("SMS list {} loaded from {}.", list.name, path);
    } else {
        spdlog::warn("SMS list {} can't be read.", path);
    }
    return list.entries;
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
// SMSService::ProtectUnicodeEscapes), as they are shown. An emoji takes two of those. It reads them as
// SMSService::AddMessage does, which also takes what a visitor typed, such as !!U!!0062 or, next to a real one, \u0062.
// byBytes: the four digits are the next four bytes, not characters. If that leaves nothing, the message is shown as it is.
std::string WithoutEscapes(const std::string& message, bool byBytes)
{
    std::string text = message;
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
                digits += byBytes ? text[pos++] : (char)NextCharacter(text, pos);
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
    return res.empty() ? message : res;
}

// Characters that aren't seen, such as a soft hyphen or a zero width space. Not white space, nor the zero width joiners,
// which change the letters or emoji next to them, nor the tags behind a black flag, which make it the flag of England,
// Scotland or Wales.
bool IsInvisible(char32_t c)
{
    if (c < 0x20) return c < '\t' || c > '\r';
    static const std::pair<char32_t, char32_t> ranges[] = {
        { 0x7F, 0x84 }, { 0x86, 0x9F }, { 0xAD, 0xAD }, { 0x034F, 0x034F }, { 0x061C, 0x061C }, { 0x180B, 0x180F }, { 0x200B, 0x200B }, { 0x200E, 0x200F },
        { 0x202A, 0x202E }, { 0x2060, 0x206F }, { 0xFE00, 0xFE0F }, { 0xFEFF, 0xFEFF }, { 0xFFF9, 0xFFFB }, { 0xE0000, 0xE0FFF }
    };
    return std::any_of(std::begin(ranges), std::end(ranges), [c](const auto& r) { return c >= r.first && c <= r.second; });
}

std::string WithoutInvisible(const std::string& text)
{
    std::string res;
    bool afterFlag = false;
    for (size_t pos = 0; pos < text.size();) {
        const size_t start = pos;
        const char32_t c = NextCharacter(text, pos);
        afterFlag = c == 0x1F3F4 || (afterFlag && c >= 0xE0020 && c <= 0xE007F);
        // a byte that isn't UTF-8 can be a letter in an old character set
        if (afterFlag || !IsInvisible(c) || (c >= 0x80 && pos - start == 1)) res.append(text, start, pos - start);
    }
    return res;
}

// The message as it is seen. A visitor can type a code with another letter, such as an accented one, among its digits.
// Then it matters whether the digits are taken as bytes or as characters, so both are looked at.
std::set<std::string> AsSeen(const std::string& message)
{
    return { WithoutInvisible(WithoutEscapes(message, true)), WithoutInvisible(WithoutEscapes(message, false)) };
}

bool IsBlank(const std::string& text)
{
    return text.find_first_not_of(" \t\r\n") == std::string::npos;
}

// Punctuation, symbols and emoji. Not the apostrophe, nor other marks used inside words of some languages, such as the
// middle dot (Catalan) and the zero width joiners (Persian, Hindi).
bool IsPunctuation(char32_t c)
{
    if (c < 0x80) return !(c >= '0' && c <= '9') && !(c >= 'A' && c <= 'Z') && !(c >= 'a' && c <= 'z') && c != '\'';
    static const std::pair<char32_t, char32_t> ranges[] = {
        { 0x80, 0xA9 }, { 0xAB, 0xB1 }, { 0xB4, 0xB4 }, { 0xB6, 0xB6 }, { 0xB8, 0xB8 }, { 0xBB, 0xBF }, { 0xD7, 0xD7 }, { 0xF7, 0xF7 },
        { 0x060C, 0x060C }, { 0x061B, 0x061B }, { 0x061F, 0x061F }, { 0x06D4, 0x06D4 }, { 0x0964, 0x0965 }, // Arabic, Hindi
        { 0x2000, 0x200A }, { 0x2010, 0x2018 }, { 0x201A, 0x2029 }, { 0x202F, 0x205F },                     // dashes, quotes
        { 0x20A0, 0x2BFF },                                                                                 // currency, symbols, older emoji
        { 0x115F, 0x1160 }, { 0x3164, 0x3164 }, { 0xFFA0, 0xFFA0 },                                         // Korean fillers, which look like a space
        { 0x3000, 0x3003 }, { 0x3008, 0x3020 }, { 0x3030, 0x3030 },                                         // Chinese, Japanese
        { 0xD800, 0xDFFF }, { 0xFE10, 0xFE1F }, { 0xFE30, 0xFE6F },
        { 0xFF01, 0xFF0F }, { 0xFF1A, 0xFF20 }, { 0xFF3B, 0xFF40 }, { 0xFF5B, 0xFF65 }, { 0xFFE0, 0xFFFF },
        { 0x1F000, 0x1FBFF }, { 0xE0020, 0xE007F } // emoji, and the tags of a flag
    };
    return std::any_of(std::begin(ranges), std::end(ranges), [c](const auto& r) { return c >= r.first && c <= r.second; });
}

// Symbols that are letters or look like them, which can spell a word: circled or squared ones, Roman numerals, those of
// flags, currency signs, (c) and (r).
bool IsLetterSymbol(char32_t c)
{
    static const std::pair<char32_t, char32_t> ranges[] = {
        { 0xA2, 0xA5 }, { 0xA9, 0xA9 }, { 0xAE, 0xAE }, { 0x20A0, 0x20CF }, { 0x2100, 0x214F }, { 0x2160, 0x2188 }, { 0x249C, 0x24E9 }, { 0x1F110, 0x1F1AD }, { 0x1F1E6, 0x1F1FF }
    };
    return std::any_of(std::begin(ranges), std::end(ranges), [c](const auto& r) { return c >= r.first && c <= r.second; });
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

// the words of a text; an apostrophe, joiner or middle dot only belongs to a word when it is inside it
template <typename F>
std::vector<std::string> Words(const std::string& text, F separator)
{
    static const std::vector<std::string> marks = { "'", "\xE2\x80\x99", "\xE2\x80\x8C", "\xE2\x80\x8D", "\xC2\xB7" }; // ', U+2019, U+200C, U+200D, U+00B7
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

// The small letter of a Latin, Greek, Cyrillic or Armenian capital. Not wxString::Lower, which only knows the letters of
// the system's language settings, and on Windows often none but A to Z.
char32_t LowerCharacter(char32_t c)
{
    struct Range {
        char32_t first, last, offset;
    };
    static const Range ranges[] = {
        { 'A', 'Z', 32 }, { 0xC0, 0xD6, 32 }, { 0xD8, 0xDE, 32 }, { 0x0181, 0x0181, 210 }, { 0x0186, 0x0186, 206 }, { 0x0189, 0x018A, 205 }, { 0x018F, 0x018F, 202 }, { 0x0190, 0x0190, 203 },
        { 0x0194, 0x0194, 207 }, { 0x0198, 0x0198, 1 }, { 0x01AF, 0x01AF, 1 }, { 0x01B3, 0x01B3, 1 },
        { 0x0386, 0x0386, 38 }, { 0x0388, 0x038A, 37 }, { 0x038C, 0x038C, 64 }, { 0x038E, 0x038F, 63 }, { 0x0391, 0x03AB, 32 }, { 0x03C2, 0x03C2, 1 }, // both small sigmas are one
        { 0x0400, 0x040F, 80 }, { 0x0410, 0x042F, 32 }, { 0x04C0, 0x04C0, 15 }, { 0x0531, 0x0556, 48 }, { 0xFF21, 0xFF3A, 32 }
    };
    // a capital and its small letter in turns
    static const std::pair<char32_t, char32_t> pairs[] = {
        { 0x0100, 0x012F }, { 0x0132, 0x0137 }, { 0x0139, 0x0148 }, { 0x014A, 0x0177 }, { 0x0179, 0x017E }, { 0x01A0, 0x01A5 }, { 0x01CD, 0x01DC }, { 0x01DE, 0x01EF },
        { 0x01F8, 0x021F }, { 0x0222, 0x0233 }, { 0x0460, 0x0481 }, { 0x048A, 0x04BF }, { 0x04C1, 0x04CE }, { 0x04D0, 0x052F }, { 0x1E00, 0x1E95 }, { 0x1EA0, 0x1EFF }
    };
    for (const auto& r : ranges) {
        if (c >= r.first && c <= r.last) return c + r.offset;
    }
    for (const auto& [first, last] : pairs) {
        if (c >= first && c <= last) return (c - first) % 2 == 0 ? c + 1 : c;
    }
    return c == 0x0130 ? 'i' : c == 0x0178 ? 0xFF : c == 0x1E9E ? 0xDF : c;
}

// the capital of a small letter: the other way round
char32_t UpperCharacter(char32_t c)
{
    if (c == 0xDF || c == 0x03C2) return c == 0xDF ? c : 0x03A3; // a sharp s stays, both small sigmas have one capital
    if (c == 'i') return 'I';                                    // not the Turkish one
    for (const char32_t offset : { 32, 1, 80, 48, 37, 38, 63, 64, 15, 202, 203, 205, 206, 207, 210 }) {
        if (c > offset && LowerCharacter(c - offset) == c) return c - offset;
    }
    return c == 0xFF ? 0x0178 : c;
}

bool IsBlankCharacter(char32_t c)
{
    return c == ' ' || (c >= '\t' && c <= '\r') || c == 0x85 || c == 0xA0 || (c >= 0x2000 && c <= 0x200A) || c == 0x2028 || c == 0x2029 || c == 0x202F || c == 0x205F || c == 0x3000;
}

// how entries and messages are compared: in small letters, with one space between words and a straight apostrophe
// (phones type a curly one)
std::string Normal(const std::string& text)
{
    std::string res;
    for (size_t pos = 0; pos < text.size();) {
        const size_t start = pos;
        const char32_t c = NextCharacter(text, pos);
        if (c >= 0x80 && pos - start == 1) {
            res += text[start]; // not UTF-8
        } else if (!IsBlankCharacter(c)) {
            AppendCharacter(res, c == 0x2019 ? U'\'' : LowerCharacter(c));
        } else if (!res.ends_with(' ')) {
            res += ' ';
        }
    }
    return res;
}

bool IsListed(const std::set<std::string>& list, const std::string& word)
{
    return list.contains(Normal(word));
}

// the characters that always split a message into words
constexpr const char* BLACKLIST_SEPARATORS = " ,;:.)([]\\/<>-_*&^%$#~`\"?";
constexpr const char* WHITELIST_SEPARATORS = " ,;:.!|)([]\\/<>-_*&^%$#@~`\"?";

std::vector<std::string> SplitAt(const std::string& text, const char* separators)
{
    return Split(text, [separators](char32_t c) { return c != 0 && c < 0x80 && strchr(separators, (char)c) != nullptr; });
}

// Whether a word goes on before pos, or from there. An apostrophe, joiner or middle dot only belongs to it when a
// letter or digit follows.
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
        if (c != '\'' && c != 0x2019 && c != 0x200C && c != 0x200D && c != 0xB7) return !IsPunctuation(c);
        if (!before) pos = next;
    }
    return false;
}

// Whether an entry can't be found as one word of a message, as it holds a space, a hyphen or other punctuation, such as
// "bad phrase", "b!tch" or an emoji.
bool HasPunctuation(const std::string& entry)
{
    const auto words = Words(entry, IsPunctuation);
    return words.size() != 1 || words[0] != entry;
}

// Where an entry that holds punctuation is in the text, from pos on: a phrase or word from the start of a word to the
// end of one, an emoji not as a part of another one.
size_t FindEntry(const std::string& text, const std::string& entry, size_t pos = 0)
{
    static const std::string joiner = "\xE2\x80\x8D"; // U+200D
    static const std::string tag = "\xF3\xA0\x81";    // the first bytes of the tags behind a flag
    if (entry.empty()) return std::string::npos;
    pos = text.find(entry, pos);
    if (pos == std::string::npos) return pos;
    const bool isSymbol = Words(entry, IsPunctuation).empty();
    if (isSymbol && (unsigned char)entry[0] < 0x80) return std::string::npos; // "=" is only found by itself
    for (; pos != std::string::npos; pos = text.find(entry, pos + 1)) {
        const size_t end = pos + entry.size();
        const bool isPart = isSymbol ? text.compare(end, joiner.size(), joiner) == 0 || text.compare(end, tag.size(), tag) == 0 || (pos >= joiner.size() && text.compare(pos - joiner.size(), joiner.size(), joiner) == 0)
                                     : IsInWord(text, pos, true) || IsInWord(text, end, false);
        if (!isPart) return pos;
    }
    return pos;
}

bool HasEntryWithPunctuation(const std::set<std::string>& list, const std::string& text)
{
    const std::string plain = Normal(text);
    return std::any_of(list.begin(), list.end(), [&plain](const auto& entry) { return FindEntry(plain, entry) != std::string::npos && HasPunctuation(entry); });
}

// the text without the entries that are more than one word, such as "La Verne"
std::string WithoutPhrases(const std::set<std::string>& list, const std::string& text)
{
    std::string res = Normal(text);
    std::vector<std::string> phrases;
    for (const auto& entry : list) {
        if (entry.find_first_of(WHITELIST_SEPARATORS) != std::string::npos && FindEntry(res, entry) != std::string::npos) phrases.push_back(entry);
    }
    // the longest first, as one can hold another
    std::stable_sort(phrases.begin(), phrases.end(), [](const auto& a, const auto& b) { return a.size() > b.size(); });
    for (const auto& phrase : phrases) {
        for (size_t pos = FindEntry(res, phrase); pos != std::string::npos; pos = FindEntry(res, phrase, pos)) {
            res.replace(pos, phrase.size(), " ");
        }
    }
    return res;
}

// Without the zero width joiners between two letters, which can hide a word. Those in an emoji stay.
std::string WithoutJoiners(const std::string& text)
{
    std::string res, joiners;
    bool afterLetter = false;
    for (size_t pos = 0; pos < text.size();) {
        const size_t start = pos;
        const char32_t c = NextCharacter(text, pos);
        if (c == 0x200C || c == 0x200D) {
            joiners.append(text, start, pos - start);
            continue;
        }
        const bool isLetter = !IsPunctuation(c);
        if (!afterLetter || !isLetter) res += joiners;
        joiners.clear();
        res.append(text, start, pos - start);
        afterLetter = isLetter;
    }
    return res + joiners;
}

} // namespace

std::string SMSMessage::ForComparing(const std::string& text)
{
    return Normal(WithoutInvisible(WithoutEscapes(text, false)));
}

std::string SMSMessage::InCapitals(const std::string& text)
{
    std::string res;
    for (size_t pos = 0; pos < text.size();) {
        const size_t start = pos;
        if (text.compare(pos, 5, "!!u!!") == 0 && pos + 9 <= text.size() && text.find_first_not_of("0123456789abcdefABCDEF", pos + 5) >= pos + 9) {
            const auto c = (char32_t)strtoul(text.substr(pos + 5, 4).c_str(), nullptr, 16);
            res += wxString::Format("!!u!!%04x", (unsigned)UpperCharacter(c)).ToStdString();
            pos += 9;
            continue;
        }
        const char32_t c = NextCharacter(text, pos);
        if (c >= 0x80 && pos - start == 1) {
            res += text[start]; // not UTF-8
        } else {
            AppendCharacter(res, UpperCharacter(c));
        }
    }
    return res;
}

bool SMSMessage::Censor(bool reject, const std::string& answer)
{
    if (reject) {
        const wxString found = wxString(answer).Trim().Trim(false);
        if (found != "true" && found != "false") return false;
        if (found == "true") {
            _filtered = true;
        } else {
            _message = _rawMessage;
        }
        return true;
    }

    const std::string tag = "<result>";
    const size_t start = answer.find(tag);
    const size_t end = answer.find("</result>");
    if (start == std::string::npos || end == std::string::npos || end < start) return false;
    std::string text = answer.substr(start + tag.size(), end - start - tag.size());
    // it is XML; the ampersand last, or "&amp;lt;" would become "<"
    for (const auto& [code, character] : { std::pair{ "&lt;", "<" }, { "&gt;", ">" }, { "&quot;", "\"" }, { "&#34;", "\"" }, { "&apos;", "'" }, { "&#39;", "'" }, { "&amp;", "&" } }) {
        Replace(text, code, character);
    }
    _message = text;
    return true;
}

bool SMSMessage::LoadList(std::set<std::string>& set, const wxFileName& file)
{
    std::ifstream t;
    t.open(file.GetFullPath().ToStdString());
    if (!t.is_open()) return false;
    std::string line;
    while (t) {
        std::getline(t, line);
        // also the mark Notepad can write at the start of a file
        line = Normal(WithoutInvisible(line));
        // any white space is one space now
        line.erase(0, line.find_first_not_of(' '));
        line.erase(line.find_last_not_of(' ') + 1);
        set.insert(line);
    }
    t.close();
    return true;
}

std::string SMSMessage::WithoutCommas(const std::string& text)
{
    // whether a character the service sent as \uXXXX is at pos; then value is its number, and pos moves past it
    const auto isEscape = [&text](size_t& pos, char32_t& value) {
        const std::string digits = text.compare(pos, 5, "!!u!!") == 0 ? text.substr(pos + 5, 4) : "";
        if (digits.size() < 4 || digits.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) return false;
        value = (char32_t)std::stoul(digits, nullptr, 16);
        pos += 9;
        return true;
    };
    // the character at pos as it will be shown; one above U+FFFF, such as an emoji, takes two \uXXXX
    const auto next = [&text, &isEscape](size_t& pos) {
        char32_t c = 0, second = 0;
        if (!isEscape(pos, c)) return NextCharacter(text, pos);
        size_t end = pos;
        if (c >= 0xD800 && c < 0xDC00 && isEscape(end, second) && second >= 0xDC00 && second < 0xE000) {
            c = 0x10000 + ((c - 0xD800) << 10) + (second - 0xDC00);
            pos = end;
        }
        return c;
    };
    const auto isDigit = [](char32_t c) { return c >= '0' && c <= '9'; };
    std::string res;
    char32_t before = ' ';
    for (size_t pos = 0; pos < text.size();) {
        const size_t start = pos;
        const char32_t c = next(pos);
        if (text[start] != ',') {
            res.append(text, start, pos - start);
            before = c;
            continue;
        }
        pos = std::min(text.find_first_not_of(',', pos), text.size());
        if (pos == text.size()) break;
        size_t end = pos;
        const char32_t after = next(end);
        if (!IsPunctuation(before) && !IsPunctuation(after) && !(isDigit(before) && isDigit(after))) res += ' ';
    }
    return res;
}

bool SMSMessage::HasBlacklisted(const std::string& message)
{
    const auto& blacklist = GetEntries(_blacklist);

    std::set<std::string> texts = AsSeen(message);
    for (const auto& text : AsSeen(message)) {
        texts.insert(WithoutJoiners(text));
    }
    for (const auto& text : texts) {
        auto words = SplitAt(text, BLACKLIST_SEPARATORS);
        for (const auto& word : Words(text, IsPunctuation)) {
            words.push_back(word);
        }
        // an entry such as "#" by itself
        for (const auto& word : Split(text, IsBlankCharacter)) {
            words.push_back(word);
        }
        for (const auto& word : words) {
            if (IsListed(blacklist, word)) {
                spdlog::debug("Blacklist failed on '{}'", word);
                return true;
            }
        }
        if (HasEntryWithPunctuation(blacklist, text)) {
            spdlog::debug("Blacklist failed on '{}'", text);
            return true;
        }
    }
    // as it came too: next to a \uXXXX, a backslash in the message is shown between all letters after it
    for (const auto& word : SplitAt(message, BLACKLIST_SEPARATORS)) {
        if (IsListed(blacklist, word)) {
            spdlog::debug("Blacklist failed on '{}'", word);
            return true;
        }
    }
    return false;
}

bool SMSMessage::PassesBlacklist() const
{
    // with the commas, and without anything in their place, too: "bad,word" is shown as "bad word"
    std::string joined = _receivedMessage;
    Replace(joined, ",", "");
    return !HasBlacklisted(_rawMessage) && !HasBlacklisted(_receivedMessage) && !HasBlacklisted(joined);
}

bool SMSMessage::ShownPassesBlacklist() const
{
    return _message == _rawMessage || !HasBlacklisted(_message);
}

bool SMSMessage::PassesWhitelist() const
{
    const auto& whitelist = GetEntries(_whitelist);

    for (const auto& text : AsSeen(_rawMessage)) {
        if (IsBlank(text) && !IsBlank(_rawMessage)) {
            spdlog::debug("Whitelist failed on a message that shows nothing");
            return false;
        }
        const std::string rest = WithoutPhrases(whitelist, text);
        bool hasWord = rest != Normal(text), hasSymbol = false;
        for (const auto& part : SplitAt(rest, WHITELIST_SEPARATORS)) {
            const auto words = Words(part, [](char32_t c) { return IsPunctuation(c) && !IsLetterSymbol(c); });
            if (!IsListed(whitelist, part)) { // an entry can be an emoji
                for (const auto& word : words) {
                    if (!IsListed(whitelist, word)) {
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
    }
    return true;
}
