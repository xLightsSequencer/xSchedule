// Sequence files that are shorter than their header says, because the copy was interrupted or the disk was full (issue #272).

#include <catch2/catch_test_macros.hpp>

#include "PlayList/FseqCheck.h"

#include <wx/filename.h>

#include <cstdint>
#include <string>
#include <vector>

namespace {
struct TempFile {
    std::string name = wxFileName::CreateTempFileName("xsfseq").ToStdString();
    ~TempFile() { wxRemoveFile(name); }
    void Write(const std::vector<uint8_t>& data, size_t length) {
        wxFile f(name, wxFile::write);
        REQUIRE(f.Write(data.data(), length) == length);
    }
};

void Put(std::vector<uint8_t>& d, size_t at, uint32_t value, int bytes) {
    for (int i = 0; i < bytes; ++i) d[at + i] = (uint8_t)(value >> (8 * i));
}

// 10 frames of 100 channels; blocks are the lengths of the compressed blocks, none if it isn't compressed
std::vector<uint8_t> Sequence(int version, const std::vector<uint32_t>& blocks = {}, uint32_t channels = 100) {
    const size_t header = 32 + blocks.size() * 8;
    size_t data = blocks.empty() ? 1000 : 0;
    for (const auto& b : blocks) data += b;
    std::vector<uint8_t> d(header + data, 1);
    std::fill(d.begin(), d.begin() + header, (uint8_t)0);
    d[0] = 'P'; d[1] = 'S'; d[2] = 'E'; d[3] = 'Q';
    Put(d, 4, (uint32_t)header, 2);
    d[7] = (uint8_t)version;
    Put(d, 10, channels, 4);
    Put(d, 14, 10, 4);
    d[18] = 50;
    d[20] = blocks.empty() ? 0 : 1;
    d[21] = (uint8_t)blocks.size();
    for (size_t i = 0; i < blocks.size(); ++i) Put(d, 32 + i * 8 + 4, blocks[i], 4);
    return d;
}
}

TEST_CASE("A sequence that was only half copied is noticed", "[fseq]") {
    TempFile file;
    for (const auto& whole : { Sequence(1), Sequence(2), Sequence(2, { 300, 200, 0 }) }) {
        INFO("version " << (int)whole[7] << ", " << (int)whole[21] << " blocks");
        file.Write(whole, whole.size());
        CHECK_FALSE(FseqCheck::File(file.name).IsCut());
        CHECK(FseqCheck::File(file.name).expected == whole.size());

        // what an xLights of a later day may put behind the data doesn't matter
        auto longer = whole;
        longer.resize(whole.size() + 50);
        file.Write(longer, longer.size());
        CHECK_FALSE(FseqCheck::File(file.name).IsCut());

        file.Write(whole, whole.size() / 2);
        const FseqCheck half = FseqCheck::File(file.name);
        CHECK(half.IsCut());
        CHECK(half.hasFrame); // the first part plays
        CHECK(half.Describe().find(std::to_string(whole.size() / 2) + " of " + std::to_string(whole.size())) != std::string::npos);
    }
}

TEST_CASE("A sequence without one whole frame isn't played", "[fseq]") {
    TempFile file;
    // a damaged header with far more channels than there is data for
    const auto huge = Sequence(1, {}, 200000000);
    file.Write(huge, huge.size());
    CHECK(FseqCheck::File(file.name).IsCut());
    CHECK_FALSE(FseqCheck::File(file.name).hasFrame);
}

TEST_CASE("Files whose size can't be checked are left alone", "[fseq]") {
    TempFile file;
    auto check = [&](const std::vector<uint8_t>& d) {
        file.Write(d, d.size());
        const FseqCheck res = FseqCheck::File(file.name);
        CHECK_FALSE(res.IsCut());
        CHECK(res.hasFrame);
    };
    check({});
    check(std::vector<uint8_t>(500, 7));
    auto eseq = Sequence(2);
    eseq[0] = 'E'; // an effect file has no length of its own
    check(eseq);
    CHECK_FALSE(FseqCheck::File(file.name + ".gone").IsCut());
}
