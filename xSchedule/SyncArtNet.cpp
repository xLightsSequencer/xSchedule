/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "SyncArtNet.h"
#include "ScheduleManager.h"
#include "ScheduleOptions.h"
#include "../xlights/src-core/outputs/IPOutput.h"
#include "PlayList/PlayList.h"
#include "PlayList/PlayListStep.h"
#include "events/ListenerARTNet.h"
#include "events/ListenerManager.h"

#include "../xlights/src-core/utils/UtilFunctions.h"
#include "../xlights/src-ui-wx/shared/utils/wxUtilities.h"
#include "../xlights/src-core/outputs/ArtNetOutput.h"
#include "Diagnostics.h"
#include <log.h>

#include <chrono>
#include <mutex>
#include <thread>

// Joinable: the owning SyncArtNet stops and waits for it before closing the socket it sends on
class ArtNetTimecodeThread : public wxThread {
    std::atomic<bool> _stop;
    std::mutex _lock; // guards _syncArtNet, which changes when the SyncArtNet is moved
    SyncArtNet* _syncArtNet = nullptr;
    ScheduleManager* _scheduleManager = nullptr;
    bool _toSendStop = false; // prevents us sending multiple stops
    bool _started = false;

public:
    ArtNetTimecodeThread(SyncArtNet* syncArtNet, ScheduleManager* scheduleManager) :
        wxThread(wxTHREAD_JOINABLE) {
        _stop = false;
        _syncArtNet = syncArtNet;
        _scheduleManager = scheduleManager;

        if (Run() != wxTHREAD_NO_ERROR) {
            spdlog::error("Failed to start ArtNet Timecode thread");
        } else {
            _started = true;
            spdlog::info("ArtNet Timecode thread created.");
        }
    }

    // Stops the thread and waits for it to finish. Call before deleting it.
    void StopAndWait() {
        spdlog::info("ArtNet Timecode thread stopping.");
        _stop = true;
        if (_started) {
            Wait();
        }
    }

    void UpdateSyncArtNet(SyncArtNet* syncArtNet) {
        std::lock_guard<std::mutex> lock(_lock);
        _syncArtNet = syncArtNet;
    }

    void* Entry() override {
        Diagnostics::ThreadName threadName("ArtNet timecode");
        std::chrono::microseconds interval;
        {
            std::lock_guard<std::mutex> lock(_lock);
            interval = std::chrono::microseconds((long long)(_syncArtNet->GetInterval() * 1000.0));
        }
        // when the next sync is due: the thread sleeps until then rather than spinning
        auto next = std::chrono::steady_clock::now();
        while (!_stop && !TestDestroy()) {
            auto now = std::chrono::steady_clock::now();
            if (now >= next) {
                // get our absolute position
                PlaybackState playing = _scheduleManager->GetPlaybackSnapshot();
                {
                    std::lock_guard<std::mutex> lock(_lock);
                    if (playing.playing) {
                        // sent a sync
                        _syncArtNet->SendSync(0, 0, playing.stepMS, playing.playlistMS, "", "", "", "", playing.stepNo, playing.baseTimeCodeSecs);
                        _toSendStop = true;
                    } else {
                        if (_toSendStop) {
                            _syncArtNet->SendStop();
                            _toSendStop = false;
                        }
                    }
                }
                // a long way behind (a stall) starts again from now rather than catching up in a burst
                next = (now - next > interval) ? now + interval : next + interval;
            }

            // sleep in short slices so a stop is noticed promptly
            auto wake = std::min(next, std::chrono::steady_clock::now() + std::chrono::milliseconds(20));
            std::this_thread::sleep_until(wake);
        }
        if (_toSendStop) {
            // the master is switched off or closed while a song plays
            std::lock_guard<std::mutex> lock(_lock);
            _syncArtNet->SendStop();
        }
        spdlog::info("ArtNet Timecode thread stopped.");
        return nullptr;
    }
};

SyncArtNet::SyncArtNet(SYNCMODE sm, REMOTEMODE rm, const ScheduleOptions& options, ScheduleManager* schm, ListenerManager* listenerManager, const std::string& localIP) :
    SyncBase(sm, rm, options, schm) {
    _supportsStepMMSSFormat = true;
    _timeCodeFormat = options.GetARTNetTimeCodeFormat();

    _remoteAddr.Hostname("255.255.255.255");
    _remoteAddr.Service(ARTNET_PORT);

    if (sm == SYNCMODE::ARTNETMASTER) {
        wxIPV4address localaddr;
        if (localIP == "") {
            localaddr.AnyAddress();
        } else {
            localaddr.Hostname(localIP);
        }

        _artnetSocket = new wxDatagramSocket(localaddr, wxSOCKET_NOWAIT | wxSOCKET_BROADCAST);
        if (_artnetSocket == nullptr) {
            spdlog::error("Error opening datagram for ARTNet Sync as master. {}", localaddr.IPAddress().ToStdString());
        } else if (!_artnetSocket->IsOk()) {
            spdlog::error("Error opening datagram for ARTNet Sync as master. {} OK : FALSE", localaddr.IPAddress().ToStdString());
            delete _artnetSocket;
            _artnetSocket = nullptr;
        } else if (_artnetSocket->Error()) {
            spdlog::error("Error opening datagram for ARTNet Sync as master. {} : {}",
                          _artnetSocket->LastError(),
                          DecodeIPError(_artnetSocket->LastError()));
            delete _artnetSocket;
            _artnetSocket = nullptr;
        } else {
            spdlog::info("ARTNet Sync as master datagram opened successfully.");
            _threadTimecode = new ArtNetTimecodeThread(this, listenerManager->GetScheduleManager());
        }
    }

    if (rm == REMOTEMODE::ARTNETSLAVE) {
        listenerManager->SetRemoteArtNet();
    }
}

