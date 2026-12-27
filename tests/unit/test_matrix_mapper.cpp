// Matrices built from xLights models: reading model sizes from xlights_rgbeffects.xml
// (old parm1/2/3 and the named attributes xLights 2026 writes) and parsing custom model data.

#include <catch2/catch_test_macros.hpp>

#include "MatrixMapper.h"
#include "RGBEffects.h"
#include "xScheduleConfig.h"

#include "outputs/OutputManager.h"

#include <wx/sstream.h>
#include <wx/xml/xml.h>

#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

// RGBEffects normally loads the show folder's xlights_rgbeffects.xml, found through the running app. The tests
// don't link RGBEffects.cpp; instead these definitions serve the layout from g_layout.
namespace {
std::string g_layout;
}

RGBEffects::RGBEffects() {
    _rgbEffects = new wxXmlDocument();
    if (!g_layout.empty()) {
        wxStringInputStream in(wxString::FromUTF8(g_layout));
        _rgbEffects->Load(in);
    }
}

wxXmlNode* RGBEffects::GetModel(const std::string& model) {
    wxXmlNode* root = _rgbEffects->GetRoot();
    if (root == nullptr) return nullptr;
    for (wxXmlNode* n = root->GetChildren(); n != nullptr; n = n->GetNext()) {
        if (n->GetName() == "models") {
            for (wxXmlNode* nn = n->GetChildren(); nn != nullptr; nn = nn->GetNext()) {
                if (nn->GetName() == "model" && nn->GetAttribute("name") == model) {
                    return nn;
                }
            }
        }
    }
    return nullptr;
}

struct MatrixMapperTestAccess {
    using Grid = std::vector<std::vector<std::vector<int>>>;
    static Grid ParseCompressed(const std::string& s) { return MatrixMapper::ParseCompressed(s); }
    static Grid ParseCustomModel(const std::string& s) { return MatrixMapper::ParseCustomModel(s); }
    static size_t MapCustom(const MatrixMapper& mm, int x, int y) { return mm.MapCustom(x, y, mm.GetStartChannelAsNumber()); }
    static size_t MapCustom(const MatrixMapper& mm, int x, int y, long startChannel) { return mm.MapCustom(x, y, startChannel); }
};

