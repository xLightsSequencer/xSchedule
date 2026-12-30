// FPP master sync decisions (FPPSyncTracker) and the FPP command packet parser used by the FPP listener.

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include "Control.h"
#include "FPPSyncTracker.h"

#include <cstring>
#include <string>
#include <vector>

namespace {

struct Sent {
    std::string item;
    uint8_t type;
    uint32_t pos;
};

struct Recorder {
    std::vector<Sent> sent;
    FPPSyncTracker::Sender sender() {
        return [this](const std::string& item, uint8_t type, uint32_t pos, uint32_t) { sent.push_back({ item, type, pos }); };
    }
    size_t count(uint8_t type, const std::string& item) const {
        size_t n = 0;
        for (const auto& s : sent) {
            if (s.type == type && s.item == item) ++n;
        }
        return n;
    }
};

std::vector<uint8_t> CommandPacket(const std::vector<std::string>& fields, int numArgs) {
    std::vector<uint8_t> p(sizeof(ControlPkt));
    p.push_back((uint8_t)numArgs);
    for (const auto& f : fields) {
        p.insert(p.end(), f.begin(), f.end());
        p.push_back(0);
    }
    ControlPkt* cp = (ControlPkt*)p.data();
    memcpy(cp->fppd, "FPPD", 4);
    cp->pktType = CTRL_PKT_CMD;
    cp->extraDataLen = (uint16_t)(p.size() - sizeof(ControlPkt));
    return p;
}

} // namespace

TEST_CASE("FPP sync starts, syncs periodically and stops once", "[fpp]") {
    FPPSyncTracker t;
    Recorder r;
    for (uint32_t ms = 0; ms <= 2000; ms += 50) {
        t.Sync(50, ms, "show.fseq", "", 0, r.sender());
    }
    CHECK(r.count(SYNC_PKT_START, "show.fseq") == 1);
    CHECK(r.sent.front().type == SYNC_PKT_START);
    CHECK(r.count(SYNC_PKT_SYNC, "show.fseq") > 3);

    t.Sync(50, 0xFFFFFFFF, "", "", 0, r.sender());
    t.Sync(50, 0xFFFFFFFF, "", "", 0, r.sender());
    CHECK(r.count(SYNC_PKT_STOP, "show.fseq") == 1);
}

TEST_CASE("FPP sync of a step with no sequence stops the last one once", "[fpp]") {
    FPPSyncTracker t;
    Recorder r;
    t.Sync(50, 0, "a.fseq", "", 0, r.sender());
    for (uint32_t ms = 0; ms < 500; ms += 50) {
        t.Sync(50, ms, "", "", 1, r.sender());
    }
    CHECK(r.count(SYNC_PKT_STOP, "a.fseq") == 1);
}

TEST_CASE("FPP sync syncs media only steps", "[fpp]") {
    FPPSyncTracker t;
    Recorder r;
    for (uint32_t ms = 0; ms <= 1500; ms += 50) {
        t.Sync(50, ms, "", "song.mp3", 0, r.sender());
    }
    CHECK(r.count(SYNC_PKT_START, "song.mp3") == 1);
    CHECK(r.count(SYNC_PKT_SYNC, "song.mp3") >= 2);
}

TEST_CASE("FPP sync sends STOP then START when the same file starts again", "[fpp]") {
    FPPSyncTracker t;
    Recorder r;
    for (uint32_t ms = 0; ms <= 1000; ms += 50) {
        t.Sync(50, ms, "a.fseq", "", 0, r.sender());
    }
    // looped: the same step from the top
    t.Sync(50, 0, "a.fseq", "", 0, r.sender());
    CHECK(r.count(SYNC_PKT_START, "a.fseq") == 2);
    CHECK(r.count(SYNC_PKT_STOP, "a.fseq") == 1);

    // the same file in the next step
    t.Sync(50, 50, "a.fseq", "", 1, r.sender());
    CHECK(r.count(SYNC_PKT_START, "a.fseq") == 3);
    CHECK(r.count(SYNC_PKT_STOP, "a.fseq") == 2);
}

TEST_CASE("FPP sync trackers are independent", "[fpp]") {
    // two FPP master modes on at once each send their own periodic syncs
    FPPSyncTracker a;
    FPPSyncTracker b;
    Recorder ra;
    Recorder rb;
    for (uint32_t ms = 0; ms <= 2000; ms += 50) {
        a.Sync(50, ms, "show.fseq", "", 0, ra.sender());
        b.Sync(50, ms, "show.fseq", "", 0, rb.sender());
    }
    CHECK(ra.count(SYNC_PKT_SYNC, "show.fseq") == rb.count(SYNC_PKT_SYNC, "show.fseq"));
    CHECK(rb.count(SYNC_PKT_START, "show.fseq") == 1);
}

