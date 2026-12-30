/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "PlayListItemFSEQ.h"
#include "PlayListItemFSEQPanel.h"
#include "PlayListStep.h"
#include "FseqCheck.h"
#include "../xlights/src-core/media/AudioManager.h"
#include "../xlights/src-core/render/FSEQFile.h"
#include "../xlights/src-core/utils/UtilFunctions.h"
#include "../xlights/src-ui-wx/shared/utils/wxUtilities.h"
#include "../xlights/src-core/outputs/OutputManager.h"
#include "../ScheduleManager.h"
#include "../xScheduleMain.h"
#include "wx/xml/xml.h"
#include <log.h>
#include <wx/notebook.h>

PlayListItemFSEQ::PlayListItemFSEQ(OutputManager* outputManager, wxXmlNode* node) :
    PlayListItem(node) {
    _outputManager = outputManager;
    _fastStartAudio = false;
    _cachedAudioFilename = "";
    _currentFrame = 0;
    _channels = 0;
    _sc = 0;
    _startChannel = "1";
    _controlsTimingCache = false;
    _applyMethod = APPLYMETHOD::METHOD_OVERWRITE;
    _fseqFileName = "";
    _overrideAudio = false;
    _audioFile = "";
    _durationMS = 0;
    _fseqFile = nullptr;
    _audioManager = nullptr;
    _audioDevice = "";
    PlayListItemFSEQ::Load(node);
}

void PlayListItemFSEQ::Load(wxXmlNode* node) {
    PlayListItem::Load(node);
    _fseqFileName = node->GetAttribute("FSEQFile", "");
    _fseqFileName = FixFile("", _fseqFileName);
    _audioFile = node->GetAttribute("AudioFile", "");
    _startChannel = node->GetAttribute("StartChannel", "1").ToStdString();
    _audioFile = FixFile("", _audioFile);
    _overrideAudio = (_audioFile != "");
    _applyMethod = (APPLYMETHOD)wxAtoi(node->GetAttribute("ApplyMethod", ""));
    _channels = wxAtol(node->GetAttribute("Channels", "0"));
    _fastStartAudio = (node->GetAttribute("FastStartAudio", "FALSE") == "TRUE");
    _audioDevice = node->GetAttribute("AudioDevice", "");
    _currentFrame = 0;

    // if (_fastStartAudio)
    //{
    //     LoadAudio();
    // }
    // else
    {
        FastSetDuration();
    }
}

std::string PlayListItemFSEQ::GetAudioFilename() {
    if (_overrideAudio) {
        return _audioFile;
    } else {
        if (_fseqFile != nullptr) {
            auto audio = FixFile("", _fseqFile->getMediaFilename());
            return audio;
        } else {
            if (_cachedAudioFilename != "") {
                return _cachedAudioFilename;
            }
            _cachedAudioFilename = FixFile("", FSEQFile::getMediaFilename(_fseqFileName));
            return _cachedAudioFilename;
        }
    }

    return "";
}

void PlayListItemFSEQ::LoadAudio() {
    auto af = GetAudioFilename();

    if (_audioManager != nullptr) {
        if (_audioManager->FileName() == af) {
            // already open

            // If audio file is shorter than fseq override the duration
            if ((size_t)_audioManager->LengthMS() < _durationMS) {
                spdlog::debug("FSEQ length {} overridden by audio length {}.", (long)_audioManager->LengthMS(), (long)_durationMS);
                _durationMS = _audioManager->LengthMS();
            }

            return;
        } else {
            delete _audioManager;
            _audioManager = nullptr;
        }
    }

    if (IsInSlaveMode() && IsSuppressAudioOnSlaves()) {
    } else if (wxFile::Exists(af)) {
        spdlog::debug("FSEQ: Loading audio file '{}'.", (const char*)af.c_str());
        _audioManager = _preload.TakeOrCreate(af, _audioDevice);

        if (!_audioManager->IsOk()) {
            spdlog::error("FSEQ: Audio file '{}' has a problem opening.", (const char*)af.c_str());
            if (_fseqFile != nullptr)
                _durationMS = _fseqFile->getTotalTimeMS();
            delete _audioManager;
            _audioManager = nullptr;
        } else {
            spdlog::debug("    Loaded ok.");
            _durationMS = _audioManager->LengthMS();
        }

        if (_volume != -1 && _audioManager != nullptr)
            _audioManager->SetVolume(_volume);
        _controlsTimingCache = true;

        // If the FSEQ is shorter than the audio ... then override the length
        std::unique_ptr<FSEQFile> fseq(FSEQFile::openFSEQFile(_fseqFileName));
        if (fseq) {
            size_t durationFSEQ = fseq->getTotalTimeMS();
            if (durationFSEQ < _durationMS) {
                spdlog::debug("Audio length {} overridden by FSEQ length {}.", (long)_durationMS, (long)durationFSEQ);
                _durationMS = durationFSEQ;
            }
        }
    } else {
        if (af != "") {
            spdlog::error("FSEQ: Audio file '{}' cannot be opened because it does not exist.", (const char*)af.c_str());
        }
    }
}