namespace {
OutputManager& OM() {
    static OutputManager om;
    return om;
}

void SetLayout(const std::string& models) {
    g_layout = "<?xml version=\"1.0\" encoding=\"UTF-8\"?><xrgb><models>" + models + "</models></xrgb>";
}

std::unique_ptr<MatrixMapper> FromModel(const std::string& model, OutputManager& om = OM()) {
    wxXmlNode n(nullptr, wxXML_ELEMENT_NODE, "Matrix");
    n.AddAttribute("Name", "test");
    n.AddAttribute("FromModel", model);
    return std::make_unique<MatrixMapper>(&om, &n);
}

// Two controllers with two universes each: House (1 and 2) and Tree (3 and 4). They are inactive, so not even pinged.
void LoadControllers(OutputManager& om, int houseChannels = 510) {
    const std::string house = std::to_string(houseChannels);
    REQUIRE(om.LoadFromText("", "<Networks computer=\"x\">"
                                "<Controller Id=\"1\" Name=\"House\" Type=\"Ethernet\" IP=\"127.0.1.1\" Protocol=\"E131\" ActiveState=\"Inactive\">"
                                "<network NetworkType=\"E131\" ComPort=\"127.0.1.1\" BaudRate=\"1\" MaxChannels=\"" + house + "\"/>"
                                "<network NetworkType=\"E131\" ComPort=\"127.0.1.1\" BaudRate=\"2\" MaxChannels=\"" + house + "\"/></Controller>"
                                "<Controller Id=\"2\" Name=\"Tree\" Type=\"Ethernet\" IP=\"127.0.1.2\" Protocol=\"E131\" ActiveState=\"Inactive\">"
                                "<network NetworkType=\"E131\" ComPort=\"127.0.1.2\" BaudRate=\"3\" MaxChannels=\"510\"/>"
                                "<network NetworkType=\"E131\" ComPort=\"127.0.1.2\" BaudRate=\"4\" MaxChannels=\"510\"/></Controller>"
                                "</Networks>"));
}

// every way to write a start channel, all of them channel 1535 with the controllers above
const std::vector<std::string> SAME_START = { "1535", "!Tree:515", "#4:5", "#127.0.1.2:4:5" };
// these can't be found and give 0
const std::vector<std::string> NO_START = { "", "junk", "9:1", "!Gone:1", "#9:1", "#127.0.1.9:4:5" };

// the first channel of the pixel at x, y (y = 0 is the bottom row), worked out strand by strand
size_t WiredChannel(bool vertical, const std::string& corner, int strings, int strands, int stringLength, size_t start, int x, int y) {
    const int perStrand = stringLength / strands;
    const int width = vertical ? strings * strands : perStrand;
    const int height = vertical ? perStrand : strings * strands;
    const int fromSide = corner.find("Left") != std::string::npos ? x : width - 1 - x;
    const int fromEnd = corner.find("Bottom") != std::string::npos ? y : height - 1 - y;
    const int strand = vertical ? fromSide : fromEnd;
    int node = vertical ? fromEnd : fromSide;
    if ((strand % strands) % 2 == 1) node = perStrand - 1 - node; // every second strand of a string runs back
    return start + ((size_t)strand * perStrand + node) * 3;
}

// a known bug, see "A horizontal matrix from the top starts each row at its start corner's side"
bool StartsAtWrongSide(bool vertical, const std::string& corner, int strands) {
    return !vertical && corner.find("Top") != std::string::npos && strands % 2 == 0;
}

std::unique_ptr<wxXmlNode> Model(std::initializer_list<std::pair<const char*, const char*>> attrs) {
    auto n = std::make_unique<wxXmlNode>(nullptr, wxXML_ELEMENT_NODE, "model");
    for (const auto& [k, v] : attrs) {
        n->AddAttribute(k, v);
    }
    return n;
}
} // namespace

TEST_CASE("RGBEffects reads the named model size attributes, falling back to parm", "[rgbeffects]") {
    SECTION("xLights 2026 names") {
        auto m = Model({ { "NumStrings", "4" }, { "NodesPerString", "50" }, { "StrandsPerString", "2" }, { "parm1", "9" } });
        CHECK(RGBEffects::GetStrings(m.get()) == 4);
        CHECK(RGBEffects::GetNodesPerString(m.get()) == 50);
        CHECK(RGBEffects::GetStrandsPerString(m.get()) == 2);
    }
    SECTION("older layouts") {
        auto m = Model({ { "parm1", "3" }, { "parm2", "100" }, { "parm3", "4" } });
        CHECK(RGBEffects::GetStrings(m.get()) == 3);
        CHECK(RGBEffects::GetNodesPerString(m.get()) == 100);
        CHECK(RGBEffects::GetStrandsPerString(m.get()) == 4);
    }
    SECTION("custom model size") {
        auto m = Model({ { "CustomWidth", "20" }, { "CustomHeight", "10" } });
        CHECK(RGBEffects::GetCustomWidth(m.get()) == 20);
        CHECK(RGBEffects::GetCustomHeight(m.get()) == 10);
        auto old = Model({ { "parm1", "7" }, { "parm2", "8" } });
        CHECK(RGBEffects::GetCustomWidth(old.get()) == 7);
        CHECK(RGBEffects::GetCustomHeight(old.get()) == 8);
    }
    SECTION("defaults") {
        auto m = Model({});
        CHECK(RGBEffects::GetStrings(m.get()) == 0);
        CHECK(RGBEffects::GetNodesPerString(m.get()) == 0);
        CHECK(RGBEffects::GetStrandsPerString(m.get()) == 1);
    }
    SECTION("not a number reads as 0") {
        auto m = Model({ { "NumStrings", "abc" } });
        CHECK(RGBEffects::GetStrings(m.get()) == 0);
    }
}

