/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "ReportSecrets.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <pugixml.hpp>
#include <string_view>
#include <utility>

namespace ReportSecrets {

namespace {

constexpr size_t NONE = std::string::npos;
// No address or login is longer. It keeps the time short for a file with very long lines.
constexpr size_t MAX_ADDRESS = 4096;
constexpr size_t MAX_LOGIN = 256;

bool IsSpace(char c) { return c == ' ' || (c >= '\t' && c <= '\r'); }
bool IsQuote(char c) { return c == '"' || c == '\''; }
bool IsDigit(char c) { return c >= '0' && c <= '9'; }
bool IsNameChar(char c) { return std::isalnum((unsigned char)c) != 0 || c == '_' || c == '-' || c == '.'; }

std::string LowerCase(std::string s) {
    for (auto& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

template <size_t N>
bool IsOneOf(const std::string& s, const char* const (&list)[N]) {
    return std::find(std::begin(list), std::end(list), s) != std::end(list);
}

bool StartsWith(const std::string& s, const std::string& what) { return s.compare(0, what.size(), what) == 0; }
bool EndsWith(const std::string& s, const std::string& what) { return s.size() >= what.size() && s.compare(s.size() - what.size(), what.size(), what) == 0; }

// secret as the name of a setting, a parameter (key=...) or an option (--key ...), but too common in ordinary text (Key: C major)
bool IsShortName(const std::string& name) {
    static const char* const NAMES[] = { "key", "auth", "pass", "pw", "pin", "sig", "signature" };
    return IsOneOf(LowerCase(name.substr(std::min(name.size(), name.find_first_not_of('-')))), NAMES);
}

// The parts of a text that are secret. They may overlap.
struct Part {
    size_t from;
    size_t to;
    bool collect; // also to be hidden elsewhere in the log
};
using Parts = std::vector<Part>;

std::string Replace(const std::string& s, Parts& parts, std::set<std::string>* hidden) {
    std::sort(parts.begin(), parts.end(), [](const Part& a, const Part& b) { return a.from < b.from; });
    std::string res;
    size_t done = 0;
    bool first = true;
    for (const auto& it : parts) {
        if (it.from >= it.to) continue;
        if (it.collect && hidden != nullptr) {
            const std::string secret = s.substr(it.from, it.to - it.from);
            if (secret.find(HIDDEN) == NONE) hidden->insert(secret);
        }
        if (first || it.from > done) {
            res.append(s, done, it.from - done);
            res += HIDDEN;
        }
        first = false;
        done = std::max(done, it.to);
    }
    return res.append(s, done, NONE);
}

// find, but only between from and to, as a line of the log can be very long
size_t FindIn(const std::string& s, const char* what, size_t from, size_t to) {
    const size_t at = std::string_view(s).substr(from, to - from).find(what);
    return at == NONE ? NONE : from + at;
}

// where the first of chars is, or to
size_t FirstOf(const std::string& s, const char* chars, size_t from, size_t to) {
    const size_t at = std::string_view(s).substr(from, to - from).find_first_of(chars);
    return at == NONE ? to : from + at;
}

size_t LastAt(const std::string& s, size_t from, size_t to) {
    const size_t at = std::string_view(s).substr(from, to - from).rfind('@');
    return at == NONE ? NONE : from + at;
}

// Where an address or login ends: at the quote before it, or at a space unless spaces can be in it
size_t AddressEnd(const std::string& s, size_t from, char quote, bool spaces, size_t max) {
    const size_t end = s.size() - from > max ? from + max : s.size();
    size_t i = from;
    while (i < end && s[i] != '\n' && (spaces || !IsSpace(s[i])) && (quote == 0 ? spaces || !IsQuote(s[i]) : s[i] != quote)) ++i;
    return i;
}

// Where the value of a parameter ends. a=1&password=it's me&b=2: at the &, and other quotes than the one around it are
// a part of it.
size_t ParameterEnd(const std::string& s, size_t from, char quote, bool spaces, bool amp) {
    size_t i = from;
    while (i < s.size() && s[i] != '\n' && s[i] != '\r' && (spaces || !IsSpace(s[i])) && !(amp && s[i] == '&') &&
           !(IsQuote(s[i]) && (s[i] == quote || (!spaces && i > from && s[i - 1] == '\\')))) ++i;
    if (i < s.size() && IsQuote(s[i])) {
        while (i > from && s[i - 1] == '\\') --i; // \" closes
    }
    return i;
}

// Where a word of a command ends. A quoted part belongs to it: me:"a b"
size_t WordEnd(const std::string& s, size_t from, char quote, bool amp) {
    bool unclosed = false;
    size_t i = from;
    for (; i < s.size() && !IsSpace(s[i]) && !(amp && s[i] == '&'); ++i) {
        if (!IsQuote(s[i])) continue;
        if (s[i] == quote || (i > from && s[i - 1] == '\\')) break;
        const size_t close = unclosed ? NONE : s.find(s[i], i + 1);
        if (close == NONE) {
            unclosed = true; // it's
        } else {
            i = close;
        }
    }
    if (i < s.size() && IsQuote(s[i])) {
        while (i > from && s[i - 1] == '\\') --i; // \" closes
    }
    return i;
}

// The end of a quoted value that starts at from. slashes is how many backslashes are before its quotes: 0 for
// "it is \" here", 1 for \"it is \\\" here\"
size_t QuoteEnd(const std::string& s, size_t from, char quote, size_t slashes) {
    size_t run = 0;
    for (size_t i = from; i < s.size(); ++i) {
        if (s[i] == '\\') {
            ++run;
        } else {
            if (s[i] == quote && run >= slashes && (run - slashes) % (2 * (slashes + 1)) == 0) return i - slashes;
            run = 0;
        }
    }
    return s.size();
}

// The end of the JSON list or object at from
size_t BracketEnd(const std::string& s, size_t from, size_t slashes) {
    size_t depth = 0;
    for (size_t i = from; i < s.size(); ++i) {
        if (IsQuote(s[i])) {
            i = QuoteEnd(s, i + 1, s[i], slashes) + slashes;
        } else if (s[i] == '{' || s[i] == '[') {
            ++depth;
        } else if ((s[i] == '}' || s[i] == ']') && --depth == 0) {
            return i + 1;
        }
    }
    return s.size();
}

// whether what is at i can follow a quoted value
bool IsAfterValue(const std::string& s, size_t i) {
    return i >= s.size() || IsSpace(s[i]) || std::string_view(",;)]}>&|\"'\\").find(s[i]) != NONE || s.compare(i, 2, "/>") == 0;
}

struct Value {
    size_t from;
    size_t end;
    size_t next; // where to go on
    bool quoted;
};

// Reads the value at p, a word or in quotes. inQuote are the quotes around all of it, quote those that end a word.
// false: the quote at p isn't the start of a value.
bool ReadValue(const std::string& s, size_t p, char inQuote, char quote, bool amp, Value& v) {
    size_t from = p;
    while (from < s.size() && s[from] == '\\') ++from;
    if (from >= s.size() || !IsQuote(s[from])) {
        const size_t end = WordEnd(s, p, quote, amp);
        v = { p, end, end, false };
        return true;
    }

    const size_t slashes = from - p;
    const char open = s[from];
    size_t run = 1;
    while (slashes == 0 && from + run < s.size() && s[from + run] == open) ++run;
    if (run > 1) {
        if (IsAfterValue(s, from + run)) { // password=""
            v = { from + 1, from + 1, from + 2, true };
            return open != inQuote;
        }
        // cmd /c "run --password=""a b""", where two quotes stand for one
        v.from = from + run;
        v.end = std::min(s.size(), s.find(open, v.from));
        v.next = v.end;
        while (v.next < s.size() && s[v.next] == open && v.next - v.end < run) ++v.next;
        v.quoted = true;
        return true;
    }
    // "say password=" closes, but "run --password="a b"" has quotes in quotes
    if (slashes == 0 && open == inQuote && IsAfterValue(s, from + 1)) return false;

    v.from = from + 1;
    v.end = QuoteEnd(s, v.from, open, slashes);
    v.next = std::min(s.size(), v.end + slashes + 1);
    v.quoted = true;
    const char after = slashes == 0 && v.next < s.size() ? s[v.next] : 0;
    if (after == ':' || (after != '.' && IsNameChar(after)) || (IsQuote(after) && after != inQuote)) { // "me":ab
        v.from = p;
        v.end = v.next = WordEnd(s, v.next, quote, amp);
    }
    return true;
}

// user:password@host, and what follows a "key", "token" or "webhook" in the path of an address
void FindLogins(const std::string& s, Parts& parts) {
    static const char* const HUE_PARTS[] = { "lights", "groups", "scenes", "sensors", "config", "schedules", "rules" };

    const bool hasLogin = s.find('@') != NONE;
    size_t i = 0;
    while ((i = s.find(':', i)) != NONE) {
        size_t user = i; // where the user name or the "http" before the : starts
        while (user > 0 && i - user < MAX_LOGIN && !IsSpace(s[user - 1]) && std::string_view("\"'=&,;<>(){}|:/\\@").find(s[user - 1]) == NONE) --user;
        const char quote = user > 0 && IsQuote(s[user - 1]) ? s[user - 1] : 0;
        if (user == i) {
            ++i;
            continue;
        }

        if (s.compare(i, 3, "://") != 0) {
            // a login without http:// before it
            const size_t from = ++i;
            if (!hasLogin) continue;
            const std::string name = LowerCase(s.substr(user, from - 1 - user));
            if (from == s.size() || s[from] == '/' || s[from] == '\\' || name == "mailto" || name == "sip") continue;
            const size_t end = AddressEnd(s, from, quote, false, MAX_LOGIN);
            if (FindIn(s, "://", from, end) != NONE) continue; // an address, which is next
            const size_t at = LastAt(s, from, end);
            if (at == NONE || at == from || at + 1 >= s.size() || (!std::isalnum((unsigned char)s[at + 1]) && s[at + 1] != '[')) continue;
            size_t port = from;
            while (IsDigit(s[port])) ++port;
            if (s[port] == '/') continue; // host:80/path
            parts.push_back({ from, at, true });
            i = at;
            continue;
        }

        const size_t start = i + 3;
        size_t end = AddressEnd(s, start, quote, false, MAX_ADDRESS);
        size_t host = start;
        const size_t hostEnd = FirstOf(s, "/?#", start, end);
        size_t at = LastAt(s, start, hostEnd);
        const size_t colon = FindIn(s, ":", start, end);
        if (at == NONE && colon < hostEnd && s[start] != '[' && !std::all_of(s.begin() + colon + 1, s.begin() + hostEnd, IsDigit)) {
            // what is after the : is no port, so it's a password with a / or a quote in it
            end = AddressEnd(s, start, quote, quote != 0 || user == 0, MAX_ADDRESS);
            at = LastAt(s, start, end);
        }
        if (at != NONE) {
            parts.push_back({ colon < at ? colon + 1 : start, at, true });
            host = at + 1;
        }

        const size_t pathEnd = FirstOf(s, "?#", host, AddressEnd(s, host, quote, false, MAX_ADDRESS));
        std::string before;
        for (size_t from = host; from < pathEnd;) {
            const size_t to = FirstOf(s, "/", from, pathEnd);
            const std::string part = LowerCase(s.substr(from, to - from));
            if (StartsWith(part, "hook.") || StartsWith(part, "hooks.") || StartsWith(part, "webhook") || part == "key" || (IsSecretName(part) && !IsShortName(part))) {
                parts.push_back({ to + 1, pathEnd, true });
                break;
            }
            const size_t bot = StartsWith(part, "bot") ? part.find(':') : NONE; // /bot<id>:<token>/
            if (bot != NONE) parts.push_back({ from + bot + 1, to, true });
            if (before == "api" && part.size() >= 10 && to < pathEnd) { // /api/<key>/lights of a Hue bridge
                const size_t next = to + 1;
                if (IsOneOf(LowerCase(s.substr(next, FirstOf(s, "/", next, pathEnd) - next)), HUE_PARTS)) parts.push_back({ from, to, true });
            }
            before = part;
            from = to + 1;
        }
        i = std::max(host, pathEnd);
    }
}

// Where the first program is that takes a password as -p, which is a port or a path for others
size_t FindPasswordTool(const std::string& s) {
    size_t res = NONE;
    if (s.find("-p") == NONE && s.find("-P") == NONE) return res;
    const std::string lower = LowerCase(s);
    for (const char* it : { "sshpass", "mysql", "mariadb", "mosquitto" }) res = std::min(res, lower.find(it));
    return res;
}

// password=..., "password":"...", <password>...</password>, --password ..., Authorization: ..., -u user:...
void FindNamed(const std::string& s, Parts& parts) {
    static const char* const LOGIN_OPTIONS[] = { "-u", "-user", "--user", "--username", "--proxy-user" };
    static const char* const HEADERS[] = { "authorization", "proxy-authorization", "cookie", "set-cookie" };

    const size_t tool = FindPasswordTool(s);
    size_t word = 0;    // where the word at i starts, and the quote just before it
    char wordQuote = 0;
    char inQuote = 0;   // the quotes around it, which may have more words in them
    size_t noPassword = 0; // up to here there is none directly after an option
    size_t i = 0;
    while (i < s.size()) {
        if (!IsNameChar(s[i])) {
            if (IsQuote(s[i])) {
                const char last = i > 0 ? s[i - 1] : 0;
                if (inQuote == s[i] && last != '\\') {
                    inQuote = 0;
                } else if (inQuote == 0 && last != '\\' && !std::isalnum((unsigned char)last)) { // not the one of "it's"
                    inQuote = s[i];
                }
                word = i + 1;
                wordQuote = s[i];
            } else if (IsSpace(s[i])) {
                word = i + 1;
                wordQuote = 0;
            }
            ++i;
            continue;
        }

        const size_t nameStart = i;
        while (i < s.size() && IsNameChar(s[i])) ++i;
        const char before = nameStart > 0 ? s[nameStart - 1] : 0;
        const char quote = wordQuote != 0 ? wordQuote : inQuote;
        Value v{};
        // hides v, or what is after the : in it, and goes on behind it
        auto hide = [&](bool isLogin, bool collect) {
            size_t from = v.from;
            if (isLogin) {
                const size_t colon = FindIn(s, ":", v.from, v.end);
                if (colon == NONE || s.compare(colon, 3, "://") == 0) return false;
                from = colon + 1;
            }
            parts.push_back({ from, v.end, collect });
            // token: --password ab
            if (!v.quoted && s[v.from] == '-' && std::all_of(s.begin() + v.from, s.begin() + v.end, IsNameChar)) return true;
            i = std::max(i, v.next);
            if (v.quoted) {
                word = i;
                wordQuote = 0;
            }
            return true;
        };

        // -pPASSWORD and -uUSER:PASSWORD, in one word
        const size_t attached = nameStart + 2;
        if (s[nameStart] == '-' && attached < s.size() && (s[attached - 1] == 'p' || s[attached - 1] == 'u') && !IsSpace(s[attached]) && s[attached] != '=' && s[attached] != ':' && nameStart >= noPassword) {
            const std::string name = s.substr(nameStart, i - nameStart);
            const bool isOther = i > attached && (IsSecretName(name) || IsOneOf(LowerCase(name), LOGIN_OPTIONS)); // -password
            if (!isOther && ReadValue(s, attached, inQuote, quote, false, v)) {
                const bool isLogin = s[attached - 1] == 'u';
                const bool isPassword = v.quoted || (tool < nameStart && !std::all_of(s.begin() + v.from, s.begin() + v.end, IsDigit)); // -p22 is a port
                if ((isLogin || isPassword) && hide(isLogin, true)) continue;
                noPassword = v.end;
            }
        }

        // what is between the name and its value
        size_t p = i;
        if (p < s.size() && s[p] == ']') ++p; // user[password]=
        if (s.compare(p, 3, "%5D") == 0) p += 3;
        const size_t nameEnd = p;
        while (p < s.size() && s[p] == '\\') ++p;
        const size_t slashes = p - nameEnd;
        const bool quoted = p < s.size() && IsQuote(s[p]) && IsQuote(before);
        p = quoted ? p + 1 : nameEnd;
        const size_t afterName = p;
        while (p < s.size() && (s[p] == ' ' || s[p] == '\t')) ++p;
        const char sep = p < s.size() ? s[p] : 0;
        const bool isOption = s[nameStart] == '-' || (before == '/' && nameStart - 1 == word);
        const bool isTag = before == '<' && (p > nameEnd || sep == '>');
        const bool isPair = sep == '=' || (sep == ':' && s.compare(p, 3, "://") != 0);
        if (!isPair && !isTag && !(isOption && p > afterName)) continue;

        const std::string name = s.substr(nameStart, i - nameStart);
        const std::string lower = LowerCase(name);
        const bool isShort = IsShortName(name);
        // curl -u, and -su, which is -s and -u
        const bool isLogin = isOption && sep != ':' && (IsOneOf(lower, LOGIN_OPTIONS) || (name.size() > 2 && name.size() < 9 && name.back() == 'u' && std::all_of(name.begin() + 1, name.end(), [](char c) { return std::isalpha((unsigned char)c) != 0; })));
        const bool isPassword = lower == "-p" && sep != ':';
        const bool isCookie = name == "-b" && !isPair;
        const bool isSecret = IsSecretName(name) && (!isShort || quoted || isOption || isTag || sep == '=');
        if (!isLogin && !isPassword && !isCookie && !isSecret) continue;

        if (isTag && !isPair) {
            // <password type="text">...</password>
            const size_t tagEnd = FirstOf(s, "<>", nameEnd, s.size());
            if (tagEnd == s.size() || s[tagEnd] == '<' || s[tagEnd - 1] == '/') continue;
            v.from = tagEnd + 1;
            v.end = v.next = std::min(s.size(), s.find("</", v.from));
            hide(false, true);
            continue;
        }
        if (isPair) ++p;
        while (p < s.size() && (s[p] == ' ' || s[p] == '\t')) ++p;

        const bool isJson = quoted && sep == ':';
        if (isJson && p < s.size() && (s[p] == '{' || s[p] == '[')) {
            if (isShort && s[p] == '{') continue; // its own names are next
            v.from = p;
            v.end = v.next = BracketEnd(s, p, slashes);
            hide(false, false);
            inQuote = 0;
            continue;
        }
        if (quoted && slashes == 0) inQuote = 0;

        const size_t addressStart = std::max(word, nameStart - std::min(nameStart, MAX_ADDRESS));
        const bool isAddress = FindIn(s, "://", addressStart, nameStart) != NONE || FindIn(s, "?", addressStart, nameStart) != NONE;
        // the whole text, or all that is in quotes, is name=value&name=value
        const bool isForm = sep == '=' && !quoted && !isOption && !isAddress && (before == '&' || nameStart == 0 || IsQuote(before));
        const size_t first = std::min(s.size(), s.find_first_not_of('\\', p));
        const bool isValueQuoted = first < s.size() && IsQuote(s[first]);
        if (!isValueQuoted && IsOneOf(lower, HEADERS)) {
            // -H "Authorization: Digest username=\"me\", response=\"...\""
            v.from = p;
            v.end = v.next = inQuote != 0 ? QuoteEnd(s, p, inQuote, 0) : ParameterEnd(s, p, quote, true, false);
            for (const char* it : { "bearer ", "basic " }) {
                const std::string scheme = it;
                if (LowerCase(s.substr(v.from, scheme.size())) == scheme) v.from = std::min(v.end, v.from + scheme.size());
            }
        } else if (!isValueQuoted && (isAddress || isForm)) {
            v.from = p;
            v.end = v.next = ParameterEnd(s, p, quote, isForm || word == 0 || wordQuote != 0, true);
        } else if (!ReadValue(s, p, inQuote, quote, sep == '=' && !isOption, v)) {
            continue;
        }
        if (isJson && !v.quoted) v.end = v.next = FirstOf(s, ",}]", v.from, v.end); // "token": 123}

        if (isOption && !isPair && !v.quoted && s[v.from] == '-') continue; // the next option
        if (isSecret) {
            hide(false, true);
        } else if (isLogin) {
            if (v.end - v.from > 2 && s[v.from + 1] == ':' && (s[v.from + 2] == '\\' || s[v.from + 2] == '/')) continue; // python -u C:\show\run.py
            hide(true, true);
        } else if (isCookie) {
            if (FindIn(s, "=", v.from, v.end) != NONE) hide(false, true); // else it's a file
        } else if (v.quoted || !std::all_of(s.begin() + v.from, s.begin() + v.end, IsDigit)) { // -p 22 is a port
            hide(false, tool < nameStart);
        }
    }
}

// PJLink sends a hash of the password, from which a simple one can be found
void FindHashes(const std::string& s, Parts& parts) {
    for (size_t from = 0; from < s.size();) {
        size_t to = from;
        while (to < s.size() && std::isxdigit((unsigned char)s[to])) ++to;
        if (to - from == 32 && (from == 0 || !std::isalnum((unsigned char)s[from - 1])) && (to == s.size() || !std::isalnum((unsigned char)s[to]))) parts.push_back({ from, to, false });
        from = to + 1;
    }
}

// s without the entities of XML. at gets the place in s of each character, and the end.
std::string Decode(const std::string& s, std::vector<size_t>& at) {
    static const std::pair<const char*, char> ENTITIES[] = { { "&quot;", '"' }, { "&apos;", '\'' }, { "&lt;", '<' }, { "&gt;", '>' }, { "&amp;", '&' } };
    std::string res;
    size_t i = 0;
    while (i < s.size()) {
        char c = s[i];
        size_t next = i + 1;
        if (s.compare(i, 2, "&#") == 0) {
            char* end = nullptr;
            const long code = std::strtol(s.substr(i + 2, 4).c_str(), &end, 10);
            const size_t semicolon = s.find_first_not_of("0123456789", i + 2);
            if (code > 0 && code < 128 && semicolon != NONE && s[semicolon] == ';') {
                c = (char)code;
                next = semicolon + 1;
            }
        } else if (c == '&') {
            for (const auto& it : ENTITIES) {
                const size_t size = std::string_view(it.first).size();
                if (s.compare(i, size, it.first) == 0) {
                    c = it.second;
                    next = i + size;
                }
            }
        }
        at.push_back(i);
        res += c;
        i = next;
    }
    at.push_back(s.size());
    return res;
}

std::string HideInValue(const std::string& value, std::set<std::string>& hidden) {
    Parts parts;
    FindLogins(value, parts);
    FindNamed(value, parts);
    if (value.find('&') != NONE) {
        // the data of MQTT and serial items is escaped once more
        std::vector<size_t> at;
        const std::string plain = Decode(value, at);
        Parts plainParts;
        FindLogins(plain, plainParts);
        FindNamed(plain, plainParts);
        Replace(plain, plainParts, &hidden);
        for (const auto& it : plainParts) {
            if (it.from < it.to) parts.push_back({ at[it.from], at[it.to], false });
        }
    }
    return Replace(value, parts, &hidden);
}

struct XmlHider : pugi::xml_tree_walker {
    std::set<std::string>& hidden;
    explicit XmlHider(std::set<std::string>& h) : hidden(h) {}

    std::string Hide(const std::string& value, bool isSecret) {
        if (value.empty()) return value;
        if (!isSecret) return HideInValue(value, hidden);
        hidden.insert(value);
        return HIDDEN;
    }

    // <Password value="..."/>, <ExtraProperty name="password" value="..."/>, <ExtraProperty name="password">...</ExtraProperty>
    static bool IsSecretNode(const pugi::xml_node& node) {
        return IsSecretName(node.name()) || IsSecretName(node.attribute("name").value());
    }

    bool for_each(pugi::xml_node& node) override {
        // the Key and SubKey of an Art-Net trigger are numbers
        const bool isTrigger = std::string_view(node.name()).find("ARTNetTrigger") != NONE;
        const bool isSecretNode = IsSecretNode(node);
        for (auto& a : node.attributes()) {
            const std::string name = LowerCase(a.name());
            const std::string value = a.value();
            const std::string safe = Hide(value, (IsSecretName(a.name()) && !(isTrigger && (name == "key" || name == "subkey"))) || (isSecretNode && name == "value"));
            if (safe != value) a.set_value(safe.c_str());
        }
        if (node.type() == pugi::node_pcdata || node.type() == pugi::node_cdata || node.type() == pugi::node_comment) {
            const std::string value = node.value();
            if (std::all_of(value.begin(), value.end(), IsSpace)) return true;
            const std::string safe = Hide(value, node.type() != pugi::node_comment && IsSecretNode(node.parent()));
            if (safe != value) node.set_value(safe.c_str());
        }
        return true;
    }
};

bool CopyXml(const std::string& from, const std::string& to, std::set<std::string>& hidden) {
    std::error_code ec;
    if (std::filesystem::file_size(from, ec) > 64 * 1024 * 1024 || ec) return false;
    pugi::xml_document doc;
    const auto res = doc.load_file(from.c_str(), pugi::parse_full | pugi::parse_ws_pcdata);
    if (!res || !doc.document_element()) return false;
    XmlHider hider(hidden);
    doc.traverse(hider);
    return doc.save_file(to.c_str(), "", pugi::format_raw | pugi::format_no_declaration, res.encoding);
}

bool CopyLog(const std::string& from, const std::string& to, const std::set<std::string>& hidden) {
    // Very short ones are in too many words. One with line breaks is on several lines of the log.
    std::set<std::string> secrets;
    for (const auto& it : hidden) {
        for (size_t at = 0; at < it.size();) {
            const size_t end = FirstOf(it, "\r\n", at, it.size());
            if (end - at >= 4) secrets.insert(it.substr(at, end - at));
            at = end + 1;
        }
    }

    std::ifstream in(from, std::ios::binary);
    std::ofstream out(to, std::ios::binary | std::ios::trunc);
    if (!in || !out) return false;
    std::string line;
    while (std::getline(in, line)) {
        // All look at the line as it was: a password that is "password" must not hide the name before another one
        Parts parts;
        for (const auto& it : secrets) {
            for (size_t at = line.find(it); at != NONE; at = line.find(it, at + it.size())) parts.push_back({ at, at + it.size(), false });
        }
        FindLogins(line, parts);
        FindNamed(line, parts);
        FindHashes(line, parts);
        out << Replace(line, parts, nullptr);
        if (!in.eof()) out << '\n';
    }
    out.close();
    return in.eof() && !out.fail();
}

} // namespace

bool IsSecretName(const std::string& name) {
    // words: "WebPassword" and "web_password" are web, password
    std::vector<std::string> words;
    std::string all;
    char last = 0;
    for (size_t i = 0; i < name.size(); ++i) {
        const char c = name[i];
        if (std::isalnum((unsigned char)c)) {
            // MQTTKey is mqtt, key
            const bool isCapital = std::isupper((unsigned char)c) && (!std::isupper((unsigned char)last) || (i + 1 < name.size() && std::islower((unsigned char)name[i + 1])));
            if (words.empty() || !std::isalnum((unsigned char)last) || isCapital) words.emplace_back();
            words.back() += (char)std::tolower((unsigned char)c);
            all += (char)std::tolower((unsigned char)c);
        }
        last = c;
    }
    if (words.empty()) return false;
    if (IsShortName(name)) return true;

    // about a password, but not one
    for (const char* it : { "timeout", "passwordset", "required", "enabled", "file" }) {
        if (EndsWith(all, it)) return false;
    }
    for (const char* it : { "password", "passwd", "passphrase", "passcode", "secret", "token", "credential", "bearer", "apikey", "accesskey", "authkey", "privatekey" }) {
        if (all.find(it) != NONE) return true;
    }
    for (const char* it : { "pwd", "psk", "psw", "passw", "appid", "userpass", "loginpass", "loginpas", "adminpass", "mqttpass", "webpass", "wifipass", "dbpass" }) {
        if (EndsWith(all, it)) return true;
    }
    for (const auto& it : words) {
        if (it == "pwd" || it == "authorization" || it == "cookie") return true;
    }
    // any other key, but not a key to press
    return words.size() > 1 && (words.back() == "pass" || words.back() == "pw" || (words.back() == "key" && words[words.size() - 2] != "hot"));
}

std::string HideInText(const std::string& text, std::set<std::string>* hidden) {
    Parts parts;
    FindLogins(text, parts);
    FindNamed(text, parts);
    return Replace(text, parts, hidden);
}

std::string HideAddresses(const std::string& line) {
    std::string res = HideInText(line);
    for (size_t at = 0; (at = res.find('?', at)) != NONE; ++at) {
        const size_t from = at + 1;
        const size_t to = std::min({ res.size(), res.find("    Method: ", from), res.find("    Response Code: ", from), res.find('\n', from) });
        if (to > from) res.replace(from, to - from, HIDDEN);
    }
    return res;
}

std::vector<std::string> PrepareFiles(const std::string& showDir, const std::vector<std::string>& showFiles, const std::string& reportDir,
                                      const std::string& logFile, std::vector<std::string>& leftOut) noexcept {
    std::vector<std::string> res;
    // no folder could be made, on a full disk. The copies would go to the root of the drive.
    if (reportDir.empty()) return res;
    try {
        std::set<std::string> hidden;
        std::error_code ec;
        auto make = [&](const std::string& name, auto copy) {
            bool ok = false;
            try {
                ok = copy();
            } catch (...) {
            }
            if (!ok) std::filesystem::remove(reportDir + "/" + name, ec); // it can be half done
            (ok ? res : leftOut).push_back(name);
        };

        for (const auto& it : showFiles) {
            const std::string from = showDir + "/" + it;
            if (std::filesystem::exists(from, ec) || ec) make(it, [&] { return CopyXml(from, reportDir + "/" + it, hidden); });
        }
        const std::string log = reportDir + "/" + logFile;
        if (std::filesystem::is_regular_file(log, ec)) {
            const std::string safe = log + ".tmp";
            make(logFile, [&] {
                if (!CopyLog(log, safe, hidden)) return false;
                std::filesystem::rename(safe, log, ec);
                return !ec;
            });
            std::filesystem::remove(safe, ec);
        }
    } catch (...) {
        // what is not in the result doesn't go into the report
    }
    return res;
}

} // namespace ReportSecrets