void PlayListItemFSEQ::LoadFiles() {
    CloseFiles();

    if (wxFile::Exists(_fseqFileName)) {
        const FseqCheck check = FseqCheck::File(_fseqFileName);
        if (check.IsCut()) {
            spdlog::error("FSEQ: '{}': {}", _fseqFileName, check.Describe());
        }
        // without one whole frame there is nothing to play; in one that is not compressed, a damaged header may ask for a huge one
        _fseqFile = check.hasFrame ? FSEQFile::openFSEQFile(_fseqFileName) : nullptr;
        if (_fseqFile != nullptr) {
            _msPerFrame = _fseqFile->getStepTime();
            _durationMS = _fseqFile->getTotalTimeMS();
        } else {
            _msPerFrame = 50;
            _durationMS = 0;
        }
    }

    LoadAudio();
}

long PlayListItemFSEQ::GetFSEQChannels() const {
    if (_fseqFile != nullptr) {
        return _fseqFile->getMaxChannel(); // +1;
    } else {
        if (wxFile::Exists(_fseqFileName)) {
            std::unique_ptr<FSEQFile> fseqFile(FSEQFile::openFSEQFile(_fseqFileName));
            if (fseqFile) {
                long ch = fseqFile->getMaxChannel(); // +1;
                return ch;
            }
        }
    }
    return 0;
}

PlayListItemFSEQ::PlayListItemFSEQ(OutputManager* outputManager) :
    PlayListItem() {
    _type = "PLIFSEQ";
    _outputManager = outputManager;
    _cachedAudioFilename = "";
    _audioDevice = "";
    _fastStartAudio = false;
    _channels = 0;
    _sc = 0;
    _startChannel = "1";
    _controlsTimingCache = false;
    _applyMethod = APPLYMETHOD::METHOD_OVERWRITE;
    _fseqFileName = "";
    _overrideAudio = false;
    _audioFile = "";
    _durationMS = 0;
    _audioManager = nullptr;
    _fseqFile = nullptr;
    _currentFrame = 0;
}

PlayListItem* PlayListItemFSEQ::Copy(const bool isClone) const {
    PlayListItemFSEQ* res = new PlayListItemFSEQ(_outputManager);
    PlayListItem::Copy(res, isClone);
    res->_outputManager = _outputManager;
    res->_cachedAudioFilename = _cachedAudioFilename;
    res->_audioDevice = _audioDevice;
    res->_fseqFileName = _fseqFileName;
    res->_applyMethod = _applyMethod;
    res->_overrideAudio = _overrideAudio;
    res->_durationMS = _durationMS;
    res->_controlsTimingCache = _controlsTimingCache;
    res->_channels = _channels;
    res->_startChannel = _startChannel;
    res->_fastStartAudio = _fastStartAudio;
    res->_audioFile = _audioFile; // the duration is copied, so the audio needn't be opened to find it

    // decode in the background rather than holding up whoever is copying (e.g. a schedule starting)
    if (_fastStartAudio) {
        res->PreloadAudio();
    }

    return res;
}