TEST_CASE("RGBEffects works out the string direction", "[rgbeffects]") {
    CHECK_FALSE(RGBEffects::IsVertical(Model({ { "DisplayAs", "Horiz Matrix" } }).get()));
    CHECK(RGBEffects::IsVertical(Model({ { "DisplayAs", "Vert Matrix" } }).get()));
    CHECK_FALSE(RGBEffects::IsVertical(Model({ { "DisplayAs", "Matrix" } }).get()));
    CHECK_FALSE(RGBEffects::IsVertical(Model({ { "DisplayAs", "Matrix" }, { "Vertical", "false" } }).get()));
    CHECK(RGBEffects::IsVertical(Model({ { "DisplayAs", "Matrix" }, { "Vertical", "true" } }).get()));
    CHECK(RGBEffects::IsVertical(Model({ { "DisplayAs", "Tree 360" } }).get()));
    CHECK(RGBEffects::IsVertical(Model({ { "DisplayAs", "Tree" }, { "StrandDir", "Vertical" } }).get()));
    CHECK_FALSE(RGBEffects::IsVertical(Model({ { "DisplayAs", "Tree" }, { "StrandDir", "Horizontal" } }).get()));
    CHECK(RGBEffects::IsVertical(Model({ { "DisplayAs", "Sphere" } }).get()));
}

TEST_CASE("Matrix from a model saved by xLights 2026", "[matrixmapper]") {
    SetLayout(R"(<model name="Mega" DisplayAs="Matrix" NumStrings="8" NodesPerString="100" StrandsPerString="4" Vertical="true" StartSide="T" Dir="L" StartChannel="1"/>)");
    auto mm = FromModel("Mega");
    CHECK(mm->IsValid());
    CHECK(mm->GetStrings() == 8);
    CHECK(mm->GetStringLength() == 100);
    CHECK(mm->GetStrandsPerString() == 4);
    CHECK(mm->GetOrientation() == "Vertical");
    CHECK(mm->GetStartLocation() == "Top Left");
    CHECK(mm->GetWidth() == 32);
    CHECK(mm->GetHeight() == 25);
}

TEST_CASE("Matrix from a model in an older layout", "[matrixmapper]") {
    SetLayout(R"(<model name="Old" DisplayAs="Horiz Matrix" parm1="10" parm2="60" parm3="2" StartSide="B" Dir="R" StartChannel="1"/>)");
    auto mm = FromModel("Old");
    CHECK(mm->IsValid());
    CHECK(mm->GetStrings() == 10);
    CHECK(mm->GetStringLength() == 60);
    CHECK(mm->GetStrandsPerString() == 2);
    CHECK(mm->GetOrientation() == "Horizontal");
    CHECK(mm->GetStartLocation() == "Bottom Right");
}

TEST_CASE("Matrix from a horizontal tree", "[matrixmapper]") {
    SetLayout(R"(<model name="Tree" DisplayAs="Tree" NumStrings="16" NodesPerString="50" StrandsPerString="1" StrandDir="Horizontal" StartChannel="1"/>)");
    auto mm = FromModel("Tree");
    CHECK(mm->IsValid());
    CHECK(mm->GetOrientation() == "Horizontal");
}

TEST_CASE("Matrix whose model is missing", "[matrixmapper]") {
    SECTION("renamed or deleted in xLights") {
        SetLayout(R"(<model name="Other" DisplayAs="Matrix" NumStrings="1" NodesPerString="1"/>)");
        CHECK_FALSE(FromModel("Gone")->IsValid());
    }
    SECTION("no layout at all") {
        g_layout.clear();
        CHECK_FALSE(FromModel("Gone")->IsValid());
    }
}

TEST_CASE("Matrix with a strands per string of 0 does not divide by zero", "[matrixmapper]") {
    SetLayout(R"(<model name="Zero" DisplayAs="Matrix" NumStrings="2" NodesPerString="10" StrandsPerString="0" StartChannel="1"/>)");
    auto mm = FromModel("Zero");
    CHECK(mm->GetStrandsPerString() == 1);
    CHECK(mm->GetWidth() == 10);
}

