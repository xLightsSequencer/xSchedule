#include "SMSDaemonOptions.h"

#include <wx/xml/xml.h>
#include <wx/file.h>
#include <wx/filename.h>
#include <wx/wfstream.h>
#include "../../xlights/src-core/utils/UtilFunctions.h"
#include "../../xlights/src-ui-wx/shared/utils/wxUtilities.h"
#include "MagicWord.h"
#include "SMSMessage.h"

#include <algorithm>
#include <log.h>
#include <wx/wxcrt.h>

SMSDaemonOptions::SMSDaemonOptions()
{
}

SMSDaemonOptions::~SMSDaemonOptions()
{
    while (_magicWords.size() > 0) {
        delete _magicWords.back();
        _magicWords.pop_back();
    }
}

void SMSDaemonOptions::Load(const std::string& showDir)
{
    _showDir = showDir;
    wxString options = showDir;
    if (options != "" && !options.EndsWith("/") && !options.EndsWith("\\"))
    {
        options += wxFileName::GetPathSeparator();
    }
    options += "xSMSDaemon.xSMSDaemon";

    if (wxFile::Exists(options))
    {
        wxXmlDocument doc(options);

        if (doc.IsOk())
        {
            spdlog::debug("Options loaded from {}.", options.ToStdString());
            auto n = doc.GetRoot();
            {
                std::lock_guard<std::mutex> lock(_textsLock);
                _textItem = n->GetAttribute("TextItem", "");
                _user = n->GetAttribute("User", "");
                _sid = n->GetAttribute("SID", "");
                _token = n->GetAttribute("Token", "");
                _phone = n->GetAttribute("Phone", "");
                _smsService = n->GetAttribute("SMSService", "Bandwidth");
                if (_smsService == "")
                {
                    _smsService = "Bandwidth";
                }
                _defaultMessage = n->GetAttribute("DefaultMessage", "");
                _successMessage = n->GetAttribute("SuccessMessage", "");
                _rejectMessage = n->GetAttribute("RejectMessage", "");
            }

            _retrieveInterval = wxAtoi(n->GetAttribute("RetrieveInterval", "10"));
            _displayDuration = wxAtoi(n->GetAttribute("DisplayDuration", "30"));
            _maximiumMessageLength = wxAtoi(n->GetAttribute("MaxMsgLen", "100"));
            _maximiumTimesToDisplay = wxAtoi(n->GetAttribute("MaxDisplays", "0"));
            _maxMsgAgeMinsForResponse = wxAtoi(n->GetAttribute("MaxMsgAgeMinsForResponse", "10"));
            _maxMsgsPerPhone = wxAtoi(n->GetAttribute("MaxMsgsPerPhone", "0"));
            _maximiumMessageAge = wxAtoi(n->GetAttribute("MaxMsgAge", "10"));
            _timezoneAdjust = wxAtoi(n->GetAttribute("TimezoneAdjust", "0"));

            _rejectProfanity = n->GetAttribute("RejectProfanity", "TRUE") == "TRUE";
            _usePurgoMalum = n->GetAttribute("UsePurgoMalum", "FALSE") == "TRUE";
            _usePhoneBlacklist = n->GetAttribute("UsePhoneBlacklist", "FALSE") == "TRUE";
            _useLocalBlacklist = n->GetAttribute("UseLocalBlacklist", "FALSE") == "TRUE";
            _useLocalWhitelist = n->GetAttribute("UseLocalWhitelist", "FALSE") == "TRUE";
            _acceptOneWordOnly = n->GetAttribute("AcceptOneWordOnly", "FALSE") == "TRUE";
            _manualModeration = n->GetAttribute("ManualModeration", "FALSE") == "TRUE";
            _ignoreOversizedMessages = n->GetAttribute("IgnoreOversizedMessages", "FALSE") == "TRUE";
            _upperCase = n->GetAttribute("UpperCase", "FALSE") == "TRUE";

            // these replace the words there are: the options are loaded again each time Options is closed with OK
            std::list<MagicWord*> words;
            for (wxXmlNode* nn = n->GetChildren(); nn != nullptr; nn = nn->GetNext()) {
                if (nn->GetName() == "MagicWords") {
                    for (wxXmlNode* nnn = nn->GetChildren(); nnn != nullptr; nnn = nnn->GetNext()) {
                        if (nnn->GetName() == "MagicWord") {
                            auto* word = new MagicWord(nnn);
                            // before 2027.01 every OK in Options doubled the words in the file
                            if (std::any_of(words.begin(), words.end(), [word](const MagicWord* w) { return w->SameAs(*word); })) {
                                delete word;
                            } else {
                                words.push_back(word);
                            }
                        }
                    }
                }
            }
            {
                std::lock_guard<std::mutex> lock(_magicWordsLock);
                _magicWords.swap(words);
            }
            for (auto* it : words) {
                delete it;
            }
        }
        else
        {
            spdlog::debug("Options xml file not valid XML {}.", options.ToStdString());
        }
    }
    else
    {
        spdlog::debug("Options did not exist {}.", options.ToStdString());
    }
}