void PlayListItemFSEQ::PreloadAudio() {
    if (_audioManager == nullptr && !(IsInSlaveMode() && IsSuppressAudioOnSlaves())) {
        _preload.Start(GetAudioFilename(), _audioDevice);
    }
}

void PlayListItemFSEQ::DiscardPreload() {
    if (!_fastStartAudio) {
        _preload.Discard();
    }
}

wxXmlNode* PlayListItemFSEQ::Save() {
    wxXmlNode* node = new wxXmlNode(nullptr, wxXML_ELEMENT_NODE, GetType());

    node->AddAttribute("FSEQFile", _fseqFileName);
    node->AddAttribute("AudioDevice", _audioDevice);
    node->AddAttribute("ApplyMethod", wxString::Format(wxT("%i"), (int)_applyMethod));
    node->AddAttribute("StartChannel", _startChannel);
    node->AddAttribute("Channels", wxString::Format(wxT("%ld"), (long)_channels));
    if (_fastStartAudio) {
        node->AddAttribute("FastStartAudio", "TRUE");
    }

    if (_overrideAudio) {
        node->AddAttribute("AudioFile", _audioFile);
    }

    PlayListItem::Save(node);

    return node;
}

std::string PlayListItemFSEQ::GetTitle() const {
    return "FSEQ";
}

size_t PlayListItemFSEQ::GetStartChannelAsNumber() {
    if (_sc == 0) {
        _sc = _outputManager->DecodeStartChannel(_startChannel);
    }

    return _sc;
}

void PlayListItemFSEQ::Configure(wxNotebook* notebook) {
    notebook->AddPage(new PlayListItemFSEQPanel(notebook, _outputManager, this), GetTitle(), true);
}

std::string PlayListItemFSEQ::GetNameNoTime() const {
    wxFileName fn(_fseqFileName);
    if (fn.GetName() == "") {
        return "FSEQ";
    } else {
        return fn.GetName().ToStdString();
    }
}

void PlayListItemFSEQ::SetFSEQFileName(const std::string& fseqFileName) {
    if (_fseqFileName != fseqFileName) {
        _fseqFileName = fseqFileName;
        _cachedAudioFilename = ""; // the name inside the sequence chosen before
        FastSetDuration(); // also with fast start: LoadAudio doesn't read the sequence when there is no audio to load
        if (_fastStartAudio) {
            LoadAudio();
        }
        _changeCount++;
    }
}

void PlayListItemFSEQ::SetAudioFile(const std::string& audioFile) {
    if (_audioFile != audioFile) {
        _audioFile = audioFile;
        _changeCount++;
        if (_fastStartAudio) {
            LoadAudio();
        } else {
            FastSetDuration();
        }
    }
}

void PlayListItemFSEQ::SetAudioDevice(const std::string& audioDevice) {
    if (_audioDevice != audioDevice) {
        _audioDevice = audioDevice;
        _changeCount++;
    }
}

void PlayListItemFSEQ::SetOverrideAudio(bool overrideAudio) {
    if (_overrideAudio != overrideAudio) {
        _overrideAudio = overrideAudio;
        _changeCount++;
        if (_fastStartAudio) {
            LoadAudio();
        } else {
            FastSetDuration();
        }
    }
}

void PlayListItemFSEQ::SetFastStartAudio(bool fastStartAudio) {
    if (_fastStartAudio != fastStartAudio) {
        _fastStartAudio = fastStartAudio;
        _changeCount++;
        if (_fastStartAudio) {
            LoadAudio();
        } else {
            if (_audioManager != nullptr) {
                delete _audioManager;
                _audioManager = nullptr;
            }
        }
    }
}

