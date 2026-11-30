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

//(*Headers(CalendarNightDialog)
#include <wx/button.h>
#include <wx/dialog.h>
#include <wx/listctrl.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
//*)

#include <wx/datetime.h>

#include <functional>

class ScheduleManager;

// A night from the Calendar tab, played out step by step (ScheduleCalendar::PlayByPlay)
class CalendarNightDialog: public wxDialog
{
    ScheduleManager* _manager = nullptr;
    wxDateTime _night;
    std::function<void(wxUint32)> _edit;

    void Fill();
    void ValidateWindow();
    void EditSelected();

	public:

		// edit opens a schedule (by id) for editing; the night is worked out again afterwards
		CalendarNightDialog(wxWindow* parent, ScheduleManager* manager, const wxDateTime& night, std::function<void(wxUint32)> edit, wxWindowID id=wxID_ANY,const wxPoint& pos=wxDefaultPosition,const wxSize& size=wxDefaultSize);
		virtual ~CalendarNightDialog();

		// a time to the minute in the computer's 12 or 24 hour style
		static wxString FormatShortTime(const wxDateTime& t);

		//(*Declarations(CalendarNightDialog)
		wxButton* Button_Close;
		wxButton* Button_EditSchedule;
		wxListView* ListView_Plays;
		wxStaticText* StaticText_Night;
		wxStaticText* StaticText_Findings;
		wxStaticText* StaticText_Note;
		//*)

	protected:

		//(*Identifiers(CalendarNightDialog)
		static const wxWindowID ID_STATICTEXT1;
		static const wxWindowID ID_STATICTEXT2;
		static const wxWindowID ID_STATICTEXT3;
		static const wxWindowID ID_LISTVIEW1;
		static const wxWindowID ID_BUTTON1;
		//*)

	private:

		//(*Handlers(CalendarNightDialog)
		void OnListView_PlaysItemSelect(wxListEvent& event);
		void OnListView_PlaysItemDeselect(wxListEvent& event);
		void OnListView_PlaysItemActivated(wxListEvent& event);
		void OnButton_EditScheduleClick(wxCommandEvent& event);
		//*)

		DECLARE_EVENT_TABLE()
};
