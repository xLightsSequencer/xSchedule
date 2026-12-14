/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "PlayListItemTest.h"
#include "../Blend.h"
#include <wx/xml/xml.h>
#include <wx/notebook.h>
#include "PlayListItemTestPanel.h"
#include "../xlights/src-core/outputs/OutputManager.h"

PlayListItemTest::PlayListItemTest(OutputManager* outputManager, wxXmlNode* node) : PlayListItem(node)
{
    _outputManager = outputManager;
    _sc = 0;
    _startChannel = "1";
    _channels = 100;
    _duration = 60000;
    _frameDuration = 500;
    _mode = "Value 2";
    _state = 0;
    _value1 = 0;
    _value2 = 255;
    PlayListItemTest::Load(node);
}

PlayListItemTest::~PlayListItemTest()
{
}

void PlayListItemTest::Load(wxXmlNode* node)
{
    PlayListItem::Load(node);
    _mode = NormaliseMode(node->GetAttribute("Mode", "").ToStdString());
    _startChannel = node->GetAttribute("StartChannel", "1").ToStdString();
    _channels = wxAtoi(node->GetAttribute("Channels", "1000"));
    _value1 = wxAtoi(node->GetAttribute("Value1", "0"));
    _value2 = wxAtoi(node->GetAttribute("Value2", "255"));
    _duration = wxAtol(node->GetAttribute("Duration", "60000"));
    _frameDuration = wxAtol(node->GetAttribute("FrameDuration", "500"));
}

std::string PlayListItemTest::NormaliseMode(const std::string& mode)
{
    // the names the Mode list shows. Value 1, Value 2 and None-A-B-C-All (listed as "Node-A-B-C-All") used to be
    // compared with other spellings and so output nothing; accept every spelling a playlist may have saved (issue #57)
    if (mode == "Value1") return "Value 1";
    if (mode == "Value2") return "Value 2";
    if (mode == "Node-A-B-C-All") return "None-A-B-C-All";
    return mode;
}

PlayListItemTest::PlayListItemTest(OutputManager* outputManager) : PlayListItem()
{
    _type = "PLITest";
    _outputManager = outputManager;
    _sc = 0;
    _startChannel = "1";
    _channels = 100;
    _duration = 60000;
    _frameDuration = 500;
    _mode = "Value 2";
    _state = 0;
    _value1 = 0;
    _value2 = 255;
}

PlayListItem* PlayListItemTest::Copy(const bool isClone) const
{
    PlayListItemTest* res = new PlayListItemTest(_outputManager);
    res->_outputManager = _outputManager;
    res->_startChannel = _startChannel;
    res->_channels = _channels;
    res->_duration = _duration;
    res->_frameDuration = _frameDuration;
    res->_mode = _mode;
    res->_value1 = _value1;
    res->_value2 = _value2;
    PlayListItem::Copy(res, isClone);

    return res;
}

wxXmlNode* PlayListItemTest::Save()
{
    wxXmlNode * node = new wxXmlNode(nullptr, wxXML_ELEMENT_NODE, GetType());

    node->AddAttribute("Mode", _mode);
    node->AddAttribute("StartChannel", _startChannel);
    node->AddAttribute("Channels", wxString::Format(wxT("%ld"), (long)_channels));
    node->AddAttribute("Value1", wxString::Format(wxT("%i"), _value1));
    node->AddAttribute("Value2", wxString::Format(wxT("%i"), _value2));
    node->AddAttribute("Duration", wxString::Format(wxT("%ld"), (long)_duration));
    node->AddAttribute("FrameDuration", wxString::Format(wxT("%ld"), (long)_frameDuration));

    PlayListItem::Save(node);

    return node;
}

void PlayListItemTest::Configure(wxNotebook* notebook)
{
    notebook->AddPage(new PlayListItemTestPanel(notebook, _outputManager, this), GetTitle(), true);
}

size_t PlayListItemTest::GetStartChannelAsNumber()
{
    if (_sc == 0)
    {
        _sc = _outputManager->DecodeStartChannel(_startChannel);
    }

    return _sc;
}

std::string PlayListItemTest::GetTitle() const
{
    return "Test";
}

std::string PlayListItemTest::GetNameNoTime() const
{
    if (_name != "") return _name;
    if (_mode != "") return _mode;
    return GetTitle();
}

void PlayListItemTest::Frame(uint8_t* buffer, size_t size, size_t ms, size_t framems, bool outputframe)
{
    size_t sc = GetStartChannelAsNumber();
    int toset = (int)ChannelsInBuffer(sc, _channels, size);
    if (outputframe && toset > 0)
    {

        if (_mode == "Value 1")
        {
            memset(buffer + sc - 1, _value1, toset);
        }
        else if (_mode == "Value 2")
        {
            memset(buffer + sc - 1, _value2, toset);
        }
        else if (_mode == "Alternate")
        {
            for (int i = 0; i < toset; i++)
            {
                if ((_state + i) % 2 == 0)
                {
                    *(buffer + sc - 1 + i) = _value1;
                }
                else
                {
                    *(buffer + sc - 1 + i) = _value2;
                }
            }
        }
        else if (_mode == "A-B-C")
        {
            int state = _state % 3;
            for (int i = 0; i < toset; i++)
            {
                if (i % 3 == state)
                {
                    *(buffer + sc - 1 + i) = 255;
                }
                else
                {
                    *(buffer + sc - 1 + i) = 0;
                }
            }
        }
        else if (_mode == "A-B-C-All")
        {
            int state = _state % 4;

            for (int i = 0; i < toset; i++)
            {
                if (state == 3)
                {
                    *(buffer + sc - 1 + i) = 255;
                }
                else if (i % 3 == state)
                {
                    *(buffer + sc - 1 + i) = 255;
                }
                else
                {
                    *(buffer + sc - 1 + i) = 0;
                }
            }
        }
        else if (_mode == "None-A-B-C")
        {
            int state = _state % 4;

            for (int i = 0; i < toset; i++)
            {
                if (state == 0)
                {
                    *(buffer + sc - 1 + i) = 0;
                }
                else if(i%3 == state - 1)
                {
                    *(buffer + sc - 1 + i) = 255;
                }
                else
                {
                    *(buffer + sc - 1 + i) = 0;
                }
            }
        }
        else if (_mode == "None-A-B-C-All")
        {
            int state = _state % 5;

            for (int i = 0; i < toset; i++)
            {
                if (state == 0)
                {
                    *(buffer + sc - 1 + i) = 0;
                }
                else if (state == 4)
                {
                    *(buffer + sc - 1 + i) = 255;
                }
                else if (i % 3 == state - 1)
                {
                    *(buffer + sc - 1 + i) = 255;
                }
                else
                {
                    *(buffer + sc - 1 + i) = 0;
                }
            }
        }

        size_t frameDuration = std::max((size_t)1, (size_t)_frameDuration);
        if (ms >= framems && ms / frameDuration > (ms - framems) / frameDuration)
        {
            _state++;
        }
    }
}

void PlayListItemTest::Start(long stepLengthMS)
{
    PlayListItem::Start(stepLengthMS);
    _state = 0;
}

