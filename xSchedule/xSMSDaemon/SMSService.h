#ifndef SMSSERVICE_H
#define SMSSERVICE_H

#include <algorithm>
#include <vector>
#include <atomic>
#include <mutex>

#include <wx/uri.h>

#include "SMSMessage.h"
#include "SMSDaemonOptions.h"
#include "MagicWord.h"

class SMSService;

class RetrieveThread : public wxThread
{
    SMSService* _service;
    std::atomic_bool _stop = {false};
    std::atomic_bool _running = {false};
    uint32_t _interval = 30000;

public:
    RetrieveThread(SMSService* service, uint32_t interval);
    virtual ~RetrieveThread() {};
    bool IsOk() const { return _running; }
    virtual void* Entry() override;
    void Stop() { _stop = true; }
};

class SMSService
{
    // _threadLock guards _messages and _lastRetrieved, which the UI and web handlers read; it is never held across
    // a network call. _addLock serialises AddMessage (which filters, censors and replies over the network) and
    // guards _rejectedMessages and _msgsReceivedFromPhone, which only AddMessage uses. Order: _addLock first.
    std::recursive_mutex _threadLock;
    std::recursive_mutex _addLock;
    RetrieveThread* _thread = nullptr;
    std::vector<SMSMessage> _messages;
    std::vector<SMSMessage> _rejectedMessages;
    wxDateTime _lastRetrieved = wxInvalidDateTime;
    std::map<std::string, int> _msgsReceivedFromPhone;

    protected:

    SMSDaemonOptions* _options;

    int GetMessagesReceivedFromPhone(const std::string& phone)
    {
        if (_msgsReceivedFromPhone.find(phone) == _msgsReceivedFromPhone.end())
        {
            return 0;
        }
        return _msgsReceivedFromPhone[phone];
    }

    bool MessagesBelowMaximumMessageCount(int max, const std::string& phone)
    {
        if (_msgsReceivedFromPhone.find(phone) == _msgsReceivedFromPhone.end())
        {
            _msgsReceivedFromPhone[phone] = 0;
            return true;
        }

        _msgsReceivedFromPhone[phone] = _msgsReceivedFromPhone[phone] + 1;

        return (max == 0 || _msgsReceivedFromPhone[phone] <= max);
    }

    public:

        // The retrieve thread calls virtual functions, so it is started by Start() once the derived service is
        // fully built, and each derived service stops it in its own destructor.
        SMSService(SMSDaemonOptions* options) : _options(options)
        {
        }
        virtual ~SMSService()
        {
            StopThread();
        }
        void Start()
        {
            StartThread(_options->GetRetrieveInterval() * 1000);
        }

