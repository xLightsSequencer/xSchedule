/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "OutputProcessRemap.h"
#include "../xlights/src-core/outputs/OutputManager.h"
#include <wx/xml/xml.h>

OutputProcessRemap::OutputProcessRemap(OutputManager* outputManager, wxXmlNode* node) : OutputProcess(outputManager, node)
{
    _channels = wxAtol(node->GetAttribute("Channels", "1"));
    // older versions saved a plain number, which still decodes to the same channel
    _to = node->GetAttribute("To", "1").ToStdString();
}

OutputProcessRemap::OutputProcessRemap(const OutputProcessRemap& op) : OutputProcess(op)
{
    _channels = op._channels;
    _to = op._to;
}

OutputProcessRemap::OutputProcessRemap(OutputManager* outputManager, std::string startChannel, const std::string& to, size_t p2, const std::string& description) : OutputProcess(outputManager, startChannel, description)
{
    _to = to;
    _channels = p2;
}

OutputProcessRemap::OutputProcessRemap(OutputManager* outputManager, std::string startChannel, size_t p1, size_t p2, const std::string& description) :
    OutputProcessRemap(outputManager, startChannel, std::to_string(p1), p2, description)
{
}

OutputProcessRemap::OutputProcessRemap(OutputManager* outputManager) : OutputProcess(outputManager)
{
    _channels = 1;
    _to = "1";
}

size_t OutputProcessRemap::GetToAsNumber()
{
    // decoded on first use, like the start channel: the controllers may not be loaded when the process is
    if (_toChannel == 0) {
        const int32_t to = _outputManager->DecodeStartChannel(_to);
        _toChannel = to > 0 ? (size_t)to : 0;
    }
    return _toChannel;
}

wxXmlNode* OutputProcessRemap::Save()
{
    wxXmlNode* res = new wxXmlNode(nullptr, wxXML_ELEMENT_NODE, "OPRemap");

    res->AddAttribute("Channels", wxString::Format(wxT("%ld"), (long)_channels));
    res->AddAttribute("To", _to);

    OutputProcess::Save(res);

    return res;
}

void OutputProcessRemap::Frame(uint8_t* buffer, size_t size, std::list<OutputProcess*>& processes)
{
    if (!_enabled) return;

    size_t off;
    if (!GetBufferOffset(size, off)) return;
    size_t sc = off + 1;

    const size_t to = GetToAsNumber();
    if (to == 0 || to > size) return;
    if (sc == to) return;

    size_t chs1 = std::min(_channels, size - (sc - 1));
    size_t chs2 = std::min(_channels, size - (to - 1));
    size_t chs = std::min(chs1, chs2);

    // the source and target ranges can overlap
    memmove(buffer + to - 1, buffer + sc - 1, chs);
}
