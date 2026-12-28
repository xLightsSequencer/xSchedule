// Playlists: entries a newer xSchedule wrote are kept when the show is saved, and step start times.

#include <catch2/catch_test_macros.hpp>

#include "UnknownXmlNodes.h"
#include "PlayList/PlayList.h"
#include "StepTimecode.h"

#include <wx/sstream.h>
#include <wx/xml/xml.h>

#include <memory>
#include <set>
#include <string>
#include <vector>

namespace {

// a playlist step as a newer xSchedule could write it: PLIHologram is not an item this version knows
const char* STEP_XML =
    "<?xml version=\"1.0\" encoding=\"UTF-8\"?>"
    "<PlayListStep Name=\"Song\">"
    "<PLIFSEQ Name=\"a\" Delay=\"0\"/>"
    "<PLIHologram Name=\"h\" Depth=\"3\"><Layer Colour=\"#FF0000\">text</Layer></PLIHologram>"
    "<PLIAudio Name=\"b\"/>"
    "<PLIFuture Name=\"f\"/>"
    "</PlayListStep>";

const std::set<std::string> KNOWN = { "PLIFSEQ", "PLIAudio" };

std::unique_ptr<wxXmlDocument> Parse(const char* xml) {
    auto doc = std::make_unique<wxXmlDocument>();
    wxStringInputStream in(xml);
    REQUIRE(doc->Load(in));
    return doc;
}

// load the way PlayListStep::Load does: known children become items, the others are kept
std::vector<std::string> Load(const wxXmlNode* parent, UnknownXmlNodes& unknown) {
    std::vector<std::string> items;
    for (wxXmlNode* n = parent->GetChildren(); n != nullptr; n = n->GetNext()) {
        if (n->GetType() != wxXML_ELEMENT_NODE) {
            continue;
        }
        if (KNOWN.count(n->GetName().ToStdString()) != 0) {
            items.push_back(n->GetName().ToStdString());
        } else {
            unknown.Add(items.size(), n);
        }
    }
    return items;
}

// save the way PlayListStep::Save does: the items, then the kept nodes
std::unique_ptr<wxXmlNode> Save(const std::vector<std::string>& items, const UnknownXmlNodes& unknown) {
    auto res = std::make_unique<wxXmlNode>(nullptr, wxXML_ELEMENT_NODE, "PlayListStep");
    for (const auto& it : items) {
        res->AddChild(new wxXmlNode(nullptr, wxXML_ELEMENT_NODE, it));
    }
    unknown.AddTo(res.get());
    return res;
}

std::vector<std::string> Names(const wxXmlNode* parent) {
    std::vector<std::string> names;
    for (wxXmlNode* n = parent->GetChildren(); n != nullptr; n = n->GetNext()) {
        names.push_back(n->GetName().ToStdString());
    }
    return names;
}

const wxXmlNode* Child(const wxXmlNode* parent, const std::string& name) {
    for (wxXmlNode* n = parent->GetChildren(); n != nullptr; n = n->GetNext()) {
        if (n->GetName() == name) {
            return n;
        }
    }
    return nullptr;
}

struct FakeStep {
    size_t length;
    bool every;
    size_t GetLengthMS() const { return length; }
    bool GetEveryStep() const { return every; }
};

} // namespace

TEST_CASE("Unknown playlist items are saved back where they were", "[playlist][xml]") {
    auto doc = Parse(STEP_XML);
    UnknownXmlNodes unknown;
    auto items = Load(doc->GetRoot(), unknown);

    REQUIRE(items == std::vector<std::string>{ "PLIFSEQ", "PLIAudio" });
    REQUIRE(unknown.Count() == 2);

    auto saved = Save(items, unknown);
    CHECK(Names(saved.get()) == std::vector<std::string>{ "PLIFSEQ", "PLIHologram", "PLIAudio", "PLIFuture" });

    // the whole node comes back, attributes and children included
    const wxXmlNode* h = Child(saved.get(), "PLIHologram");
    REQUIRE(h != nullptr);
    CHECK(h->GetAttribute("Name") == "h");
    CHECK(h->GetAttribute("Depth") == "3");
    REQUIRE(h->GetChildren() != nullptr);
    CHECK(h->GetChildren()->GetName() == "Layer");
    CHECK(h->GetChildren()->GetAttribute("Colour") == "#FF0000");
    CHECK(h->GetChildren()->GetNodeContent() == "text");

    // saving twice gives the same result: the kept nodes are copied, not handed over
    auto again = Save(items, unknown);
    CHECK(Names(again.get()) == Names(saved.get()));
}

