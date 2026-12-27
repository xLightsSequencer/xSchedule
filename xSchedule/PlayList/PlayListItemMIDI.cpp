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

#include "PlayListItemMIDI.h"
#include "PlayListItemMIDIPanel.h"
#include "../xlights/src-core/utils/UtilFunctions.h"
#include "../xlights/src-ui-wx/shared/utils/wxUtilities.h"

#include <log.h>
#include "../wxMIDI/src/wxMidi.h"
#include "../MIDIDeviceName.h"

PlayListItemMIDI::PlayListItemMIDI(wxXmlNode* node) : PlayListItem(node)
{
    _started = false;
    _device = "";
    _status = "0x9n - Note On";
    _channel = "0x00";
    _data1 = "0x00";
    _data2 = "0x00";
    PlayListItemMIDI::Load(node);
}

void PlayListItemMIDI::Load(wxXmlNode* node)
{
    PlayListItem::Load(node);
    _device = node->GetAttribute("Device", "");
    _status = node->GetAttribute("Status", "0x9n - Note On");
    _channel = node->GetAttribute("Channel", "0x00");
    _data1 = node->GetAttribute("Data1", "0x00");
    _data2 = node->GetAttribute("Data2", "0x00");
}

PlayListItemMIDI::PlayListItemMIDI() : PlayListItem()
{
    _type = "PLIMIDI";
    _started = false;
    _device = "";
    _status = "0x9n - Note On";
    _channel = "0x00";
    _data1 = "0x00";
    _data2 = "0x00";
}

PlayListItem* PlayListItemMIDI::Copy(const bool isClone) const
{
    PlayListItemMIDI* res = new PlayListItemMIDI();
    res->_device = _device;
    res->_status = _status;
    res->_channel = _channel;
    res->_data1 = _data1;
    res->_data2 = _data2;
    res->_started = false;
    PlayListItem::Copy(res, isClone);

    return res;
}

wxXmlNode* PlayListItemMIDI::Save()
{
    wxXmlNode * node = new wxXmlNode(nullptr, wxXML_ELEMENT_NODE, GetType());

    node->AddAttribute("Device", _device);
    node->AddAttribute("Status", _status);
    node->AddAttribute("Channel", _channel);
    node->AddAttribute("Data1", _data1);
    node->AddAttribute("Data2", _data2);

    PlayListItem::Save(node);

    return node;
}

std::string PlayListItemMIDI::GetTitle() const
{
    return "MIDI";
}

void PlayListItemMIDI::Configure(wxNotebook* notebook)
{
    notebook->AddPage(new PlayListItemMIDIPanel(notebook, this), GetTitle(), true);
}

std::string PlayListItemMIDI::GetNameNoTime() const
{
    if (_name != "") return _name;

    return _device;
}

void PlayListItemMIDI::Frame(uint8_t* buffer, size_t size, size_t ms, size_t framems, bool outputframe)
{
	if (ms >= _delay && !_started)
	{
		_started = true;

		// Not a device with another name when this one is unplugged: it would get a message that isn't for it. An
		// item saved without a device uses the first one, as it always has.
		wxMidiOutDevice inUse(0); // while a device exists the MIDI timecode thread doesn't renumber them (Rescan)
		int id = _device.empty() ? 0 : FindMIDIDevice(_device, GetDevices());
		if (id < 0)
		{
			spdlog::error("PlayListItemMIDI MIDI device {} is not available.", _device);
			return;
		}

		auto midi = new wxMidiOutDevice(id);
		if (midi->IsOutputPort())
		{
			wxMidiError err = midi->Open(0);
			if (err == wxMIDI_NO_ERROR)
			{
				// values are stored as "0xNN"; a short or empty value (hand edited show file) reads as 0
				auto after = [](const std::string& v, size_t pos, size_t len = std::string::npos) {
					std::string r = v.size() > pos ? v.substr(pos, len) : std::string("0");
					// wxHexToDec reads two digits
					return len == std::string::npos && r.size() < 2 ? "0" + r : r;
				};
				int data1 = wxHexToDec(after(_data1, 2));
				int data2 = wxHexToDec(after(_data2, 2));
				int channel = wxHexToDec(after(_channel, 2));
				wxString s = after(_status, 2, 1) + "0";
				int status = wxHexToDec(s);
				wxMidiShortMessage msg(status + channel, data1, data2);
				msg.SetTimestamp(wxMidiSystem::GetInstance()->GetTime());
				spdlog::debug("MIDI Short Message {:02x} Data {:02x} {:02x} Timestamp {:04x}", msg.GetStatus(), msg.GetData1(), msg.GetData2(), (int)msg.GetTimestamp());
				midi->Write(&msg);
			}
			else
			{
				spdlog::error("PlayListItemMIDI failed to open MIDI device {} : {}", _device, err);
			}
		}
		midi->Close();
		delete midi;
	}
}

void PlayListItemMIDI::Start(long stepLengthMS)
{
    PlayListItem::Start(stepLengthMS);

    _started = false;
}

std::list<std::string> PlayListItemMIDI::GetDevices()
{
    std::list<std::string> res;

    wxMidiSystem* midiSystem = wxMidiSystem::GetInstance();
    int devices = midiSystem->CountDevices();
    for (int i = 0; i < devices; i++)
    {
        wxMidiOutDevice* midiDev = new wxMidiOutDevice(i);
        if (midiDev->IsOutputPort())
        {
            res.push_back(wxString::Format("Output %s [%s] %d", midiDev->DeviceName(), midiDev->InterfaceUsed(), i).ToStdString());
        }
        delete midiDev;
    }

    return res;
}
