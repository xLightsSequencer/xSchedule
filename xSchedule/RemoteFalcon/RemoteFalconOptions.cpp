/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "RemoteFalconOptions.h"

#include <wx/xml/xml.h>
#include <wx/file.h>
#include <wx/filename.h>
#include <wx/config.h>
#include <wx/wxcrt.h>

#include "../../xlights/src-core/utils/UtilFunctions.h"
#include "../../xlights/src-ui-wx/shared/utils/wxUtilities.h"

RemoteFalconOptions::RemoteFalconOptions()
{
}

void RemoteFalconOptions::Load()
{
    wxConfigBase* config = wxConfigBase::Get();
    _token = config->Read(_("RemoteFalconToken"), wxEmptyString).ToStdString();
    _playDuring = config->Read(_("RemoteFalconPlayDuring"), wxEmptyString).ToStdString();
    _playlistName = config->Read(_("RemoteFalconPlaylistName"), wxEmptyString).ToStdString();
    _playlist = config->ReadLong(_("RemoteFalconPlaylist"), -1);
    _immediatelyInterrupt = config->ReadBool(_("RemoteFalconImmediatelyInterrupt"), true);
    _clearQueueOnStart = config->ReadBool(_("RemoteFalconClearQueueOnStart"), true);
    _sendEnableDisable = config->ReadBool(_("RemoteFalconSendEnableDisable"), true);
    _leadTime = config->ReadLong(_("RemoteFalconLeadTime"), 5);
    _effectPlaylist = config->ReadBool(_("RemoteFalconEffectPlaylist"), false);
    _effectMode = (EFFECT_MODE)config->ReadLong(_("RemoteFalconEffectMode"), (int)EFFECT_MODE::EM_PLAY_IMMEDIATELY);
    _messageLevel = (MESSAGE_LEVEL)config->ReadLong(_("RemoteFalconMessageLevel"), (int)MESSAGE_LEVEL::ML_WARN);
    _sendPlayingEffect = config->ReadBool(_("RemoteFalconSendPlayingEffect"), false);
    ClearDirty();
}

void RemoteFalconOptions::Save()
{
    wxConfigBase* config = wxConfigBase::Get();
    config->Write(_("RemoteFalconToken"), wxString(_token));
    config->Write(_("RemoteFalconPlayDuring"), wxString(_playDuring));
    config->Write(_("RemoteFalconPlaylistName"), wxString(_playlistName));
    config->Write(_("RemoteFalconPlaylist"), _playlist);
    config->Write(_("RemoteFalconLeadTime"), _leadTime);
    config->Write(_("RemoteFalconImmediatelyInterrupt"), _immediatelyInterrupt);
    config->Write(_("RemoteFalconClearQueueOnStart"), _clearQueueOnStart);
    config->Write(_("RemoteFalconSendEnableDisable"), _sendEnableDisable);
    config->Write(_("RemoteFalconEffectPlaylist"), _effectPlaylist);
    config->Write(_("RemoteFalconEffectMode"), (int)_effectMode);
    config->Write(_("RemoteFalconMessageLevel"), (int)_messageLevel);
    config->Write(_("RemoteFalconSendPlayingEffect"), _sendPlayingEffect);
    ClearDirty();
}

bool RemoteFalconOptions::IsValid() const
{
    return _token != "" && HasPlaylist();
}

bool RemoteFalconOptions::NamePlaylist(const RemoteFalconPlaylists& playlists)
{
    if (_playlistName != "" || _playlist == -1) return false;
    for (const auto& it : playlists) {
        if (it.second == _playlist) {
            SetPlaylist(it.first, it.second);
            return true;
        }
    }
    return false;
}

bool RemoteFalconOptions::RenamePlaylists(const std::map<std::string, std::string>& renamed)
{
    const int before = _changeCount;
    if (const auto it = renamed.find(_playlistName); it != renamed.end()) {
        SetPlaylist(it->second, _playlist);
    }
    if (!renamed.empty() && _playDuring != "") {
        // |one|two|
        std::string res = "|";
        size_t start = 1;
        for (size_t end = _playDuring.find('|', start); end != std::string::npos; end = _playDuring.find('|', start)) {
            const std::string name = _playDuring.substr(start, end - start);
            const auto it = renamed.find(name);
            res += (it == renamed.end() ? name : it->second) + "|";
            start = end + 1;
        }
        SetPlayDuring(res);
    }
    return _changeCount != before;
}

bool RemoteFalconOptions::IsPlayDuring(const std::string& playlist)
{
	return _playDuring == "" || Contains(_playDuring, "|" + playlist + "|");
}

bool RemoteFalconOptions::IsDirty() const
{
    return _lastSavedChangeCount != _changeCount;
}

void RemoteFalconOptions::ClearDirty()
{
    _lastSavedChangeCount = _changeCount;
}