TEST_CASE("Unknown playlist items outlive the document they were loaded from", "[playlist][xml]") {
    UnknownXmlNodes copy;
    {
        auto doc = Parse(STEP_XML);
        UnknownXmlNodes unknown;
        Load(doc->GetRoot(), unknown);
        copy = unknown; // what copying or cloning a step does
        UnknownXmlNodes constructed(unknown);
        CHECK(constructed.Count() == 2);
    }
    REQUIRE(copy.Count() == 2);
    CHECK(copy.Get(0)->GetName() == "PLIHologram");
    CHECK(copy.Get(0)->GetParent() == nullptr);
    CHECK(copy.Get(1)->GetName() == "PLIFuture");
}

TEST_CASE("Unknown playlist items are kept when known items were removed", "[playlist][xml]") {
    auto doc = Parse(STEP_XML);
    UnknownXmlNodes unknown;
    Load(doc->GetRoot(), unknown);

    // the user deleted both known items in the editor
    auto saved = Save({}, unknown);
    CHECK(Names(saved.get()) == std::vector<std::string>{ "PLIHologram", "PLIFuture" });

    unknown.Clear();
    CHECK(unknown.IsEmpty());
    auto none = Save({ "PLIFSEQ" }, unknown);
    CHECK(Names(none.get()) == std::vector<std::string>{ "PLIFSEQ" });
}

TEST_CASE("Step start times skip every step steps", "[playlist]") {
    // while a playlist is being edited its "every step" steps sit amongst the normal ones
    std::vector<const FakeStep*> steps;
    FakeStep a{ 1000, false }, every{ 500, true }, b{ 2000, false }, c{ 4000, false }, everyLast{ 300, true };
    steps = { &a, &every, &b, &c, &everyLast };

    CHECK(PlayList::StepStartTimeMS(steps, 0) == 0);
    CHECK(PlayList::StepStartTimeMS(steps, 1) == 1000);
    CHECK(PlayList::StepStartTimeMS(steps, 2) == 3000);
    CHECK(PlayList::StepStartTimeMS(steps, 3) == 7000);
    // past the last step: all of them, without running off the end of the list
    CHECK(PlayList::StepStartTimeMS(steps, 4) == 7000);
    CHECK(PlayList::StepStartTimeMS(steps, 100) == 7000);

    std::vector<const FakeStep*> onlyEvery = { &every, &everyLast };
    CHECK(PlayList::StepStartTimeMS(onlyEvery, 1) == 0);

    std::vector<const FakeStep*> empty;
    CHECK(PlayList::StepStartTimeMS(empty, 3) == 0);
}

TEST_CASE("The step at a timecode position", "[playlist][sync]") {
    std::vector<const FakeStep*> steps;
    FakeStep a{ 1000, false }, every{ 500, true }, b{ 2000, false };
    steps = { &a, &every, &b };

    long into = -99;
    CHECK(PlayList::StepAtTime(steps, 0, into) == &a);
    CHECK(into == 0);
    CHECK(PlayList::StepAtTime(steps, 999, into) == &a);
    CHECK(into == 999);
    // the "every step" step takes no time in the playlist
    CHECK(PlayList::StepAtTime(steps, 1000, into) == &b);
    CHECK(into == 0);
    CHECK(PlayList::StepAtTime(steps, 2999, into) == &b);
    CHECK(into == 1999);
    CHECK(PlayList::StepAtTime(steps, 3000, into) == nullptr);

    // issue #108: the sync control codes (-1 stop, -2 pause, -3 continue) and a position before the start (timecode
    // before the MIDI offset) are no step, not a position in the first one
    for (long ms : { -1L, -2L, -3L, -500L }) {
        into = -99;
        CHECK(PlayList::StepAtTime(steps, ms, into) == nullptr);
        CHECK(into == -99);
    }
}

TEST_CASE("Step numbers in timecode agree between master and remote", "[playlist][sync]") {
    // issue #109
    std::vector<const FakeStep*> steps;
    FakeStep every{ 500, true }, a{ 1000, false }, b{ 2000, false };
    steps = { &every, &a, &b };
    CHECK(PlayList::StepIndex(steps, &a) == 0);
    CHECK(PlayList::StepIndex(steps, &b) == 1);
    CHECK(PlayList::StepIndex(steps, &every) == -1);
    CHECK(PlayList::StepStartTimeMS(steps, PlayList::StepIndex(steps, &b)) == 1000);

    for (long offset : { 0L, 5000L, 3600000L, 3700000L }) {
        for (long step : { 0L, 1L, 7L }) {
            INFO(offset << " " << step);
            CHECK(StepTimecode::StepForHours(StepTimecode::HoursForStep(step, offset), offset) == step);
        }
    }
    CHECK(StepTimecode::HoursForStep(2, 3700000) == 3);
    CHECK(StepTimecode::OffsetWithinStep(3700000) == 100000);
    CHECK(StepTimecode::StepForHours(0, 3600000) == -1); // before the first step
}