bool SMSDaemonOptions::Save(const std::string& showDir)
{
    wxString options = showDir;
    if (options != "" && !options.EndsWith("/") && !options.EndsWith("\\"))
    {
        options += wxFileName::GetPathSeparator();
    }
    options += "xSMSDaemon.xSMSDaemon";

    wxXmlDocument doc;

    wxXmlNode * node = new wxXmlNode(nullptr, wxXML_ELEMENT_NODE, "SMSDaemon");

    node->AddAttribute("TextItem", _textItem);
    node->AddAttribute("User", _user);
    node->AddAttribute("SID", _sid);
    node->AddAttribute("Token", _token);
    node->AddAttribute("Phone", _phone);
    node->AddAttribute("SMSService", _smsService);
    wxString def = _defaultMessage;
    if (def.StartsWith('\b'))
    {
        def = def.substr(1);
    }
    node->AddAttribute("DefaultMessage", def);
    node->AddAttribute("SuccessMessage", _successMessage);
    node->AddAttribute("RejectMessage", _rejectMessage);

    node->AddAttribute("RetrieveInterval", wxString::Format("%d", _retrieveInterval));
    node->AddAttribute("DisplayDuration", wxString::Format("%d", _displayDuration));
    node->AddAttribute("MaxMsgLen", wxString::Format("%d", _maximiumMessageLength));
    node->AddAttribute("MaxMsgAge", wxString::Format("%d", _maximiumMessageAge));
    node->AddAttribute("TimezoneAdjust", wxString::Format("%d", _timezoneAdjust));
    node->AddAttribute("MaxDisplays", wxString::Format("%d", _maximiumTimesToDisplay));
    node->AddAttribute("MaxMsgAgeMinsForResponse", wxString::Format("%d", _maxMsgAgeMinsForResponse));
    node->AddAttribute("MaxMsgsPerPhone", wxString::Format("%d", _maxMsgsPerPhone));

    if (!_rejectProfanity) node->AddAttribute("RejectProfanity", "FALSE");
    if (_usePurgoMalum) node->AddAttribute("UsePurgoMalum", "TRUE");
    if (_usePhoneBlacklist) node->AddAttribute("UsePhoneBlacklist", "TRUE");
    if (_useLocalBlacklist) node->AddAttribute("UseLocalBlacklist", "TRUE");
    if (_useLocalWhitelist) node->AddAttribute("UseLocalWhitelist", "TRUE");
    if (_acceptOneWordOnly) node->AddAttribute("AcceptOneWordOnly", "TRUE");
    if (_manualModeration) node->AddAttribute("ManualModeration", "TRUE");
    if (_ignoreOversizedMessages) node->AddAttribute("IgnoreOversizedMessages", "TRUE");
    if (_upperCase) node->AddAttribute("UpperCase", "TRUE");

    wxXmlNode* mws = new wxXmlNode(nullptr, wxXML_ELEMENT_NODE, "MagicWords");
    node->AddChild(mws);
    for (const auto& it : _magicWords)         {
        it->Save(mws);
    }

    doc.SetRoot(node);
    {
        wxLogNull quiet; // or wxWidgets shows a message box
        // a temporary file that replaces the old one only once it is complete, so a crash or a full disk can't cost the logins
        wxTempFileOutputStream out(options);
        if (!out.IsOk() || !doc.Save(out) || !out.Commit())
        {
            out.Discard();
            spdlog::error("The SMS options could not be saved to {}.", options.ToStdString());
            return false;
        }
    }
    spdlog::debug("Options saved to {}.", options.ToStdString());
    ClearDirty();
    return true;
}

bool SMSDaemonOptions::IsValid() const
{
    if (_smsService == "Bandwidth")
    {
        if (_sid == "" || _token == "" || _textItem == "" || _user == "") return false;
    }
    else if (_smsService == "Voip.ms")
    {
        if (_sid == "" || _textItem == "" || _user == "") return false;
    }
    return true;
}

void SMSDaemonOptions::SetDefaultMessage(std::string defaultMessage) 
{ 
    wxString def = defaultMessage;
    if (def.StartsWith('\b'))
    {
        def = def.substr(1);
    }
    ChangeText(_defaultMessage, def.ToStdString());
}

void SMSDaemonOptions::AddMagicWord(MagicWord* word)
{
    std::lock_guard<std::mutex> lock(_magicWordsLock);
    _magicWords.push_back(word);
    SetDirty();
}

void SMSDaemonOptions::ChangeMagicWord(const MagicWord& word)
{
    std::lock_guard<std::mutex> lock(_magicWordsLock);
    for (auto* it : _magicWords) {
        if (*it == word) {
            *it = word;
            SetDirty();
        }
    }
}

void SMSDaemonOptions::DeleteMagicWord(int id)
{
    std::lock_guard<std::mutex> lock(_magicWordsLock);
    auto it = std::find_if(_magicWords.begin(), _magicWords.end(), [id](const MagicWord* w) { return w->GetId() == id; });
    if (it != _magicWords.end()) {
        delete *it;
        _magicWords.erase(it);
        SetDirty();
    }
}

std::optional<MagicWord> SMSDaemonOptions::FindMagicWord(const SMSMessage& msg) const
{
    std::lock_guard<std::mutex> lock(_magicWordsLock);
    for (const auto* it : _magicWords) {
        if (it->Matches(msg)) {
            return *it;
        }
    }
    return std::nullopt;
}

bool SMSDaemonOptions::IsDirty() const
{
    return _lastSavedChangeCount != _changeCount;
}

void SMSDaemonOptions::ClearDirty()
{
    _lastSavedChangeCount = _changeCount;
}
