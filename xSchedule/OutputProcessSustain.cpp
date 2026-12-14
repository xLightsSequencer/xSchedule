/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "OutputProcessSustain.h"
#include <wx/xml/xml.h>

OutputProcessSustain::OutputProcessSustain(OutputManager* outputManager, wxXmlNode* node) : OutputProcess(outputManager, node)
{
    _channels = wxAtol(node->GetAttribute("Channels", "1"));
}

OutputProcessSustain::OutputProcessSustain(const OutputProcessSustain& op) : OutputProcess(op)
{
    _channels = op._channels;
}

OutputProcessSustain::OutputProcessSustain(OutputManager* outputManager, std::string startChannel, size_t p1, const std::string& description) : OutputProcess(outputManager, startChannel, description)
{
    _channels = p1;
}

OutputProcessSustain::~OutputProcessSustain()
{
}

OutputProcessSustain::OutputProcessSustain(OutputManager* outputManager) : OutputProcess(outputManager)
{
    _channels = 1;
}

wxXmlNode* OutputProcessSustain::Save()
{
    wxXmlNode* res = new wxXmlNode(nullptr, wxXML_ELEMENT_NODE, "OPSustain");

    res->AddAttribute("Channels", wxString::Format(wxT("%ld"), (long)_channels));

    OutputProcess::Save(res);

    return res;
}

void OutputProcessSustain::Frame(uint8_t* buffer, size_t size, std::list<OutputProcess*>& processes)
{
    if (!_enabled) return;

    size_t off;
    if (!GetBufferOffset(size, off)) return;
    size_t chs = std::min(_channels, size - off);

    // the buffer size can change (e.g. outputs added) so the saved copy has to follow it
    if (_save.size() != chs) {
        _save.assign(chs, 0x00);
    }

    // copy from save wherever the value is zero
    for (size_t i = 0; i < chs; i++)
    {
        if (*(buffer + off + i) == 0)
        {
            *(buffer + off + i) = _save[i];
        }
    }

    // back everything up for next time
    memcpy(_save.data(), buffer + off, chs);
}