void PlayListItemFSEQ::FastSetDuration() {
    _controlsTimingCache = false;
    std::string af = GetAudioFile();
    if (af == "") {
        std::unique_ptr<FSEQFile> fseq(FSEQFile::openFSEQFile(_fseqFileName));

        if (fseq) {
            _msPerFrame = fseq->getStepTime();
            af = FixFile("", fseq->getMediaFilename());

            if (!_overrideAudio && af != "" && wxFile::Exists(af)) {
                _durationMS = AudioManager::GetAudioFileLength(af);
                _controlsTimingCache = true;

                // If the FSEQ is shorter than the audio ... then override the length
                size_t durationFSEQ = fseq->getTotalTimeMS();
                if (_durationMS == 0) {
                    spdlog::debug("Audio length {} overridden by FSEQ length {} as zero just cant be right ... likely audio file load failed.", (long)_durationMS, (long)durationFSEQ);
                    _durationMS = durationFSEQ;
                } else if (durationFSEQ < _durationMS) {
                    spdlog::debug("Audio length {} overridden by FSEQ length {}.", (long)_durationMS, (long)durationFSEQ);
                    _durationMS = durationFSEQ;
                }
            } else {
                _durationMS = fseq->getTotalTimeMS();
            }
        }
    } else {
        _durationMS = AudioManager::GetAudioFileLength(GetAudioFilename());
        _controlsTimingCache = true;

        // If the FSEQ is shorter than the audio ... then override the length
        std::unique_ptr<FSEQFile> fseq(FSEQFile::openFSEQFile(_fseqFileName));
        size_t durationFSEQ = 0;
        if (fseq) {
            _msPerFrame = fseq->getStepTime();
            durationFSEQ = fseq->getTotalTimeMS();
        }
        if (_durationMS == 0) {
            spdlog::debug("Audio length {} overridden by FSEQ length {} as zero just cant be right ... likely audio file load failed.", (long)_durationMS, (long)durationFSEQ);
            _durationMS = durationFSEQ;
        } else if (durationFSEQ < _durationMS) {
            spdlog::debug("Audio length {} overridden by FSEQ length {}.", (long)_durationMS, (long)durationFSEQ);
            _durationMS = durationFSEQ;
        }
    }
}

bool PlayListItemFSEQ::Advance(int seconds) {
    const bool hasSound = ControlsTiming() && _audioManager != nullptr;
    long newPos = hasSound ? (long)GetPositionMS() : (long)(_currentFrame * GetFrameMS());
    newPos = std::max(0L, std::min(newPos + seconds * 1000L, (long)PlayListStep::LastFrameMS(GetDurationMS(), GetFrameMS())));
    _currentFrame = newPos / GetFrameMS();
    _frameClock.Reset();

    if (hasSound) {
        _sound.SetPosition(*_audioManager, newPos, _delay);
        return true;
    }
    return false;
}

size_t PlayListItemFSEQ::GetPositionMS() const {
    if (ControlsTiming() && _audioManager != nullptr) {
        return _sound.PositionMS(*_audioManager, _delay, _currentFrame * _msPerFrame);
    } else {
        return _currentFrame * _msPerFrame;
    }
}

bool PlayListItemFSEQ::Done() const {
    return PlayListStep::IsSequenceOver(GetPositionMS(), GetDurationMS(), _msPerFrame, ControlsTiming() && _audioManager != nullptr);
}

void PlayListItemFSEQ::Frame(uint8_t* buffer, size_t size, size_t ms, size_t framems, bool outputframe) {
    if (outputframe) {
        if (ControlsTiming() && _audioManager != nullptr) {
            _sound.Frame(*_audioManager, ms, _delay);
        }

        if (_fseqFile != nullptr) {
            if (ms < _delay) {
                // do nothing
            } else {
                ms -= _delay;

                int frame = ms / framems;
                FSEQFile::FrameData* data = _fseqFile->getFrame(frame);
                if (data != nullptr) {
                    // getMaxChannel() is a channel count, not the last channel
                    const size_t fseqChannels = _fseqFile->getMaxChannel();
                    // reuse one buffer rather than allocating a full size one every frame
                    _frameBuffer.resize(fseqChannels);
                    if (fseqChannels > 0) {
                        data->readFrame(_frameBuffer.data(), fseqChannels);
                        if (_channels > 0) {
                            // never read past the end of the sequence's data
                            const size_t sc = GetStartChannelAsNumber();
                            if (sc >= 1 && sc <= fseqChannels) {
                                const size_t offset = sc - 1;
                                Blend(buffer, size, &_frameBuffer[offset], std::min(_channels, fseqChannels - offset), _applyMethod, offset);
                            }
                        } else {
                            Blend(buffer, size, _frameBuffer.data(), fseqChannels, _applyMethod, 0);
                        }
                    }
                    delete data;
                } else {
                    wxASSERT(false);
                }
            }
        }
        if (ControlsTiming() && _audioManager != nullptr) {
            _currentFrame++;
        } else {
            // no audio to follow: advance by the real time elapsed so late or dropped timer ticks don't slow the sequence.
            // When syncing to a master the frame timer is sped up or slowed down by the timer adjustment, so the
            // frame length is measured against that adjusted interval.
            long frameMS = (long)_msPerFrame;
            if (xScheduleFrame::GetScheduleManager() != nullptr) {
                frameMS -= xScheduleFrame::GetScheduleManager()->GetTimerAdjustment();
            }
            _currentFrame += _frameClock.Tick(frameMS);
        }
    }
}

