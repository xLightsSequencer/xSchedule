#pragma once

#include <locale>
#include <fstream>
#include <set>

#include <log.h>

#include "utils/CurlManager.h"

#include "../ShowFileStamp.h"
#include "string_utils.h"

#include <wx/wx.h>
#include <wx/uri.h>
#include <wx/filename.h>

// percent-encodes text (as UTF-8) for use as a URL query value
inline std::string SMSUrlEncode(const std::string& value)
{
    static const char hex[] = "0123456789ABCDEF";
    std::string res;
    for (unsigned char c : value) {
        if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.' || c == '~') {
            res += (char)c;
        } else {
            res += '%';
            res += hex[c >> 4];
            res += hex[c & 0x0F];
        }
    }
    return res;
}

class SMSMessage
{
    // the entries of a list file, as it was when it was last read
    struct List {
        std::string name;
        std::set<std::string> entries;
        std::string path;
        ShowFileStamp stamp;
        bool searched = false;
    };
    static List _phoneBlacklist;
    static List _blacklist;
    static List _whitelist;
    static std::string _showDir;
    static int __nextId;

    static bool HasBlacklisted(const std::string& message);

    public:
    // list files in the show folder are used before the ones installed with xSchedule; a new folder reloads them
    static void SetShowDir(const std::string& showDir);
    // the entries of a list, read again when its file was changed
    static const std::set<std::string>& GetEntries(List& list);
    // where a list file such as Blacklist.txt is found, or an empty name when it is nowhere
    static wxFileName FindList(const std::string& name);

    int _id;
    wxDateTime _timestamp; // Timezone Adjust included
    int _timeAdjustMins = 0;
	std::string _rawMessage;
    std::string _receivedMessage; // _rawMessage before the commas were removed
	std::string _message;
	std::wstring _wmessage;
	std::string _from;
    int _displayCount = 0;
    bool _displayed = false;
    bool _filtered = false;
    bool _moderatedOk = false;
    int _moderatedOkCount = 0;
    bool _answered = false; // with the Success Response, which can still be on its way

    SMSMessage()
    {
        _id = __nextId++;
    }

    bool Censored() const
    {
        return _filtered || _rawMessage == "" || _message != "";
    }

    bool IsModeratedOk() const { return _moderatedOk; }
    void SetModeratedOk(bool moderatedOk) 
    { 
        _moderatedOk = moderatedOk; 
        if (_moderatedOk)
        {
            _moderatedOkCount++;
        }
    }
    // this is the same message, retrieved again: what happened to it before goes on
    void ContinueFrom(const SMSMessage& earlier)
    {
        _displayCount = earlier._displayCount;
        _moderatedOk = earlier._moderatedOk;
        _moderatedOkCount = earlier._moderatedOkCount;
        _answered = earlier._answered;
    }
    int IsFirstModeratedOk() const { return _moderatedOkCount == 1 && _moderatedOk; }
    // what to ask the PurgoMalum profanity service about this message. reject: whether there is profanity in it;
    // otherwise for the text with that replaced
    std::string GetCensorURL(bool reject) const
    {
        // the text must be encoded: unencoded, a message starting with '#' or holding '&' would send PurgoMalum
        // only part of it (or nothing), get "false" back and be accepted unchecked
        return std::string("https://www.purgomalum.com/service/") + (reject ? "containsprofanity" : "xml") + "?text=" + SMSUrlEncode(_rawMessage);
    }
    // Takes the service's answer to that. Returns false if it isn't one, as when the service is down: then the message
    // is not checked.
    bool Censor(bool reject, const std::string& answer);

    wxString GetLog() const
    {
        return wxString::Format("%s: %s %s", _from, _timestamp.FromTimezone(wxDateTime::TZ::GMT0).FormatISOCombined(), _rawMessage);
    }

    std::string GetStatus() const
    {
        return wxString::Format("Age %d mins, Displayed %d", GetAgeMins(), _displayCount);
    }

    void Display()
    {
        _displayCount++;
        _displayed = true;
    }

    wxString GetUIMessage() const
    {
        if (!_wmessage.empty())
        {
            return wxString(_from) + ": " + wxString(_wmessage);
        }
        else
        {
            return _from + ": " + _message;
        }
    }

    int GetId() const
    {
        return _id;
    }

    // for Timezone Adjust
    void AdjustTime(int mins)
    {
        _timestamp += wxTimeSpan(0, mins);
        _timeAdjustMins += mins;
    }

    // as the service gave it
    wxDateTime GetSentTime() const
    {
        return _timestamp - wxTimeSpan(0, _timeAdjustMins);
    }

    int GetAgeMins() const
    {
        return GetAgeMins(_timeAdjustMins);
    }

    // with another Timezone Adjust
    int GetAgeMins(int adjustMins) const
    {
        wxTimeSpan age = wxDateTime::Now().MakeGMT() - (GetSentTime() + wxTimeSpan(0, adjustMins));
        return age.GetMinutes(); // the whole age, days and hours included
    }

    bool operator==(const int i) const
    {
        return _id == i;
    }

    // the same message, also when it was retrieved with another Timezone Adjust
	bool operator==(const SMSMessage& other) const
	{
        return GetSentTime() == other.GetSentTime() && _from == other._from && _rawMessage == other._rawMessage;
	}

    bool operator<(const SMSMessage& other) const
    {
        if (_displayCount < other._displayCount)
        {
            return true;
        }
        else if (_displayCount == other._displayCount)
        {
            return (_timestamp < other._timestamp);
        }
        return false;
    }

    static bool LoadList(std::set<std::string>& set, const wxFileName& file); // false if it can't be read

    // A text as magic words are compared: as it is shown, in small letters and with plain spaces and apostrophes. Not
    // with wxString::Lower, which doesn't know accented letters on every computer.
    static std::string ForComparing(const std::string& text);
    // the text in capitals, also the letters the service sent as \uXXXX
    static std::string InCapitals(const std::string& text);

    // commas cause issues in messages; one between two words becomes a space, so they stay apart
    static std::string WithoutCommas(const std::string& text);

    // no word or phrase of the message is in the blacklist, whatever punctuation or emoji is next to it
    bool PassesBlacklist() const;
    // the same for the text as it will be shown, which can be cut to the maximum length
    bool ShownPassesBlacklist() const;

    bool PassesPhoneBlacklist() const
    {
        const auto& phones = GetEntries(_phoneBlacklist);
        if (phones.find(_from) == phones.end())
        {
            return true;
        }
        spdlog::debug("Phone blacklist failed on '{}'", _from);
        return false;
    }

    // all words of the message are in the whitelist, whatever punctuation or emoji is next to them
    bool PassesWhitelist() const;
};
