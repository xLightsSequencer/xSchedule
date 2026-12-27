#pragma once

#include <locale>
#include <fstream>
#include <set>

#include <log.h>

#include "utils/CurlManager.h"

#include "string_utils.h"

#include <wx/wx.h>
#include <wx/uri.h>
#include <wx/regex.h>
#include <wx/tokenzr.h>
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
    static std::set<std::string> _phoneBlacklist;
    static std::set<std::string> _blacklist;
    static std::set<std::string> _whitelist;
    static std::string _showDir;
    static int __nextId;

    public:
    // list files in the show folder are used before the ones installed with xSchedule; a new folder reloads them
    static void SetShowDir(const std::string& showDir);
    // where a list file such as Blacklist.txt is found, or an empty name when it is nowhere
    static wxFileName FindList(const std::string& name);

    int _id;
    wxDateTime _timestamp; // Timezone Adjust included
    int _timeAdjustMins = 0;
	std::string _rawMessage;
	std::string _message;
	std::wstring _wmessage;
	std::string _from;
    int _displayCount = 0;
    bool _displayed = false;
    bool _filtered = false;
    bool _moderatedOk = false;
    int _moderatedOkCount = 0;
    bool _answered = false; // with the Success Response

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
        _displayed = earlier._displayed;
        _moderatedOk = earlier._moderatedOk;
        _moderatedOkCount = earlier._moderatedOkCount;
        _answered = earlier._answered;
    }
    int IsFirstModeratedOk() const { return _moderatedOkCount == 1 && _moderatedOk; }
    void Censor(bool reject)
    {
        if (reject)
        {
            // the text must be encoded: unencoded, a message starting with '#' or holding '&' would send PurgoMalum
            // only part of it (or nothing), get "false" back and be accepted unchecked
            auto msg = CurlManager::HTTPSGet("https://www.purgomalum.com/service/containsprofanity?text=" + SMSUrlEncode(_rawMessage));
            if (msg == "false")
            {
                _message = _rawMessage;
            }
            else
            {
                _filtered = true;
            }
        }
        else
        {
            auto msg = CurlManager::HTTPSGet("https://www.purgomalum.com/service/xml?text=" + SMSUrlEncode(_rawMessage));

            wxRegEx regex("result>([^<]*)<\\/result");
            regex.Matches(msg);
            _message = regex.GetMatch(msg, 1);
        }
    }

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
        return GetSentTime() == other.GetSentTime() && _rawMessage == other._rawMessage;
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

    static void LoadList(std::set<std::string>& set, const wxFileName& file)
    {
        std::ifstream t;
        t.open(file.GetFullPath().ToStdString());
        std::string line;
        while (t) {
            std::getline(t, line);
            set.insert(Lower(line));
        }
        t.close();
    }

    static void LoadBlackList()
    {
        if (_blacklist.size() > 0) return;

        wxFileName fn = FindList("Blacklist.txt");
        if (!fn.IsOk()) return;

        LoadList(_blacklist, fn);
    }

    static void LoadPhoneBlackList()
    {
        if (_phoneBlacklist.size() > 0) return;

        wxFileName fn = FindList("PhoneBlacklist.txt");
        if (!fn.IsOk()) return;

        LoadList(_phoneBlacklist, fn);
    }

    static void LoadWhiteList()
    {
        if (_whitelist.size() > 0) return;

        wxFileName fn = FindList("Whitelist.txt");
        if (!fn.IsOk()) return;

        LoadList(_whitelist, fn);
    }

    bool PassesBlacklist() const
    {
        LoadBlackList();

        wxStringTokenizer tkz(_rawMessage, wxT(" ,;:.)([]\\/<>-_*&^%$#~`\"?"));
        while (tkz.HasMoreTokens())
        {
            wxString token = tkz.GetNextToken().Lower();
            if (_blacklist.find(token.ToStdString()) != _blacklist.end())
            {
                spdlog::debug("Blacklist failed on '{}'", token.ToStdString());
                return false;
            }
        }
        return true;
    }

    bool PassesPhoneBlacklist() const
    {
        LoadPhoneBlackList();

        if (_phoneBlacklist.find(_from) == _phoneBlacklist.end())
        {
            return true;
        }
        spdlog::debug("Phone blacklist failed on '{}'", _from);
        return false;
    }

    bool PassesWhitelist() const
    {
        LoadWhiteList();

        wxStringTokenizer tkz(_rawMessage, wxT(" ,;:.!|)([]\\/<>-_*&^%$#@~`\"?"));
        while (tkz.HasMoreTokens())
        {
            wxString token = tkz.GetNextToken().Lower();
            if (_whitelist.find(token.ToStdString()) == _whitelist.end())
            {
                spdlog::debug("Whitelist failed on '{}'", token.ToStdString());
                return false;
            }
        }
        return true;
    }
};
