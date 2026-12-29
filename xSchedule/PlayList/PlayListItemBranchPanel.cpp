/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "PlayListItemBranchPanel.h"
#include "PlayListItemBranch.h"
#include "PlayListDialog.h"
#include "PlayList.h"
#include "PlayListStep.h"
#include "../ScheduleManager.h"
#include "../xScheduleMain.h"

//(*InternalHeaders(PlayListItemBranchPanel)
#include <wx/intl.h>
#include <wx/string.h>
//*)

//(*IdInit(PlayListItemBranchPanel)
const wxWindowID PlayListItemBranchPanel::ID_STATICTEXT_HELP = wxNewId();
const wxWindowID PlayListItemBranchPanel::ID_STATICTEXT1 = wxNewId();
const wxWindowID PlayListItemBranchPanel::ID_CHOICE_CONDITION = wxNewId();
const wxWindowID PlayListItemBranchPanel::ID_STATICTEXT2 = wxNewId();
const wxWindowID PlayListItemBranchPanel::ID_TIMEPICKERCTRL_START = wxNewId();
const wxWindowID PlayListItemBranchPanel::ID_STATICTEXT3 = wxNewId();
const wxWindowID PlayListItemBranchPanel::ID_TIMEPICKERCTRL_END = wxNewId();
const wxWindowID PlayListItemBranchPanel::ID_STATICTEXT4 = wxNewId();
const wxWindowID PlayListItemBranchPanel::ID_SPINCTRL_LOOPEVERY = wxNewId();
const wxWindowID PlayListItemBranchPanel::ID_STATICTEXT5 = wxNewId();
const wxWindowID PlayListItemBranchPanel::ID_SPINCTRL_LOOPFROM = wxNewId();
const wxWindowID PlayListItemBranchPanel::ID_STATICTEXT6 = wxNewId();
const wxWindowID PlayListItemBranchPanel::ID_CHOICE_TRUEACTION = wxNewId();
const wxWindowID PlayListItemBranchPanel::ID_STATICTEXT_TRUETARGET = wxNewId();
const wxWindowID PlayListItemBranchPanel::ID_CHOICE_TRUETARGET = wxNewId();
const wxWindowID PlayListItemBranchPanel::ID_STATICTEXT8 = wxNewId();
const wxWindowID PlayListItemBranchPanel::ID_CHOICE_FALSESTEP = wxNewId();
//*)

BEGIN_EVENT_TABLE(PlayListItemBranchPanel,wxPanel)
	//(*EventTable(PlayListItemBranchPanel)
	//*)
END_EVENT_TABLE()

