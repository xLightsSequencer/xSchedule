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

//(*Headers(SeasonCheckDialog)
#include <wx/button.h>
#include <wx/dateevt.h>
#include <wx/datectrl.h>
#include <wx/dialog.h>
#include <wx/listctrl.h>
#include <wx/sizer.h>
#include <wx/stattext.h>
//*)

#include <wx/datetime.h>

#include <functional>
#include <vector>

class ScheduleManager;

// The Calendar tab's "Check season...": a range of nights checked at once (ScheduleCalendar::CheckSeason) for nights
// without a show, same priority clashes, skipped nights and song timing problems
class SeasonCheckDialog: public wxDialog
{
    // what double-clicking a row does
    struct Row {
        wxUint32 schedule = 0; // edit this schedule ...
        wxDateTime night;      // ... or open this night
    };

    ScheduleManager* _manager = nullptr;
    std::function<void(wxUint32)> _edit;
    std::function<void(const wxDateTime&)> _openNight;
    std::vector<Row> _rows;

    void Check();
    void ValidateWindow();
    void ActivateSelected();

	public:

		// edit opens a schedule (by id), openNight a night's play-by-play; the season is checked again afterwards
		SeasonCheckDialog(wxWindow* parent, ScheduleManager* manager, const wxDateTime& from, std::function<void(wxUint32)> edit,
		                  std::function<void(const wxDateTime&)> openNight, wxWindowID id=wxID_ANY,const wxPoint& pos=wxDefaultPosition,const wxSize& size=wxDefaultSize);
		virtual ~SeasonCheckDialog();

		//(*Declarations(SeasonCheckDialog)
		wxButton* Button_Check;
		wxButton* Button_Close;
		wxButton* Button_Open;
		wxDatePickerCtrl* DatePickerCtrl_From;
		wxDatePickerCtrl* DatePickerCtrl_To;
		wxListView* ListView_Results;
		wxStaticText* StaticText1;
		wxStaticText* StaticText2;
		wxStaticText* StaticText_Summary;
		//*)

	protected:

		//(*Identifiers(SeasonCheckDialog)
		static const wxWindowID ID_STATICTEXT1;
		static const wxWindowID ID_DATEPICKERCTRL1;
		static const wxWindowID ID_STATICTEXT2;
		static const wxWindowID ID_DATEPICKERCTRL2;
		static const wxWindowID ID_BUTTON1;
		static const wxWindowID ID_STATICTEXT3;
		static const wxWindowID ID_LISTVIEW1;
		static const wxWindowID ID_BUTTON2;
		//*)

	private:

		//(*Handlers(SeasonCheckDialog)
		void OnButton_CheckClick(wxCommandEvent& event);
		void OnListView_ResultsItemSelect(wxListEvent& event);
		void OnListView_ResultsItemDeselect(wxListEvent& event);
		void OnListView_ResultsItemActivated(wxListEvent& event);
		void OnButton_OpenClick(wxCommandEvent& event);
		//*)

		DECLARE_EVENT_TABLE()
};
