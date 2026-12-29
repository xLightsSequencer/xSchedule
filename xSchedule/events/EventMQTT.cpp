/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "EventMQTT.h"
#include <wx/xml/xml.h>
#include <log.h>
#include "../MQTTPacket.h"
#include "../ScheduleManager.h"
#include "../Diagnostics.h"

EventMQTT::EventMQTT() : EventBase()
{
    _topic = "/xSchedule/Event";
    _ip = "127.0.0.1";
    _port = 1883;
    SetDefaultClientId();
}

EventMQTT::EventMQTT(wxXmlNode* node) : EventBase(node)
{
    _topic = node->GetAttribute("Topic", "/xSchedule/Event").ToStdString();
    _ip = node->GetAttribute("IP", "127.0.0.1").ToStdString();
    _username = node->GetAttribute("Username", "").ToStdString();
    _password = node->GetAttribute("Password", "").ToStdString();
    _clientId = node->GetAttribute("ClientId", "").ToStdString();
    _port = wxAtoi(node->GetAttribute("Port", "1883"));

    if (_clientId == "") SetDefaultClientId();
}

wxXmlNode* EventMQTT::Save()
{
    wxXmlNode* en = new wxXmlNode(nullptr, wxXML_ELEMENT_NODE, "EventMQTT");
    en->AddAttribute("Topic", _topic);
    en->AddAttribute("IP", _ip);
    en->AddAttribute("Username", _username);
    en->AddAttribute("Password", _password);
    en->AddAttribute("ClientId", _clientId);
    en->AddAttribute("Port", wxString::Format("%d", _port));
    EventBase::Save(en);
    return en;
}

void EventMQTT::Process(const std::string& topic, const std::string& data, ScheduleManager* scheduleManager)
{
    if (!MQTTTopicMatches(_topic, topic)) return;

    wxString p1 = _parm1;
    wxString p2 = _parm2;
    wxString p3 = _parm3;

    auto split = wxSplit(data, ',');

    p1.Replace("%DATA%", data);
    if (split.size() > 0)
    {
        p1.Replace("%DATA1%", split[0]);
        if (split.size() > 1)
        {
            p1.Replace("%DATA2%", split[1]);
            if (split.size() > 2)
            {
                p1.Replace("%DATA3%", split[2]);
            }
        }
    }

    p2.Replace("%DATA%", data);
    if (split.size() > 0)
    {
        p2.Replace("%DATA1%", split[0]);
        if (split.size() > 1)
        {
            p2.Replace("%DATA2%", split[1]);
            if (split.size() > 2)
            {
                p2.Replace("%DATA3%", split[2]);
            }
        }
    }

    p3.Replace("%DATA%", data);
    if (split.size() > 0)
    {
        p3.Replace("%DATA1%", split[0]);
        if (split.size() > 1)
        {
            p3.Replace("%DATA2%", split[1]);
            if (split.size() > 2)
            {
                p3.Replace("%DATA3%", split[2]);
            }
        }
    }

    const std::string parameters = scheduleManager->GetCommandManager()->JoinParameters(_command, p1.ToStdString(), p2.ToStdString(), p3.ToStdString());

    spdlog::debug("Event fired {}:{} -> {}:{}", GetType(), GetName(), _command.c_str(), parameters);

    size_t rate = 0;
    wxString msg;
    Diagnostics::CommandSource source("event " + GetType() + ":" + GetName());
    scheduleManager->Action(_command, parameters, "", nullptr, nullptr, nullptr, rate, msg);
    spdlog::debug("    Event processed.");
}

std::string EventMQTT::GetParmToolTip()
{
    return "Available:\n\n   %DATA% - entire payload\n   %DATA1% - payload first CSV value\n   %DATA2% - payload second CSV value\n   %DATA3% - payload third CSV value\n";
}

void EventMQTT::SetClientId(std::string clientId)
{
    if (clientId == "") {
        _changeCount++;
        SetDefaultClientId();
    }
    else
    {
        if (_clientId != clientId) {
            _clientId = clientId;
            _changeCount++;
        }
    }
}
