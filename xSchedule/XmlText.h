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

#include <wx/stream.h>
#include <wx/xml/xml.h>

#include <cstddef>
#include <cstdint>
#include <string>

// XML 1.0 has no way to write some characters, not even escaped: a file with one of them in it can't be read again.
// They are invisible and can come in with a paste, such as character 11 for a line break copied from Word.
// Save() writes a document to a file in large pieces.
namespace XmlText
{
    // text without the characters XML 1.0 does not allow
    inline std::wstring RemoveInvalid(const std::wstring& text)
    {
        std::wstring res;
        res.reserve(text.size());
        for (size_t i = 0; i < text.size(); ++i) {
            const uint32_t c = (uint32_t)text[i];
            if (c >= 0xD800 && c <= 0xDFFF) {
                // half of a character above 0xFFFF where wchar_t has 16 bits (Windows): only the two together are valid
                if (sizeof(wchar_t) == 2 && c <= 0xDBFF && i + 1 < text.size() && (uint32_t)text[i + 1] >= 0xDC00 && (uint32_t)text[i + 1] <= 0xDFFF) {
                    res += text[i];
                    res += text[++i];
                }
            } else if ((c >= 0x20 || c == '\t' || c == '\n' || c == '\r') && c != 0xFFFE && c != 0xFFFF && c <= 0x10FFFF) {
                res += text[i];
            }
        }
        return res;
    }

    // does the same to every value and text in node and below it, and returns how many characters it took out
    inline size_t RemoveInvalid(wxXmlNode* node)
    {
        size_t removed = 0;
        auto clean = [&removed](const wxString& text) {
            const std::wstring before = text.ToStdWstring();
            const std::wstring after = RemoveInvalid(before);
            removed += before.size() - after.size();
            return after;
        };
        for (wxXmlAttribute* a = node->GetAttributes(); a != nullptr; a = a->GetNext()) {
            const size_t count = removed;
            const std::wstring value = clean(a->GetValue());
            if (removed != count) a->SetValue(value);
        }
        const size_t count = removed;
        const std::wstring content = clean(node->GetContent());
        if (removed != count) node->SetContent(content);
        for (wxXmlNode* n = node->GetChildren(); n != nullptr; n = n->GetNext()) {
            removed += RemoveInvalid(n);
        }
        return removed;
    }

    // writes doc to out. When this returns false, what is in out is incomplete.
    inline bool Save(const wxXmlDocument& doc, wxOutputStream& out)
    {
        // wxWidgets writes every name, value and bracket by itself: tens of thousands of tiny writes for a large show
        wxBufferedOutputStream buffered(out, 64 * 1024);
        if (!doc.Save(buffered)) return false;
        buffered.Sync();
        return out.IsOk(); // ask out, which keeps its error: the buffer forgets one at the next write
    }
}