TEST_CASE("FPP sync joining part way sends START with the position and a SYNC", "[fpp]") {
    FPPSyncTracker t;
    Recorder r;
    t.Sync(50, 5000, "a.fseq", "", 0, r.sender());
    REQUIRE(r.sent.size() == 2);
    CHECK(r.sent[0].type == SYNC_PKT_START);
    CHECK(r.sent[0].pos == 5000);
    CHECK(r.sent[1].type == SYNC_PKT_SYNC);
}

TEST_CASE("FPP sync of a master that was paused starts the song again where it goes on", "[fpp]") {
    // the remotes were told to stop, so they need a START as well as the position
    FPPSyncTracker t;
    Recorder r;
    t.Sync(50, 12000, "a.fseq", "a.mp3", 3, r.sender());
    t.Stop(50, r.sender());
    t.Stop(50, r.sender()); // every frame of the pause
    CHECK(r.count(SYNC_PKT_STOP, "a.fseq") == 1);
    CHECK(r.count(SYNC_PKT_STOP, "a.mp3") == 1);

    // from the same place, or from another after a jump during the pause
    const uint32_t resumeAt = GENERATE(12000, 3000, 60000);
    r.sent.clear();
    t.Sync(50, resumeAt, "a.fseq", "a.mp3", 3, r.sender());
    REQUIRE(r.sent.size() == 4);
    for (size_t i = 0; i < 4; ++i) {
        CHECK(r.sent[i].item == (i < 2 ? "a.fseq" : "a.mp3"));
        CHECK(r.sent[i].type == (i % 2 == 0 ? SYNC_PKT_START : SYNC_PKT_SYNC));
        CHECK(r.sent[i].pos == resumeAt);
    }
    t.Sync(50, resumeAt + 50, "a.fseq", "a.mp3", 3, r.sender());
    CHECK(r.sent.size() == 4);
}

TEST_CASE("FPP command packets parse per FPP's format", "[fpp]") {
    std::vector<std::string> fields;

    auto all = CommandPacket({ "", "Trigger Command Preset", "Lights On" }, 1);
    REQUIRE(ParseFPPCommandPacket(all.data(), all.size(), fields));
    CHECK(fields == std::vector<std::string>{ "", "Trigger Command Preset", "Lights On" });

    auto slot = CommandPacket({ "myhost", "Trigger Command Preset Slot", "7" }, 1);
    REQUIRE(ParseFPPCommandPacket(slot.data(), slot.size(), fields));
    CHECK(fields[0] == "myhost");
    CHECK(fields[2] == "7");
}

TEST_CASE("FPP command packets that are cut short are rejected", "[fpp]") {
    std::vector<std::string> fields;
    auto p = CommandPacket({ "", "Trigger Command Preset", "Lights On" }, 1);

    // received fewer bytes than sent: the last string isn't terminated inside the packet
    CHECK_FALSE(ParseFPPCommandPacket(p.data(), p.size() - 1, fields));

    // the header says it is shorter than what arrived
    ((ControlPkt*)p.data())->extraDataLen -= 3;
    CHECK_FALSE(ParseFPPCommandPacket(p.data(), p.size(), fields));

    // more arguments claimed than present
    auto q = CommandPacket({ "", "Trigger Command Preset", "x" }, 3);
    CHECK_FALSE(ParseFPPCommandPacket(q.data(), q.size(), fields));

    // just a header
    std::vector<uint8_t> h(sizeof(ControlPkt), 0);
    CHECK_FALSE(ParseFPPCommandPacket(h.data(), h.size(), fields));
}

TEST_CASE("FPP CSV messages keep a comma in the name of the sequence", "[fpp]") {
    for (const std::string name : { "Song.fseq", "Song, part 2.fseq", "a,b,,c.fseq", ",12,500.fseq" }) {
        CAPTURE(name);
        FPPCSVSync sync;
        REQUIRE(ParseFPPCSVSync("FPP,1,0,0," + name + "\n", sync));
        CHECK(sync.type == SYNC_PKT_START);
        CHECK(sync.sequence == name);

        REQUIRE(ParseFPPCSVSync("FPP,1,0,1," + name, sync));
        CHECK(sync.type == SYNC_PKT_STOP);
        CHECK(sync.sequence == name);

        REQUIRE(ParseFPPCSVSync("FPP,1,0,2," + name + ",12,500\n", sync));
        CHECK(sync.type == SYNC_PKT_SYNC);
        CHECK(sync.sequence == name);
        CHECK(sync.ms == 12500);
    }
}

TEST_CASE("FPP CSV messages that are cut off are ignored", "[fpp]") {
    FPPCSVSync sync;
    for (const std::string message : { "", "FPP", "FPP,1,0", "FPP,1,0,2", "FPP,1,0,2,", "FPP,1,0,2,Song.fseq", "FPP,1,0,2,Song.fseq,12", "FPP,1,0,2,,", "FPP,3\n" }) {
        CAPTURE(message);
        const bool cutOff = !ParseFPPCSVSync(message, sync) || sync.sequence.empty();
        CHECK(cutOff);
    }
}
