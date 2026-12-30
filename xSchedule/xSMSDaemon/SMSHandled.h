#pragma once

/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include <algorithm>
#include <cstdint>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <wx/file.h>
#include <wx/filename.h>
#include <wx/log.h>

#include <nlohmann/json.hpp>

#include <log.h>

#include "SMSMessage.h"

// What happened to the messages, kept in a file in the show folder: the SMS service gives the same messages again after
// a restart. The file holds no phone numbers or texts, only when a message was sent and a number worked out from it.
class SMSHandled
{
public:
    struct State {
        std::string sent; // as the service gave it
        bool done = false; // rejected, or a magic word
        bool counted = false; // for the maximum per phone; only kept for one that is done
        bool answered = false;
        bool moderatedOk = false;
        int moderatedOkCount = 0;
        int displayCount = 0;
    };

    // "" for no file
    explicit SMSHandled(const std::string& showDir)
    {
        if (showDir.empty()) return;
        _file = wxFileName(showDir, "xSMSDaemon_handled.json").GetFullPath().ToStdString();
        if (!wxFileExists(_file)) return;

        std::ifstream in(_file, std::ios::binary);
        std::stringstream text;
        text << in.rdbuf();
        _saved = text.str();
        try {
            const auto root = nlohmann::json::parse(_saved);
            for (const auto& [key, m] : root.at("messages").items()) {
                State state;
                state.sent = m.at("sent").get<std::string>();
                state.done = m.value("done", false);
                state.counted = m.value("counted", false);
                state.answered = m.value("answered", false);
                state.moderatedOk = m.value("moderatedok", false);
                state.moderatedOkCount = m.value("moderatedokcount", 0);
                state.displayCount = m.value("displayed", 0);
                _states[key] = state;
            }
        } catch (const std::exception& e) {
            spdlog::error("{} can't be read: {}", _file, e.what());
        }
    }

    const State* Find(const SMSMessage& msg) const
    {
        const auto it = _states.find(GetKey(msg));
        return it == _states.end() ? nullptr : &it->second;
    }

    void Set(const SMSMessage& msg, bool done, bool counted = false)
    {
        // test messages are never retrieved again
        if (_file.empty() || msg._from == "TEST" || !msg._timestamp.IsValid()) return;
        State state{ GetSent(msg), done, counted, msg._answered, msg._moderatedOk, msg._moderatedOkCount, msg._displayCount };
        if (state.done || state.answered || state.moderatedOkCount != 0 || state.displayCount != 0) {
            _states[GetKey(msg)] = state;
        } else {
            _states.erase(GetKey(msg));
        }
    }

    // forgets the messages that were sent before that
    void Prune(const wxDateTime& oldest)
    {
        const std::string sent = oldest.FormatISOCombined().ToStdString();
        std::erase_if(_states, [&sent](const auto& it) { return it.second.sent < sent; });
    }

    // writes the file if something changed
    void Save()
    {
        if (_file.empty() || (_states.empty() && _saved.empty())) return;

        // without a maximum age nothing is pruned, but a service only gives its newest messages again
        constexpr size_t MOST = 2000;
        if (_states.size() > MOST) {
            std::vector<std::string> sent;
            for (const auto& it : _states) sent.push_back(it.second.sent);
            std::nth_element(sent.begin(), sent.end() - MOST, sent.end());
            const std::string oldest = *(sent.end() - MOST);
            std::erase_if(_states, [&oldest](const auto& it) { return it.second.sent < oldest; });
        }

        nlohmann::json messages = nlohmann::json::object();
        for (const auto& [key, state] : _states) {
            auto& m = messages[key];
            m["sent"] = state.sent;
            if (state.done) m["done"] = true;
            if (state.counted) m["counted"] = true;
            if (state.answered) m["answered"] = true;
            if (state.moderatedOk) m["moderatedok"] = true;
            if (state.moderatedOkCount != 0) m["moderatedokcount"] = state.moderatedOkCount;
            if (state.displayCount != 0) m["displayed"] = state.displayCount;
        }
        nlohmann::json root;
        root["messages"] = messages;
        const std::string text = root.dump(1);
        if (text == _saved) return;
        _saved = text; // also when it can't be written: it is tried again with the next change

        wxLogNull quiet; // or wxWidgets shows a message box
        wxTempFile file(_file); // so that a crash leaves the old one or the new one, not half of it
        if (!file.IsOpened() || !file.Write(text.data(), text.size()) || !file.Commit()) {
            spdlog::error("{} can't be written. After a restart visitors can get their answer again.", _file);
        }
    }

private:
    static std::string GetSent(const SMSMessage& msg) { return msg.GetSentTime().FormatISOCombined().ToStdString(); }

    static std::string GetKey(const SMSMessage& msg)
    {
        if (!msg._timestamp.IsValid()) return "";
        // FNV-1a. Not std::hash: that can give other numbers in another version.
        uint64_t hash = 0xcbf29ce484222325;
        for (const unsigned char c : GetSent(msg) + "\n" + msg._from + "\n" + msg._rawMessage) {
            hash = (hash ^ c) * 0x100000001b3;
        }
        return wxString::Format("%016llx", (unsigned long long)hash).ToStdString();
    }

    std::string _file;
    std::string _saved; // what is in the file
    std::map<std::string, State> _states;
};
