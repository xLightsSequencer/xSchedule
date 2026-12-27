/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "SyncMIDI.h"
#include "MIDIDeviceName.h"
#include "ScheduleManager.h"
#include "ScheduleOptions.h"
#include "PlayList/PlayList.h"
#include "PlayList/PlayListStep.h"
#include "events/EventMIDI.h"
#include "events/ListenerManager.h"
#include "wxMIDI/src/wxMidi.h"

#include "../xlights/src-core/utils/UtilFunctions.h"
#include "../xlights/src-ui-wx/shared/utils/wxUtilities.h"
#include "Diagnostics.h"
#include "xScheduleMain.h"
#include <log.h>

#include <chrono>
#include <thread>

// Joinable: the owning SyncMIDI stops and waits for it before closing the MIDI device it sends on
class MIDITimecodeThread : public wxThread {
    std::atomic<bool> _stop;
    std::mutex _lock; // guards _syncMidi, which changes when the SyncMIDI is moved
    SyncMIDI* _syncMidi = nullptr;
    ScheduleManager* _scheduleManager = nullptr;
    bool _toSendStop = false; // prevents us sending multiple stops
    bool _started = false;

public:
    MIDITimecodeThread(SyncMIDI* syncMIDI, ScheduleManager* scheduleManager) :
        wxThread(wxTHREAD_JOINABLE) {
        _stop = false;
        _syncMidi = syncMIDI;
        _scheduleManager = scheduleManager;

        if (Run() != wxTHREAD_NO_ERROR) {
            spdlog::error("Failed to start MIDI Timecode thread");
        } else {
            _started = true;
            spdlog::info("MIDI Timecode thread created.");
        }
    }

    // Stops the thread and waits for it to finish. Call before deleting it.
    void StopAndWait() {
        spdlog::info("MIDI Timecode thread stopping.");
        _stop = true;
        if (_started) {
            Wait();
        }
    }

    void UpdateSyncMIDI(SyncMIDI* syncMIDI) {
        std::lock_guard<std::mutex> lock(_lock);
        _syncMidi = syncMIDI;
    }

    void* Entry() override {
        Diagnostics::ThreadName threadName("MIDI timecode");
        std::chrono::microseconds interval;
        {
            std::lock_guard<std::mutex> lock(_lock);
            interval = std::chrono::microseconds((long long)(_syncMidi->GetInterval() * 1000.0)); // quarter frame messages;
        }
        // when the next send is due: the thread sleeps until then rather than spinning
        auto next = std::chrono::steady_clock::now();
        // a device that isn't there (yet) is tried again every 30 s, as the listeners do
        auto nextOpen = next + std::chrono::seconds(30);
        int refused = 0;
        while (!_stop && !TestDestroy()) {
            auto now = std::chrono::steady_clock::now();
            if (now >= nextOpen) {
                std::lock_guard<std::mutex> lock(_lock);
                if (!_syncMidi->IsOpen()) {
                    // the MIDI devices are listed once, so look again for one that was plugged in since
                    // refused twice in a row is more than a MIDI playlist item that was just sending
                    if (wxMidiSystem::GetInstance()->Rescan()) {
                        refused = 0;
                    } else if (++refused == 2) {
                        spdlog::warn("MIDI timecode: a device plugged in now can't be found while another MIDI device is in use, for example for MIDI events.");
                    }
                    if (_syncMidi->Open()) {
                        spdlog::info("MIDI timecode device found. Timecode is being sent.");
                    }
                }
                nextOpen = std::chrono::steady_clock::now() + std::chrono::seconds(30);
            }
            if (now >= next) {
                PlaybackState playing = _scheduleManager->GetPlaybackSnapshot();
                {
                    std::lock_guard<std::mutex> lock(_lock);
                    if (playing.playing) {
                        _syncMidi->SendSync(0, 0, playing.stepMS, playing.playlistMS, "", "", "", "", playing.stepNo, playing.baseTimeCodeSecs);
                        _toSendStop = true;
                    } else if (_toSendStop) {
                        _syncMidi->SendStop();
                        _toSendStop = false;
                    }
                }
                // a long way behind (a stall) starts again from now rather than catching up in a burst
                next = (now - next > interval) ? now + interval : next + interval;
            }

            // sleep in short slices so a stop is noticed promptly
            auto wake = std::min(next, std::chrono::steady_clock::now() + std::chrono::milliseconds(20));
            std::this_thread::sleep_until(wake);
        }
        spdlog::info("MIDI Timecode thread stopped.");
        return nullptr;
    }
};