        // nlohmann decodes \uXXXX escapes to UTF-8, which the message handling here can't take, so the escapes are
        // kept as text ("!!u!!XXXX") and turned into wide characters later. Only a real escape is protected: in
        // "\\u" the backslash is itself escaped, and rewriting it would make the JSON invalid.
        static void ProtectUnicodeEscapes(std::string& json)
        {
            std::string res;
            res.reserve(json.size());
            for (size_t i = 0; i < json.size(); ++i) {
                if (json[i] == '\\' && i + 1 < json.size()) {
                    if (json[i + 1] == 'u') {
                        res += "!!u!!";
                    } else {
                        res += json[i];
                        res += json[i + 1];
                    }
                    ++i;
                } else {
                    res += json[i];
                }
            }
            json = res;
        }
        std::string GetLastRetrieved()
        {
            std::lock_guard<std::recursive_mutex> lock(_threadLock);
            if (_lastRetrieved == wxInvalidDateTime)
            {
                return "Never";
            }
            return _lastRetrieved.FormatTime().ToStdString();
        }
        void Retrieved()
        {
            std::lock_guard<std::recursive_mutex> lock(_threadLock);
            _lastRetrieved = wxDateTime::Now();
        }
        void StartThread(uint32_t interval)
        {
            StopThread();
            _thread = new RetrieveThread(this, interval);
        }
        void StopThread()
        {
            if (_thread != nullptr)
            {
                _thread->Stop();
                _thread->Wait(wxTHREAD_WAIT_BLOCK);
                delete _thread;
                _thread = nullptr;
            }
        }
        std::string GetUser()
        {
            std::lock_guard<std::recursive_mutex> lock(_threadLock);
            return _options->GetUser();
        }
        std::string GetSID()
        {
            std::lock_guard<std::recursive_mutex> lock(_threadLock);
            return _options->GetSID();
        }
        std::string GetToken()
        {
            std::lock_guard<std::recursive_mutex> lock(_threadLock);
            return _options->GetToken();
        }
        std::string GetPhone()
        {
            std::lock_guard<std::recursive_mutex> lock(_threadLock);
            return _options->GetPhone();
        }
        void PrepareMessages(int maxAgeMins)
        {
            std::lock_guard<std::recursive_mutex> lock(_threadLock);

            // remove any messages that are too old
            _messages.erase(std::remove_if(_messages.begin(),
                _messages.end(),
                [maxAgeMins](SMSMessage& x) {return maxAgeMins != 0 && x.GetAgeMins() >= maxAgeMins; }),
                _messages.end());

            // put the next one to display at the front
            std::sort(_messages.begin(), _messages.end());
        }
        std::vector<SMSMessage> GetMessages()
		{
            std::lock_guard<std::recursive_mutex> lock(_threadLock);
            // return a copy of the messages ... so it can use it in a thread safe manner
		    return _messages;
		}
        std::vector<SMSMessage> GetModeratedMessages()
        {
            std::lock_guard<std::recursive_mutex> lock(_threadLock);
            // return a copy of the messages ... so it can use it in a thread safe manner

            std::vector<SMSMessage> res;

            for (const auto& it : _messages)
            {
                if (it.IsModeratedOk())
                {
                    res.push_back(it);
                }
            }

            return res;
        }
        void Reset(SMSDaemonOptions* options)
        {
            std::lock_guard<std::recursive_mutex> lock(_threadLock);
            _options = options;
            _messages.clear();
        }
        void Display(const SMSMessage& msg)
        {
            std::lock_guard<std::recursive_mutex> lock(_threadLock);
            for (auto& it : _messages)
            {
                if (it == msg)
                {
                    it.Display();
                }
            }
        }
        virtual std::string GetServiceName() const = 0;
        virtual bool SendSMS(const std::string& number, const std::string& message) = 0;
        virtual bool RetrieveMessages() = 0;
        void SendSuccessMessage(const SMSMessage& msg, const wxString& successMessage)
        {
            if (successMessage != "" &&
                (_options->GetMaxMsgAgeMinsForResponse() == 0 || msg.GetAgeMins() < _options->GetMaxMsgAgeMinsForResponse()))
            {
                SendSMS(msg._from, successMessage);
            }
        }
        bool Moderate(int id, bool moderate)
        {
            SMSMessage accepted;
            bool reply = false;
            {
                std::lock_guard<std::recursive_mutex> lock(_threadLock);
                auto it = std::find_if(_messages.begin(), _messages.end(), [id](const SMSMessage& m) { return m == id; });
                if (it == _messages.end() || it->IsModeratedOk() == moderate) {
                    return false;
                }
                it->SetModeratedOk(moderate);
                if (it->IsFirstModeratedOk()) {
                    spdlog::info("Moderated Accepted Msg: {}", it->GetLog().ToStdString());
                    if (it->_from != GetPhone()) {
                        accepted = *it;
                        reply = true;
                    }
                }
            }
            // the reply goes out without the lock held
            if (reply) {
                SendSuccessMessage(accepted, _options->GetSuccessMessage());
            }
            return true;
        }
        bool IsDisplayed(int id)
        {
            std::lock_guard<std::recursive_mutex> lock(_threadLock);
            for (auto& it : _messages)
            {
                if (it == id)
                {
                    return it._displayed;
                }
            }
            return false;
        }
        void SendRejectMessage(const SMSMessage& msg, const wxString& rejectMessage)
        {
            if (rejectMessage != "" &&
                (_options->GetMaxMsgAgeMinsForResponse() == 0 || msg.GetAgeMins() < _options->GetMaxMsgAgeMinsForResponse()))
            {
                SendSMS(msg._from, rejectMessage);
            }
        }
        bool AddMessage(SMSMessage& msg)
        {
            std::lock_guard<std::recursive_mutex> addLock(_addLock);
            bool added = false;

            msg._receivedMessage = msg._rawMessage;
            msg._rawMessage = SMSMessage::WithoutCommas(msg._rawMessage);

            int maxAgeMins = _options->GetMaxMessageAge();

            // Rejected messages are remembered so they aren't processed again. Past the maximum age they would be
            // ignored anyway, so drop them rather than letting the list grow for the whole season.
            if (maxAgeMins != 0)
            {
                _rejectedMessages.erase(std::remove_if(_rejectedMessages.begin(), _rejectedMessages.end(),
                    [maxAgeMins](const SMSMessage& m) { return m.GetAgeMins() >= maxAgeMins; }), _rejectedMessages.end());
            }

            // Only add if not too old
            if (maxAgeMins == 0 || msg.GetAgeMins() < maxAgeMins)
            {
                // Only add if not already there
                bool found = false;
                {
                    std::lock_guard<std::recursive_mutex> lock(_threadLock);
                    for (const auto& it : _messages)
                    {
                        if (it == msg)
                        {
                            found = true;
                            break;
                        }
                    }
                }
                for (const auto& it : _rejectedMessages)
                {
                    if (it == msg)
                    {
                        found = true;
                        break;
                    }
                }
                if (!found)
                {
                    if (!_options->GetUsePhoneBlacklist() || msg.PassesPhoneBlacklist())
                    {
                        if (_options->GetMaximumMessagesPerPhone() == 0 || MessagesBelowMaximumMessageCount(_options->GetMaximumMessagesPerPhone(), msg._from))
                        {
                            if (!_options->GetUseLocalBlacklist() || msg.PassesBlacklist())
                            {
                                if (!_options->GetUseLocalWhitelist() || msg.PassesWhitelist())
                                {
                                    if (_options->GetUsePurgoMalum())
                                    {
                                        msg.Censor(_options->GetRejectProfanity());
                                    }
                                    else
                                    {
                                        msg._message = msg._rawMessage;
                                    }

                                    if (msg._message != "")
                                    {
                                        int maxMessageLen = _options->GetMaxMessageLength();
                                        if (maxMessageLen != 0 && msg._message.size() > (size_t)maxMessageLen &&
                                            !_options->GetIgnoreOversizedMessages())
                                        {
                                            msg._message = msg._message.substr(0, maxMessageLen);
                                        }

                                        // messages have to be under the max
                                        if (maxMessageLen == 0 || msg._message.size() <= (size_t)maxMessageLen)
                                        {
                                            if (_options->GetUseLocalBlacklist() && !msg.ShownPassesBlacklist())
                                            {
                                                // a longer word was cut into one that is in the list
                                                spdlog::warn("Rejected Msg: Blacklist, as shown : {}", msg.GetLog().ToStdString());
                                                _rejectedMessages.push_back(msg);
                                                SendRejectMessage(msg, _options->GetRejectMessage());
                                            }
                                            else if (!_options->GetAcceptOneWordOnly() || msg._message.find(" ") == std::string::npos)
                                            {
                                                if (_options->GetUpperCase())
                                                {
                                                    msg._message = wxString(msg._message).Upper().ToStdString();
                                                }

                                                if (Contains(msg._message, "!!u!!") || Contains(msg._message, "!!U!!"))
                                                {
                                                    auto s = msg._message;
                                                    Replace(s, "!!u!!", "\\u");
                                                    Replace(s, "!!U!!", "\\u");
                                                    std::wstring w;
                                                    std::string utf;
                                                    int state = 0;
                                                    for (auto c : s)
                                                    {
                                                        if (state == 1)
                                                        {
                                                            if (c == 'u')
                                                            {
                                                                state = 2;
                                                            }
                                                            else
                                                            {
                                                                w += '\\';
                                                                w += c;
                                                            }
                                                        }
                                                        else if (state == 2)
                                                        {
                                                            utf += c;
                                                            if (utf.size() == 4)
                                                            {
                                                                unsigned int u = 0;
                                                                sscanf(utf.c_str(), "%x", &u);
                                                                w += wchar_t(u);
                                                                state = 0;
                                                                utf = "";
                                                            }
                                                        }
                                                        else if (state == 0)
                                                        {
                                                            if (c == '\\')
                                                            {
                                                                state = 1;
                                                                utf = "";
                                                            }
                                                            else
                                                            {
                                                                w += c;
                                                            }
                                                        }
                                                    }
                                                    msg._wmessage = w;
                                                }

                                                bool magic = false;
                                                for (const auto& it : _options->GetMagicWords()) {
                                                    if (it->CheckMessage(msg)) {
                                                        spdlog::info("Magic Msg: {}", msg.GetLog().ToStdString());
                                                        _rejectedMessages.push_back(msg);
                                                        magic = true;
                                                        break;
                                                    }
                                                }

                                                if (!magic) {
                                                    {
                                                        std::lock_guard<std::recursive_mutex> lock(_threadLock);
                                                        _messages.push_back(msg);
                                                    }
                                                    added = true;
                                                    spdlog::info("Accepted Msg: {}", msg.GetLog().ToStdString());

                                                    // with moderation the reply waits until the message is allowed
                                                    if (msg._from != GetPhone() && (!_options->GetManualModeration() || msg.IsModeratedOk())) {
                                                        SendSuccessMessage(msg, _options->GetSuccessMessage());
                                                    }
                                                }
                                            }
                                            else
                                            {
                                                spdlog::warn("Rejected Msg: Not one word : {}", msg.GetLog().ToStdString());
                                                _rejectedMessages.push_back(msg);
                                                SendRejectMessage(msg, _options->GetRejectMessage());
                                            }
                                        }
                                        else
                                        {
                                            spdlog::warn("Rejected Msg: Too long : {}", msg.GetLog().ToStdString());
                                            _rejectedMessages.push_back(msg);
                                            SendRejectMessage(msg, _options->GetRejectMessage());
                                        }
                                    }
                                    else
                                    {
                                        if (_options->GetRejectProfanity())
                                        {
                                            spdlog::warn("Rejected Msg: Censored : {}", msg.GetLog().ToStdString());
                                            _rejectedMessages.push_back(msg);
                                            SendRejectMessage(msg, _options->GetRejectMessage());
                                        } else {
                                            spdlog::warn("Rejected Msg: Blank : '{}'", msg.GetLog().ToStdString());
                                        }
                                    }
                                }
                                else
                                {
                                    spdlog::warn("Rejected Msg: Whitelist : {}", msg.GetLog().ToStdString());
                                    _rejectedMessages.push_back(msg);
                                    SendRejectMessage(msg, _options->GetRejectMessage());
                                }
                            }
                            else
                            {
                                spdlog::warn("Rejected Msg: Blacklist : {}", msg.GetLog().ToStdString());
                                _rejectedMessages.push_back(msg);
                                SendRejectMessage(msg, _options->GetRejectMessage());
                            }
                        }
                        else
                        {
                            spdlog::warn("Rejected Msg: Too many messages from number : {} : {} > {}", msg.GetLog().ToStdString(), GetMessagesReceivedFromPhone(msg._from), _options->GetMaximumMessagesPerPhone());
                            _rejectedMessages.push_back(msg);
                            //SendRejectMessage(msg, _options.GetRejectMessage()); //  - we dont want to do this
                        }
                    }
                    else
                    {
                        spdlog::warn("Rejected Msg: Phone Blacklist : {}", msg.GetLog().ToStdString());
                        _rejectedMessages.push_back(msg);
                        SendRejectMessage(msg, _options->GetRejectMessage());
                    }
                }
                else
                {
                    // we already have this message but dont log
                    spdlog::debug("Rejected Msg: Already in list : {}", msg.GetLog().ToStdString());
                }
            }
            else
            {
                spdlog::debug("Rejected Msg: Too old : {}. Age {} > Max Age {}", msg.GetLog().ToStdString(), msg.GetAgeMins(), maxAgeMins);
            }

            return added;
        }

