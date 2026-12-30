#ifndef CONTROL_H
#define CONTROL_H

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#define FPP_CTRL_PORT 32320
#define FPP_CTRL_CSV_PORT 32321

// 239.F.P.P
#define MULTISYNC_MULTICAST_ADDRESS "239.70.80.80"

#define CTRL_PKT_SYNC  1
#define CTRL_PKT_EVENT 2
#define CTRL_PKT_BLANK 3
#define CTRL_PKT_PING  4
#define CTRL_PKT_CMD   6

// Force the structures to not be aligned on boundaries
// (#pragma pack for every other compiler: the old __attribute__((packed)) fallback, used whenever this was included
// before any wx header, was ignored on a typedef and left the packets padded)
#ifdef _MSC_VER
#define PACK( __Declaration__ ) __pragma( pack(push, 1) ) __Declaration__ __pragma( pack(pop) )
#else
#pragma pack(push)
#pragma pack(1)
#define PACK( __Declaration__ ) __Declaration__
#endif

PACK( typedef struct { char fppd[4]; uint8_t pktType; uint16_t extraDataLen; } ControlPkt);

#define CTRL_PKT_SYNC   1
#define CTRL_PKT_EVENT  2
#define CTRL_PKT_BLANK  3
#define CTRL_PKT_PING   4
#define CTRL_PKT_CMD    6

#define SYNC_PKT_START 0
#define SYNC_PKT_STOP  1
#define SYNC_PKT_SYNC  2

#define SYNC_FILE_SEQ   0
#define SYNC_FILE_MEDIA 1

PACK( typedef struct { uint8_t  pktType; uint8_t  fileType; uint32_t frameNumber; float secondsElapsed; char filename[1]; } SyncPkt);

#ifndef _MSC_VER
#pragma pack(pop)
#endif

static_assert(sizeof(ControlPkt) == 7, "FPP packets must not be padded");

// An FPP command packet (CTRL_PKT_CMD, FPP's SendFPPCommandPacket): after the header comes the argument count, then
// the host, the command and each argument as null terminated strings; an empty host means every host. Fills fields
// with host, command, arguments. Everything is bounded by len (the bytes received) and the header's length.
inline bool ParseFPPCommandPacket(const uint8_t* buffer, size_t len, std::vector<std::string>& fields)
{
    fields.clear();
    if (len < sizeof(ControlPkt) + 1) return false;
    const ControlPkt* cp = (const ControlPkt*)buffer;
    len = std::min(len, sizeof(ControlPkt) + (size_t)cp->extraDataLen);

    size_t pos = sizeof(ControlPkt);
    if (pos >= len) return false;
    size_t numArgs = buffer[pos++];
    while (pos < len && fields.size() < numArgs + 2) {
        const char* s = (const char*)&buffer[pos];
        size_t slen = strnlen(s, len - pos);
        if (slen == len - pos) break; // not terminated inside the packet
        fields.emplace_back(s, slen);
        pos += slen + 1;
    }
    return fields.size() == numArgs + 2;
}

// A message of the FPP CSV protocol: "FPP,1,0,type,sequence" and a new line. A sync also has ",seconds,milliseconds" at
// the end. The sequence name is sent as it is and can have commas of its own.
struct FPPCSVSync {
    int type = -1; // SYNC_PKT_*
    std::string sequence;
    long ms = 0;
};

inline bool ParseFPPCSVSync(const std::string& message, FPPCSVSync& sync)
{
    std::string rest = message.substr(0, message.find('\n'));
    for (int i = 0; i < 4; i++) {
        size_t comma = rest.find(',');
        if (comma == std::string::npos) return false;
        if (i == 3) sync.type = atoi(rest.substr(0, comma).c_str());
        rest.erase(0, comma + 1);
    }
    if (sync.type == SYNC_PKT_SYNC) {
        size_t milliseconds = rest.rfind(',');
        size_t seconds = milliseconds == std::string::npos || milliseconds == 0 ? std::string::npos : rest.rfind(',', milliseconds - 1);
        if (seconds == std::string::npos) return false;
        sync.ms = atol(rest.c_str() + seconds + 1) * 1000 + atol(rest.c_str() + milliseconds + 1);
        rest.erase(seconds);
    }
    sync.sequence = rest;
    return true;
}

#endif /* _CONTROL_H */