#ifdef USE_CLOCK_THREAD
// Joinable: the owning SyncMIDI stops and waits for it before closing the MIDI device it sends on
class MIDIClockThread : public wxThread {
    std::atomic<bool> _stop;
    std::mutex _lock; // guards _syncMidi, which changes when the SyncMIDI is moved
    SyncMIDI* _syncMidi = nullptr;
    ScheduleManager* _scheduleManager = nullptr;
    bool _started = false;

public:
    MIDIClockThread(SyncMIDI* syncMIDI, ScheduleManager* scheduleManager) :
        wxThread(wxTHREAD_JOINABLE) {
        _stop = false;
        _syncMidi = syncMIDI;
        _scheduleManager = scheduleManager;

        if (Run() != wxTHREAD_NO_ERROR) {
            spdlog::error("Failed to start MIDI Clock thread");
        } else {
            _started = true;
            spdlog::info("MIDI Clock thread created.");
        }
    }

    // Stops the thread and waits for it to finish. Call before deleting it.
    void StopAndWait() {
        spdlog::info("MIDI Clock thread stopping.");
        _stop = true;
        if (_started) {
            Wait();
        }
    }

    void UpdateSyncMIDI(SyncMIDI* syncMIDI) {
        std::lock_guard<std::mutex> lock(_lock);
        _syncMidi = syncMIDI;
    }

    void* Entry() override {
        Diagnostics::ThreadName threadName("MIDI clock");
        std::chrono::microseconds interval;
        {
            std::lock_guard<std::mutex> lock(_lock);
            interval = std::chrono::microseconds(1000000 / 24); // 24 clocks a second;
        }
        // when the next send is due: the thread sleeps until then rather than spinning
        auto next = std::chrono::steady_clock::now();
        while (!_stop && !TestDestroy()) {
            auto now = std::chrono::steady_clock::now();
            if (now >= next) {
                PlaybackState playing = _scheduleManager->GetPlaybackSnapshot();
                {
                    std::lock_guard<std::mutex> lock(_lock);
                    if (playing.playing) {
                        _syncMidi->SendClock();
                    }
                }
                // a long way behind (a stall) starts again from now rather than catching up in a burst
                next = (now - next > interval) ? now + interval : next + interval;
            }

            // sleep in short slices so a stop is noticed promptly
            auto wake = std::min(next, std::chrono::steady_clock::now() + std::chrono::milliseconds(20));
            std::this_thread::sleep_until(wake);
        }
        spdlog::info("MIDI Clock thread stopped.");
        return nullptr;
    }
};
#endif

SyncMIDI::SyncMIDI(SYNCMODE sm, REMOTEMODE rm, const ScheduleOptions& options, ScheduleManager* schm, ListenerManager* listenerManager) :
    SyncBase(sm, rm, options, schm) {
    _supportsStepMMSSFormat = true;
    _timeCodeDevice = options.GetMIDITimecodeDevice();
    _timeCodeFormat = options.GetMIDITimecodeFormat();
    _timeCodeOffset = options.GetMIDITimecodeOffset();

    if (sm == SYNCMODE::MIDIMASTER) {
        if (_timeCodeDevice != "") {
            // the dialog lists inputs too, for a remote
            const bool isInput = _timeCodeDevice.starts_with("Input ");
            if (isInput || !Open()) {
                // no message box: this runs while the show loads, and nobody may be there to click it away
                const std::string msg = "MIDI timecode is not sent: '" + _timeCodeDevice + (isInput ? "' is an input. Choose an output device." : "' is not available.");
                spdlog::error("{}{}", msg, isInput ? "" : " Trying again every 30 s.");
                if (wxTheApp->GetTopWindow() != nullptr) {
                    wxCommandEvent event(EVT_STATUSMSG);
                    event.SetString(msg);
                    wxPostEvent(wxTheApp->GetTopWindow(), event);
                }
            }
            if (!isInput) {
                // Start the sending thread, which also tries again to open a device that is not there
                _threadTimecode = new MIDITimecodeThread(this, listenerManager->GetScheduleManager());
#ifdef USE_CLOCK_THREAD
                _threadClock = new MIDIClockThread(this, listenerManager->GetScheduleManager());
#endif
            }
        }
    }

    if (rm == REMOTEMODE::MIDISLAVE) {
        listenerManager->SetRemoteMIDI();
    }
}

