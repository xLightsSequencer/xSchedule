#ifndef SMSDaemonOPTIONS_H
#define SMSDaemonOPTIONS_H
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <vector>
#include <wx/wx.h>

#include "MagicWord.h"

class SMSMessage;

class SMSDaemonOptions
{
    int _changeCount = 0;
    int _lastSavedChangeCount = 0;

    // The texts are changed only on the main thread, with _textsLock held, as the threads that fetch the messages and
    // send the replies read them. The lock is held just long enough to copy or replace them, never during a web call.
    mutable std::mutex _textsLock;
	std::string _textItem = "";
	std::string _user = "";
	std::string _sid = "";
	std::string _token = "";
	std::string _phone = "";
	std::string _defaultMessage = "";
	std::string _smsService = "";
	wxString _successMessage = "";
	wxString _rejectMessage = "";
	int _retrieveInterval = 10;
	int _displayDuration = 30;
	int _maximiumMessageLength = 100;
	int _maximiumMessageAge = 10;
	int _maximiumTimesToDisplay = 0;
    int _maxMsgAgeMinsForResponse = 10;
    int _maxMsgsPerPhone = 0;
    int _timezoneAdjust = 0;
	bool _usePurgoMalum = false;
	bool _rejectProfanity = true;
	bool _usePhoneBlacklist = false;
	bool _useLocalBlacklist = false;
	bool _useLocalWhitelist = false;
	bool _acceptOneWordOnly = false;
    bool _manualModeration = false;
	bool _ignoreOversizedMessages = false;
    bool _upperCase = false;
    // Changed only on the main thread, with _magicWordsLock held, as the thread that fetches the messages looks for
    // magic words in them. The lock is never held while a magic word's command runs: that waits for the main thread.
    std::list<MagicWord*> _magicWords;
    mutable std::mutex _magicWordsLock;
    std::string _showDir;

    template <typename T>
    T ReadText(const T& text) const
    {
        std::lock_guard<std::mutex> lock(_textsLock);
        return text;
    }
    template <typename T>
    void ChangeText(T& text, const T& value)
    {
        if (value == text) return;
        std::lock_guard<std::mutex> lock(_textsLock);
        text = value;
        _changeCount++;
    }

    public:

		std::string GetTextItem() const { return ReadText(_textItem); }
        void SetTextItem(std::string textItem) { ChangeText(_textItem, textItem); }
		std::string GetUser() const { return ReadText(_user); }
        void SetUser(std::string user) { ChangeText(_user, user); }
		std::string GetSID() const { return ReadText(_sid); }
        void SetSID(std::string sid) { ChangeText(_sid, sid); }
		std::string GetToken() const { return ReadText(_token); }
        void SetToken(std::string token) { ChangeText(_token, token); }
		std::string GetPhone() const { return ReadText(_phone); }
        void SetPhone(std::string phone) { ChangeText(_phone, phone); }
		std::string GetSMSService() const { return ReadText(_smsService); }
        void SetSMSService(std::string smsService) { ChangeText(_smsService, smsService); }
        std::string GetDefaultMessage() const { return "\b" + ReadText(_defaultMessage); }
        std::string GetUnderlyingDefaultMessage() const { return ReadText(_defaultMessage); }
        void SetDefaultMessage(std::string defaultMessage);
		wxString GetSuccessMessage() const { return ReadText(_successMessage); }
        void SetSuccessMessage(wxString successMessage) { ChangeText(_successMessage, successMessage); }
		wxString GetRejectMessage() const { return ReadText(_rejectMessage); }
        void SetRejectMessage(wxString rejectMessage) { ChangeText(_rejectMessage, rejectMessage); }

        int GetMaximumMessagesPerPhone() const { return _maxMsgsPerPhone; }
        void SetMaximumMessagesPerPhone(int maxMessages) { if (maxMessages != _maxMsgsPerPhone) { _maxMsgsPerPhone = maxMessages; _changeCount++; } }

        int GetTimezoneAdjust() const { return _timezoneAdjust; }
        void SetTimezoneAdjust(int timezoneAdjust) { if (timezoneAdjust != _timezoneAdjust) { _timezoneAdjust = timezoneAdjust; _changeCount++; } }

