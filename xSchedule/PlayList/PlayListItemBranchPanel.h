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

//(*Headers(PlayListItemBranchPanel)
#include <wx/choice.h>
#include <wx/dateevt.h>
#include <wx/panel.h>
#include <wx/sizer.h>
#include <wx/spinctrl.h>
#include <wx/stattext.h>
#include <wx/timectrl.h>
//*)

#include "BranchCondition.h"

#include <vector>

class PlayListItemBranch;

class PlayListItemBranchPanel: public wxPanel
{
    PlayListItemBranch* _branch;
    // what each entry in the target choices refers to
    std::vector<BranchTarget> _steps;
    std::vector<BranchTarget> _playlists;
    std::vector<BranchTarget> _trueTargets;
    std::vector<BranchTarget> _falseTargets;

    void ValidateWindow();
    void FillTrueTargets(const BranchTarget& selected);
    static void FillChoice(wxChoice* choice, std::vector<BranchTarget>& targets, const std::vector<BranchTarget>& options, const BranchTarget& selected);
    static BranchTarget GetSelectedTarget(wxChoice* choice, const std::vector<BranchTarget>& targets);

	public:

		PlayListItemBranchPanel(wxWindow* parent, PlayListItemBranch* branch, wxWindowID id=wxID_ANY,const wxPoint& pos=wxDefaultPosition,const wxSize& size=wxDefaultSize);
		virtual ~PlayListItemBranchPanel();

		//(*Declarations(PlayListItemBranchPanel)
		wxChoice* Choice_Condition;
		wxChoice* Choice_FalseStep;
		wxChoice* Choice_TrueAction;
		wxChoice* Choice_TrueTarget;
		wxSpinCtrl* SpinCtrl_LoopEvery;
		wxSpinCtrl* SpinCtrl_LoopFrom;
		wxStaticText* StaticText1;
		wxStaticText* StaticText2;
		wxStaticText* StaticText3;
		wxStaticText* StaticText4;
		wxStaticText* StaticText5;
		wxStaticText* StaticText6;
		wxStaticText* StaticText8;
		wxStaticText* StaticText_Help;
		wxStaticText* StaticText_TrueTarget;
		wxTimePickerCtrl* TimePickerCtrl_End;
		wxTimePickerCtrl* TimePickerCtrl_Start;
		//*)

	protected:

		//(*Identifiers(PlayListItemBranchPanel)
		static const wxWindowID ID_STATICTEXT_HELP;
		static const wxWindowID ID_STATICTEXT1;
		static const wxWindowID ID_CHOICE_CONDITION;
		static const wxWindowID ID_STATICTEXT2;
		static const wxWindowID ID_TIMEPICKERCTRL_START;
		static const wxWindowID ID_STATICTEXT3;
		static const wxWindowID ID_TIMEPICKERCTRL_END;
		static const wxWindowID ID_STATICTEXT4;
		static const wxWindowID ID_SPINCTRL_LOOPEVERY;
		static const wxWindowID ID_STATICTEXT5;
		static const wxWindowID ID_SPINCTRL_LOOPFROM;
		static const wxWindowID ID_STATICTEXT6;
		static const wxWindowID ID_CHOICE_TRUEACTION;
		static const wxWindowID ID_STATICTEXT_TRUETARGET;
		static const wxWindowID ID_CHOICE_TRUETARGET;
		static const wxWindowID ID_STATICTEXT8;
		static const wxWindowID ID_CHOICE_FALSESTEP;
		//*)

	private:

		//(*Handlers(PlayListItemBranchPanel)
		void OnChoice_ConditionSelect(wxCommandEvent& event);
		void OnChoice_TrueActionSelect(wxCommandEvent& event);
		//*)

		DECLARE_EVENT_TABLE()
};