// Opens the chosen device if it is there. Never one with another name in its place: that would get timecode it didn't
// ask for.
bool SyncMIDI::Open() {
    int id = FindMIDIDevice(_timeCodeDevice, EventMIDI::GetOutputDevices());
    if (id < 0) return false;

    auto midi = new wxMidiOutDevice(id);
    wxMidiError err = midi->Open(0);
    if (err != wxMIDI_NO_ERROR) {
        delete midi;
        spdlog::debug("MIDI failed to open as a timecode master: {}", (int)err);
        return false;
    }
    spdlog::debug("MIDI opened as a timecode master");

    // both threads and the main thread send
#ifdef USE_CLOCK_THREAD
    std::scoped_lock lock(_sendMutex, _mutex);
#else
    std::scoped_lock lock(_sendMutex);
#endif
    _midi = midi;
    return true;
}

SyncMIDI::SyncMIDI(SyncMIDI&& from) :
    SyncBase(from) {
    _midi = from._midi;
    from._midi = nullptr; // this is a transfer of ownership
    _timeCodeDevice = from._timeCodeDevice;
    _timeCodeFormat = from._timeCodeFormat;
    _timeCodeOffset = from._timeCodeOffset;
    {
        std::lock_guard<std::mutex> lock(from._sendMutex);
        _lastmsec = from._lastmsec;
        _firstquarterframe = from._firstquarterframe;
    }

    // the device is in place before the threads are pointed at this object
    _threadTimecode = from._threadTimecode;
    from._threadTimecode = nullptr; // this is a transfer of ownership
    if (_threadTimecode != nullptr) {
        _threadTimecode->UpdateSyncMIDI(this);
    }

#ifdef USE_CLOCK_THREAD
    _threadClock = from._threadClock;
    from._threadClock = nullptr; // this is a transfer of ownership
    if (_threadClock != nullptr) {
        _threadClock->UpdateSyncMIDI(this);
    }
#endif
}

SyncMIDI::~SyncMIDI() {
    // stop the sending threads and wait for them before the device goes
    if (_threadTimecode != nullptr) {
        _threadTimecode->StopAndWait();
        delete _threadTimecode;
        _threadTimecode = nullptr;
    }

#ifdef USE_CLOCK_THREAD
    if (_threadClock != nullptr) {
        _threadClock->StopAndWait();
        delete _threadClock;
        _threadClock = nullptr;
    }
#endif

    if (_midi != nullptr) {
        _midi->Close();
        delete _midi;
        _midi = nullptr;
    }
}