        void ClearDisplayed()
        {
            std::lock_guard<std::recursive_mutex> lock(_threadLock);
            for (auto& it : _messages)
            {
                it._displayed = false;
            }
        }

        void AddTestMessages(wxArrayString msgs, bool suppressTimezoneAdjust = false)
        {
            for (auto m : msgs)
            {
                SMSMessage msg;
                msg._timestamp = wxDateTime::Now().MakeGMT() + (suppressTimezoneAdjust ? 0 : wxTimeSpan(0, _options->GetTimezoneAdjust()));
                msg._from = "TEST";
                msg._rawMessage = m;
                AddMessage(msg);
            }
        }
};

inline RetrieveThread::RetrieveThread(SMSService* service, uint32_t interval) : wxThread(wxTHREAD_JOINABLE)
{
    _service = service;
    _interval = interval;
    Run();
}

inline void* RetrieveThread::Entry()
{
    if (_service == nullptr)
    {
        spdlog::info("Retrieve thread started but service was null. Exiting.");
        return nullptr;
    }

    _running = true;
    spdlog::info("Retrieve thread for {} running.", _service->GetServiceName());
    bool first = true;

    while (!_stop)
    {
        if (first)
        {
            first = false;
        }
        else
        {
            wxDateTime next = wxDateTime::Now() + wxTimeSpan(0, 0, 0, _interval);
            spdlog::debug("Next message retrieval at {}.", next.FormatTime().ToStdString());

            while (!_stop && wxDateTime::Now() < next)
            {
                wxMilliSleep(100);
            }
        }

        if (!_stop)
        {
            // an exception escaping a thread ends the process, and this runs on whatever the SMS service sends
            try {
                _service->RetrieveMessages();
            } catch (const std::exception& e) {
                spdlog::error("Retrieving SMS messages failed: {}", e.what());
            } catch (...) {
                spdlog::error("Retrieving SMS messages failed.");
            }
        }
    }

    _running = false;
    return nullptr;
}

class TestService : public SMSService
{
public:

    TestService(SMSDaemonOptions* options) : SMSService(options) {}
    virtual ~TestService() { StopThread(); }
    virtual bool SendSMS(const std::string& number, const std::string& message) override { return true; }
    virtual std::string GetServiceName() const override { return "Test"; }
    virtual bool RetrieveMessages() override { return true; }
};
#endif
