/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "PlayListItemBranch.h"
#include "PlayListItemBranchPanel.h"

#include <wx/notebook.h>
#include <wx/xml/xml.h>

#include <algorithm>

namespace {
const char* ConditionName(PlayListItemBranch::Condition condition)
{
    switch (condition) {
    case PlayListItemBranch::Condition::Loop:
        return "Loop";
    case PlayListItemBranch::Condition::Always:
        return "Always";
    default:
        return "Time";
    }
}

int TimeAttribute(wxXmlNode* node, const wxString& name, int def)
{
    int minutes = BranchCondition::ParseTimeOfDay(node->GetAttribute(name, "").ToStdString());
    return minutes < 0 ? def : minutes;
}
} // namespace

PlayListItemBranch::PlayListItemBranch(wxXmlNode* node) : PlayListItem(node)
{
    PlayListItemBranch::Load(node);
}

PlayListItemBranch::PlayListItemBranch() : PlayListItem()
{
    _type = "PLIBranch";
    SetName("Branch");
}

void PlayListItemBranch::Load(wxXmlNode* node)
{
    PlayListItem::Load(node);
    wxString condition = node->GetAttribute("Condition", "Time");
    _condition = condition == "Loop" ? Condition::Loop : condition == "Always" ? Condition::Always : Condition::TimeOfDay;
    _startTime = TimeAttribute(node, "StartTime", 21 * 60);
    _endTime = TimeAttribute(node, "EndTime", 0);
    _loopEvery = std::max(1, wxAtoi(node->GetAttribute("LoopEvery", "2")));
    _loopFrom = std::max(1, wxAtoi(node->GetAttribute("LoopFrom", "2")));
    // the show file keeps names; ids are matched up once all the playlists are loaded
    _trueStep = BranchTarget{ node->GetAttribute("TrueStep", "").ToStdString(), std::nullopt };
    _truePlayList = BranchTarget{ node->GetAttribute("TruePlayList", "").ToStdString(), std::nullopt };
    _falseStep = BranchTarget{ node->GetAttribute("FalseStep", "").ToStdString(), std::nullopt };
}

PlayListItem* PlayListItemBranch::Copy(const bool isClone) const
{
    PlayListItemBranch* res = new PlayListItemBranch();
    res->_condition = _condition;
    res->_startTime = _startTime;
    res->_endTime = _endTime;
    res->_loopEvery = _loopEvery;
    res->_loopFrom = _loopFrom;
    res->_trueStep = _trueStep;
    res->_truePlayList = _truePlayList;
    res->_falseStep = _falseStep;
    PlayListItem::Copy(res, isClone);
    return res;
}

wxXmlNode* PlayListItemBranch::Save()
{
    wxXmlNode* node = new wxXmlNode(nullptr, wxXML_ELEMENT_NODE, GetType());
    node->AddAttribute("Condition", ConditionName(_condition));
    node->AddAttribute("StartTime", BranchCondition::FormatTimeOfDay(_startTime));
    node->AddAttribute("EndTime", BranchCondition::FormatTimeOfDay(_endTime));
    node->AddAttribute("LoopEvery", wxString::Format("%d", _loopEvery));
    node->AddAttribute("LoopFrom", wxString::Format("%d", _loopFrom));
    node->AddAttribute("TrueStep", _trueStep.name);
    node->AddAttribute("TruePlayList", _truePlayList.name);
    node->AddAttribute("FalseStep", _falseStep.name);
    PlayListItem::Save(node);
    return node;
}

std::string PlayListItemBranch::GetTitle() const
{
    return "Branch";
}

void PlayListItemBranch::Configure(wxNotebook* notebook)
{
    notebook->AddPage(new PlayListItemBranchPanel(notebook, this), GetTitle(), true);
}

bool PlayListItemBranch::IsTrue(int minuteOfDay, int loop) const
{
    switch (_condition) {
    case Condition::Always:
        return true;
    case Condition::Loop:
        return BranchCondition::IsNthLoop(loop, _loopEvery, _loopFrom);
    case Condition::TimeOfDay:
        return BranchCondition::IsInTimeWindow(minuteOfDay, _startTime, _endTime);
    }
    return false;
}