double SyncMIDI::GetInterval() {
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

void SyncMIDI::SendClock() const {
#ifdef USE_CLOCK_THREAD
    std::unique_lock<std::mutex> lock(_mutex);
#endif
    if (_midi == nullptr)
        return;

    wxMidiShortMessage msg(0xF8, 0, 0);
    msg.SetTimestamp(wxMidiSystem::GetInstance()->GetTime());
    spdlog::debug("MIDI Short Message {:02x} Data {:02x} {:02x} Timestamp {:04x}", msg.GetStatus(), msg.GetData1(), msg.GetData2(), (int)msg.GetTimestamp());
    _midi->Write(&msg);
}

void SyncMIDI::SendSync(uint32_t frameMS, uint32_t stepLengthMS, uint32_t stepMS, uint32_t playlistMS, const std::string& fseq, const std::string& media, const std::string& step, const std::string& timeItem, uint32_t stepno, int overridetimeSecs) const {
    // the timecode thread and the main thread (SyncManager::SendStop) both send, and share the state below
    std::lock_guard<std::mutex> sendLock(_sendMutex);
    size_t& lastmsec = _lastmsec;
    bool& firstquarterframe = _firstquarterframe;

    if (_midi == nullptr)
        return;

    bool dosend = false;
    if (playlistMS == 0)
        dosend = true;

    if (!dosend) {
        // if (msec - lastmsec > 1000)
        {
            dosend = true;
        }
    }

    if (!dosend)
        return;

    // a stop when nothing has been started: don't send a start and timecode for it
    if (playlistMS == 0xFFFFFFFF && lastmsec == 999999999)
        return;

    bool sendresync = false;
    if (playlistMS - lastmsec < 0 || playlistMS - lastmsec > 1000) {
        sendresync = true;
    }

    if (lastmsec == 999999999) {
        wxMidiShortMessage msg(0xFA, 0, 0);
        msg.SetTimestamp(wxMidiSystem::GetInstance()->GetTime());
        spdlog::debug("MIDI Short Message {:02x} Data {:02x} {:02x} Timestamp {:04x}", msg.GetStatus(), msg.GetData1(), msg.GetData2(), (int)msg.GetTimestamp());

        {
#ifdef USE_CLOCK_THREAD
            std::unique_lock<std::mutex> lock(_mutex);
#endif
            _midi->Write(&msg);
        }
    } else if (playlistMS == 0xFFFFFFFF) {
        lastmsec = 999999999;
        wxMidiShortMessage msg(0xFC, 0, 0);
        msg.SetTimestamp(wxMidiSystem::GetInstance()->GetTime());
        spdlog::debug("MIDI Short Message {:02x} Data {:02x} {:02x} Timestamp {:04x}", msg.GetStatus(), msg.GetData1(), msg.GetData2(), (int)msg.GetTimestamp());
        {
#ifdef USE_CLOCK_THREAD
            std::unique_lock<std::mutex> lock(_mutex);
#endif
            _midi->Write(&msg);
        }
        return;
    }

    lastmsec = playlistMS;

    // send the packet

    if (sendresync) {
        uint8_t buffer[10];
        size_t ms = playlistMS;

        if (overridetimeSecs >= 0) {
            ms += overridetimeSecs * 1000;
        } else {
            if (_useStepMMSSFormat && _supportsStepMMSSFormat) {
                ms = stepMS;
            }
            ms += _timeCodeOffset;
        }

        buffer[0] = 0xF0;
        buffer[1] = 0x7F;
        buffer[2] = 0x7F;
        buffer[3] = 0x01;
        buffer[4] = 0x01;

        buffer[5] = (static_cast<int>(_timeCodeFormat) << 5) + GetHours(ms, stepno, overridetimeSecs); // hour
        buffer[6] = GetMinutes(ms);                                                                    // minute
        buffer[7] = GetSeconds(ms);                                                                    // seconds
        ms = ms % 1000;

        switch (_timeCodeFormat) {
        default:
        case TIMECODEFORMAT::F24: // 24 fps
            buffer[8] = ms * 24 / 1000;
            break;
        case TIMECODEFORMAT::F25: // 25 fps
            buffer[8] = ms * 25 / 1000;
            break;
        case TIMECODEFORMAT::F2997: // 29.97 fps
            buffer[8] = ms * 2997 / 100000;
            break;
        case TIMECODEFORMAT::F30: // 30 fps
            buffer[8] = ms * 30 / 1000;
            break;
        }
        buffer[9] = 0xF7;
        {
#ifdef USE_CLOCK_THREAD
            std::unique_lock<std::mutex> lock(_mutex);
#endif
            _midi->Write(buffer, wxMidiSystem::GetInstance()->GetTime());
        }
        firstquarterframe = true;
    } else {
        size_t ms = playlistMS;
        if (overridetimeSecs >= 0) {
            ms += overridetimeSecs * 1000;
        } else {
            if (_useStepMMSSFormat && _supportsStepMMSSFormat) {
                ms = stepMS;
            }
            ms += _timeCodeOffset;
        }

        int hours = (static_cast<int>(_timeCodeFormat) << 5) + GetHours(ms, stepno, overridetimeSecs);
        int mins = GetMinutes(ms);
        int secs = GetSeconds(ms);
        ms = ms % 1000;

        int frames;
        switch (_timeCodeFormat) {
        default:
        case TIMECODEFORMAT::F24: // 24 fps
            frames = ms * 24 / 1000;
            break;
        case TIMECODEFORMAT::F25: // 25 fps
            frames = ms * 25 / 1000;
            break;
        case TIMECODEFORMAT::F2997: // 29.97 fps
            frames = ms * 2997 / 100000;
            break;
        case TIMECODEFORMAT::F30: // 30 fps
            frames = ms * 30 / 1000;
            break;
        }

        spdlog::debug("{}:{:02d}:{:02d}.{:02d}", hours, mins, secs, frames);

        uint8_t data = 0;
        if (firstquarterframe) {
            for (int i = 0; i < 4; i++) {
                switch (i) {
                case 0:
                    data = frames & 0x0F;
                    break;
                case 1:
                    data = (frames & 0xF0) >> 4;
                    break;
                case 2:
                    data = secs & 0x0F;
                    break;
                case 3:
                    data = (secs & 0xF0) >> 4;
                    break;
                }
                data += (i << 4);
                wxMidiShortMessage msg(0xF1, data, 0);
                msg.SetTimestamp(wxMidiSystem::GetInstance()->GetTime());
                spdlog::debug("MIDI Short Message {:02x} Data {:02x} {:02x} Timestamp {:04x}", msg.GetStatus(), msg.GetData1(), msg.GetData2(), (int)msg.GetTimestamp());
                {
#ifdef USE_CLOCK_THREAD
                    std::unique_lock<std::mutex> lock(_mutex);
#endif
                    _midi->Write(&msg);
                }
            }
        } else {
            for (int i = 4; i < 8; i++) {
                switch (i) {
                case 4:
                    data = mins & 0x0F;
                    break;
                case 5:
                    data = (mins & 0xF0) >> 4;
                    break;
                case 6:
                    data = hours & 0x0F;
                    break;
                case 7:
                    data = ((hours & 0x10) >> 4) + GetTimeCodeBits();
                    break;
                }
                data += (i << 4);
                wxMidiShortMessage msg(0xF1, data, 0);
                msg.SetTimestamp(wxMidiSystem::GetInstance()->GetTime());
                spdlog::debug("MIDI Short Message {:02x} Data {:02x} {:02x} Timestamp {:04x}", msg.GetStatus(), msg.GetData1(), msg.GetData2(), (int)msg.GetTimestamp());
                {
#ifdef USE_CLOCK_THREAD
                    std::unique_lock<std::mutex> lock(_mutex);
#endif
                    _midi->Write(&msg);
                }
            }
        }
        firstquarterframe = !firstquarterframe;
#ifndef USE_CLOCK_THREAD
        SendClock();
#endif
    }
}

uint8_t SyncMIDI::GetTimeCodeBits() const {
    switch (_timeCodeFormat) {
    default:
    case TIMECODEFORMAT::F24: // 24 fps
        return 0;
    case TIMECODEFORMAT::F25: // 25 fps
        return 2;
    case TIMECODEFORMAT::F2997: // 29.97 fps
        return 4;
    case TIMECODEFORMAT::F30: // 30 fps
        return 6;
        break;
    }
    return 2;
}

void SyncMIDI::SendStop() const {
    SendSync(50, 0, 0, 0xFFFFFFFF, "", "", "", "", 0, 0);
}
