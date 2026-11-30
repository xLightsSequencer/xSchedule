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

#include "FPPSyncTracker.h"
#include "ScheduleOptions.h"
#include "SyncManager.h"
#include <wx/socket.h>

#include <ctime>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <vector>

class ListenerManager;

// Unicast remotes can be host names. Sync packets go out from the frame loop, so names are looked up on a
// background thread (a slow or failing DNS lookup held up the show) and cached; a failed lookup is retried after
// 30 seconds. Packets to a remote are skipped until its address is known.
class FPPHostLookup {
    struct State {
        std::mutex lock;
        std::map<std::string, std::string> found;
        std::map<std::string, time_t> failed;
        std::set<std::string> pending;
    };
    // shared with the lookup threads, which may finish after this is gone
    std::shared_ptr<State> _state = std::make_shared<State>();

public:
    // true with the address filled in when it is known; otherwise starts a lookup if one isn't running
    bool Get(const std::string& host, unsigned short port, wxIPV4address& address);
};

class SyncFPP : public SyncBase {
    virtual void SendFPPSync(const std::string& item, uint8_t pktType, uint32_t positionMS, uint32_t frameMS) const = 0;

    // per master: with function statics, a second FPP master mode never sent periodic syncs
    mutable FPPSyncTracker _tracker;

protected:
    static std::vector<uint8_t> MakeSyncPacket(const std::string& item, uint8_t pktType, uint32_t positionMS, uint32_t frameMS);

public:
    static void Ping(bool remote, const std::string& localIP);

    SyncFPP(SYNCMODE sm, REMOTEMODE rm, const ScheduleOptions& options, ScheduleManager* schm) :
        SyncBase(sm, rm, options, schm) {
    }
    virtual void SendSync(uint32_t frameMS, uint32_t stepLengthMS, uint32_t stepMS, uint32_t playlistMS, const std::string& fseq, const std::string& media, const std::string& step, const std::string& timeItem, uint32_t stepno, int overridetimeSecs) const override;
    virtual void SendStop() const override;
};

class SyncBroadcastFPP : public SyncFPP {
    wxDatagramSocket* _fppBroadcastSocket = nullptr;
    wxIPV4address _remoteAddr;

    virtual void SendFPPSync(const std::string& item, uint8_t pktType, uint32_t positionMS, uint32_t frameMS) const override;

public:
    SyncBroadcastFPP(SYNCMODE sm, REMOTEMODE rm, const ScheduleOptions& options, ScheduleManager* schm, ListenerManager* listenerManager, const std::string& localIP);
    SyncBroadcastFPP(SyncBroadcastFPP&& from) noexcept;
    virtual ~SyncBroadcastFPP();
    virtual std::string GetType() const override {
        return "FPPBROADCAST";
    }
};

class SyncUnicastFPP : public SyncFPP {
    wxDatagramSocket* _fppUnicastSocket = nullptr;
    std::list<std::string> _remotes;
    std::shared_ptr<FPPHostLookup> _lookup = std::make_shared<FPPHostLookup>();

    virtual void SendFPPSync(const std::string& item, uint8_t pktType, uint32_t positionMS, uint32_t frameMS) const override;

public:
    SyncUnicastFPP(SYNCMODE sm, REMOTEMODE rm, const ScheduleOptions& options, ScheduleManager* schm, ListenerManager* listenerManager, const std::string& localIP);
    SyncUnicastFPP(SyncUnicastFPP&& from) noexcept;
    virtual ~SyncUnicastFPP();
    virtual std::string GetType() const override {
        return "FPPUNICAST";
    }
};

class SyncUnicastCSVFPP : public SyncFPP {
    wxDatagramSocket* _fppUnicastSocket = nullptr;
    std::list<std::string> _remotes;
    std::shared_ptr<FPPHostLookup> _lookup = std::make_shared<FPPHostLookup>();

    void SendUnicastSync(const std::string& ip, const std::string& item, size_t msec, size_t frameMS, int action) const;
    virtual void SendFPPSync(const std::string& item, uint8_t pktType, uint32_t positionMS, uint32_t frameMS) const override;

public:
    SyncUnicastCSVFPP(SYNCMODE sm, REMOTEMODE rm, const ScheduleOptions& options, ScheduleManager* schm, ListenerManager* listenerManager, const std::string& localIP);
    SyncUnicastCSVFPP(SyncUnicastCSVFPP&& from) noexcept;
    virtual ~SyncUnicastCSVFPP();
    virtual std::string GetType() const override {
        return "FPPCSV";
    }
};

class SyncMulticastFPP : public SyncFPP {
    wxDatagramSocket* _fppMulticastSocket = nullptr;
    wxIPV4address _remoteAddr;

    virtual void SendFPPSync(const std::string& item, uint8_t pktType, uint32_t positionMS, uint32_t frameMS) const override;

public:
    SyncMulticastFPP(SYNCMODE sm, REMOTEMODE rm, const ScheduleOptions& options, ScheduleManager* schm, ListenerManager* listenerManager, const std::string& localIP);
    SyncMulticastFPP(SyncMulticastFPP&& from) noexcept;
    virtual ~SyncMulticastFPP();
    virtual std::string GetType() const override {
        return "FPPMULTICAST";
    }
};
