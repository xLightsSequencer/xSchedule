/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include <wx/xml/xml.h>
#include <wx/notebook.h>
#include <wx/socket.h>

#include "PlayListItemMQTT.h"
#include "PlayListItemMQTTPanel.h"
#include "../xScheduleMain.h"
#include "../ScheduleManager.h"
#include "../MQTTClientId.h"
#include "../MQTTPacket.h"
#include "../xlights/src-core/utils/UtilFunctions.h"
#include "../xlights/src-ui-wx/shared/utils/wxUtilities.h"
#include "../Diagnostics.h"

#include <log.h>

class MQTTThread : public wxThread
{
    std::string _brokerIP;
    int _port;
    std::string _username;
    std::string _password;
    std::string _clientId;
    bool _cleanSession; // the broker forgets the client when it disconnects
    std::string _topic;
    std::string _data;

public:
    MQTTThread(const std::string& brokerIP, int port, const std::string& clientId, const std::string& username, const std::string& password, const std::string& topic, const std::string& data) :
        _brokerIP(brokerIP), _port(port), _username(username), _password(password), _clientId(MQTTConnectionClientId(clientId)), _cleanSession(_clientId != clientId), _topic(topic), _data(data) { }

    virtual void* Entry() override
    {
        Diagnostics::ThreadName threadName("MQTT item");
        spdlog::debug("PlayListMQTT in thread.");

        wxSocketClient client(wxSOCKET_BLOCK);
        wxIPV4address addr;
        addr.Hostname(_brokerIP);
        addr.Service(_port);

        spdlog::debug("PlayListMQTT Connecting to broker {}:{}.", _brokerIP, _port);
        if (client.Connect(addr, false) || client.WaitOnConnect(0, 500))
        {
            spdlog::debug("    PlayListMQTT Connected to MQTT Broker.");
            std::vector<uint8_t> packet = MQTTPacketBuilder::MakeConnect(_clientId, _username, _password, 30, _cleanSession);

            spdlog::debug("    PlayListMQTT Sending connect packet.");
            client.Write(packet.data(), packet.size());
            uint8_t buffer[1500];
            memset(buffer, 0x00, sizeof(buffer));
            client.WaitForRead(0, 500);
            client.Read(buffer, sizeof(buffer));
            if (client.GetLastIOReadSize() > 0)
            {
                spdlog::debug("    PlayListMQTT Response received.");
                if ((buffer[0] & 0xF0) >> 4 == 2)
                {
                    spdlog::debug("    PlayListMQTT Connected ok.");
                    std::vector<uint8_t> data = PlayListItemMQTT::PrepareData(_data);
                    if (data.size() > PlayListItemMQTT::MAX_MQTT_PAYLOAD) {
                        spdlog::warn("PlayListMQTT data truncated to {} bytes.", PlayListItemMQTT::MAX_MQTT_PAYLOAD);
                        data.resize(PlayListItemMQTT::MAX_MQTT_PAYLOAD);
                    }

                    std::vector<uint8_t> body;
                    MQTTPacketBuilder::AppendString(body, _topic);
                    body.insert(body.end(), data.begin(), data.end());
                    packet = MQTTPacketBuilder::MakePacket(0x30, body); // publish
                    client.Write(packet.data(), packet.size());
                    spdlog::info("PlayListMQTT MQTT Sent.");
                    client.WaitForRead(0, 500);
                    client.Read(buffer, sizeof(buffer));
                }
                else
                {
                    spdlog::error("PlayListMQTT Illegal response from MQTT broker for connect.");
                }
            }
            else
            {
                spdlog::error("PlayListMQTT No response from MQTT broker for connect.");
            }
            spdlog::debug("    PlayListMQTT Disconnecting from MQTT Broker.");
            client.Close();
        }
        else
        {
            spdlog::error("PlayListMQTT Unable to connect to MQTT broker.");
        }

        spdlog::debug("PlayListMQTT thread done");

        return nullptr;
    }
};

PlayListItemMQTT::PlayListItemMQTT(wxXmlNode* node) : PlayListItem(node)
{
    PlayListItemMQTT::Load(node);
}

