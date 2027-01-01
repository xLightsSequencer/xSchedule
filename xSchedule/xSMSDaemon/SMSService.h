#ifndef SMSSERVICE_H
#define SMSSERVICE_H

#include <algorithm>
#include <iterator>
#include <vector>
#include <atomic>
#include <mutex>

#include <wx/uri.h>

#include "SMSMessage.h"
#include "SMSDaemonOptions.h"
#include "MagicWord.h"
#include "SMSHandled.h"
#include "SMSReplyQueue.h"
#include "SMSText.h"

class SMSService;

class RetrieveThread : public wxThread
{
    SMSService* _service;
    std::atomic_bool _stop = {false};
    std::atomic_bool _running = {false};
    std::atomic<uint32_t> _interval = {30000};

public:
    RetrieveThread(SMSService* service, uint32_t interval);
    virtual ~RetrieveThread() {};
    bool IsOk() const { return _running; }
    virtual void* Entry() override;
    void Stop() { _stop = true; }
    void SetInterval(uint32_t interval) { _interval = interval; } // also for the wait that is going on
};

class SMSService
{
    // _threadLock guards _messages, _earlierMessages and _lastRetrieved, which the UI and web handlers use; it is never
    // held across a network call. _addLock serialises AddMessage (which filters and censors over the network) and guards
    // _rejectedMessages, _countedMessages and _handled, which only AddMessage and SaveHandled use. Order: _addLock first.
    std::recursive_mutex _threadLock;
    std::recursive_mutex _addLock;
    RetrieveThread* _thread = nullptr;
    std::vector<SMSMessage> _messages;
    std::vector<SMSMessage> _earlierMessages; // taken off the list, but they can be retrieved again
    std::vector<SMSMessage> _rejectedMessages;
    SMSHandled _handled; // also before a restart
    bool _profanityServiceIsDown = false;
    std::atomic_bool _stopping = { false };
    wxDateTime _lastRetrieved = wxInvalidDateTime;
    std::map<std::string, std::vector<SMSMessage>> _countedMessages; // by phone, for the maximum per phone
    SMSReplyQueue _replies{ [this](const SMSMessage& to, const std::string& reply) {
        // again, as it can have waited for the ones before it
        if (!IsRecentEnoughForResponse(to)) {
            spdlog::info("Reply not sent, the message is too old by now: {}", to.GetLog().ToStdString());
            SetAnswered(to, false);
            return;
        }
        // a reply that isn't sent, for example because the options are wrong, can be sent after Ok in Options
        try {
            if (!SendSMS(to._from, reply)) {
                spdlog::warn("Reply not sent: {}", to.GetLog().ToStdString());
                SetAnswered(to, false);
            }
        } catch (...) {
            SetAnswered(to, false);
            throw;
        }
    } };

    bool IsRecentEnoughForResponse(const SMSMessage& msg) const
    {
        const int maxAgeMins = _options->GetMaxMsgAgeMinsForResponse();
        return maxAgeMins == 0 || msg.GetAgeMins() < maxAgeMins;
    }

    // takes messages off the list and remembers what happened to them; _threadLock must be held
    template <typename F>
    void TakeOffTheList(F which)
    {
        const auto off = std::stable_partition(_messages.begin(), _messages.end(), [&which](const SMSMessage& m) { return !which(m); });
        // test messages are never retrieved again
        std::copy_if(off, _messages.end(), std::back_inserter(_earlierMessages), [](const SMSMessage& m) { return m._from != "TEST"; });
        _messages.erase(off, _messages.end());
    }

    // what is remembered of a message that is retrieved again, if anything; _threadLock must be held
    std::vector<SMSMessage>::iterator FindEarlier(const SMSMessage& msg)
    {
        return std::find_if(_earlierMessages.begin(), _earlierMessages.end(), [&msg](const SMSMessage& m) { return m == msg; });
    }

    void SetAnswered(const SMSMessage& msg, bool answered)
    {
        std::lock_guard<std::recursive_mutex> lock(_threadLock);
        for (auto* messages : { &_messages, &_earlierMessages })
        {
            for (auto& it : *messages)
            {
                if (it == msg) it._answered = answered;
            }
        }
    }

    protected:

    SMSDaemonOptions* _options;

