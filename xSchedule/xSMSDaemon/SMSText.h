#pragma once

/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include <string>

#include <wx/strconv.h>
#include <wx/string.h>

// Text on its way from the SMS plugin to xSchedule, whose commands take wide characters.
namespace SMSText {

// the plugin's texts are UTF-8; one that isn't is taken as Latin-1 rather than lost
inline std::wstring ToWide(const std::string& text)
{
    wxString res = wxString::FromUTF8(text.data(), text.size());
    if (res.empty() && !text.empty()) {
        res = wxString(text.data(), wxConvISO8859_1, text.size());
    }
    return res.ToStdWstring();
}

// The first maxBytes of a message, without half a character at the end. A character can be UTF-8, or text such as
// !!u!!00e9 (see SMSService::ProtectUnicodeEscapes), of which an emoji takes two.
inline std::string Cut(const std::string& text, size_t maxBytes)
{
    if (text.size() <= maxBytes) return text;
    size_t end = maxBytes;
    while (end > 0 && ((unsigned char)text[end] & 0xC0) == 0x80) {
        --end;
    }
    constexpr size_t ESCAPE = 9; // !!u!!XXXX
    auto escapeAt = [&text](size_t pos) { return text.compare(pos, 5, "!!u!!") == 0; };
    for (size_t pos = end > ESCAPE ? end - ESCAPE + 1 : 0; pos < end; ++pos) {
        if (escapeAt(pos)) {
            end = pos;
        }
    }
    // the first half of an emoji is D800 to DBFF
    if (end >= ESCAPE && escapeAt(end - ESCAPE) && (text[end - 4] == 'd' || text[end - 4] == 'D') &&
        std::string("89abAB").find(text[end - 3]) != std::string::npos) {
        end -= ESCAPE;
    }
    return text.substr(0, end);
}

// A value as one parameter of a command: a comma in it is written \, (see API Documentation.txt), also when it was
// typed that way already.
inline std::wstring Parameter(const std::wstring& value)
{
    std::wstring res;
    for (const wchar_t c : value) {
        if (c == L',' && (res.empty() || res.back() != L'\\')) {
            res += L'\\';
        }
        res += c;
    }
    if (!res.empty() && res.back() == L'\\') {
        res += L' '; // or it would hide the comma that follows
    }
    return res;
}

// the parameters of "Set current text": the text item, the text and no properties
inline std::wstring SetCurrentTextParameters(const std::string& item, const std::wstring& text)
{
    return Parameter(ToWide(item)) + L"," + Parameter(text) + L",";
}

} // namespace SMSText
