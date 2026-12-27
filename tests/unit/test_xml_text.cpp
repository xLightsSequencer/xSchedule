// Characters XML can't hold are left out of a saved show, so that it can always be opened again (issue #171).

#include <catch2/catch_test_macros.hpp>

#include "XmlText.h"

#include <wx/log.h>
#include <wx/mstream.h>
#include <wx/xml/xml.h>

#include <cstdint>
#include <memory>
#include <string>

namespace {
// one character (a surrogate pair where wchar_t has 16 bits)
std::wstring Char(uint32_t c) {
    if (sizeof(wchar_t) == 2 && c > 0xFFFF) {
        return { (wchar_t)(0xD800 + ((c - 0x10000) >> 10)), (wchar_t)(0xDC00 + ((c - 0x10000) & 0x3FF)) };
    }
    return { (wchar_t)c };
}

std::wstring Between(uint32_t c) {
    return XmlText::RemoveInvalid(L"a" + Char(c) + L"b");
}
} // namespace

TEST_CASE("Characters XML 1.0 does not allow are taken out", "[xmltext]") {
    CHECK(XmlText::RemoveInvalid(std::wstring()).empty());
    CHECK(XmlText::RemoveInvalid(std::wstring(L"Merry\x0b") + L"Christmas") == L"MerryChristmas");

    for (uint32_t c = 0; c < 0x20; ++c) {
        INFO(c);
        const bool allowed = c == 0x09 || c == 0x0A || c == 0x0D;
        CHECK(Between(c) == (allowed ? L"a" + Char(c) + L"b" : std::wstring(L"ab")));
    }
    for (uint32_t c : { 0xD800, 0xDBFF, 0xDC00, 0xDFFF, 0xFFFE, 0xFFFF }) {
        INFO(c);
        CHECK(Between(c) == L"ab");
    }
    // accented letters, the snowflake, private use, and characters above 0xFFFF such as emoji stay
    for (uint32_t c : { 0x20, 0x7F, 0xE9, 0x2744, 0xD7FF, 0xE000, 0xFFFD, 0x10000, 0x1F384, 0x10FFFF }) {
        INFO(c);
        CHECK(Between(c) == L"a" + Char(c) + L"b");
    }
}

TEST_CASE("Halves of a character are only kept together", "[xmltext]") {
    if (sizeof(wchar_t) != 2) SKIP("wchar_t holds whole characters here");
    const wchar_t high = (wchar_t)0xD83C, low = (wchar_t)0xDF84; // a Christmas tree
    using S = std::wstring;
    CHECK(XmlText::RemoveInvalid(S{ high, low }) == S{ high, low });
    CHECK(XmlText::RemoveInvalid(S{ low, high }).empty());
    CHECK(XmlText::RemoveInvalid(S{ high, high, low }) == S{ high, low });
    CHECK(XmlText::RemoveInvalid(S{ high, low, low }) == S{ high, low });
    CHECK(XmlText::RemoveInvalid(S{ L'a', high }) == L"a");
    CHECK(XmlText::RemoveInvalid(S{ high, L'a' }) == L"a");
}

TEST_CASE("A document with such characters can be read again after cleaning", "[xmltext]") {
    const wxString bad = wxString(std::wstring(L"Merry\x0b") + L"Christmas");
    auto make = [&bad] {
        auto doc = std::make_unique<wxXmlDocument>();
        auto* root = new wxXmlNode(nullptr, wxXML_ELEMENT_NODE, "xSchedule");
        auto* list = new wxXmlNode(nullptr, wxXML_ELEMENT_NODE, "PlayList");
        list->AddAttribute("Name", "Main");
        list->AddAttribute("Text", bad);
        list->AddChild(new wxXmlNode(nullptr, wxXML_TEXT_NODE, "", bad));
        root->AddChild(new wxXmlNode(nullptr, wxXML_ELEMENT_NODE, "Options"));
        root->AddChild(list);
        doc->SetRoot(root);
        return doc;
    };
    auto readBack = [](const wxXmlDocument& doc, wxXmlDocument& res) {
        wxMemoryOutputStream out;
        REQUIRE(doc.Save(out));
        wxMemoryInputStream in(out);
        return res.Load(in);
    };
    wxXmlDocument res;
    auto doc = make();
    {
        wxLogNull quiet;
        CHECK_FALSE(readBack(*doc, res)); // why it is needed
    }

    CHECK(XmlText::RemoveInvalid(doc->GetRoot()) == 2);
    REQUIRE(readBack(*doc, res));
    const wxXmlNode* list = res.GetRoot()->GetChildren()->GetNext();
    CHECK(list->GetAttribute("Name") == "Main");
    CHECK(list->GetAttribute("Text") == "MerryChristmas");
    CHECK(list->GetNodeContent() == "MerryChristmas");

    CHECK(XmlText::RemoveInvalid(doc->GetRoot()) == 0);
}
