/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "wx/xml/xml.h"
#include <wx/mediactrl.h> //for wxMediaCtrl
#include <wx/notebook.h>

#include "PlayListItemFSEQVideo.h"
#include "PlayListItemFSEQVideoPanel.h"
#include "PlayListStep.h"
#include "FseqCheck.h"
#include "PlayerFrame.h"
#include "PlayerWindow.h"
#include "../xlights/src-core/media/AudioManager.h"
#include "../xlights/src-core/render/FSEQFile.h"
#include "../xlights/src-core/utils/UtilFunctions.h"
#include "../xlights/src-ui-wx/shared/utils/wxUtilities.h"
#include "../xlights/src-core/media/VideoReader.h"
#include "../xlights/src-core/outputs/OutputManager.h"
#include "../ScheduleManager.h"
#include "../ScheduleOptions.h"
#include "../VideoCache.h"
#include "../xScheduleApp.h"
#include "../xScheduleMain.h"

#include <log.h>

PlayListItemFSEQVideo::PlayListItemFSEQVideo(OutputManager* outputManager, wxXmlNode* node) :
    PlayListItem(node) {
    _outputManager = outputManager;
    _loopVideo = false;
    _fadeInMS = 0;
    _fadeOutMS = 0;
    _useMediaPlayer = false;
    _fastStartAudio = false;
    _cachedAudioFilename = "";
    _videoReader = nullptr;
    _cachedVideoReader = nullptr;
    _cacheVideo = false;
    _currentFrame = 0;
    _topMost = true;
    _suppressVirtualMatrix = false;
    _window = nullptr;
    _frame = nullptr;
    _videoFile = "";
    _audioDevice = "";
    _videoLength = 0;
    _sc = 0;
    _channels = 0;
    _startChannel = "1";
    _controlsTimingCache = false;
    _applyMethod = APPLYMETHOD::METHOD_OVERWRITE;
    _fseqFileName = "";
    _overrideAudio = false;
    _audioFile = "";
    _durationMS = 0;
    _fseqFile = nullptr;
    _audioManager = nullptr;
    PlayListItemFSEQVideo::Load(node);
}

void PlayListItemFSEQVideo::Load(wxXmlNode* node) {
    PlayListItem::Load(node);
    _fseqFileName = node->GetAttribute("FSEQFile", "");
    _fseqFileName = FixFile("", _fseqFileName);
    _audioFile = node->GetAttribute("AudioFile", "");
    _audioFile = FixFile("", _audioFile);
    _overrideAudio = (_audioFile != "");
    _applyMethod = (APPLYMETHOD)wxAtoi(node->GetAttribute("ApplyMethod", ""));
    _fadeInMS = wxAtoi(node->GetAttribute("FadeInMS", "0"));
    _fadeOutMS = wxAtoi(node->GetAttribute("FadeOutMS", "0"));
    _channels = wxAtol(node->GetAttribute("Channels", "0"));
    _startChannel = node->GetAttribute("StartChannel", "1").ToStdString();
    _fastStartAudio = (node->GetAttribute("FastStartAudio", "FALSE") == "TRUE");
    _cacheVideo = (node->GetAttribute("CacheVideo", "FALSE") == "TRUE");
    _loopVideo = (node->GetAttribute("LoopVideo", "FALSE") == "TRUE");
    _useMediaPlayer = (node->GetAttribute("UseMediaPlayer", "FALSE") == "TRUE");
    _videoFile = node->GetAttribute("VideoFile", "");
    _videoFile = FixFile("", _videoFile);
    _audioDevice = node->GetAttribute("AudioDevice", "");
    _origin = wxPoint(wxAtoi(node->GetAttribute("X", "0")), wxAtoi(node->GetAttribute("Y", "0")));
    _size = wxSize(wxAtoi(node->GetAttribute("W", "100")), wxAtoi(node->GetAttribute("H", "100")));
    _topMost = (node->GetAttribute("Topmost", "TRUE") == "TRUE");
    _suppressVirtualMatrix = (node->GetAttribute("SuppressVM", "FALSE") == "TRUE");

    // if (_fastStartAudio)
    //{
    //     LoadAudio();
    // }
    // else
    {
        FastSetDuration();
    }
}