TEST_CASE("Every pixel of a matrix gets its own channel", "[matrixmapper][map]") {
    OutputManager om;
    LoadControllers(om);
    // output:channel only works with a networks file from before controllers
    OutputManager old;
    REQUIRE(old.LoadFromText("", "<Networks>"
                                 "<network NetworkType=\"E131\" ComPort=\"127.0.1.1\" BaudRate=\"1\" MaxChannels=\"510\" Enabled=\"No\"/>"
                                 "<network NetworkType=\"E131\" ComPort=\"127.0.1.1\" BaudRate=\"2\" MaxChannels=\"510\" Enabled=\"No\"/></Networks>"));
    REQUIRE(old.DecodeStartChannel("2:5") > 0);

    struct Start {
        OutputManager* om;
        std::string text;
        size_t channel;
    };
    std::vector<Start> starts = { { &old, "2:5", (size_t)old.DecodeStartChannel("2:5") } };
    for (const auto& s : SAME_START) starts.push_back({ &om, s, 1535 });
    for (const auto& s : NO_START) starts.push_back({ &om, s, 0 });

    for (const char* orientation : { "Horizontal", "Vertical" }) {
        for (const char* corner : { "Top Left", "Top Right", "Bottom Left", "Bottom Right" }) {
            for (int strands : { 1, 2, 3, 4 }) {
                for (const auto& [outputs, text, start] : starts) {
                    CAPTURE(orientation, corner, strands, text);
                    MatrixMapper mm(outputs, 3, strands, 5 * strands, orientation, corner, text, "test", "");
                    const bool vertical = mm.GetOrientation() == "Vertical";
                    const bool known = StartsAtWrongSide(vertical, corner, strands);
                    REQUIRE(mm.GetWidth() * mm.GetHeight() == 3 * 5 * strands);
                    REQUIRE(mm.GetStartChannelAsNumber() == (long)start);
                    int wrong = 0;
                    for (int x = 0; x < mm.GetWidth(); ++x) {
                        for (int y = 0; y < mm.GetHeight(); ++y) {
                            const size_t channel = mm.Map(x, y);
                            if (mm.Map(x, y, (long)start) != channel) ++wrong;
                            if (!known && channel != WiredChannel(vertical, corner, 3, strands, 5 * strands, start, x, y)) ++wrong;
                        }
                    }
                    CHECK(wrong == 0);
                }
            }
        }
    }
}

TEST_CASE("A horizontal matrix from the top starts each row at its start corner's side", "[matrixmapper][map][bug][!shouldfail]") {
    // with an even number of strands per string every row begins at the opposite side, so text comes out mirrored
    int wrong = 0;
    for (const char* corner : { "Top Left", "Top Right" }) {
        for (int strands : { 2, 4 }) {
            REQUIRE(StartsAtWrongSide(false, corner, strands));
            MatrixMapper mm(&OM(), 3, strands, 5 * strands, "Horizontal", corner, "1", "test", "");
            for (int x = 0; x < mm.GetWidth(); ++x) {
                for (int y = 0; y < mm.GetHeight(); ++y) {
                    if (mm.Map(x, y) != WiredChannel(false, corner, 3, strands, 5 * strands, 1, x, y)) ++wrong;
                }
            }
        }
    }
    CHECK(wrong == 0);
}

