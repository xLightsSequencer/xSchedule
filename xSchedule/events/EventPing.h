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

#include "EventBase.h"

#include <map>
#include <string>

// Whether a Ping event set to this controller is about the one with this address and name. The event holds the address.
// Events saved by older versions hold the text that was in the list: the name with what state the controller was in, or
// before 2020 the address followed by a description.
inline bool IsPingEventFor(const std::string& setTo, const std::string& address, const std::string& name)
{
    if (!address.empty()) {
        if (setTo == address) return true;
        // a host name without a dot could be the start of another controller's name
        if (address.find('.') != std::string::npos && setTo.starts_with(address + " ")) return true;
    }
    if (name.empty() || !setTo.starts_with(name)) return false;
    const std::string state = setTo.substr(name.size());
    return state == "" || state == " (Inactive)" || state == " (Down)" || state == " (Inactive) (Down)";
}

class EventPing: public EventBase
{
    int _failures;
    std::string _ip;
    std::map<std::string, int> _count;
    bool _onceOnly;

	public:
        EventPing();
		EventPing(wxXmlNode* node);
		virtual ~EventPing() {}
		virtual wxXmlNode* Save() override;
		virtual std::string GetType() const override { return "Ping"; }
        void SetFailures(int failures) { if (_failures != failures) { _failures = failures; _changeCount++; } }
        int GetFailures() const { return _failures; }
        void SetIP(std::string ip) { if (_ip != ip) { _ip = ip; _changeCount++; } }
        std::string GetIP() const { return _ip; }
        void SetOnceOnly(bool onceOnly) { if (_onceOnly != onceOnly) { _onceOnly = onceOnly; _changeCount++; } }
        bool GetOnceOnly() const { return _onceOnly; }
        virtual void Process(bool success, const std::string& ip, const std::string& name, ScheduleManager* scheduleManager) override;
        static std::string GetParmToolTip();
};