    // Whether a message is one of the first max processed from its phone (0 is no limit). It is remembered, also without
    // a limit, as there can be one later: a message can be retrieved again, for example after a change of options, and
    // isn't one more then. An empty one doesn't count, nor do test messages, which are never retrieved again.
    bool IsWithinMaximumPerPhone(int max, const SMSMessage& msg)
    {
        if (msg._from == "TEST") return true;
        auto& counted = _countedMessages[msg._from];
        const auto it = std::find(counted.begin(), counted.end(), msg);
        if (it != counted.end()) return max == 0 || it - counted.begin() < max; // the limit can be lower now
        if (max != 0 && counted.size() >= (size_t)max) return false;
        if (msg._rawMessage != "") counted.push_back(msg);
        return true;
    }

    bool IsCounted(const SMSMessage& msg)
    {
        const auto& counted = _countedMessages[msg._from];
        return std::find(counted.begin(), counted.end(), msg) != counted.end();
    }

    // The services make their web calls through these, so that a test can answer in place of the service.
    // quiet: the address has a password in it and must not be logged
    virtual std::string WebGet(const std::string& url, const std::string& user, const std::string& password, bool quiet)
    {
        return CurlManager::HTTPSGet(url, user, password, 10, {}, nullptr, quiet);
    }
    virtual std::string WebPostForm(const std::string& url, const std::vector<CurlManager::Var>& vars, const std::string& user, const std::string& password)
    {
        return CurlManager::HTTPSPost(url, vars, user, password);
    }
    virtual std::string WebPostJSON(const std::string& url, const std::string& body, const std::string& user, const std::string& password, int& responseCode)
    {
        return CurlManager::HTTPSPost(url, body, user, password, "JSON", 10, {}, &responseCode);
    }

    public:

        // The retrieve thread and the replies call virtual functions, so the thread is started by Start() once the
        // derived service is fully built, and each derived service stops both in its own destructor.
        SMSService(SMSDaemonOptions* options) : _handled(options->GetShowDir()), _options(options)
        {
        }
        virtual ~SMSService()
        {
            StopThread();
        }
        uint32_t GetRetrieveIntervalMS() const { return _options->GetRetrieveInterval() * 1000; }
        void Start()
        {
            StartThread(GetRetrieveIntervalMS());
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
            _stopping = false;
            _thread = new RetrieveThread(this, interval);
        }
        void StopThread()
        {
            _replies.RequestStop();
            _stopping = true;
            if (_thread != nullptr)
            {
                _thread->Stop();
                _thread->Wait(wxTHREAD_WAIT_BLOCK);
                delete _thread;
                _thread = nullptr;
            }
            std::vector<SMSMessage> notSent;
            const size_t dropped = _replies.Stop(&notSent);
            if (dropped > 0)
            {
                spdlog::warn("Stopped with {} SMS replies still to be sent. They are not sent.", dropped);
            }
            {
                // so that they are after a restart
                std::lock_guard<std::recursive_mutex> addLock(_addLock);
                for (const auto& msg : notSent)
                {
                    SetAnswered(msg, false);
                    std::erase(_rejectedMessages, msg);
                    _handled.Set(msg, false);
                }
            }
            SaveHandled();
        }
        // Remembers in the show folder what happened to the messages. Called on the retrieve thread, and once that has
        // stopped.
        void SaveHandled()
        {
            std::lock_guard<std::recursive_mutex> addLock(_addLock);
            {
                std::lock_guard<std::recursive_mutex> lock(_threadLock);
                for (const auto* messages : { &_earlierMessages, &_messages })
                {
                    for (const auto& it : *messages) _handled.Set(it, false);
                }
            }
            for (const auto& it : _rejectedMessages) _handled.Set(it, true, IsCounted(it));
            // as long as AddMessage remembers them
            if (const int maxAgeMins = _options->GetMaxMessageAge(); maxAgeMins != 0)
            {
                _handled.Prune(wxDateTime::Now().MakeGMT() - wxTimeSpan::Minutes(maxAgeMins + _options->GetTimezoneAdjust() + 2 * 780));
            }
            _handled.Save();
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
            TakeOffTheList([maxAgeMins](const SMSMessage& x) { return maxAgeMins != 0 && x.GetAgeMins() >= maxAgeMins; });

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
            // the messages that aren't too old are retrieved again, except test messages
            TakeOffTheList([](const SMSMessage&) { return true; });
            if (_thread != nullptr)
            {
                _thread->SetInterval(GetRetrieveIntervalMS());
            }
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
        virtual std::string AskProfanityService(const std::string& url) { return CurlManager::HTTPSGet(url); }
        // Adds the messages in a service's answer. read(entry, msg) returns false for one that isn't from a visitor.
        // Returns true if there was a new one.
        template <typename F>
        bool AddMessages(const nlohmann::json& entries, F read)
        {
            bool added = false;
            bool noAnswer = false; // from the profanity service
            for (const auto& entry : entries)
            {
                if (_stopping) break; // adding one can wait for the profanity service
                // one that can't be read, for example with null as its text, doesn't hold up the others
                try {
                    SMSMessage msg;
                    if (read(entry, msg) && AddMessage(msg, &noAnswer)) added = true;
                } catch (const std::exception& e) {
                    spdlog::debug("A message can't be read: {}", e.what());
                }
            }
            return added;
        }
        void SendSuccessMessage(const SMSMessage& msg, const wxString& successMessage)
        {
            // one reply for each message, also when it is retrieved again
            if (!msg._answered && successMessage != "" && IsRecentEnoughForResponse(msg))
            {
                SetAnswered(msg, true); // first, as sending it can fail at once
                _replies.Add(msg, successMessage);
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
            if (!msg._answered && rejectMessage != "" && IsRecentEnoughForResponse(msg))
            {
                _replies.Add(msg, rejectMessage);
            }
        }
        // noAnswer: whether the profanity service couldn't be reached for one of the messages before this one. Then it isn't
        // asked again, as each time can take 10 seconds.
        bool AddMessage(SMSMessage& msg, bool* noAnswer = nullptr)
        {
            std::lock_guard<std::recursive_mutex> addLock(_addLock);
            bool added = false;

            msg._receivedMessage = msg._rawMessage;
            msg._rawMessage = SMSMessage::WithoutCommas(msg._rawMessage);

            int maxAgeMins = _options->GetMaxMessageAge();

            // Rejected messages are remembered so they aren't processed again. Past the maximum age they would be
            // ignored anyway, so drop them rather than letting the list grow for the whole season. Not at once: a
            // higher Timezone Adjust (-780 to 780 minutes) would make them young enough again.
            if (maxAgeMins != 0)
            {
                const int adjustMins = _options->GetTimezoneAdjust();
                const auto isOld = [maxAgeMins, adjustMins](const SMSMessage& m) { return m.GetAgeMins(adjustMins) >= maxAgeMins + 2 * 780; };
                std::erase_if(_rejectedMessages, isOld);
                {
                    std::lock_guard<std::recursive_mutex> lock(_threadLock);
                    std::erase_if(_earlierMessages, isOld);
                }
                // with a maximum per phone the old ones go on counting
                if (_options->GetMaximumMessagesPerPhone() == 0)
                {
                    for (auto it = _countedMessages.begin(); it != _countedMessages.end();)
                    {
                        std::erase_if(it->second, isOld);
                        it = it->second.empty() ? _countedMessages.erase(it) : std::next(it);
                    }
                }
            }

            // Only add if not too old
            if (maxAgeMins == 0 || msg.GetAgeMins() < maxAgeMins)
            {
                // Only add if not already there
                bool found = false;
                {
                    std::lock_guard<std::recursive_mutex> lock(_threadLock);
                    for (auto& it : _messages)
                    {
                        if (it == msg)
                        {
                            it.AdjustTime(msg._timeAdjustMins - it._timeAdjustMins); // the setting can have changed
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
                const SMSHandled::State* const handled = _handled.Find(msg);
                if (handled != nullptr && handled->done)
                {
                    found = true;
                    // it goes on counting after a restart, but not if it was over the maximum or from a blacklisted phone
                    if (handled->counted) IsWithinMaximumPerPhone(_options->GetMaximumMessagesPerPhone(), msg);
                }
                if (!found)
                {
                    {
                        std::lock_guard<std::recursive_mutex> lock(_threadLock);
                        const auto earlier = FindEarlier(msg);
                        if (earlier != _earlierMessages.end())
                        {
                            msg.ContinueFrom(*earlier);
                        }
                        else if (handled != nullptr) // before a restart
                        {
                            msg._displayCount = handled->displayCount;
                            msg._moderatedOk = handled->moderatedOk;
                            msg._moderatedOkCount = handled->moderatedOkCount;
                            msg._answered = handled->answered;
                        }
                    }

                    if (!_options->GetUsePhoneBlacklist() || msg.PassesPhoneBlacklist())
                    {
                        const int maxPerPhone = _options->GetMaximumMessagesPerPhone();
                        if (IsWithinMaximumPerPhone(maxPerPhone, msg))
                        {
                            if (!_options->GetUseLocalBlacklist() || msg.PassesBlacklist())
                            {
                                if (!_options->GetUseLocalWhitelist() || msg.PassesWhitelist())
                                {
                                    // a picture without text has nothing to check
                                    if (_options->GetUsePurgoMalum() && msg._rawMessage.find_first_not_of(" \t\r\n") != std::string::npos)
                                    {
                                        if (noAnswer != nullptr && *noAnswer) return false; // as below
                                        const bool reject = _options->GetRejectProfanity();
                                        const std::string answer = AskProfanityService(msg.GetCensorURL(reject));
                                        if (noAnswer != nullptr) *noAnswer = answer.empty();
                                        const bool checked = msg.Censor(reject, answer);
                                        if (_profanityServiceIsDown == checked)
                                        {
                                            _profanityServiceIsDown = !checked;
                                            if (checked) spdlog::info("The profanity service answers again.");
                                            else spdlog::warn("The profanity service gives no answer. New messages wait until it does.");
                                        }
                                        if (!checked) return false; // it is checked when it is retrieved again
                                    }
                                    else
                                    {
                                        msg._message = msg._rawMessage;
                                    }

                                    if (msg._message != "")
                                    {
                                        const int maxMessageLen = _options->GetMaxMessageLength();
                                        const std::string cut = maxMessageLen == 0 ? msg._message : SMSText::Cut(msg._message, maxMessageLen);
                                        if (!_options->GetIgnoreOversizedMessages())
                                        {
                                            msg._message = cut;
                                        }

                                        // messages have to be under the max
                                        if (msg._message == cut)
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
                                                    msg._message = SMSMessage::InCapitals(msg._message);
                                                }

                                                if (Contains(msg._message, "!!u!!") || Contains(msg._message, "!!U!!"))
                                                {
                                                    auto s = msg._message;
                                                    Replace(s, "!!u!!", "\\u");
                                                    Replace(s, "!!U!!", "\\u");
                                                    std::wstring w;
                                                    std::string utf;
                                                    int state = 0;
                                                    for (const wchar_t c : SMSText::ToWide(s))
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
                                                            utf += (char)c;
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

                                                const auto magicWord = _options->FindMagicWord(msg);
                                                if (magicWord) {
                                                    magicWord->Fire();
                                                    spdlog::info("Magic Msg: {}", msg.GetLog().ToStdString());
                                                    _rejectedMessages.push_back(msg);
                                                } else {
                                                    {
                                                        std::lock_guard<std::recursive_mutex> lock(_threadLock);
                                                        // again, as its reply can have failed in the meantime
                                                        const auto earlier = FindEarlier(msg);
                                                        if (earlier != _earlierMessages.end())
                                                        {
                                                            msg.ContinueFrom(*earlier);
                                                            _earlierMessages.erase(earlier);
                                                        }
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
                                            _rejectedMessages.push_back(msg);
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
                        else if (IsCounted(msg))
                        {
                            // not in _rejectedMessages: it comes back when the limit is raised again
                            spdlog::debug("Rejected Msg: Over the lower limit of {} : {}", maxPerPhone, msg.GetLog().ToStdString());
                        }
                        else
                        {
                            spdlog::warn("Rejected Msg: Too many messages from number : {} : more than {}", msg.GetLog().ToStdString(), maxPerPhone);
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
                msg._timestamp = wxDateTime::Now().MakeGMT();
                if (!suppressTimezoneAdjust) msg.AdjustTime(_options->GetTimezoneAdjust());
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
            // the interval can change while this waits
            const wxDateTime last = wxDateTime::Now();
            spdlog::debug("Next message retrieval at {}.", (last + wxTimeSpan(0, 0, 0, _interval.load())).FormatTime().ToStdString());

            while (!_stop && wxDateTime::Now() < last + wxTimeSpan(0, 0, 0, _interval.load()))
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
            _service->SaveHandled();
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
