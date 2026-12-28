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
    static size_t MapCustom(const MatrixMapper& mm, int x, int y) { return mm.MapCustom(x, y); }
};

namespace {
OutputManager& OM() {
    static OutputManager om;
    return om;
}

void SetLayout(const std::string& models) {
    g_layout = "<?xml version=\"1.0\" encoding=\"UTF-8\"?><xrgb><models>" + models + "</models></xrgb>";
}

std::unique_ptr<MatrixMapper> FromModel(const std::string& model) {
    wxXmlNode n(nullptr, wxXML_ELEMENT_NODE, "Matrix");
    n.AddAttribute("Name", "test");
    n.AddAttribute("FromModel", model);
    return std::make_unique<MatrixMapper>(&OM(), &n);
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

TEST_CASE("A matrix from a custom model maps like the same panel as a matrix model", "[matrixmapper][custom]") {
    // 3 x 2, wired row by row from the top left
    SetLayout(R"(<model name="Grid" DisplayAs="Horiz Matrix" parm1="2" parm2="3" parm3="1" StartSide="T" Dir="L" StartChannel="10"/>)"
              R"(<model name="Plain" DisplayAs="Custom" CustomModel="1,2,3;4,5,6" StartChannel="10"/>)"
              R"(<model name="Compressed" DisplayAs="Custom" CustomModelCompressed="1,0,0;2,0,1;3,0,2;4,1,0;5,1,1;6,1,2" StartChannel="10"/>)");
    auto grid = FromModel("Grid");
    REQUIRE(grid->Map(0, 1) == 10); // the top left, as y counts from the bottom
    for (const char* name : { "Plain", "Compressed" }) {
        INFO(name);
        auto mm = FromModel(name);
        REQUIRE(mm->IsValid());
        CHECK(mm->GetWidth() == 3);
        CHECK(mm->GetHeight() == 2);
        CHECK(mm->GetChannels() == 18);
        for (int x = 0; x < 3; ++x) {
            for (int y = 0; y < 2; ++y) {
                CHECK(mm->Map(x, y) == grid->Map(x, y));
            }
        }
    }
}

TEST_CASE("Places in a custom model without a node have no pixel", "[matrixmapper][custom]") {
    SetLayout(R"(<model name="C" DisplayAs="Custom" CustomWidth="2" CustomHeight="2" CustomModelCompressed="1,0,0;2,1,1" StartChannel="10"/>)"
              R"(<model name="Zero" DisplayAs="Custom" CustomModel="0,1" StartChannel="10"/>)"
              R"(<model name="NoStart" DisplayAs="Custom" CustomModel="1,2" StartChannel="!Gone:1"/>)"
              R"(<model name="Deep" DisplayAs="Custom" Depth="2" CustomModel="1|2" StartChannel="10"/>)");
    constexpr size_t none = MatrixMapper::NO_PIXEL;
    auto mm = FromModel("C");
    REQUIRE(mm->IsValid());
    CHECK(mm->GetChannels() == 6);
    CHECK(MatrixMapperTestAccess::MapCustom(*mm, 0, 1) == 10); // top left
    CHECK(MatrixMapperTestAccess::MapCustom(*mm, 1, 0) == 13); // bottom right
    CHECK(MatrixMapperTestAccess::MapCustom(*mm, 1, 1) == none); // no node there
    CHECK(MatrixMapperTestAccess::MapCustom(*mm, 0, 2) == none); // one row past the end
    CHECK(MatrixMapperTestAccess::MapCustom(*mm, 2, 0) == none); // one column past the end
    CHECK(MatrixMapperTestAccess::MapCustom(*mm, -1, 0) == none);
    CHECK(MatrixMapperTestAccess::MapCustom(*mm, 0, -1) == none);

    auto zero = FromModel("Zero");
    CHECK(MatrixMapperTestAccess::MapCustom(*zero, 0, 0) == none);
    CHECK(MatrixMapperTestAccess::MapCustom(*zero, 1, 0) == 10);

    CHECK(MatrixMapperTestAccess::MapCustom(*FromModel("NoStart"), 1, 0) == none); // a controller that isn't there

    auto deep = FromModel("Deep"); // more than one layer isn't supported
    CHECK_FALSE(deep->IsValid());
    CHECK(deep->GetWidth() == 0);
    CHECK(deep->GetHeight() == 0);
    CHECK(MatrixMapperTestAccess::MapCustom(*deep, 0, 0) == none);
}

TEST_CASE("A custom model keeps its empty columns and rows", "[matrixmapper][custom]") {
    // the compressed data only lists the nodes, so it doesn't tell what is empty on the right and at the bottom
    std::string nodes;
    for (int col = 0; col < 70; ++col) {
        nodes += (col == 0 ? "" : ";") + std::to_string(col + 1) + ",0," + std::to_string(col);
    }
    const std::string model = R"(DisplayAs="Custom" StartChannel="10" CustomModelCompressed=")" + nodes + R"(")";
    SetLayout("<model name=\"New\" CustomWidth=\"100\" CustomHeight=\"20\" " + model + "/>" +
              "<model name=\"Old\" parm1=\"100\" parm2=\"20\" " + model + "/>" +
              "<model name=\"Small\" CustomWidth=\"5\" CustomHeight=\"-3\" " + model + "/>" +
              "<model name=\"Absurd\" CustomWidth=\"90000\" CustomHeight=\"90000\" " + model + "/>");
    constexpr size_t none = MatrixMapper::NO_PIXEL;
    for (const char* name : { "New", "Old" }) {
        INFO(name);
        auto mm = FromModel(name);
        REQUIRE(mm->IsValid());
        CHECK(mm->GetWidth() == 100);
        CHECK(mm->GetHeight() == 20);
        CHECK(mm->GetChannels() == 210);
        CHECK(MatrixMapperTestAccess::MapCustom(*mm, 0, 19) == 10);        // the first node is at the top
        CHECK(MatrixMapperTestAccess::MapCustom(*mm, 69, 19) == 10 + 207); // the last node
        CHECK(MatrixMapperTestAccess::MapCustom(*mm, 70, 19) == none);     // empty on the right
        CHECK(MatrixMapperTestAccess::MapCustom(*mm, 99, 0) == none);      // empty at the bottom
    }
    for (const char* name : { "Small", "Absurd" }) { // a size that can't be right doesn't lose or add anything
        INFO(name);
        auto mm = FromModel(name);
        REQUIRE(mm->IsValid());
        CHECK(mm->GetWidth() == 70);
        CHECK(mm->GetHeight() == 1);
        CHECK(MatrixMapperTestAccess::MapCustom(*mm, 69, 0) == 10 + 207);
    }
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

TEST_CASE("A horizontal matrix starts each string at its start corner's side", "[matrixmapper][corner]") {
    const auto wired = [](const std::string& corner, int strands, int width, int height, int x, int y) {
        const int strand = corner.find("Bottom") != std::string::npos ? y : height - 1 - y;
        int node = corner.find("Left") != std::string::npos ? x : width - 1 - x;
        if ((strand % strands) % 2 == 1) node = width - 1 - node; // every second strand of a string runs back
        return (size_t)(strand * width + node) * 3 + 1;
    };
    for (const std::string corner : { "Bottom Left", "Bottom Right", "Top Left", "Top Right" }) {
        for (int strands : { 1, 2, 3, 4, 6 }) {
            CAPTURE(corner, strands);
            const std::string strandAttr = std::to_string(strands);
            const std::string attrs = " parm1=\"3\" parm2=\"" + std::to_string(5 * strands) + "\" parm3=\"" + strandAttr + "\" StartSide=\"" + corner.substr(0, 1) +
                                      "\" Dir=\"" + (corner.find("Left") != std::string::npos ? "L" : "R") + "\" StartChannel=\"1\"/>";
            SetLayout("<model name=\"M\" DisplayAs=\"Horiz Matrix\"" + attrs + "<model name=\"T\" DisplayAs=\"Tree\" StrandDir=\"Horizontal\"" + attrs);
            auto fromModel = FromModel("M"), fromTree = FromModel("T");
            MatrixMapper mm(&OM(), 3, strands, 5 * strands, "Horizontal", corner, "1", "test", "");
            REQUIRE(mm.GetWidth() == 5);
            REQUIRE(mm.GetHeight() == 3 * strands);
            int wrong = 0, wrongFromModel = 0, wrongFromTree = 0;
            for (int x = 0; x < mm.GetWidth(); ++x) {
                for (int y = 0; y < mm.GetHeight(); ++y) {
                    const size_t channel = wired(corner, strands, mm.GetWidth(), mm.GetHeight(), x, y);
                    if (mm.Map(x, y) != channel) ++wrong;
                    if (fromModel->Map(x, y) != channel) ++wrongFromModel;
                    if (fromTree->Map(x, y) != channel) ++wrongFromTree;
                }
            }
            CHECK(wrong == 0);
            CHECK(wrongFromModel == 0);
            CHECK(wrongFromTree == 0);
        }
    }
}

TEST_CASE("A matrix saved before the corners were right keeps its picture", "[matrixmapper][corner]") {
    const auto channels = [](const MatrixMapper& mm) {
        std::vector<size_t> res;
        for (int y = 0; y < mm.GetHeight(); ++y) {
            for (int x = 0; x < mm.GetWidth(); ++x) res.push_back(mm.Map(x, y));
        }
        return res;
    };
    for (const std::string orientation : { "Horizontal", "Vertical" }) {
        for (const std::string corner : { "Bottom Left", "Bottom Right", "Top Left", "Top Right" }) {
            for (int strands : { 1, 2, 3, 4 }) {
                CAPTURE(orientation, corner, strands);
                MatrixMapper mm(&OM(), 3, strands, 5 * strands, orientation, corner, "1", "test", "");

                std::unique_ptr<wxXmlNode> saved(mm.Save());
                MatrixMapper loaded(&OM(), saved.get());
                CHECK(loaded.GetStartLocation() == corner);
                CHECK(channels(loaded) == channels(mm));

                // as an older version saved it
                saved->DeleteAttribute("Version");
                MatrixMapper old(&OM(), saved.get());
                const bool wasMirrored = orientation == "Horizontal" && corner.substr(0, 3) == "Top" && strands % 2 == 0;
                const std::string shown = !wasMirrored ? corner : corner == "Top Left" ? "Top Right" : "Top Left";
                CHECK(old.GetStartLocation() == shown);
                CHECK(channels(old) == channels(MatrixMapper(&OM(), 3, strands, 5 * strands, orientation, shown, "1", "test", "")));
                CHECK_FALSE(old.IsDirty());

                // saving and loading it again changes nothing more
                std::unique_ptr<wxXmlNode> again(old.Save());
                CHECK(MatrixMapper(&OM(), again.get()).GetStartLocation() == shown);
            }
        }
    }

    // what version 2026.09 gave: 3 strings of 10, 2 strands each, from the top left
    wxXmlNode n(nullptr, wxXML_ELEMENT_NODE, "Matrix");
    for (const auto& [name, value] : { std::pair("Strings", "3"), std::pair("StrandsPerString", "2"), std::pair("StringLength", "10"), std::pair("Orientation", "0"),
                                       std::pair("StartLocation", "2"), std::pair("StartChannel", "1") }) {
        n.AddAttribute(name, value);
    }
    MatrixMapper mm(&OM(), &n);
    CHECK(mm.Map(0, 5) == 13);
    CHECK(mm.Map(4, 5) == 1);
    CHECK(mm.Map(0, 4) == 16);
    CHECK(mm.Map(4, 4) == 28);

    // the corner of a matrix from a model comes from the model, which is right
    SetLayout(R"(<model name="M" DisplayAs="Horiz Matrix" parm1="3" parm2="10" parm3="2" StartSide="T" Dir="L" StartChannel="1"/>)");
    CHECK(FromModel("M")->GetStartLocation() == "Top Left");
    CHECK(FromModel("M")->Map(0, 5) == 1);
}