void PlayListItemFSEQ::Restart() {
    if (ControlsTiming() && _audioManager != nullptr) {
        _audioManager->Stop();
        _sound.Start(*_audioManager, _delay);
    }
    _currentFrame = 0;
    _frameClock.Reset();
}

void PlayListItemFSEQ::Start(long stepLengthMS) {
    PlayListItem::Start(stepLengthMS);

    // load the FSEQ
    // load the audio
    LoadFiles();

    if (_fseqFile != nullptr) {
        _fseqFile->prepareRead({ { 0, _fseqFile->getMaxChannel() } });
    }

    if (ControlsTiming() && _audioManager != nullptr) {
        _sound.Start(*_audioManager, _delay);
    }

    if (_audioManager != nullptr) {
        if (_volume != -1) {
            _audioManager->SetVolume(_volume);
        }
    }

    _currentFrame = 0;
    _frameClock.Reset();
}

void PlayListItemFSEQ::Suspend(bool suspend) {
    _frameClock.Reset();
    if (ControlsTiming() && _audioManager != nullptr) {
        _sound.Suspend(*_audioManager, suspend);
    }
}

void PlayListItemFSEQ::Pause(bool pause) {
    _frameClock.Reset();
    if (ControlsTiming() && _audioManager != nullptr) {
        _sound.Pause(*_audioManager, pause);
    }
}

void PlayListItemFSEQ::Stop() {
    if (_audioManager != nullptr) {
        _audioManager->Stop();
    }
    CloseFiles();
    _currentFrame = 0;
    _frameClock.Reset();
}

void PlayListItemFSEQ::CloseFiles() {
    if (_fseqFile != nullptr) {
        delete _fseqFile;
        _fseqFile = nullptr;
    }

    if (_audioManager != nullptr) {
        if (!_fastStartAudio) {
            delete _audioManager;
            _audioManager = nullptr;
        } else {
            _audioManager->AbsoluteStop();
        }
    }
}

PlayListItemFSEQ::~PlayListItemFSEQ() {
    CloseFiles();

    if (_audioManager != nullptr) {
        delete _audioManager;
        _audioManager = nullptr;
    }
}

std::list<std::string> PlayListItemFSEQ::GetMissingFiles() {
    std::list<std::string> res;
    if (!wxFile::Exists(GetFSEQFileName())) {
        res.push_back(GetFSEQFileName());
    }
    auto af = GetAudioFilename();
    if (af != "" && !wxFile::Exists(af)) {
        res.push_back(af);
    }

    return res;
}

bool PlayListItemFSEQ::SetPosition(size_t frame, size_t ms) {
    // wxASSERT(abs((long)frame * _msPerFrame - (long)ms) < _msPerFrame);

    // the sound gets the position itself: when the step goes on after this item, a sound that is over has to stay over
    _currentFrame = std::min(frame, PlayListStep::LastFrameMS(GetDurationMS(), _msPerFrame) / _msPerFrame);
    _frameClock.Reset();
    if (_audioManager != nullptr) {
        _sound.SetPosition(*_audioManager, frame * _msPerFrame, _delay);
        return true;
    }

    return false;
}
