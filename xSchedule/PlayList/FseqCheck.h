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

#include <wx/file.h>
#include <wx/log.h>

#include <cstdint>
#include <string>
#include <vector>

// Is a sequence file as long as its header says? One whose copy was interrupted, or that didn't fit on the disk, still
// has the header of the whole file: it would play, dark from where it ends.
struct FseqCheck {
    uint64_t expected = 0; // the size that the header asks for, 0 if this isn't a sequence whose size can be worked out
    uint64_t actual = 0;
    // false if there isn't one whole frame in it, so there is nothing to play. In a compressed one only seen when nothing
    // follows the header.
    bool hasFrame = true;

    bool IsCut() const {
        return actual < expected;
    }

    std::string Describe() const {
        return "the file is incomplete: it has " + std::to_string(actual) + " of " + std::to_string(expected) + " bytes, so the lights are dark from there on. Copy it again.";
    }

    // reads only the header
    static FseqCheck File(const std::string& filename) {
        FseqCheck res;
        wxLogNull noLog;
        wxFile file;
        if (!wxFile::Exists(filename) || !file.Open(filename)) return res;
        const wxFileOffset length = file.Length();
        if (length < FIXED_HEADER) return res;
        res.actual = (uint64_t)length;

        uint8_t h[FIXED_HEADER];
        // ESEQ files start with an E and have no length of their own
        if (file.Read(h, sizeof(h)) != (ssize_t)sizeof(h) || (h[0] != 'P' && h[0] != 'F') || h[1] != 'S' || h[2] != 'E' || h[3] != 'Q') return res;

        const uint64_t data = Number(h + 4, 2);
        const uint64_t channels = Number(h + 10, 4);
        const uint64_t frames = Number(h + 14, 4);
        const int version = h[7];
        if ((version != 1 && version != 2) || channels == 0 || frames == 0) return res;

        if (version == 1 || (h[20] & 0x0F) == 0) {
            res.expected = data + channels * frames;
            res.hasFrame = res.actual >= data + channels;
        } else {
            // compressed: the header lists the length of each block
            const size_t blocks = ((size_t)(h[20] & 0xF0) << 4) | h[21];
            std::vector<uint8_t> table(blocks * 8);
            if (blocks == 0 || file.Read(table.data(), table.size()) != (ssize_t)table.size()) return res;
            res.expected = data;
            for (size_t i = 0; i < blocks; ++i) {
                res.expected += Number(&table[i * 8 + 4], 4);
            }
            res.hasFrame = res.actual > data;
        }
        return res;
    }

private:
    static constexpr int FIXED_HEADER = 32;

    static uint64_t Number(const uint8_t* p, int bytes) {
        uint64_t res = 0;
        for (int i = 0; i < bytes; ++i) res |= (uint64_t)p[i] << (8 * i);
        return res;
    }
};