TEST_CASE("A model's matrix maps the same for every way to write its start channel", "[matrixmapper][map]") {
    OutputManager om;
    LoadControllers(om);
    const std::vector<std::string> kinds = {
        R"(DisplayAs="Horiz Matrix" parm1="4" parm2="6" parm3="2" StartSide="B" Dir="R")",
        R"(DisplayAs="Vert Matrix" parm1="4" parm2="6" parm3="3" StartSide="T" Dir="L")",
        R"(DisplayAs="Matrix" NumStrings="4" NodesPerString="6" StrandsPerString="1" Vertical="true" StartSide="B" Dir="L")",
        R"(DisplayAs="Tree" NumStrings="4" NodesPerString="6" StrandsPerString="1" StrandDir="Horizontal")",
        R"(DisplayAs="Tree 360" NumStrings="4" NodesPerString="6" StrandsPerString="2")",
        R"(DisplayAs="Tree Flat" NumStrings="4" NodesPerString="6" StrandsPerString="2")",
        R"(DisplayAs="Tree Ribbon" NumStrings="4" NodesPerString="6" StrandsPerString="2")",
        R"(DisplayAs="Sphere" NumStrings="4" NodesPerString="6" StrandsPerString="3")",
        R"(DisplayAs="Custom" CustomWidth="3" CustomHeight="2" CustomModel="1,2,;,4,3")",
        R"(DisplayAs="Custom" CustomWidth="3" CustomHeight="2" CustomModelCompressed="1,0,0;2,0,1;4,1,1;3,1,2")",
    };
    const auto channels = [&](const std::string& kind, const std::string& start) {
        SetLayout("<model name=\"M\" " + kind + " StartChannel=\"" + start + "\"/>");
        auto mm = FromModel("M", om);
        REQUIRE(mm->IsValid());
        std::vector<size_t> res;
        if (kind.find("Custom") != std::string::npos) {
            for (int y = 0; y < 2; ++y) {
                for (int x = 0; x < 3; ++x) res.push_back(MatrixMapperTestAccess::MapCustom(*mm, x, y));
            }
        } else {
            for (int y = 0; y < mm->GetHeight(); ++y) {
                for (int x = 0; x < mm->GetWidth(); ++x) res.push_back(mm->Map(x, y));
            }
        }
        return res;
    };
    for (const auto& kind : kinds) {
        const auto plain = channels(kind, "1535");
        REQUIRE(plain.size() >= 6);
        CHECK(std::set<size_t>(plain.begin(), plain.end()).size() >= 4); // the nodes are apart
        for (const auto& start : SAME_START) {
            CAPTURE(kind, start);
            CHECK(channels(kind, start) == plain);
        }
        const auto none = channels(kind, "0");
        for (const auto& start : NO_START) {
            CAPTURE(kind, start);
            CHECK(channels(kind, start) == none);
        }
    }
}

TEST_CASE("A matrix follows its controller when the controllers are loaded again", "[matrixmapper][map]") {
    OutputManager om;
    LoadControllers(om);
    MatrixMapper mm(&om, 2, 1, 3, "Horizontal", "Top Left", "!Tree:1", "test", "");
    CHECK(mm.GetStartChannelAsNumber() == 1021);
    CHECK(mm.Map(0, 1) == 1021);
    CHECK(mm.Map(2, 0) == 1021 + 5 * 3);

    LoadControllers(om, 300); // the controller before it got smaller
    CHECK(mm.GetStartChannelAsNumber() == 601);
    CHECK(mm.Map(0, 1) == 601);
    CHECK(mm.Map(2, 0) == 601 + 5 * 3);
}

TEST_CASE("With the start channel worked out for the frame, a pixel doesn't look it up again", "[matrixmapper][map]") {
    OutputManager om;
    LoadControllers(om);
    SetLayout(R"(<model name="C" DisplayAs="Custom" CustomWidth="3" CustomHeight="2" CustomModel="1,2,3;4,5,6" StartChannel="!Tree:1"/>)");
    auto custom = FromModel("C", om);
    MatrixMapper grid(&om, 2, 1, 3, "Horizontal", "Top Left", "!Tree:1", "test", "");
    const auto map = [&](std::optional<long> start) {
        std::vector<size_t> res;
        for (int x = 0; x < 3; ++x) {
            for (int y = 0; y < 2; ++y) {
                res.push_back(start ? grid.Map(x, y, *start) : grid.Map(x, y));
                const long customStart = start ? *start : custom->GetStartChannelAsNumber();
                res.push_back(MatrixMapperTestAccess::MapCustom(*custom, x, y, customStart));
            }
        }
        return res;
    };
    const auto frame = map(std::nullopt);
    const long start = grid.GetStartChannelAsNumber();
    REQUIRE(start == 1021);

    // any lookup from here on gives 601, so it would show
    LoadControllers(om, 300);
    CHECK(map(start) == frame);
    CHECK(map(grid.GetStartChannelAsNumber()) == map(std::nullopt)); // the next frame
    CHECK(map(std::nullopt) != frame);
}

