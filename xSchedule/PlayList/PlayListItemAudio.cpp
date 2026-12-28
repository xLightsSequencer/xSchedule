/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include <wx/notebook.h>
#include <wx/xml/xml.h>

#include "PlayListItemAudio.h"
#include "PlayListItemAudioPanel.h"
#include "../xlights/src-core/media/AudioManager.h"
#include "../xlights/src-core/utils/UtilFunctions.h"
#include "../xlights/src-ui-wx/shared/utils/wxUtilities.h"

#include <log.h>

PlayListItemAudio::PlayListItemAudio(wxXmlNode* node) :
    PlayListItem(node) {
    _fastStartAudio = false;
    _controlsTimingCache = false;
    _audioFile = "";
    _durationMS = 0;
    _audioManager = nullptr;
    _audioDevice = "";
    PlayListItemAudio::Load(node);
}

void PlayListItemAudio::Load(wxXmlNode* node) {
    PlayListItem::Load(node);
    _fastStartAudio = (node->GetAttribute("FastStartAudio", "FALSE") == "TRUE");
    _audioFile = node->GetAttribute("AudioFile", "");
    _audioFile = FixFile("", _audioFile);
    _audioDevice = node->GetAttribute("AudioDevice", "");

    // if (_fastStartAudio)
    //{
    //     LoadFiles();
    // }
    // else
    {
        FastSetDuration();
    }
}

void PlayListItemAudio::Frame(uint8_t* buffer, size_t size, size_t ms, size_t framems, bool outputframe) {
    if (outputframe) {
        if (ControlsTiming() && _audioManager != nullptr) {
            _sound.Frame(*_audioManager, ms, _delay);
        }
        _currentFrame++;
    }
}

bool PlayListItemAudio::SetPosition(size_t frame, size_t ms) {
    // wxASSERT(abs((long)frame * _msPerFrame - (long)ms) < _msPerFrame);
    bool res = false;

    // frame counts frames of the step, which need not be as long as _msPerFrame
    _currentFrame = ms / _msPerFrame;
    if (_audioManager != nullptr) {
        _sound.SetPosition(*_audioManager, ms, _delay);
        res = true;
    }

    return res;
}

void PlayListItemAudio::LoadFiles() {

    if (_audioManager != nullptr) {
        if (_audioManager->FileName() == _audioFile) {
            // already open
            return;
        } else {
            CloseFiles();
        }
    }

    _durationMS = 0;

    if (IsInSlaveMode() && IsSuppressAudioOnSlaves()) {
    } else if (wxFile::Exists(_audioFile)) {
        _audioManager = _preload.TakeOrCreate(_audioFile, _audioDevice);

        if (_audioManager == nullptr || !_audioManager->IsOk()) {
            spdlog::error("Audio: Audio file '{}' has a problem opening.", (const char*)_audioFile.c_str());

            if (_audioManager != nullptr) {
                delete _audioManager;
                _audioManager = nullptr;
            }
        } else {
            if (_volume != -1) {
                _audioManager->SetVolume(_volume);
            }
            _durationMS = _audioManager->LengthMS();
            _controlsTimingCache = true;
        }
    } else {
        if (_audioFile != "") {
            spdlog::error("Audio: Audio file '{}' cannot be opened because it does not exist.", (const char*)_audioFile.c_str());
        }
    }
}

PlayListItemAudio::PlayListItemAudio() :
    PlayListItem() {
    _type = "PLIAudio";
    _fastStartAudio = false;
    _controlsTimingCache = false;
    _audioFile = "";
    _audioDevice = "";
    _durationMS = 0;
    _audioManager = nullptr;
}

PlayListItemAudio::~PlayListItemAudio() {
    CloseFiles();

    if (_audioManager != nullptr) {
        delete _audioManager;
        _audioManager = nullptr;
    }
}

PlayListItem* PlayListItemAudio::Copy(const bool isClone) const {
    PlayListItemAudio* res = new PlayListItemAudio();
    PlayListItem::Copy(res, isClone);
    res->_fastStartAudio = _fastStartAudio;
    res->_durationMS = _durationMS;
    res->_controlsTimingCache = _controlsTimingCache;
    // the duration is copied, so there is no need to open the file again to find it
    res->_audioFile = _audioFile;
    res->_audioDevice = _audioDevice;

    // decode in the background rather than holding up whoever is copying (e.g. a schedule starting)
    if (_fastStartAudio) {
        res->PreloadAudio();
    }

    return res;
}

void PlayListItemAudio::PreloadAudio() {
    if (_audioManager == nullptr && !(IsInSlaveMode() && IsSuppressAudioOnSlaves())) {
        _preload.Start(_audioFile, _audioDevice);
    }
}

void PlayListItemAudio::DiscardPreload() {
    if (!_fastStartAudio) {
        _preload.Discard();
    }
}

