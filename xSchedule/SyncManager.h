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

#include <list>
#include <memory>
#include <string>

#include "StepTimecode.h"

class ScheduleOptions;
class ScheduleManager;

enum class TIMECODEFORMAT {
    F24,
    F25,
    F2997,
    F30
};

// These are or-ed together
enum class SYNCMODE {
    STANDALONE = 0,
    FPPBROADCASTMASTER = 1,
    FPPUNICASTMASTER = 2,
    ARTNETMASTER = 4,
    OSCMASTER = 8,
    MIDIMASTER = 16,
    FPPMULTICASTMASTER = 32,
    FPPUNICASTCSVMASTER = 64,
    SMPTEMASTER = 128 // not currently useable
};

enum class REMOTEMODE {
    DISABLED,
    FPPBROADCASTSLAVE,
    FPPUNICASTSLAVE,
    ARTNETSLAVE,
    OSCSLAVE,
    MIDISLAVE,
    FPPSLAVE,
    FPPCSVSLAVE,
    SMPTESLAVE
};

class SyncBase {
protected:
    bool _supportsStepMMSSFormat = false;
    uint32_t _ms = 0;
    std::string _song = "";
    SYNCMODE _mode = SYNCMODE::STANDALONE;
    REMOTEMODE _remoteMode = REMOTEMODE::DISABLED;
    bool _useStepMMSSFormat = false;
    long _stepOffsetMS = 0; // the timecode offset, for the step number in the hours
    ScheduleManager* _scheduleManager = nullptr;
    std::string _settings; // what SyncManager::MasterSettings gave when this master was created

    uint32_t GetHours(uint32_t ms, uint32_t step, int overrideBaseTime) const {
        if (overrideBaseTime < 0 && _useStepMMSSFormat && _supportsStepMMSSFormat) {
            return (uint32_t)StepTimecode::HoursForStep((long)step, _stepOffsetMS);
        }
        return ms / 3600000;
    }
    uint32_t GetMinutes(uint32_t ms) const {
        return (ms % 3600000) / 60000;
    }
    uint32_t GetSeconds(uint32_t ms) const {
        return (ms % 60000) / 1000;
    }

public:
    SyncBase(SYNCMODE mode, REMOTEMODE remoteMode, const ScheduleOptions& options, ScheduleManager* sm);
    virtual ~SyncBase() {
    }
    virtual void SendSync(uint32_t frameMS, uint32_t stepLengthMS, uint32_t stepMS, uint32_t playlistMS, const std::string& fseq, const std::string& media, const std::string& step, const std::string& timeItem, uint32_t stepno, int overridetimeSecs) const = 0;
    virtual std::string GetType() const = 0;
    // A reactive master only sends this when its remotes were following something, so it can be called again and again
    virtual void SendStop() const = 0;
    void SetSettings(const std::string& settings) {
        _settings = settings;
    }
    const std::string& GetSettings() const {
        return _settings;
    }
    uint32_t GetMS() const {
        return _ms;
    }
    std::string GetSong() const {
        return _song;
    }
    bool IsMode(SYNCMODE mode) const {
        return _mode == mode;
    }
    bool IsRemoteMode(REMOTEMODE mode) const {
        return _remoteMode == mode;
    }
    // false: a thread of its own sends the time, and the stop when nothing plays any more, the playlist is paused, or the master goes
    virtual bool IsReactive() const {
        return true;
    }
    void ReloadOptions();
};

class SyncManager {
    std::list<std::unique_ptr<SyncBase>> _masters;
    std::unique_ptr<SyncBase> _remote = nullptr;
    ScheduleManager* _scheduleManager = nullptr;

    std::unique_ptr<SyncBase> CreateSync(SYNCMODE sm, REMOTEMODE rm) const;
    std::string MasterSettings(SYNCMODE sm) const;

public:
    SyncManager(ScheduleManager* scheduleManager);
    virtual ~SyncManager() {
        _remote = nullptr;
        ClearMasters();
    }

    void AddMaster(SYNCMODE sm);
    void RemoveMaster(SYNCMODE sm);
    void SetRemote(REMOTEMODE rm);
    void ClearRemote();
    void ClearMasters();
    void SendSync(uint32_t frameMS, uint32_t stepLengthMS, uint32_t stepMS, uint32_t playlistMS, const std::string& fseq, const std::string& media, const std::string& step, const std::string& timeItem, uint32_t stepno, int overridetimeSecs) const; // send out to all masters
    void Start(int mode, REMOTEMODE remoteMode, const std::string& localIP);
    void Stop(const std::string& localIP);
    bool IsSlave() const {
        return _remote != nullptr;
    }
    bool IsTimecodeSlave() const;
    bool IsFPPRemoteOrMaster() const;
    bool IsMaster(SYNCMODE mode) const;
    void SendStop() const;
    void StopRemotes() const; // when nothing plays any more or the playlist is paused: only sends a stop to remotes that don't have it yet
    void ReloadOptions() const;
};