TEST_CASE("Custom model data", "[matrixmapper][custom]") {
    SECTION("uncompressed, with blanks and junk") {
        auto g = MatrixMapperTestAccess::ParseCustomModel("1,,2;x, 3");
        REQUIRE(g.size() == 1);
        REQUIRE(g[0].size() == 2);
        CHECK(g[0][0] == std::vector<int>{ 1, -1, 2 });
        CHECK(g[0][1] == std::vector<int>{ 0, 3, -1 });
    }
    SECTION("compressed") {
        auto g = MatrixMapperTestAccess::ParseCompressed("1,0,0;2,0,2;3,1,1");
        REQUIRE(g.size() == 1);
        REQUIRE(g[0].size() == 2);
        CHECK(g[0][0] == std::vector<int>{ 1, -1, 2 });
        CHECK(g[0][1] == std::vector<int>{ -1, 3, -1 });
    }
    SECTION("compressed with layers") {
        auto g = MatrixMapperTestAccess::ParseCompressed("1,0,0,0;2,0,0,1");
        REQUIRE(g.size() == 2);
        CHECK(g[1][0][0] == 2);
    }
    SECTION("damaged compressed data is skipped rather than indexing outside the grid") {
        auto g = MatrixMapperTestAccess::ParseCompressed("1,0,0;2,-1,0;3,0,-5;4,0,0,-1;junk;5,a,b");
        REQUIRE(g.size() == 1);
        REQUIRE(g[0].size() == 1);
        CHECK(g[0][0] == std::vector<int>{ 5 });  // "a,b" read as row 0, col 0
    }
    SECTION("an absurd size is refused") {
        auto g = MatrixMapperTestAccess::ParseCompressed("1,0,0;2,90000,90000");
        CHECK(g.empty());
    }
}

TEST_CASE("Custom model mapping outside the grid gives the start channel", "[matrixmapper][custom]") {
    SetLayout(R"(<model name="C" DisplayAs="Custom" CustomWidth="2" CustomHeight="2" CustomModelCompressed="1,0,0;2,1,1" StartChannel="10"/>)");
    auto mm = FromModel("C");
    REQUIRE(mm->IsValid());
    CHECK(MatrixMapperTestAccess::MapCustom(*mm, 0, 0) == 10 + 1 * 3);
    CHECK(MatrixMapperTestAccess::MapCustom(*mm, 1, 1) == 10 + 2 * 3);
    CHECK(MatrixMapperTestAccess::MapCustom(*mm, 1, 0) == 10);  // no node there
    CHECK(MatrixMapperTestAccess::MapCustom(*mm, 0, 2) == 10);  // one row past the end
    CHECK(MatrixMapperTestAccess::MapCustom(*mm, 2, 0) == 10);  // one column past the end
    CHECK(MatrixMapperTestAccess::MapCustom(*mm, -1, 0) == 10);
}

TEST_CASE("Show folders compare as folders", "[xlights]") {
    CHECK(IsSameFolder("/home/show", "/home/show"));
    CHECK(IsSameFolder("/home/show", "/home/show/"));
    CHECK_FALSE(IsSameFolder("/home/show", "/home/other"));
    CHECK_FALSE(IsSameFolder("", "/home/show"));
    CHECK(IsSameFolder("", ""));
#ifdef __WXMSW__
    CHECK(IsSameFolder("C:\\Show", "c:/show/"));
#endif
}
