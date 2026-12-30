// The show is saved through XmlText::Save(): the same bytes as wxXmlDocument writes, and no error gets lost.

#include <catch2/catch_test_macros.hpp>

#include "XmlText.h"
#include "support/TempDir.h"

#include <wx/mstream.h>
#include <wx/wfstream.h>
#include <wx/xml/xml.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <limits>
#include <memory>
#include <string>

namespace {
// 5 steps are smaller than the buffer, 1500 are about 260 KB
std::unique_ptr<wxXmlDocument> MakeDoc(int steps) {
    auto doc = std::make_unique<wxXmlDocument>();
    auto* root = new wxXmlNode(nullptr, wxXML_ELEMENT_NODE, "xSchedule");
    for (int i = 0; i < steps; ++i) {
        auto* step = new wxXmlNode(nullptr, wxXML_ELEMENT_NODE, "PlayListStep");
        step->AddAttribute("Name", wxString::FromUTF8("Bubl\xC3\xA9 & \"friends\" <\xF0\x9F\x8E\x84> ") + wxString::Format("%d", i));
        auto* item = new wxXmlNode(nullptr, wxXML_ELEMENT_NODE, "PLIFSEQ");
        item->AddAttribute("FSEQFile", "C:\\Shows\\song.fseq");
        item->AddAttribute("Text", "two\nlines");
        item->AddAttribute("Priority", "5");
        step->AddChild(item);
        root->AddChild(step);
    }
    doc->SetRoot(root);
    return doc;
}

std::string Expected(const wxXmlDocument& doc) {
    wxMemoryOutputStream out;
    REQUIRE(doc.Save(out));
    std::string res(out.GetSize(), '\0');
    out.CopyTo(res.data(), res.size());
    return res;
}

std::string ReadAll(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    return { std::istreambuf_iterator<char>(in), {} };
}

// a disk with room for some bytes only, which counts how often it is written to
class SmallDisk : public wxOutputStream {
public:
    explicit SmallDisk(size_t room = std::numeric_limits<size_t>::max()) :
        _room(room) {}
    std::string _content;
    size_t _writes = 0;

protected:
    size_t OnSysWrite(const void* buffer, size_t size) override {
        ++_writes;
        const size_t fits = std::min(size, _room - _content.size());
        _content.append((const char*)buffer, fits);
        if (fits < size) m_lasterror = wxSTREAM_WRITE_ERROR;
        return fits;
    }

private:
    size_t _room;
};

// a temporary file on a disk that gets full
class FullDiskTempFile : public wxTempFileOutputStream {
public:
    FullDiskTempFile(const wxString& file, size_t room) :
        wxTempFileOutputStream(file), _room(room) {}

protected:
    size_t OnSysWrite(const void* buffer, size_t size) override {
        if (size > _room) {
            m_lasterror = wxSTREAM_WRITE_ERROR;
            return 0;
        }
        _room -= size;
        return wxTempFileOutputStream::OnSysWrite(buffer, size);
    }

private:
    size_t _room;
};
} // namespace

TEST_CASE("A saved show has the bytes wxXmlDocument writes", "[xmlsave]") {
    TempDir dir;
    const std::filesystem::path file = dir.path / "xlights.xschedule";
    for (int steps : { 0, 5, 1500 }) {
        INFO(steps);
        const auto doc = MakeDoc(steps);
        wxTempFileOutputStream out(wxString(file.string()));
        REQUIRE(out.IsOk());
        REQUIRE(XmlText::Save(*doc, out));
        REQUIRE(out.Commit());
        CHECK((ReadAll(file) == Expected(*doc))); // extra parentheses: don't print 260 KB
    }
}

TEST_CASE("A write that fails is noticed wherever it happens", "[xmlsave]") {
    for (int steps : { 5, 1500 }) {
        const auto doc = MakeDoc(steps);
        const std::string expected = Expected(*doc);
        const size_t size = expected.size();
        for (size_t room : { (size_t)0, (size_t)1, size / 2, size - 1 }) {
            INFO(steps << " steps, room for " << room << " of " << size);
            SmallDisk disk(room);
            CHECK_FALSE(XmlText::Save(*doc, disk));
        }
        SmallDisk disk(size);
        CHECK(XmlText::Save(*doc, disk));
        CHECK((disk._content == expected));
    }
}

TEST_CASE("A save that fails leaves the show file as it was", "[xmlsave]") {
    TempDir dir;
    const std::filesystem::path file = dir.path / "xlights.xschedule";
    std::ofstream(file, std::ios::binary) << "the show before";
    for (int steps : { 5, 1500 }) {
        const auto doc = MakeDoc(steps);
        for (size_t room : { (size_t)0, Expected(*doc).size() - 1 }) {
            INFO(steps << " steps, room for " << room);
            FullDiskTempFile out(wxString(file.string()), room);
            REQUIRE(out.IsOk());
            // as ScheduleManager::Save() does it
            const bool saved = XmlText::Save(*doc, out) && out.Commit();
            CHECK_FALSE(saved);
            if (!saved) out.Discard();
            CHECK(ReadAll(file) == "the show before");
            const auto files = std::distance(std::filesystem::directory_iterator(file.parent_path()), std::filesystem::directory_iterator());
            CHECK(files == 1); // no temporary file is left behind
        }
    }
}

TEST_CASE("A document that can't be written is not saved", "[xmlsave]") {
    const wxXmlDocument doc; // no root
    SmallDisk disk;
    CHECK_FALSE(XmlText::Save(doc, disk));
}

TEST_CASE("A show is written in large pieces", "[xmlsave]") {
    const auto doc = MakeDoc(1500);
    SmallDisk disk;
    REQUIRE(XmlText::Save(*doc, disk));
    INFO(disk._writes << " writes for " << disk._content.size() << " bytes");
    CHECK(disk._writes <= disk._content.size() / 32768 + 1); // it was one for every name, value and bracket
}