SyncArtNet::SyncArtNet(SyncArtNet&& from) noexcept :
    SyncBase(from) {
    _artnetSocket = from._artnetSocket;
    from._artnetSocket = nullptr; // this is a transfer of ownership
    _remoteAddr = from._remoteAddr;
    _timeCodeFormat = from._timeCodeFormat;
    {
        std::lock_guard<std::mutex> lock(from._sendLock);
        _sentTime = from._sentTime;
    }

    // the socket is in place before the thread is pointed at this object
    _threadTimecode = from._threadTimecode;
    from._threadTimecode = nullptr; // this is a transfer of ownership
    if (_threadTimecode != nullptr) {
        _threadTimecode->UpdateSyncArtNet(this);
    }
}

SyncArtNet::~SyncArtNet() {
    // close the sending thread
    if (_threadTimecode != nullptr) {
        _threadTimecode->StopAndWait();
        delete _threadTimecode;
        _threadTimecode = nullptr;
    }

    if (_artnetSocket != nullptr) {
        _artnetSocket->Close();
        delete _artnetSocket;
        _artnetSocket = nullptr;
    }
}

double SyncArtNet::GetInterval() {
    switch (_timeCodeFormat) {
    default:
    case TIMECODEFORMAT::F24: // 24 fps
        return 1000.0 / 24.0;
    case TIMECODEFORMAT::F25: // 25 fps
        return 1000.0 / 25.0;
    case TIMECODEFORMAT::F2997: // 29.97 fps
        return 1000.0 / 29.97;
    case TIMECODEFORMAT::F30: // 30 fps
        return 1000.0 / 30.0;
        break;
    }
    return 1000.0 / 25.0;
}

void SyncArtNet::SendSync(uint32_t frameMS, uint32_t stepLengthMS, uint32_t stepMS, uint32_t playlistMS, const std::string& fseq, const std::string& media, const std::string& step, const std::string& timeItem, uint32_t stepno, int overridetimeSecs) const {
    // the timecode thread and the main thread (SyncManager::SendStop) both send
    std::lock_guard<std::mutex> lock(_sendLock);

    if (_artnetSocket == nullptr)
        return;

    // Artnet sends sync for every frame

    std::vector<uint8_t> buffer(19);

    buffer[0] = 'A';
    buffer[1] = 'r';
    buffer[2] = 't';
    buffer[3] = '-';
    buffer[4] = 'N';
    buffer[5] = 'e';
    buffer[6] = 't';
    buffer[9] = 0x97;
    buffer[11] = 0x0E;

    size_t ms = playlistMS;
    if (_useStepMMSSFormat && _supportsStepMMSSFormat) {
        ms = stepMS;
    }

    const bool stop = playlistMS == 0xFFFFFFFF; // sent as all zeros
    if (stop && !_sentTime) {
        return; // the remotes have it already
    }
    _sentTime = !stop;
    if (stop) {
        ms = 0;
    }

    if (overridetimeSecs >= 0) {
        ms += overridetimeSecs * 1000;
    }

    // hours
    buffer[17] = stop ? 0 : GetHours(ms, stepno, overridetimeSecs);
    // minutes
    buffer[16] = GetMinutes(ms);
    // secs
    buffer[15] = GetSeconds(ms);

    ms = ms % 1000;

    buffer[18] = static_cast<int>(_timeCodeFormat);

    switch (_timeCodeFormat) {
    case TIMECODEFORMAT::F24: // 24 fps
        buffer[14] = ms * 24 / 1000;
        break;
    case TIMECODEFORMAT::F25: // 25 fps
        buffer[14] = ms * 25 / 1000;
        break;
    case TIMECODEFORMAT::F2997: // 29.97 fps
        buffer[14] = ms * 2997 / 100000;
        break;
    case TIMECODEFORMAT::F30: // 30 fps
        buffer[14] = ms * 30 / 1000;
        break;
    default:
        break;
    }

    if (!stop) {
        KeepArtNetTimecodePlaying(&buffer[0]);
    }

    spdlog::debug("ArtnetSync: {:02d}:{:02d}:{:02d}.{:02d}", buffer[17], buffer[16], buffer[15], buffer[14]);

    _artnetSocket->SendTo(_remoteAddr, &buffer[0], buffer.size());
}

void SyncArtNet::SendStop() const {
    SendSync(50, 0, 0, 0xFFFFFFFF, "", "", "", "", 0, 0);
}