wxXmlNode* PlayListItemAudio::Save() {
    wxXmlNode* node = new wxXmlNode(nullptr, wxXML_ELEMENT_NODE, GetType());

    node->AddAttribute("AudioFile", _audioFile);
    node->AddAttribute("AudioDevice", _audioDevice);
    if (_fastStartAudio) {
        node->AddAttribute("FastStartAudio", "TRUE");
    }

    PlayListItem::Save(node);

    return node;
}

std::string PlayListItemAudio::GetTitle() const {
    return "Audio";
}

void PlayListItemAudio::Configure(wxNotebook* notebook) {
    notebook->AddPage(new PlayListItemAudioPanel(notebook, this), GetTitle(), true);
}

std::string PlayListItemAudio::GetNameNoTime() const {
    // only recalc the name if the underlying file name has changed
    if (_audioFile != _lastNameFile) {
        _lastNameFile = _audioFile;

        wxFileName fn(_audioFile);
        if (fn.GetName() == "") {
            _lastName = "Audio";
        } else {
            _lastName = fn.GetName().ToStdString();
        }
    }

    return _lastName;
}

void PlayListItemAudio::SetAudioFile(const std::string& audioFile) {
    if (_audioFile != audioFile) {
        _audioFile = audioFile;
        if (_fastStartAudio) {
            LoadFiles();
        } else {
            FastSetDuration();
        }
        _changeCount++;
    }
}

void PlayListItemAudio::SetAudioDevice(const std::string& audioDevice) {
    if (_audioDevice != audioDevice) {
        _audioDevice = audioDevice;
        _changeCount++;
    }
}

void PlayListItemAudio::FastSetDuration() {
    _durationMS = 0;
    if (wxFile::Exists(_audioFile)) {
        _durationMS = AudioManager::GetAudioFileLength(_audioFile);
        _controlsTimingCache = true;
    }
}

bool PlayListItemAudio::Advance(int seconds) {
    const bool hasSound = ControlsTiming() && _audioManager != nullptr;
    long newPos = hasSound ? (long)GetPositionMS() : (long)(_currentFrame * GetFrameMS());
    newPos = std::max(0L, std::min(newPos + seconds * 1000L, (long)GetDurationMS()));
    _currentFrame = newPos / GetFrameMS();

    if (hasSound) {
        _sound.SetPosition(*_audioManager, newPos, _delay);
    }

    return true;
}

size_t PlayListItemAudio::GetPositionMS() const {
    if (ControlsTiming() && _audioManager != nullptr) {
        return _sound.PositionMS(*_audioManager, _delay, _currentFrame * GetFrameMS());
    }

    return 0;
}

void PlayListItemAudio::Restart() {
    if (ControlsTiming() && _audioManager != nullptr) {
        _audioManager->Stop();
        _sound.Start(*_audioManager, _delay);
    }
    _currentFrame = 0;
}

void PlayListItemAudio::Start(long stepLengthMS) {
    PlayListItem::Start(stepLengthMS);

    // load the audio
    LoadFiles();

    if (ControlsTiming() && _audioManager != nullptr) {
        _sound.Start(*_audioManager, _delay);
    }

    if (_audioManager != nullptr) {
        if (_volume != -1) {
            _audioManager->SetVolume(_volume);
        }
    }

    _currentFrame = 0;
}

void PlayListItemAudio::Suspend(bool suspend) {
    if (_audioManager != nullptr) {
        _sound.Suspend(*_audioManager, suspend);
    }
}

void PlayListItemAudio::Pause(bool pause) {
    if (_audioManager != nullptr) {
        _sound.Pause(*_audioManager, pause);
    }
}

void PlayListItemAudio::Stop() {
    if (_audioManager != nullptr) {
        _audioManager->Stop();
    }
    CloseFiles();
}

void PlayListItemAudio::CloseFiles() {
    if (_audioManager != nullptr) {
        if (!_fastStartAudio) {
            delete _audioManager;
            _audioManager = nullptr;
        } else {
            _audioManager->AbsoluteStop();
        }
    }
}

bool PlayListItemAudio::IsAudio(const std::string& ext) {
    if (ext == "mp3" ||
        ext == "ogg" ||
        ext == "mid" ||
        ext == "au" ||
        ext == "wav" ||
        ext == "m4a" ||
        ext == "wma" ||
        ext == "m4p") {
        return true;
    }

    return false;
}

void PlayListItemAudio::SetFastStartAudio(bool fastStartAudio) {
    if (_fastStartAudio != fastStartAudio) {
        _fastStartAudio = fastStartAudio;
        _changeCount++;
        if (_fastStartAudio) {
            LoadFiles();
        } else {
            CloseFiles();
        }
    }
}

std::list<std::string> PlayListItemAudio::GetMissingFiles() {
    std::list<std::string> res;
    if (!wxFile::Exists(GetAudioFile())) {
        res.push_back(GetAudioFile());
    }

    return res;
}
