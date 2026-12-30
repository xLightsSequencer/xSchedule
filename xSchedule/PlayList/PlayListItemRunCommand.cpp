/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "PlayListItemRunCommand.h"
#include "PlayListItemRunCommandPanel.h"
#include <wx/xml/xml.h>
#include <wx/notebook.h>
#include <log.h>
#include "../xScheduleMain.h"
#include "../xScheduleApp.h"
#include "../ScheduleManager.h"

PlayListItemRunCommand::PlayListItemRunCommand(wxXmlNode* node) : PlayListItem(node)
{
    _command = "";
    _parm1 = "";
    _parm2 = "";
    _parm3 = "";
    PlayListItemRunCommand::Load(node);
}

void PlayListItemRunCommand::Load(wxXmlNode* node)
{
    PlayListItem::Load(node);
    _command = node->GetAttribute("Command", "");
    _parm1 = node->GetAttribute("Parm1", "");
    _parm2 = node->GetAttribute("Parm2", "");
    _parm3 = node->GetAttribute("Parm3", "");
}

PlayListItemRunCommand::PlayListItemRunCommand() : PlayListItem()
{
    _type = "PLICommand";
    _command = "";
    _parm1 = "";
    _parm2 = "";
    _parm3 = "";
}

PlayListItem* PlayListItemRunCommand::Copy(const bool isClone) const
{
    PlayListItemRunCommand* res = new PlayListItemRunCommand();
    res->_command = _command;
    res->_parm1 = _parm1;
    res->_parm2 = _parm2;
    res->_parm3 = _parm3;
    PlayListItem::Copy(res, isClone);

    return res;
}

wxXmlNode* PlayListItemRunCommand::Save()
{
    wxXmlNode * node = new wxXmlNode(nullptr, wxXML_ELEMENT_NODE, GetType());

    node->AddAttribute("Command", _command);
    node->AddAttribute("Parm1", _parm1);
    node->AddAttribute("Parm2", _parm2);
    node->AddAttribute("Parm3", _parm3);

    PlayListItem::Save(node);

    return node;
}

std::string PlayListItemRunCommand::GetTitle() const
{
    return "Run Command";
}

void PlayListItemRunCommand::Configure(wxNotebook* notebook)
{
    notebook->AddPage(new PlayListItemRunCommandPanel(notebook, this), GetTitle(), true);
}

std::string PlayListItemRunCommand::GetNameNoTime() const
{
    if (_name != "") return _name;

    return "Run Command";
}

void PlayListItemRunCommand::Frame(uint8_t* buffer, size_t size, size_t ms, size_t framems, bool outputframe)
{
    if (_trigger.IsDue(ms, _delay))
    {
        spdlog::info("Launching command {} {},{},{}.", (const char*)_command.c_str(), (const char*)_parm1.c_str(), (const char*)_parm2.c_str(), (const char*)_parm3.c_str());

        const std::string parms = xScheduleFrame::GetScheduleManager()->GetCommandManager()->JoinParameters(_command, _parm1, _parm2, _parm3);

        ActionMessageData* amd = new ActionMessageData(_command, parms, "");
        amd->_fromRunCommandItem = true;
        wxCommandEvent event(EVT_DOACTION);
        event.SetClientData(amd);
        wxPostEvent(wxGetApp().GetTopWindow(), event);
    }
}

std::list<std::string> PlayListItemRunCommand::GetCommands() const
{
    std::list<std::string> res;

    auto commands = xScheduleFrame::GetScheduleManager()->GetCommands();

    for (auto it = commands.begin(); it != commands.end(); ++it)
    {
        res.push_back((*it)->_command);
    }

    return res;
}

void PlayListItemRunCommand::Start(long stepLengthMS)
{
    PlayListItem::Start(stepLengthMS);

    _trigger.Start();
}

void PlayListItemRunCommand::Restart()
{
    _trigger.Restart();
}