PlayListItemBranchPanel::PlayListItemBranchPanel(wxWindow* parent, PlayListItemBranch* branch, wxWindowID id,const wxPoint& pos,const wxSize& size)
{
    _branch = branch;

	//(*Initialize(PlayListItemBranchPanel)
	wxBoxSizer* BoxSizer1;
	wxBoxSizer* BoxSizer2;
	wxFlexGridSizer* FlexGridSizer1;
	wxFlexGridSizer* FlexGridSizer2;

	Create(parent, id, wxDefaultPosition, wxDefaultSize, wxTAB_TRAVERSAL, _T("id"));
	FlexGridSizer1 = new wxFlexGridSizer(0, 1, 0, 0);
	FlexGridSizer1->AddGrowableCol(0);
	StaticText_Help = new wxStaticText(this, ID_STATICTEXT_HELP, _("A step holding a branch doesn\'t play.\nIt picks the step that plays next."), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT_HELP"));
	FlexGridSizer1->Add(StaticText_Help, 1, wxALL|wxALIGN_LEFT|wxALIGN_CENTER_VERTICAL, 5);
	FlexGridSizer2 = new wxFlexGridSizer(0, 2, 0, 0);
	FlexGridSizer2->AddGrowableCol(1);
	StaticText1 = new wxStaticText(this, ID_STATICTEXT1, _("If:"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT1"));
	FlexGridSizer2->Add(StaticText1, 1, wxALL|wxALIGN_LEFT|wxALIGN_CENTER_VERTICAL, 5);
	Choice_Condition = new wxChoice(this, ID_CHOICE_CONDITION, wxDefaultPosition, wxDefaultSize, 0, 0, 0, wxDefaultValidator, _T("ID_CHOICE_CONDITION"));
	Choice_Condition->SetSelection( Choice_Condition->Append(_("The time is between")) );
	Choice_Condition->Append(_("It is every nth loop"));
	Choice_Condition->Append(_("Always"));
	FlexGridSizer2->Add(Choice_Condition, 1, wxALL|wxEXPAND, 5);
	StaticText2 = new wxStaticText(this, ID_STATICTEXT2, _("Between:"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT2"));
	FlexGridSizer2->Add(StaticText2, 1, wxALL|wxALIGN_LEFT|wxALIGN_CENTER_VERTICAL, 5);
	BoxSizer1 = new wxBoxSizer(wxHORIZONTAL);
	TimePickerCtrl_Start = new wxTimePickerCtrl(this, ID_TIMEPICKERCTRL_START, wxDateTime::Now(), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_TIMEPICKERCTRL_START"));
	TimePickerCtrl_Start->SetToolTip(_("The window can run past midnight. The same start and end time means all day."));
	BoxSizer1->Add(TimePickerCtrl_Start, 0, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	StaticText3 = new wxStaticText(this, ID_STATICTEXT3, _("and"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT3"));
	BoxSizer1->Add(StaticText3, 0, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	TimePickerCtrl_End = new wxTimePickerCtrl(this, ID_TIMEPICKERCTRL_END, wxDateTime::Now(), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_TIMEPICKERCTRL_END"));
	TimePickerCtrl_End->SetToolTip(_("The window can run past midnight. The same start and end time means all day."));
	BoxSizer1->Add(TimePickerCtrl_End, 0, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	FlexGridSizer2->Add(BoxSizer1, 1, wxEXPAND, 0);
	StaticText4 = new wxStaticText(this, ID_STATICTEXT4, _("Every:"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT4"));
	FlexGridSizer2->Add(StaticText4, 1, wxALL|wxALIGN_LEFT|wxALIGN_CENTER_VERTICAL, 5);
	BoxSizer2 = new wxBoxSizer(wxHORIZONTAL);
	SpinCtrl_LoopEvery = new wxSpinCtrl(this, ID_SPINCTRL_LOOPEVERY, _T("2"), wxDefaultPosition, wxDefaultSize, 0, 1, 999, 2, _T("ID_SPINCTRL_LOOPEVERY"));
	SpinCtrl_LoopEvery->SetValue(_T("2"));
	BoxSizer2->Add(SpinCtrl_LoopEvery, 0, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	StaticText5 = new wxStaticText(this, ID_STATICTEXT5, _("loops, starting with loop"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT5"));
	BoxSizer2->Add(StaticText5, 0, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	SpinCtrl_LoopFrom = new wxSpinCtrl(this, ID_SPINCTRL_LOOPFROM, _T("2"), wxDefaultPosition, wxDefaultSize, 0, 1, 999, 2, _T("ID_SPINCTRL_LOOPFROM"));
	SpinCtrl_LoopFrom->SetValue(_T("2"));
	BoxSizer2->Add(SpinCtrl_LoopFrom, 0, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	FlexGridSizer2->Add(BoxSizer2, 1, wxEXPAND, 0);
	StaticText6 = new wxStaticText(this, ID_STATICTEXT6, _("Then:"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT6"));
	FlexGridSizer2->Add(StaticText6, 1, wxALL|wxALIGN_LEFT|wxALIGN_CENTER_VERTICAL, 5);
	Choice_TrueAction = new wxChoice(this, ID_CHOICE_TRUEACTION, wxDefaultPosition, wxDefaultSize, 0, 0, 0, wxDefaultValidator, _T("ID_CHOICE_TRUEACTION"));
	Choice_TrueAction->SetSelection( Choice_TrueAction->Append(_("Go to step")) );
	Choice_TrueAction->Append(_("Play playlist, then carry on"));
	FlexGridSizer2->Add(Choice_TrueAction, 1, wxALL|wxEXPAND, 5);
	StaticText_TrueTarget = new wxStaticText(this, ID_STATICTEXT_TRUETARGET, _("Step:"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT_TRUETARGET"));
	FlexGridSizer2->Add(StaticText_TrueTarget, 1, wxALL|wxALIGN_LEFT|wxALIGN_CENTER_VERTICAL, 5);
	Choice_TrueTarget = new wxChoice(this, ID_CHOICE_TRUETARGET, wxDefaultPosition, wxDefaultSize, 0, 0, 0, wxDefaultValidator, _T("ID_CHOICE_TRUETARGET"));
	FlexGridSizer2->Add(Choice_TrueTarget, 1, wxALL|wxEXPAND, 5);
	StaticText8 = new wxStaticText(this, ID_STATICTEXT8, _("Otherwise go to:"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT8"));
	FlexGridSizer2->Add(StaticText8, 1, wxALL|wxALIGN_LEFT|wxALIGN_CENTER_VERTICAL, 5);
	Choice_FalseStep = new wxChoice(this, ID_CHOICE_FALSESTEP, wxDefaultPosition, wxDefaultSize, 0, 0, 0, wxDefaultValidator, _T("ID_CHOICE_FALSESTEP"));
	FlexGridSizer2->Add(Choice_FalseStep, 1, wxALL|wxEXPAND, 5);
	FlexGridSizer1->Add(FlexGridSizer2, 1, wxALL|wxEXPAND, 5);
	SetSizer(FlexGridSizer1);
	FlexGridSizer1->Fit(this);
	FlexGridSizer1->SetSizeHints(this);

	Connect(ID_CHOICE_CONDITION,wxEVT_COMMAND_CHOICE_SELECTED,(wxObjectEventFunction)&PlayListItemBranchPanel::OnChoice_ConditionSelect);
	Connect(ID_CHOICE_TRUEACTION,wxEVT_COMMAND_CHOICE_SELECTED,(wxObjectEventFunction)&PlayListItemBranchPanel::OnChoice_TrueActionSelect);
	//*)

    // the steps of the playlist being edited (but not the branch's own step) and the other playlists
    PlayList* edited = nullptr;
    auto dlg = dynamic_cast<PlayListDialog*>(wxGetTopLevelParent(parent));
    if (dlg != nullptr) {
        edited = dlg->GetEditedPlayList();
    }
    if (edited != nullptr) {
        for (auto step : edited->GetSteps()) {
            if (step->GetBranch() != branch) {
                _steps.push_back(BranchTarget{ step->GetNameNoTime(), step->GetId() });
            }
        }
    }
    ScheduleManager* sm = xScheduleFrame::GetScheduleManager();
    if (sm != nullptr) {
        for (auto pl : sm->GetPlayLists()) {
            if (edited == nullptr || pl->GetId() != edited->GetId()) {
                _playlists.push_back(BranchTarget{ pl->GetNameNoTime(), pl->GetId() });
            }
        }
    }

    Choice_Condition->SetSelection((int)branch->GetCondition());
    TimePickerCtrl_Start->SetTime(branch->GetStartTime() / 60, branch->GetStartTime() % 60, 0);
    TimePickerCtrl_End->SetTime(branch->GetEndTime() / 60, branch->GetEndTime() % 60, 0);
    SpinCtrl_LoopEvery->SetValue(branch->GetLoopEvery());
    SpinCtrl_LoopFrom->SetValue(branch->GetLoopFrom());
    Choice_TrueAction->SetSelection(branch->PlaysPlayList() ? 1 : 0);
    FillTrueTargets(branch->PlaysPlayList() ? branch->GetTruePlayList() : branch->GetTrueStep());

    std::vector<BranchTarget> falseOptions;
    falseOptions.push_back(BranchTarget());
    falseOptions.insert(falseOptions.end(), _steps.begin(), _steps.end());
    FillChoice(Choice_FalseStep, _falseTargets, falseOptions, branch->GetFalseStep());

    ValidateWindow();
}

PlayListItemBranchPanel::~PlayListItemBranchPanel()
{
	//(*Destroy(PlayListItemBranchPanel)
	//*)
    _branch->SetCondition((PlayListItemBranch::Condition)Choice_Condition->GetSelection());
    int h, m, s;
    if (TimePickerCtrl_Start->GetTime(&h, &m, &s)) {
        _branch->SetStartTime(h * 60 + m);
    }
    if (TimePickerCtrl_End->GetTime(&h, &m, &s)) {
        _branch->SetEndTime(h * 60 + m);
    }
    _branch->SetLoopEvery(SpinCtrl_LoopEvery->GetValue());
    _branch->SetLoopFrom(SpinCtrl_LoopFrom->GetValue());
    BranchTarget target = GetSelectedTarget(Choice_TrueTarget, _trueTargets);
    if (Choice_TrueAction->GetSelection() == 1) {
        _branch->SetTruePlayList(target);
        _branch->SetTrueStep(BranchTarget());
    } else {
        _branch->SetTrueStep(target);
        _branch->SetTruePlayList(BranchTarget());
    }
    _branch->SetFalseStep(GetSelectedTarget(Choice_FalseStep, _falseTargets));
}

// Fill a choice with options, selecting `selected`. An unset option shows as carrying on with the next step, and a
// selected target that is no longer there is kept as an entry of its own so it isn't lost.
void PlayListItemBranchPanel::FillChoice(wxChoice* choice, std::vector<BranchTarget>& targets, const std::vector<BranchTarget>& options, const BranchTarget& selected)
{
    choice->Clear();
    targets = options;
    int sel = wxNOT_FOUND;
    for (size_t i = 0; i < targets.size(); ++i) {
        choice->Append(targets[i].IsSet() ? wxString(targets[i].name) : _("(carry on with the next step)"));
        if (sel == wxNOT_FOUND && selected.IsSet() && targets[i].IsSet() &&
            (selected.id.has_value() ? selected.id == targets[i].id : wxString(selected.name).IsSameAs(targets[i].name, false))) {
            sel = (int)i;
        }
    }
    if (sel == wxNOT_FOUND && selected.IsSet() && !selected.name.empty()) {
        // an id that didn't match: try the name before keeping it as it was
        for (size_t i = 0; i < targets.size(); ++i) {
            if (targets[i].IsSet() && wxString(selected.name).IsSameAs(targets[i].name, false)) {
                sel = (int)i;
                break;
            }
        }
        if (sel == wxNOT_FOUND) {
            targets.push_back(selected);
            sel = choice->Append(wxString::Format(_("%s (missing)"), selected.name));
        }
    }
    if (sel == wxNOT_FOUND && !targets.empty()) {
        sel = 0;
    }
    choice->SetSelection(sel);
}

BranchTarget PlayListItemBranchPanel::GetSelectedTarget(wxChoice* choice, const std::vector<BranchTarget>& targets)
{
    int sel = choice->GetSelection();
    if (sel < 0 || sel >= (int)targets.size()) {
        return BranchTarget();
    }
    return targets[sel];
}

void PlayListItemBranchPanel::FillTrueTargets(const BranchTarget& selected)
{
    if (Choice_TrueAction->GetSelection() == 1) {
        StaticText_TrueTarget->SetLabel(_("Playlist:"));
        FillChoice(Choice_TrueTarget, _trueTargets, _playlists, selected);
    } else {
        StaticText_TrueTarget->SetLabel(_("Step:"));
        FillChoice(Choice_TrueTarget, _trueTargets, _steps, selected);
    }
}

void PlayListItemBranchPanel::ValidateWindow()
{
    bool time = Choice_Condition->GetSelection() == 0;
    bool loop = Choice_Condition->GetSelection() == 1;
    TimePickerCtrl_Start->Enable(time);
    TimePickerCtrl_End->Enable(time);
    SpinCtrl_LoopEvery->Enable(loop);
    SpinCtrl_LoopFrom->Enable(loop);
    // "Always" never takes the otherwise path
    Choice_FalseStep->Enable(Choice_Condition->GetSelection() != 2);
}

void PlayListItemBranchPanel::OnChoice_ConditionSelect(wxCommandEvent& event)
{
    ValidateWindow();
}

void PlayListItemBranchPanel::OnChoice_TrueActionSelect(wxCommandEvent& event)
{
    FillTrueTargets(BranchTarget());
}