void PlayListItemMQTT::Load(wxXmlNode* node)
{
    PlayListItem::Load(node);
    _brokerIP = node->GetAttribute("IP", "");
    _topic = node->GetAttribute("Topic", "");
    _port = wxAtoi(node->GetAttribute("Port", ""));
    _data = UnXmlSafe(node->GetAttribute("Data", ""));
    _username = node->GetAttribute("Username", "");
    _password = node->GetAttribute("Password", "");
    _clientId = node->GetAttribute("ClientId", "");
    if (_clientId == "") SetDefaultClientId();
}

PlayListItemMQTT::PlayListItemMQTT() : PlayListItem()
{
    _type = "PLIMQTT";
}

PlayListItem* PlayListItemMQTT::Copy(const bool isClone) const
{
    PlayListItemMQTT* res = new PlayListItemMQTT();

	res->_brokerIP = _brokerIP;
    res->_topic = _topic;
    res->_data = _data;
    res->_port = _port;
    res->_username = _username;
    res->_password = _password;
    res->_clientId = _clientId;
    res->_started = false;
    PlayListItem::Copy(res, isClone);

    return res;
}

wxXmlNode* PlayListItemMQTT::Save()
{
    wxXmlNode * node = new wxXmlNode(nullptr, wxXML_ELEMENT_NODE, GetType());

    node->AddAttribute("Topic", _topic);
    node->AddAttribute("IP", _brokerIP);
    node->AddAttribute("Data", XmlSafe(_data));
    node->AddAttribute("Username", _username);
    node->AddAttribute("Password", _password);
    node->AddAttribute("ClientId", _clientId);
    node->AddAttribute("Port", wxString::Format("%d", _port));

    PlayListItem::Save(node);

    return node;
}

std::string PlayListItemMQTT::GetTitle() const
{
    return "MQTT";
}

void PlayListItemMQTT::Configure(wxNotebook* notebook)
{
    notebook->AddPage(new PlayListItemMQTTPanel(notebook, this), GetTitle(), true);
}

std::string PlayListItemMQTT::GetNameNoTime() const
{
    if (_name != "") return _name;

    return "MQTT";
}

std::string PlayListItemMQTT::GetTooltip()
{
    return "Use \\xAA to enter binary values where AA is a hexadecimal value.\n\n" + GetTagHint();
}

std::vector<uint8_t> PlayListItemMQTT::PrepareData(const std::string& s)
{
    return DecodeEscapedData(s);
}

int PlayListItemMQTT::DecodeInt(uint8_t* pb, int& oldindex)
{
    int index = 0;
    int multiplier = 1;
    int value = 0;
    [[maybe_unused]] uint8_t enc = 0;

    do
    {
        enc = pb[index++];
        value += (enc & 127) * multiplier;
        multiplier *= 128;
    } while ((enc & 128) != 0 && index < 4); // MQTT lengths are at most 4 bytes

    oldindex += index;

    return value;
}

std::string PlayListItemMQTT::DecodeString(uint8_t* pb, int& oldindex)
{
    std::string value = "";
    [[maybe_unused]] uint8_t enc = 0;

    int stringlen = ((int)pb[0] << 8) + pb[1];
    int index = 2;

    for (int i = 0; i < stringlen; i++)
    {
        value += pb[index++];
    }

    oldindex += index;
    return value;
}

void PlayListItemMQTT::Frame(uint8_t* buffer, size_t size, size_t ms, size_t framems, bool outputframe)
{
    if (ms >= _delay && !_started)
    {
        _started = true;

        std::string topic = ReplaceTags(_topic);
        wxString working = ReplaceTags(_data);

        spdlog::info("Sending MQTT Event to {}:{} {}", _brokerIP, _port, _topic);

        MQTTThread* thread = new MQTTThread(_brokerIP, _port, _clientId, _username, _password, topic, working);
        thread->Run();
        wxMicroSleep(1); // encourage the thread to run
    }
}

void PlayListItemMQTT::Start(long stepLengthMS)
{
    PlayListItem::Start(stepLengthMS);
    _started = false;
}

void PlayListItemMQTT::SetClientId(const std::string& clientId)
{
    if (clientId == "") {
        ++_changeCount;
        SetDefaultClientId();
    }
    else
    {
        if (_clientId != clientId) { 
            _clientId = clientId; 
            ++_changeCount; 
        } 
    }
}