namespace {
struct ShuffleStep {
    unsigned int id;
    bool excluded = false;
    bool branch = false;
    unsigned int GetId() const { return id; }
    bool GetExcludeFromRandom() const { return excluded; }
    const ShuffleStep* GetBranch() const { return branch ? this : nullptr; }
};
} // namespace

TEST_CASE("Shuffle plays every eligible step", "[playlist][shuffle]") {
    // issue #89: a first or last step that plays once and is excluded was taken off twice, so a song never played
    ShuffleStep first{ 1, true }, a{ 2 }, b{ 3 }, c{ 4 }, d{ 5 }, out{ 6, true }, last{ 7, false, true };
    const std::list<ShuffleStep*> steps{ &first, &a, &b, &c, &d, &out, &last };
    CHECK(PlayList::RandomSteps(steps, false, false) == std::vector<ShuffleStep*>{ &a, &b, &c, &d });
    const auto eligible = PlayList::RandomSteps(steps, true, true);
    REQUIRE(eligible == std::vector<ShuffleStep*>{ &a, &b, &c, &d });
    first.excluded = false;
    CHECK(PlayList::RandomSteps(steps, true, true).size() == 4);
    CHECK(PlayList::RandomSteps(steps, false, true).size() == 5);

    std::list<wxUint32> played;
    const ShuffleStep* current = &first;
    for (int pass = 0; pass < 200; ++pass) {
        std::set<unsigned int> seen;
        for (int i = 0; i < 4; ++i) {
            auto next = PlayList::PickRandomStep(eligible, played, current, (unsigned int)(pass * 7919 + i * 104729));
            CHECK(next != current); // never twice in a row, also from one pass to the next
            seen.insert(next->GetId());
            current = next;
        }
        CHECK(seen.size() == 4);
    }

    // the only one left is already playing (jumped to by hand): start again
    played = { 2, 3, 4 };
    CHECK(PlayList::PickRandomStep(eligible, played, static_cast<const ShuffleStep*>(&d), 0u) == &a);
}

TEST_CASE("A command that asks for a random step takes any number of steps", "[playlist][shuffle]") {
    // issue #242: the rule for shuffling was used, so with three steps or fewer it was always the first one
    ShuffleStep a{ 1 }, b{ 2 }, c{ 3 }, d{ 4 }, out{ 5, true }, other{ 6, true }, branch{ 7, false, true };
    std::list<wxUint32> played;
    auto pick = [&](const std::list<ShuffleStep*>& steps, ShuffleStep* current = nullptr, unsigned int random = 0, bool once = false) {
        return PlayList::PickStepForCommand(steps, once, once, played, current, random);
    };

    for (const std::list<ShuffleStep*>& steps : { std::list<ShuffleStep*>{ &a, &b }, { &a, &b, &c }, { &a, &b, &c, &d } }) {
        INFO(steps.size() << " steps");
        played.clear();
        std::set<ShuffleStep*> firsts;
        for (unsigned int random = 0; random < 12; ++random) {
            played.clear();
            firsts.insert(pick(steps, nullptr, random)); // the first time the button is pressed
        }
        CHECK(firsts.size() == steps.size());

        std::set<ShuffleStep*> pass;
        played.clear();
        for (size_t i = 0; i < steps.size(); ++i) pass.insert(pick(steps, nullptr, (unsigned int)i * 7919));
        CHECK(pass.size() == steps.size()); // each of them before one comes again

        ShuffleStep* last = nullptr;
        int twice = 0;
        for (unsigned int random = 0; random < 60; ++random) {
            ShuffleStep* step = pick(steps, nullptr, random * 7919 / 3);
            if (step == last) ++twice;
            last = step;
        }
        CHECK(twice == 0); // nor twice in a row when all of them have had their turn
    }

    // another step than the one that plays, if there is one
    played.clear();
    for (unsigned int random = 0; random < 6; ++random) CHECK(pick({ &a, &b }, &b, random) == &a);
    CHECK(pick({ &a }, &a) == &a);

    // the steps shuffling leaves out aren't picked, unless there is nothing else
    played.clear();
    for (unsigned int random = 0; random < 6; ++random) CHECK(pick({ &out, &a, &branch }, nullptr, random) == &a);
    std::set<ShuffleStep*> left;
    for (unsigned int random = 0; random < 6; ++random) left.insert(pick({ &out, &other }, nullptr, random));
    CHECK(left.size() == 2);
    CHECK(pick({ &a }, nullptr, 0, true) == &a);

    // no steps, as in a playlist that has only "every step" steps
    CHECK(pick({}) == nullptr);

    // shuffling itself still needs four
    CHECK(PlayList::RandomSteps(std::list<ShuffleStep*>{ &a, &b, &c }, false, false).size() < 4);
}