std::string PlayListItemFSEQVideo::GetAudioFilename() {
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

            std::unique_ptr<FSEQFile> f(FSEQFile::openFSEQFile(_fseqFileName));
            if (f) {
                _cachedAudioFilename = FixFile("", f->getMediaFilename());
                return _cachedAudioFilename;
            }
        }
    }

    return "";
}

void PlayListItemFSEQVideo::LoadAudio() {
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
        spdlog::debug("FSEQ Video: Loading audio file '{}'.", (const char*)af.c_str());
        _audioManager = _preload.TakeOrCreate(af, _audioDevice);

        if (!_audioManager->IsOk()) {
            spdlog::error("FSEQ Video: Audio file '{}' has a problem opening.", (const char*)af.c_str());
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
        size_t durationFSEQ = 0;
        if (fseq) {
            durationFSEQ = fseq->getTotalTimeMS();
        }
        if (durationFSEQ < _durationMS) {
            spdlog::debug("Audio length {} overridden by FSEQ length {}.", (long)_durationMS, (long)durationFSEQ);
            _durationMS = durationFSEQ;
        }
    } else {
        if (af != "") {
            spdlog::error("FSEQ Video: Audio file '{}' cannot be opened because it does not exist.", (const char*)af.c_str());
        }
    }
}

