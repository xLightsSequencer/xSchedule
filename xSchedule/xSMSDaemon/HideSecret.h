#pragma once

#include <charconv>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <wx/string.h>

// What an SMS service answers can hold our own request, and with it the password: a WiFi sign-in page or a proxy that
// answers in place of the service often repeats the address. So the password is hidden before an answer is logged.
namespace HideSecretDetail {
    enum class Encoding { ADDRESS, FORM, HTML, JSON }; // FORM is ADDRESS with + for a space

    // reads digits at pos, up to but not including end, and moves pos behind them
    inline bool ReadNumber(const std::string& text, size_t& pos, size_t end, int base, uint32_t& number) {
        const char* const from = text.data() + pos;
        const auto [to, error] = std::from_chars(from, text.data() + (end < text.size() ? end : text.size()), number, base);
        pos += to - from;
        return error == std::errc() && to != from;
    }

    // Decodes the character at pos into out. Returns how many bytes of text it takes, or 0 when it isn't an encoded one.
    inline size_t DecodeOne(Encoding encoding, const std::string& text, size_t pos, std::string& out) {
        const auto has = [&text](size_t at, const char* s) { return text.compare(at, std::char_traits<char>::length(s), s) == 0; };
        const auto addUnicode = [&out](uint32_t ch) {
            if (ch == 0 || ch > 0x10FFFF || (ch >= 0xD800 && ch <= 0xDFFF)) return false;
            out += wxString(wxUniChar(ch)).utf8_string();
            return true;
        };
        const char c = text[pos];
        uint32_t number = 0;

        if (encoding == Encoding::ADDRESS || encoding == Encoding::FORM) {
            if (c == '+' && encoding == Encoding::FORM) {
                out += ' ';
                return 1;
            }
            size_t end = pos + 1;
            if (c != '%' || !ReadNumber(text, end, pos + 3, 16, number) || end != pos + 3) return 0;
            out += (char)number;
            return 3;
        }

        if (encoding == Encoding::HTML) {
            if (c != '&') return 0;
            static const std::pair<const char*, char> names[] = { { "&amp;", '&' }, { "&lt;", '<' }, { "&gt;", '>' }, { "&quot;", '"' }, { "&apos;", '\'' } };
            for (const auto& [name, ch] : names) {
                if (has(pos, name)) {
                    out += ch;
                    return std::char_traits<char>::length(name);
                }
            }
            if (!has(pos, "&#")) return 0;
            const bool hex = has(pos + 2, "x") || has(pos + 2, "X");
            size_t end = pos + (hex ? 3 : 2);
            if (!ReadNumber(text, end, text.size(), hex ? 16 : 10, number) || !has(end, ";") || !addUnicode(number)) return 0;
            return end + 1 - pos;
        }

        // JSON: \uXXXX, which SMSService::ProtectUnicodeEscapes writes as !!u!!XXXX
        const auto readUnicode = [&](size_t at) -> size_t {
            const size_t prefix = has(at, "\\u") ? 2 : has(at, "!!u!!") ? 5 : 0;
            size_t end = at + prefix;
            return prefix != 0 && ReadNumber(text, end, at + prefix + 4, 16, number) && end == at + prefix + 4 ? prefix + 4 : 0;
        };
        if (const size_t len = readUnicode(pos); len != 0) {
            const uint32_t first = number;
            if (first >= 0xD800 && first <= 0xDBFF) { // the first half of a character
                const size_t len2 = readUnicode(pos + len);
                if (len2 == 0 || number < 0xDC00 || number > 0xDFFF) return 0;
                return addUnicode(0x10000 + ((first - 0xD800) << 10) + (number - 0xDC00)) ? len + len2 : 0;
            }
            return addUnicode(first) ? len : 0;
        }
        if (c == '\\' && pos + 1 < text.size() && (text[pos + 1] == '"' || text[pos + 1] == '\\' || text[pos + 1] == '/')) {
            out += text[pos + 1];
            return 2;
        }
        return 0;
    }

    // Marks where the secret is in text, also when text is encoded up to depth times: an address inside another address
    // has "%2526" for "&". starts holds where each byte of text comes from in marked, and one more for the end.
    inline void Mark(const std::string& text, const std::vector<size_t>& starts, const std::string& secret, int depth, std::vector<bool>& marked) {
        for (size_t pos = text.find(secret); pos != std::string::npos; pos = text.find(secret, pos + 1)) {
            for (size_t i = starts[pos]; i < starts[pos + secret.size()]; ++i) marked[i] = true;
        }
        if (depth == 0) return;

        for (const Encoding encoding : { Encoding::ADDRESS, Encoding::FORM, Encoding::HTML, Encoding::JSON }) {
            std::string decoded;
            std::vector<size_t> decodedStarts;
            bool changed = false;
            for (size_t pos = 0; pos < text.size();) {
                size_t len = DecodeOne(encoding, text, pos, decoded);
                if (len == 0) {
                    decoded += text[pos];
                    len = 1;
                } else {
                    changed = true;
                }
                decodedStarts.resize(decoded.size(), starts[pos]);
                pos += len;
            }
            decodedStarts.push_back(starts[text.size()]);
            if (changed) Mark(decoded, decodedStarts, secret, depth - 1, marked);
        }
    }
}

// Returns text for the log: with ******** for the secret, as it is and as it is written in an address, HTML or JSON
inline std::string HideSecret(const std::string& text, const std::string& secret) {
    if (secret.empty()) return text;

    std::vector<size_t> starts(text.size() + 1);
    for (size_t i = 0; i < starts.size(); ++i) starts[i] = i;
    std::vector<bool> marked(text.size(), false);
    HideSecretDetail::Mark(text, starts, secret, 3, marked);

    std::string res;
    for (size_t i = 0; i < text.size(); ++i) {
        if (!marked[i]) {
            res += text[i];
        } else if (i == 0 || !marked[i - 1]) {
            res += "********";
        }
    }
    return res;
}