		int GetRetrieveInterval() const { return _retrieveInterval; }
        void SetRetrieveInterval(int retrieveInterval) { if (retrieveInterval != _retrieveInterval) { _retrieveInterval = retrieveInterval; _changeCount++; } }
		int GetDisplayDuration() const { return _displayDuration; }
        void SetDisplayDuration(int displayDuration) { if (displayDuration != _displayDuration) { _displayDuration = displayDuration; _changeCount++; } }
		int GetMaxMessageLength() const { return _maximiumMessageLength; }
        void SetMaxMessageLength(int maximiumMessageLength) { if (maximiumMessageLength != _maximiumMessageLength) { _maximiumMessageLength = maximiumMessageLength; _changeCount++; } }
		int GetMaxMessageAge() const { return _maximiumMessageAge; }
        void SetMaxMessageAge(int maximiumMessageAge) { if (maximiumMessageAge != _maximiumMessageAge) { _maximiumMessageAge = maximiumMessageAge; _changeCount++; } }
		int GetMaxTimesToDisplay() const { return _maximiumTimesToDisplay; }
        int GetMaxMsgAgeMinsForResponse() const { return _maxMsgAgeMinsForResponse; }
        void SetMaxMsgAgeMinsForResponse(int maxMsgAgeMinsForResponse) {
            if (maxMsgAgeMinsForResponse != _maxMsgAgeMinsForResponse) {
                _maxMsgAgeMinsForResponse = maxMsgAgeMinsForResponse; 
                _changeCount++;
            }
        }
        void SetMaxTimesToDisplay(int maximiumTimesToDisplay) { if (maximiumTimesToDisplay != _maximiumTimesToDisplay) { _maximiumTimesToDisplay = maximiumTimesToDisplay; _changeCount++; } }
        std::list<MagicWord*>& GetMagicWords() { return _magicWords; } // main thread only
        void AddMagicWord(MagicWord* word); // takes ownership
        void ChangeMagicWord(const MagicWord& word); // the one with the same id
        void DeleteMagicWord(int id);
        // a copy of the magic word the message is, if any; from any thread
        std::optional<MagicWord> FindMagicWord(const SMSMessage& msg) const;

        bool GetManualModeration() const { return _manualModeration; }
        void SetManualModeration(bool manualModeration) { if (manualModeration != _manualModeration) { _manualModeration = manualModeration; _changeCount++; } }
        bool GetUsePurgoMalum() const { return _usePurgoMalum; }
        void SetUsePurgoMalum(bool usePurgoMalum) { if (usePurgoMalum != _usePurgoMalum) { _usePurgoMalum = usePurgoMalum; _changeCount++; } }
		bool GetRejectProfanity() const { return _rejectProfanity; }
        void SetRejectProfanity(bool rejectProfanity) { if (rejectProfanity != _rejectProfanity) { _rejectProfanity = rejectProfanity; _changeCount++; } }
		bool GetUsePhoneBlacklist() const { return _usePhoneBlacklist; }
        void SetUsePhoneBlacklist(bool usePhoneBlacklist) { if (usePhoneBlacklist != _usePhoneBlacklist) { _usePhoneBlacklist = usePhoneBlacklist; _changeCount++; } }
		bool GetUseLocalBlacklist() const { return _useLocalBlacklist; }
        void SetUseLocalBlacklist(bool useLocalBlacklist) { if (useLocalBlacklist != _useLocalBlacklist) { _useLocalBlacklist = useLocalBlacklist; _changeCount++; } }
		bool GetUseLocalWhitelist() const { return _useLocalWhitelist; }
        void SetUseLocalWhitelist(bool useLocalWhitelist) { if (useLocalWhitelist != _useLocalWhitelist) { _useLocalWhitelist = useLocalWhitelist; _changeCount++; } }
		bool GetAcceptOneWordOnly() const { return _acceptOneWordOnly; }
        void SetAcceptOneWordOnly(bool acceptOneWordOnly) { if (acceptOneWordOnly != _acceptOneWordOnly) { _acceptOneWordOnly = acceptOneWordOnly; _changeCount++; } }
		bool GetIgnoreOversizedMessages() const { return _ignoreOversizedMessages; }
        void SetIgnoreOversizedMessages(bool ignoreOversizedMessages) { if (ignoreOversizedMessages != _ignoreOversizedMessages) { _ignoreOversizedMessages = ignoreOversizedMessages; _changeCount++; } }
		bool GetUpperCase() const { return _upperCase; }
        void SetUpperCase(bool upperCase) { if (upperCase != _upperCase) { _upperCase = upperCase; _changeCount++; } }
		
        bool IsDirty() const;
        void ClearDirty();
        void SetDirty() { _changeCount++; }
        SMSDaemonOptions();
        ~SMSDaemonOptions();
        void Load(const std::string& showDir);
        std::string GetShowDir() const { return _showDir; } // where they were loaded from, "" before that
        //virtual ~SMSDaemonOptions();
        bool Save(const std::string& showDir); // false when the file can't be written
        bool IsValid() const;
};

#endif