void PlayListItemFSEQVideo::LoadFiles(bool doCache) {
    CloseFiles();

    if (wxFile::Exists(_fseqFileName)) {
        const FseqCheck check = FseqCheck::File(_fseqFileName);
        if (check.IsCut()) {
            spdlog::error("FSEQ Video: '{}': {}", _fseqFileName, check.Describe());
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
    } else {
        spdlog::error("FSEQ Video: File does not exist. {}", (const char*)_fseqFileName.c_str());
    }

    if (!_useMediaPlayer && _cacheVideo && doCache) {
        _cachedVideoReader = new CachedVideoReader(_videoFile, 0, GetFrameMS(), _size, false);
    } else {
        _videoReader = new VideoReader(_videoFile, _size.GetWidth(), _size.GetHeight(), false);
        if (_useMediaPlayer) {
            _videoLength = _videoReader->GetLengthMS();
            delete _videoReader;
            _videoReader = nullptr;
        }
    }

    LoadAudio();
}

PlayListItemFSEQVideo::PlayListItemFSEQVideo(OutputManager* outputManager, ScheduleOptions* options) :
    PlayListItem() {
    _type = "PLIFSEQVideo";
    _outputManager = outputManager;
    _fadeInMS = 0;
    _fadeOutMS = 0;
    _cachedAudioFilename = "";
    _currentFrame = 0;
    _topMost = true;
    _suppressVirtualMatrix = false;
    _fastStartAudio = false;
    _cacheVideo = false;
    _loopVideo = false;
    _useMediaPlayer = false;
    _videoReader = nullptr;
    _cachedVideoReader = nullptr;
    _videoLength = 0;
    _sc = 0;
    _channels = 0;
    _startChannel = "1";
    _controlsTimingCache = false;
    _applyMethod = APPLYMETHOD::METHOD_OVERWRITE;
    _fseqFileName = "";
    _overrideAudio = false;
    _audioFile = "";
    _durationMS = 0;
    _audioManager = nullptr;
    _fseqFile = nullptr;
    _window = nullptr;
    _frame = nullptr;
    _videoFile = "";
    _audioDevice = "";
    if (options != nullptr) {
        _origin = options->GetDefaultVideoPos();
        _size = options->GetDefaultVideoSize();
    }
}

PlayListItem* PlayListItemFSEQVideo::Copy(const bool isClone) const {
    PlayListItemFSEQVideo* res = new PlayListItemFSEQVideo(_outputManager, (ScheduleOptions*)nullptr);
    PlayListItem::Copy(res, isClone);
    res->_cachedAudioFilename = _cachedAudioFilename;
    res->_outputManager = _outputManager;
    res->_topMost = _topMost;
    res->_fadeInMS = _fadeInMS;
    res->_fadeOutMS = _fadeOutMS;
    res->_suppressVirtualMatrix = _suppressVirtualMatrix;
    res->_fseqFileName = _fseqFileName;
    res->_applyMethod = _applyMethod;
    res->_overrideAudio = _overrideAudio;
    res->_durationMS = _durationMS;
    res->_controlsTimingCache = _controlsTimingCache;
    res->_channels = _channels;
    res->_startChannel = _startChannel;
    res->_fastStartAudio = _fastStartAudio;
    res->_cacheVideo = _cacheVideo;
    res->_loopVideo = _loopVideo;
    res->_origin = _origin;
    res->_size = _size;
    res->_videoFile = _videoFile;
    res->_audioDevice = _audioDevice;
    res->_audioFile = _audioFile; // the duration is copied, so the audio needn't be opened to find it
    res->_useMediaPlayer = _useMediaPlayer;
    res->_videoLength = _videoLength;

    // decode in the background rather than holding up whoever is copying (e.g. a schedule starting)
    if (_fastStartAudio) {
        res->PreloadAudio();
    }

    return res;
}

void PlayListItemFSEQVideo::PreloadAudio() {
    if (_audioManager == nullptr && !(IsInSlaveMode() && IsSuppressAudioOnSlaves())) {
        _preload.Start(GetAudioFilename(), _audioDevice);
    }
}

void PlayListItemFSEQVideo::DiscardPreload() {
    if (!_fastStartAudio) {
        _preload.Discard();
    }
}

wxXmlNode* PlayListItemFSEQVideo::Save() {
    wxXmlNode* node = new wxXmlNode(nullptr, wxXML_ELEMENT_NODE, GetType());

    node->AddAttribute("FSEQFile", _fseqFileName);
    _fseqFileName = FixFile("", _fseqFileName);
    node->AddAttribute("ApplyMethod", wxString::Format(wxT("%i"), (int)_applyMethod));
    node->AddAttribute("VideoFile", _videoFile);
    node->AddAttribute("AudioDevice", _audioDevice);
    _videoFile = FixFile("", _videoFile);
    node->AddAttribute("X", wxString::Format(wxT("%i"), _origin.x));
    node->AddAttribute("Y", wxString::Format(wxT("%i"), _origin.y));
    node->AddAttribute("W", wxString::Format(wxT("%i"), _size.GetWidth()));
    node->AddAttribute("H", wxString::Format(wxT("%i"), _size.GetHeight()));
    node->AddAttribute("FadeInMS", wxString::Format(wxT("%ld"), _fadeInMS));
    node->AddAttribute("FadeOutMS", wxString::Format(wxT("%ld"), _fadeOutMS));
    node->AddAttribute("Channels", wxString::Format(wxT("%ld"), (long)_channels));
    node->AddAttribute("StartChannel", _startChannel);

    if (!_topMost) {
        node->AddAttribute("Topmost", "FALSE");
    }

    if (_suppressVirtualMatrix) {
        node->AddAttribute("SuppressVM", "TRUE");
    }

    if (_useMediaPlayer) {
        node->AddAttribute("UseMediaPlayer", "TRUE");
    }

    if (_fastStartAudio) {
        node->AddAttribute("FastStartAudio", "TRUE");
    }

    if (_cacheVideo) {
        node->AddAttribute("CacheVideo", "TRUE");
    }

    if (_loopVideo) {
        node->AddAttribute("LoopVideo", "TRUE");
    }

    if (_overrideAudio) {
        node->AddAttribute("AudioFile", _audioFile);
    }

    PlayListItem::Save(node);

    return node;
}

std::string PlayListItemFSEQVideo::GetTitle() const {
    return "FSEQ & Video";
}

size_t PlayListItemFSEQVideo::GetStartChannelAsNumber() {
    if (_sc == 0) {
        _sc = _outputManager->DecodeStartChannel(_startChannel);
    }

    return _sc;
}

void PlayListItemFSEQVideo::Configure(wxNotebook* notebook) {
    // "FSEQ & Video": escape the & so the tab label doesn't treat it as a mnemonic
    notebook->AddPage(new PlayListItemFSEQVideoPanel(notebook, _outputManager, this), wxControl::EscapeMnemonics(GetTitle()), true);
}

std::string PlayListItemFSEQVideo::GetNameNoTime() const {
    wxFileName fn(_fseqFileName);
    if (fn.GetName() == "") {
        return "FSEQ & Video";
    } else {
        return fn.GetName().ToStdString();
    }
}

void PlayListItemFSEQVideo::SetFSEQFileName(const std::string& fseqFileName) {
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

void PlayListItemFSEQVideo::SetVideoFile(const std::string& videoFile) {
    if (_videoFile != videoFile) {
        _videoFile = videoFile;
        _changeCount++;
    }
}

void PlayListItemFSEQVideo::SetAudioFile(const std::string& audioFile) {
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

void PlayListItemFSEQVideo::SetAudioDevice(const std::string& audioDevice) {
    if (_audioDevice != audioDevice) {
        _audioDevice = audioDevice;
        _changeCount++;
    }
}

void PlayListItemFSEQVideo::SetOverrideAudio(bool overrideAudio) {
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

void PlayListItemFSEQVideo::SetFastStartAudio(bool fastStartAudio) {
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

void PlayListItemFSEQVideo::FastSetDuration() {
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

bool PlayListItemFSEQVideo::Advance(int seconds) {
    const bool hasSound = ControlsTiming() && _audioManager != nullptr;
    long newPos = hasSound ? (long)GetPositionMS() : (long)(_currentFrame * GetFrameMS());
    newPos = std::max(0L, std::min(newPos + seconds * 1000L, (long)PlayListStep::LastFrameMS(GetDurationMS(), GetFrameMS())));
    _currentFrame = newPos / GetFrameMS();
    _frameClock.Reset();

    if (hasSound) {
        _sound.SetPosition(*_audioManager, newPos, _delay);
    }

    return true;
}

size_t PlayListItemFSEQVideo::GetPositionMS() const {
    if (ControlsTiming() && _audioManager != nullptr) {
        return _sound.PositionMS(*_audioManager, _delay, _currentFrame * GetFrameMS());
    } else {
        return _currentFrame * GetFrameMS();
    }
}

// Maximum milliseconds a media player file can be out of sync with the sequence
#define MAXMEDIAJITTER (3 * framems)

bool PlayListItemFSEQVideo::Done() const {
    return PlayListStep::IsSequenceOver(GetPositionMS(), GetDurationMS(), GetFrameMS(), ControlsTiming() && _audioManager != nullptr);
}

void PlayListItemFSEQVideo::Frame(uint8_t* buffer, size_t size, size_t ms, size_t framems, bool outputframe) {
    size_t adjustedMS = ms - _delay;

    wxStopWatch sw;
    if (outputframe) {
        if (ControlsTiming() && _audioManager != nullptr) {
            _sound.Frame(*_audioManager, ms, _delay);
        }

        if (ms < _delay) {
            // do nothing
        } else {
            if (_fseqFile != nullptr) {
                int frame = adjustedMS / framems;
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
            long frameMS = (long)GetFrameMS();
            if (xScheduleFrame::GetScheduleManager() != nullptr) {
                frameMS -= xScheduleFrame::GetScheduleManager()->GetTimerAdjustment();
            }
            _currentFrame += _frameClock.Tick(frameMS);
        }
    }

    if (ms < _delay) {
        // moved back into the delay
        if (_frame != nullptr && _frame->GetState() == wxMEDIASTATE_PLAYING) {
            _frame->Pause();
            _frame->Seek(0);
        }
    } else {
        long adjustedMS = ms - _delay;

        if (_useMediaPlayer) {
            bool videoOver = (!_loopVideo && (size_t)adjustedMS > _videoLength);

            if (!videoOver && _frame->GetState() != wxMEDIASTATE_PLAYING) {
                _frame->Play();
            }

            long mediapos = adjustedMS;
            if (_loopVideo && _videoLength != 0) {
                mediapos = mediapos % _videoLength;
                // loop early to try and prevent black screen when video ends but before we can tell it to loop
                if ((size_t)mediapos > _videoLength - framems) {
                    // logger_base.debug("Looping early");
                    mediapos = 0;
                }
            }

            if (videoOver) {
                _frame->Stop();
            } else {
                long videopos = _frame->Tell();
                long jitter = std::abs(videopos - mediapos);
                if ((size_t)jitter > MAXMEDIAJITTER) {
                    _frame->Seek(mediapos);
                    // logger_base.debug("Sequence pos %ld, Desired video pos %ld, Video pos %ld, Jitter %ld, Length %ld, %s", adjustedMS, mediapos, videopos, jitter, (long)_durationMS, (const char*)_videoFile.c_str());
                }
            }
        } else {
            int brightness = 100;
            if (_fadeInMS != 0 && adjustedMS < (long)_fadeInMS) {
                brightness = (float)adjustedMS * 100.0 / (float)_fadeInMS;
            } else if (_fadeOutMS != 0 && _stepLengthMS - adjustedMS < (long)_fadeOutMS) {
                brightness = (float)(_stepLengthMS - adjustedMS) * 100.0 / (float)_fadeOutMS;
            }
            brightness = std::clamp(brightness, 0, 100);

            if (_cacheVideo) {
                if (_cachedVideoReader != nullptr) {
                    auto videoLength = _cachedVideoReader->GetLengthMS();
                    while (_loopVideo && adjustedMS > (long)videoLength && videoLength > 0) {
                        adjustedMS -= videoLength;
                    }

                    _window->SetImage(CachedVideoReader::FadeImage(_cachedVideoReader->GetNextFrame(adjustedMS), brightness));
                }
            } else {
                if (_videoReader != nullptr) {
                    auto videoLength = _videoReader->GetLengthMS();
                    while (_loopVideo && videoLength > 0 && adjustedMS > (long)videoLength) {
                        adjustedMS -= videoLength;
                    }

                    VideoFrame* img = _videoReader->GetNextFrame(adjustedMS, framems);
                    _window->SetImage(CachedVideoReader::FadeImage(CachedVideoReader::CreateImageFromFrame(img, _size), brightness));
                }
            }
        }
    }

    if ((size_t)sw.Time() > framems / 2) {
        static uint32_t slowFrames = 0;
        spdlog::log(++slowFrames % 200 == 1 ? spdlog::level::warn : spdlog::level::debug, "   Getting frame {} from FSEQvideo {} took more than half a frame: {}. {} slow frames so far.", (long)adjustedMS, (const char*)GetNameNoTime().c_str(), (long)sw.Time(), slowFrames);
    }
}

void PlayListItemFSEQVideo::Restart() {
    if (ControlsTiming() && _audioManager != nullptr) {
        _audioManager->Stop();
        _sound.Start(*_audioManager, _delay);
    }
    _currentFrame = 0;
    _frameClock.Reset();
}

void PlayListItemFSEQVideo::Start(long stepLengthMS) {
    PlayListItem::Start(stepLengthMS);

    if (_suppressVirtualMatrix) {
        xScheduleFrame::GetScheduleManager()->SuppressVM(true);
    }

    // load the FSEQ
    // load the audio
    LoadFiles(true);

    if (_fseqFile != nullptr) {
        _fseqFile->prepareRead({ { 0, _fseqFile->getMaxChannel() } });
    }

    _currentFrame = 0;
    _frameClock.Reset();
    if (ControlsTiming() && _audioManager != nullptr) {
        _sound.Start(*_audioManager, _delay);
    }

    if (_audioManager != nullptr) {
        if (_volume != -1) {
            _audioManager->SetVolume(_volume);
        }
    }

    // create the window
    if (_useMediaPlayer) {
        if (_frame == nullptr) {
            _frame = new PlayerFrame(wxGetApp().GetTopWindow(), _topMost, wxID_ANY, _origin, _size);
            auto res = _frame->Load(_videoFile);
            wxASSERT(res);
            _frame->Show();
        } else {
            _frame->Move(_origin);
            _frame->SetSize(_size);
            _frame->Show();
        }
    } else {
        if (_window == nullptr) {
            _window = new PlayerWindow(wxGetApp().GetTopWindow(), _topMost, wxIMAGE_QUALITY_BILINEAR /*wxIMAGE_QUALITY_HIGH*/, -1, wxID_ANY, _origin, _size);
        } else {
            _window->Move(_origin);
            _window->SetSize(_size);
        }
    }
}

void PlayListItemFSEQVideo::Suspend(bool suspend) {
    _frameClock.Reset();
    if (ControlsTiming() && _audioManager != nullptr) {
        _sound.Suspend(*_audioManager, suspend);
    }

    if (suspend) {
        if (_window != nullptr)
            _window->Hide();
        if (_frame != nullptr) {
            _frame->Pause();
            _frame->Hide();
        }
    } else {
        if (_window != nullptr)
            _window->Show();
        // the next frame plays it, unless the playlist is paused as well
        if (_frame != nullptr)
            _frame->Show();
    }
}

void PlayListItemFSEQVideo::Pause(bool pause) {
    _frameClock.Reset();
    if (ControlsTiming() && _audioManager != nullptr) {
        _sound.Pause(*_audioManager, pause);
    }

    // when it goes on the next frame plays it, but not while the playlist is suspended or the delay isn't over
    if (_frame != nullptr && pause) {
        _frame->Pause();
    }
}

void PlayListItemFSEQVideo::Stop() {
    if (_suppressVirtualMatrix) {
        xScheduleFrame::GetScheduleManager()->SuppressVM(false);
    }

    if (_audioManager != nullptr) {
        _audioManager->Stop();
    }

    CloseFiles();

    // destroy the window
    if (_window != nullptr) {
        delete _window;
        _window = nullptr;
    }
    if (_frame != nullptr) {
        _frame->Stop();
        delete _frame;
        _frame = nullptr;
    }

    _currentFrame = 0;
    _frameClock.Reset();
}

void PlayListItemFSEQVideo::CloseFiles() {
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

    if (_videoReader != nullptr) {
        delete _videoReader;
        _videoReader = nullptr;
    }

    if (_cachedVideoReader != nullptr) {
        delete _cachedVideoReader;
        _cachedVideoReader = nullptr;
    }
}

PlayListItemFSEQVideo::~PlayListItemFSEQVideo() {
    CloseFiles();

    if (_audioManager != nullptr) {
        delete _audioManager;
        _audioManager = nullptr;
    }

    if (_window != nullptr) {
        delete _window;
        _window = nullptr;
    }

    if (_frame != nullptr) {
        delete _frame;
        _frame = nullptr;
    }
}

std::list<std::string> PlayListItemFSEQVideo::GetMissingFiles() {
    std::list<std::string> res;
    if (!wxFile::Exists(GetFSEQFileName())) {
        res.push_back(GetFSEQFileName());
    }
    auto af = GetAudioFilename();
    if (af != "" && !wxFile::Exists(af)) {
        res.push_back(af);
    }
    if (!wxFile::Exists(GetVideoFile())) {
        res.push_back(GetVideoFile());
    }

    return res;
}

bool PlayListItemFSEQVideo::SetPosition(size_t frame, size_t ms) {
    // wxASSERT(abs((long)frame * _msPerFrame - (long)ms) < _msPerFrame);
    bool res = false;

    // the sound gets the position itself: when the step goes on after this item, a sound that is over has to stay over
    _currentFrame = std::min(frame, PlayListStep::LastFrameMS(GetDurationMS(), _msPerFrame) / _msPerFrame);
    _frameClock.Reset();
    if (_audioManager != nullptr) {
        _sound.SetPosition(*_audioManager, frame * _msPerFrame, _delay);
        res = true;
    }

    if (_frame != nullptr) {
        const size_t pos = frame * _msPerFrame;
        _frame->Seek(pos > _delay ? pos - _delay : 0);
    }

    return res;
}

long PlayListItemFSEQVideo::GetFSEQChannels() const {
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
