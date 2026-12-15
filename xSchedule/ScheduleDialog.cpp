/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "ScheduleDialog.h"
#include "Schedule.h"
#include "Holidays.h"

#include <algorithm>
#include <vector>

//(*InternalHeaders(ScheduleDialog)
#include <wx/display.h>
#include <wx/intl.h>
#include <wx/settings.h>
#include <wx/string.h>
//*)

//(*IdInit(ScheduleDialog)
const long ScheduleDialog::ID_SCROLLEDWINDOW_FIELDS = wxNewId();
const long ScheduleDialog::ID_CHECKBOX11 = wxNewId();
const long ScheduleDialog::ID_STATICTEXT15 = wxNewId();
const long ScheduleDialog::ID_TEXTCTRL3 = wxNewId();
const long ScheduleDialog::ID_STATICTEXT1 = wxNewId();
const long ScheduleDialog::ID_DATEPICKERCTRL1 = wxNewId();
const long ScheduleDialog::ID_STATICTEXT_STARTHOLIDAY = wxNewId();
const long ScheduleDialog::ID_CHOICE_STARTHOLIDAY = wxNewId();
const long ScheduleDialog::ID_SPINCTRL_STARTHOLIDAYOFFSET = wxNewId();
const long ScheduleDialog::ID_STATICTEXT_STARTHOLIDAYDAYS = wxNewId();
const long ScheduleDialog::ID_STATICTEXT2 = wxNewId();
const long ScheduleDialog::ID_DATEPICKERCTRL2 = wxNewId();
const long ScheduleDialog::ID_STATICTEXT_ENDHOLIDAY = wxNewId();
const long ScheduleDialog::ID_CHOICE_ENDHOLIDAY = wxNewId();
const long ScheduleDialog::ID_SPINCTRL_ENDHOLIDAYOFFSET = wxNewId();
const long ScheduleDialog::ID_STATICTEXT_ENDHOLIDAYDAYS = wxNewId();
const long ScheduleDialog::ID_CHECKBOX1 = wxNewId();
const long ScheduleDialog::ID_STATICTEXT3 = wxNewId();
const long ScheduleDialog::ID_STATICTEXT4 = wxNewId();
const long ScheduleDialog::ID_STATICTEXT5 = wxNewId();
const long ScheduleDialog::ID_STATICTEXT6 = wxNewId();
const long ScheduleDialog::ID_STATICTEXT7 = wxNewId();
const long ScheduleDialog::ID_STATICTEXT8 = wxNewId();
const long ScheduleDialog::ID_STATICTEXT9 = wxNewId();
const long ScheduleDialog::ID_STATICTEXT10 = wxNewId();
const long ScheduleDialog::ID_CHECKBOX8 = wxNewId();
const long ScheduleDialog::ID_CHECKBOX7 = wxNewId();
const long ScheduleDialog::ID_CHECKBOX6 = wxNewId();
const long ScheduleDialog::ID_CHECKBOX5 = wxNewId();
const long ScheduleDialog::ID_CHECKBOX4 = wxNewId();
const long ScheduleDialog::ID_CHECKBOX3 = wxNewId();
const long ScheduleDialog::ID_CHECKBOX2 = wxNewId();
const long ScheduleDialog::ID_STATICTEXT16 = wxNewId();
const long ScheduleDialog::ID_SPINCTRL3 = wxNewId();
const long ScheduleDialog::ID_STATICTEXT17 = wxNewId();
const long ScheduleDialog::ID_SPINCTRL4 = wxNewId();
const long ScheduleDialog::ID_STATICTEXT18 = wxNewId();
const long ScheduleDialog::ID_STATICTEXT_SKIPDATES = wxNewId();
const long ScheduleDialog::ID_LISTBOX_SKIPDATES = wxNewId();
const long ScheduleDialog::ID_DATEPICKERCTRL_SKIP = wxNewId();
const long ScheduleDialog::ID_BUTTON_ADDSKIP = wxNewId();
const long ScheduleDialog::ID_BUTTON_REMOVESKIP = wxNewId();
const long ScheduleDialog::ID_STATICTEXT12 = wxNewId();
const long ScheduleDialog::ID_TEXTCTRL2 = wxNewId();
const long ScheduleDialog::ID_STATICTEXT20 = wxNewId();
const long ScheduleDialog::ID_SPINCTRL5 = wxNewId();
const long ScheduleDialog::ID_STATICTEXT11 = wxNewId();
const long ScheduleDialog::ID_TEXTCTRL1 = wxNewId();
const long ScheduleDialog::ID_STATICTEXT21 = wxNewId();
const long ScheduleDialog::ID_SPINCTRL6 = wxNewId();
const long ScheduleDialog::ID_CHECKBOX12 = wxNewId();
const long ScheduleDialog::ID_STATICTEXT_OFFACTION = wxNewId();
const long ScheduleDialog::ID_CHOICE_OFFACTION = wxNewId();
const long ScheduleDialog::ID_STATICTEXT19 = wxNewId();
const long ScheduleDialog::ID_CHOICE1 = wxNewId();
const long ScheduleDialog::ID_CHECKBOX9 = wxNewId();
const long ScheduleDialog::ID_STATICTEXT13 = wxNewId();
const long ScheduleDialog::ID_SPINCTRL1 = wxNewId();
const long ScheduleDialog::ID_CHECKBOX10 = wxNewId();
const long ScheduleDialog::ID_STATICTEXT14 = wxNewId();
const long ScheduleDialog::ID_SPINCTRL2 = wxNewId();
const long ScheduleDialog::ID_STATICTEXT_NEXTRUNSLABEL = wxNewId();
const long ScheduleDialog::ID_STATICTEXT_NEXTRUNS = wxNewId();
const long ScheduleDialog::ID_BUTTON1 = wxNewId();
const long ScheduleDialog::ID_BUTTON2 = wxNewId();
//*)

BEGIN_EVENT_TABLE(ScheduleDialog,wxDialog)
	//(*EventTable(ScheduleDialog)
	//*)
END_EVENT_TABLE()

ScheduleDialog::ScheduleDialog(wxWindow* parent, Schedule* schedule, wxWindowID id,const wxPoint& pos,const wxSize& size)
{
    _schedule = schedule;

	//(*Initialize(ScheduleDialog)
	wxBoxSizer* BoxSizer1;
	wxBoxSizer* BoxSizer_Main;
	wxFlexGridSizer* FlexGridSizer1;
	wxFlexGridSizer* FlexGridSizer2;
	wxFlexGridSizer* FlexGridSizer3;
	wxFlexGridSizer* FlexGridSizer4;
	wxFlexGridSizer* FlexGridSizer5;
	wxFlexGridSizer* FlexGridSizer6;
	wxFlexGridSizer* FlexGridSizer7;
	wxFlexGridSizer* FlexGridSizer8;
	wxFlexGridSizer* FlexGridSizer9;

	Create(parent, id, _("Schedule Playlist"), wxDefaultPosition, wxDefaultSize, wxCAPTION|wxRESIZE_BORDER|wxMAXIMIZE_BOX, _T("id"));
	SetClientSize(wxDefaultSize);
	Move(wxDefaultPosition);
	BoxSizer_Main = new wxBoxSizer(wxVERTICAL);
	ScrolledWindow_Fields = new wxScrolledWindow(this, ID_SCROLLEDWINDOW_FIELDS, wxDefaultPosition, wxDefaultSize, wxVSCROLL, _T("ID_SCROLLEDWINDOW_FIELDS"));
	FlexGridSizer1 = new wxFlexGridSizer(0, 2, 0, 0);
	FlexGridSizer1->Add(-1,-1,1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
	CheckBox_Enabled = new wxCheckBox(ScrolledWindow_Fields, ID_CHECKBOX11, _("Enabled"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_CHECKBOX11"));
	CheckBox_Enabled->SetValue(false);
	FlexGridSizer1->Add(CheckBox_Enabled, 1, wxALL|wxEXPAND, 5);
	StaticText15 = new wxStaticText(ScrolledWindow_Fields, ID_STATICTEXT15, _("Name:"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT15"));
	FlexGridSizer1->Add(StaticText15, 1, wxALL|wxALIGN_LEFT|wxALIGN_CENTER_VERTICAL, 5);
	TextCtrl_Name = new wxTextCtrl(ScrolledWindow_Fields, ID_TEXTCTRL3, wxEmptyString, wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_TEXTCTRL3"));
	FlexGridSizer1->Add(TextCtrl_Name, 1, wxALL|wxEXPAND, 5);
	StaticText1 = new wxStaticText(ScrolledWindow_Fields, ID_STATICTEXT1, _("Start Date:"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT1"));
	FlexGridSizer1->Add(StaticText1, 1, wxALL|wxALIGN_LEFT|wxALIGN_CENTER_VERTICAL, 5);
	DatePickerCtrl_Start = new wxDatePickerCtrl(ScrolledWindow_Fields, ID_DATEPICKERCTRL1, wxDefaultDateTime, wxDefaultPosition, wxDefaultSize, wxDP_DEFAULT|wxDP_SHOWCENTURY, wxDefaultValidator, _T("ID_DATEPICKERCTRL1"));
	FlexGridSizer1->Add(DatePickerCtrl_Start, 1, wxALL|wxEXPAND, 5);
	StaticText_StartHoliday = new wxStaticText(ScrolledWindow_Fields, ID_STATICTEXT_STARTHOLIDAY, _("Or holiday:"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT_STARTHOLIDAY"));
	FlexGridSizer1->Add(StaticText_StartHoliday, 1, wxALL|wxALIGN_LEFT|wxALIGN_CENTER_VERTICAL, 5);
	FlexGridSizer7 = new wxFlexGridSizer(0, 3, 0, 0);
	FlexGridSizer7->AddGrowableCol(0);
	Choice_StartHoliday = new wxChoice(ScrolledWindow_Fields, ID_CHOICE_STARTHOLIDAY, wxDefaultPosition, wxDefaultSize, 0, 0, 0, wxDefaultValidator, _T("ID_CHOICE_STARTHOLIDAY"));
	Choice_StartHoliday->SetToolTip(_("Follow a holiday instead of a fixed date. The date is worked out again each year."));
	FlexGridSizer7->Add(Choice_StartHoliday, 1, wxALL|wxEXPAND, 5);
	SpinCtrl_StartHolidayOffset = new wxSpinCtrl(ScrolledWindow_Fields, ID_SPINCTRL_STARTHOLIDAYOFFSET, _T("0"), wxDefaultPosition, wxDefaultSize, 0, -100, 100, 0, _T("ID_SPINCTRL_STARTHOLIDAYOFFSET"));
	SpinCtrl_StartHolidayOffset->SetValue(_T("0"));
	SpinCtrl_StartHolidayOffset->SetToolTip(_("Days after (or, if negative, before) the holiday"));
	FlexGridSizer7->Add(SpinCtrl_StartHolidayOffset, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
	StaticText_StartHolidayDays = new wxStaticText(ScrolledWindow_Fields, ID_STATICTEXT_STARTHOLIDAYDAYS, _("days"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT_STARTHOLIDAYDAYS"));
	FlexGridSizer7->Add(StaticText_StartHolidayDays, 1, wxALL|wxALIGN_LEFT|wxALIGN_CENTER_VERTICAL, 5);
	FlexGridSizer1->Add(FlexGridSizer7, 1, wxALL|wxEXPAND, 0);
	StaticText2 = new wxStaticText(ScrolledWindow_Fields, ID_STATICTEXT2, _("End Date:"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT2"));
	FlexGridSizer1->Add(StaticText2, 1, wxALL|wxALIGN_LEFT|wxALIGN_CENTER_VERTICAL, 5);
	DatePickerCtrl_End = new wxDatePickerCtrl(ScrolledWindow_Fields, ID_DATEPICKERCTRL2, wxDefaultDateTime, wxDefaultPosition, wxDefaultSize, wxDP_DEFAULT|wxDP_SHOWCENTURY, wxDefaultValidator, _T("ID_DATEPICKERCTRL2"));
	FlexGridSizer1->Add(DatePickerCtrl_End, 1, wxALL|wxEXPAND, 5);
	StaticText_EndHoliday = new wxStaticText(ScrolledWindow_Fields, ID_STATICTEXT_ENDHOLIDAY, _("Or holiday:"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT_ENDHOLIDAY"));
	FlexGridSizer1->Add(StaticText_EndHoliday, 1, wxALL|wxALIGN_LEFT|wxALIGN_CENTER_VERTICAL, 5);
	FlexGridSizer8 = new wxFlexGridSizer(0, 3, 0, 0);
	FlexGridSizer8->AddGrowableCol(0);
	Choice_EndHoliday = new wxChoice(ScrolledWindow_Fields, ID_CHOICE_ENDHOLIDAY, wxDefaultPosition, wxDefaultSize, 0, 0, 0, wxDefaultValidator, _T("ID_CHOICE_ENDHOLIDAY"));
	Choice_EndHoliday->SetToolTip(_("Follow a holiday instead of a fixed date. The date is worked out again each year."));
	FlexGridSizer8->Add(Choice_EndHoliday, 1, wxALL|wxEXPAND, 5);
	SpinCtrl_EndHolidayOffset = new wxSpinCtrl(ScrolledWindow_Fields, ID_SPINCTRL_ENDHOLIDAYOFFSET, _T("0"), wxDefaultPosition, wxDefaultSize, 0, -100, 100, 0, _T("ID_SPINCTRL_ENDHOLIDAYOFFSET"));
	SpinCtrl_EndHolidayOffset->SetValue(_T("0"));
	SpinCtrl_EndHolidayOffset->SetToolTip(_("Days after (or, if negative, before) the holiday"));
	FlexGridSizer8->Add(SpinCtrl_EndHolidayOffset, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
	StaticText_EndHolidayDays = new wxStaticText(ScrolledWindow_Fields, ID_STATICTEXT_ENDHOLIDAYDAYS, _("days"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT_ENDHOLIDAYDAYS"));
	FlexGridSizer8->Add(StaticText_EndHolidayDays, 1, wxALL|wxALIGN_LEFT|wxALIGN_CENTER_VERTICAL, 5);
	FlexGridSizer1->Add(FlexGridSizer8, 1, wxALL|wxEXPAND, 0);
	FlexGridSizer1->Add(-1,-1,1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
	CheckBox_EveryYear = new wxCheckBox(ScrolledWindow_Fields, ID_CHECKBOX1, _("Every year"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_CHECKBOX1"));
	CheckBox_EveryYear->SetValue(false);
	FlexGridSizer1->Add(CheckBox_EveryYear, 1, wxALL|wxEXPAND, 5);
	StaticText3 = new wxStaticText(ScrolledWindow_Fields, ID_STATICTEXT3, _("Days of Week:"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT3"));
	FlexGridSizer1->Add(StaticText3, 1, wxALL|wxALIGN_LEFT|wxALIGN_CENTER_VERTICAL, 5);
	FlexGridSizer2 = new wxFlexGridSizer(2, 7, 0, 0);
	StaticText4 = new wxStaticText(ScrolledWindow_Fields, ID_STATICTEXT4, _("M"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT4"));
	FlexGridSizer2->Add(StaticText4, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
	StaticText5 = new wxStaticText(ScrolledWindow_Fields, ID_STATICTEXT5, _("Tu"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT5"));
	FlexGridSizer2->Add(StaticText5, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
	StaticText6 = new wxStaticText(ScrolledWindow_Fields, ID_STATICTEXT6, _("W"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT6"));
	FlexGridSizer2->Add(StaticText6, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
	StaticText7 = new wxStaticText(ScrolledWindow_Fields, ID_STATICTEXT7, _("Th"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT7"));
	FlexGridSizer2->Add(StaticText7, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
	StaticText8 = new wxStaticText(ScrolledWindow_Fields, ID_STATICTEXT8, _("F"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT8"));
	FlexGridSizer2->Add(StaticText8, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
	StaticText9 = new wxStaticText(ScrolledWindow_Fields, ID_STATICTEXT9, _("Sa"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT9"));
	FlexGridSizer2->Add(StaticText9, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
	StaticText10 = new wxStaticText(ScrolledWindow_Fields, ID_STATICTEXT10, _("Su"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT10"));
	FlexGridSizer2->Add(StaticText10, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
	CheckBox_Mon = new wxCheckBox(ScrolledWindow_Fields, ID_CHECKBOX8, wxEmptyString, wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_CHECKBOX8"));
	CheckBox_Mon->SetValue(false);
	FlexGridSizer2->Add(CheckBox_Mon, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
	CheckBox_Tue = new wxCheckBox(ScrolledWindow_Fields, ID_CHECKBOX7, wxEmptyString, wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_CHECKBOX7"));
	CheckBox_Tue->SetValue(false);
	FlexGridSizer2->Add(CheckBox_Tue, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
	CheckBox_Wed = new wxCheckBox(ScrolledWindow_Fields, ID_CHECKBOX6, wxEmptyString, wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_CHECKBOX6"));
	CheckBox_Wed->SetValue(false);
	FlexGridSizer2->Add(CheckBox_Wed, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
	CheckBox_Thu = new wxCheckBox(ScrolledWindow_Fields, ID_CHECKBOX5, wxEmptyString, wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_CHECKBOX5"));
	CheckBox_Thu->SetValue(false);
	FlexGridSizer2->Add(CheckBox_Thu, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
	CheckBox_Fri = new wxCheckBox(ScrolledWindow_Fields, ID_CHECKBOX4, wxEmptyString, wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_CHECKBOX4"));
	CheckBox_Fri->SetValue(false);
	FlexGridSizer2->Add(CheckBox_Fri, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
	CheckBox_Sat = new wxCheckBox(ScrolledWindow_Fields, ID_CHECKBOX3, wxEmptyString, wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_CHECKBOX3"));
	CheckBox_Sat->SetValue(false);
	FlexGridSizer2->Add(CheckBox_Sat, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
	CheckBox_Sun = new wxCheckBox(ScrolledWindow_Fields, ID_CHECKBOX2, wxEmptyString, wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_CHECKBOX2"));
	CheckBox_Sun->SetValue(false);
	FlexGridSizer2->Add(CheckBox_Sun, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
	FlexGridSizer1->Add(FlexGridSizer2, 1, wxALL|wxEXPAND, 5);
	StaticText16 = new wxStaticText(ScrolledWindow_Fields, ID_STATICTEXT16, _("Every nth day:"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT16"));
	FlexGridSizer1->Add(StaticText16, 1, wxALL|wxALIGN_LEFT|wxALIGN_CENTER_VERTICAL, 5);
	FlexGridSizer4 = new wxFlexGridSizer(0, 4, 0, 0);
	SpinCtrl_NthDay = new wxSpinCtrl(ScrolledWindow_Fields, ID_SPINCTRL3, _T("1"), wxDefaultPosition, wxDefaultSize, 0, 1, 14, 1, _T("ID_SPINCTRL3"));
	SpinCtrl_NthDay->SetValue(_T("1"));
	FlexGridSizer4->Add(SpinCtrl_NthDay, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
	StaticText17 = new wxStaticText(ScrolledWindow_Fields, ID_STATICTEXT17, _("Offset"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT17"));
	FlexGridSizer4->Add(StaticText17, 1, wxALL|wxALIGN_LEFT|wxALIGN_CENTER_VERTICAL, 5);
	SpinCtrl_NthDayOffset = new wxSpinCtrl(ScrolledWindow_Fields, ID_SPINCTRL4, _T("0"), wxDefaultPosition, wxDefaultSize, 0, 0, 13, 0, _T("ID_SPINCTRL4"));
	SpinCtrl_NthDayOffset->SetValue(_T("0"));
	FlexGridSizer4->Add(SpinCtrl_NthDayOffset, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
	StaticText_NextDay = new wxStaticText(ScrolledWindow_Fields, ID_STATICTEXT18, _("2000-01-01"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT18"));
	FlexGridSizer4->Add(StaticText_NextDay, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
	FlexGridSizer1->Add(FlexGridSizer4, 1, wxALL|wxEXPAND, 5);
	StaticText_SkipDates = new wxStaticText(ScrolledWindow_Fields, ID_STATICTEXT_SKIPDATES, _("Skip dates:"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT_SKIPDATES"));
	FlexGridSizer1->Add(StaticText_SkipDates, 1, wxALL|wxALIGN_LEFT|wxALIGN_TOP, 5);
	FlexGridSizer9 = new wxFlexGridSizer(0, 2, 0, 0);
	FlexGridSizer9->AddGrowableCol(0);
	FlexGridSizer9->AddGrowableRow(0);
	ListBox_SkipDates = new wxListBox(ScrolledWindow_Fields, ID_LISTBOX_SKIPDATES, wxDefaultPosition, wxDLG_UNIT(ScrolledWindow_Fields,wxSize(-1,50)), 0, 0, wxLB_EXTENDED|wxLB_SORT, wxDefaultValidator, _T("ID_LISTBOX_SKIPDATES"));
	ListBox_SkipDates->SetToolTip(_("Nights this schedule does not run, including the hours after midnight. When the schedule repeats every year only the month and day are used."));
	FlexGridSizer9->Add(ListBox_SkipDates, 1, wxALL|wxEXPAND, 5);
	BoxSizer1 = new wxBoxSizer(wxVERTICAL);
	DatePickerCtrl_Skip = new wxDatePickerCtrl(ScrolledWindow_Fields, ID_DATEPICKERCTRL_SKIP, wxDefaultDateTime, wxDefaultPosition, wxDefaultSize, wxDP_DEFAULT|wxDP_SHOWCENTURY, wxDefaultValidator, _T("ID_DATEPICKERCTRL_SKIP"));
	BoxSizer1->Add(DatePickerCtrl_Skip, 0, wxALL|wxEXPAND, 5);
	Button_AddSkipDate = new wxButton(ScrolledWindow_Fields, ID_BUTTON_ADDSKIP, _("Add"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_BUTTON_ADDSKIP"));
	BoxSizer1->Add(Button_AddSkipDate, 0, wxALL|wxEXPAND, 5);
	Button_RemoveSkipDate = new wxButton(ScrolledWindow_Fields, ID_BUTTON_REMOVESKIP, _("Remove"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_BUTTON_REMOVESKIP"));
	BoxSizer1->Add(Button_RemoveSkipDate, 0, wxALL|wxEXPAND, 5);
	FlexGridSizer9->Add(BoxSizer1, 0, wxEXPAND, 0);
	FlexGridSizer1->Add(FlexGridSizer9, 1, wxALL|wxEXPAND, 0);
	StaticText12 = new wxStaticText(ScrolledWindow_Fields, ID_STATICTEXT12, _("On Time:"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT12"));
	FlexGridSizer1->Add(StaticText12, 1, wxALL|wxALIGN_LEFT|wxALIGN_CENTER_VERTICAL, 5);
	FlexGridSizer5 = new wxFlexGridSizer(0, 3, 0, 0);
	FlexGridSizer5->AddGrowableCol(0);
	TextCtrl_OnTime = new wxTextCtrl(ScrolledWindow_Fields, ID_TEXTCTRL2, _("19:00"), wxDefaultPosition, wxDefaultSize, wxTE_RIGHT, wxDefaultValidator, _T("ID_TEXTCTRL2"));
	TextCtrl_OnTime->SetToolTip(_("A time such as 19:30, or sunrise, sunset, dawn or dusk. Dawn and dusk are civil twilight, when the sun is 6 degrees below the horizon."));
	FlexGridSizer5->Add(TextCtrl_OnTime, 1, wxALL|wxEXPAND, 5);
	StaticText_OnOffsetMins = new wxStaticText(ScrolledWindow_Fields, ID_STATICTEXT20, _("Offset Mins:"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT20"));
	FlexGridSizer5->Add(StaticText_OnOffsetMins, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
	SpinCtrl_OnOffsetMins = new wxSpinCtrl(ScrolledWindow_Fields, ID_SPINCTRL5, _T("0"), wxDefaultPosition, wxDefaultSize, 0, -120, 120, 0, _T("ID_SPINCTRL5"));
	SpinCtrl_OnOffsetMins->SetValue(_T("0"));
	FlexGridSizer5->Add(SpinCtrl_OnOffsetMins, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
	FlexGridSizer1->Add(FlexGridSizer5, 1, wxALL|wxEXPAND, 5);
	StaticText11 = new wxStaticText(ScrolledWindow_Fields, ID_STATICTEXT11, _("Off Time:"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT11"));
	FlexGridSizer1->Add(StaticText11, 1, wxALL|wxALIGN_LEFT|wxALIGN_CENTER_VERTICAL, 5);
	FlexGridSizer6 = new wxFlexGridSizer(0, 3, 0, 0);
	FlexGridSizer6->AddGrowableCol(0);
	TextCtrl_OffTime = new wxTextCtrl(ScrolledWindow_Fields, ID_TEXTCTRL1, _("22:00"), wxDefaultPosition, wxDefaultSize, wxTE_RIGHT, wxDefaultValidator, _T("ID_TEXTCTRL1"));
	TextCtrl_OffTime->SetToolTip(_("A time such as 19:30, or sunrise, sunset, dawn or dusk. Dawn and dusk are civil twilight, when the sun is 6 degrees below the horizon."));
	FlexGridSizer6->Add(TextCtrl_OffTime, 1, wxALL|wxEXPAND, 5);
	StaticText_OffOffsetMins = new wxStaticText(ScrolledWindow_Fields, ID_STATICTEXT21, _("Offset Mins:"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT21"));
	FlexGridSizer6->Add(StaticText_OffOffsetMins, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
	SpinCtrl_OffOffsetMins = new wxSpinCtrl(ScrolledWindow_Fields, ID_SPINCTRL6, _T("0"), wxDefaultPosition, wxDefaultSize, 0, -120, 120, 0, _T("ID_SPINCTRL6"));
	SpinCtrl_OffOffsetMins->SetValue(_T("0"));
	FlexGridSizer6->Add(SpinCtrl_OffOffsetMins, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
	FlexGridSizer1->Add(FlexGridSizer6, 1, wxALL|wxEXPAND, 5);
	FlexGridSizer1->Add(-1,-1,1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
	CheckBox_GracefullyInterrupt = new wxCheckBox(ScrolledWindow_Fields, ID_CHECKBOX12, _("Gracefully interrupt any lower priority playing schedule"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_CHECKBOX12"));
	CheckBox_GracefullyInterrupt->SetValue(false);
	FlexGridSizer1->Add(CheckBox_GracefullyInterrupt, 1, wxALL|wxEXPAND, 5);
	StaticText_OffAction = new wxStaticText(ScrolledWindow_Fields, ID_STATICTEXT_OFFACTION, _("At off time:"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT_OFFACTION"));
	FlexGridSizer1->Add(StaticText_OffAction, 1, wxALL|wxALIGN_LEFT|wxALIGN_CENTER_VERTICAL, 5);
	Choice_OffAction = new wxChoice(ScrolledWindow_Fields, ID_CHOICE_OFFACTION, wxDefaultPosition, wxDefaultSize, 0, 0, 0, wxDefaultValidator, _T("ID_CHOICE_OFFACTION"));
	Choice_OffAction->SetSelection( Choice_OffAction->Append(_("Stop gracefully (finish the current step)")) );
	Choice_OffAction->Append(_("Hard stop"));
	Choice_OffAction->Append(_("Stop at the end of the playlist loop"));
	Choice_OffAction->SetToolTip(_("What happens when the off time arrives. Stopping gracefully or at the end of the loop also plays the playlist\'s last step if it is set to play once at the end."));
	FlexGridSizer1->Add(Choice_OffAction, 1, wxALL|wxEXPAND, 5);
	StaticText18 = new wxStaticText(ScrolledWindow_Fields, ID_STATICTEXT19, _("Refire frequency:"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT19"));
	FlexGridSizer1->Add(StaticText18, 1, wxALL|wxALIGN_LEFT|wxALIGN_CENTER_VERTICAL, 5);
	Choice_FireFrequency = new wxChoice(ScrolledWindow_Fields, ID_CHOICE1, wxDefaultPosition, wxDefaultSize, 0, 0, 0, wxDefaultValidator, _T("ID_CHOICE1"));
	Choice_FireFrequency->SetSelection( Choice_FireFrequency->Append(_("Fire once")) );
	Choice_FireFrequency->Append(_("Fire every 90 minutes"));
	Choice_FireFrequency->Append(_("Fire every hour"));
	Choice_FireFrequency->Append(_("Fire every 30 minutes"));
	Choice_FireFrequency->Append(_("Fire every 20 minutes"));
	Choice_FireFrequency->Append(_("Fire every 15 minutes"));
	Choice_FireFrequency->Append(_("Fire every 10 minutes"));
	FlexGridSizer1->Add(Choice_FireFrequency, 1, wxALL|wxEXPAND, 5);
	FlexGridSizer1->Add(-1,-1,1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
	CheckBox_Loop = new wxCheckBox(ScrolledWindow_Fields, ID_CHECKBOX9, _("Loop"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_CHECKBOX9"));
	CheckBox_Loop->SetValue(false);
	FlexGridSizer1->Add(CheckBox_Loop, 1, wxALL|wxEXPAND, 5);
	StaticText13 = new wxStaticText(ScrolledWindow_Fields, ID_STATICTEXT13, _("Max Loops:"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT13"));
	FlexGridSizer1->Add(StaticText13, 1, wxALL|wxALIGN_LEFT|wxALIGN_CENTER_VERTICAL, 5);
	SpinCtrl_MaxLoops = new wxSpinCtrl(ScrolledWindow_Fields, ID_SPINCTRL1, _T("0"), wxDefaultPosition, wxDefaultSize, 0, 0, 100, 0, _T("ID_SPINCTRL1"));
	SpinCtrl_MaxLoops->SetValue(_T("0"));
	FlexGridSizer1->Add(SpinCtrl_MaxLoops, 1, wxALL|wxEXPAND, 5);
	FlexGridSizer1->Add(-1,-1,1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
	CheckBox_Shuffle = new wxCheckBox(ScrolledWindow_Fields, ID_CHECKBOX10, _("Shuffle"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_CHECKBOX10"));
	CheckBox_Shuffle->SetValue(false);
	FlexGridSizer1->Add(CheckBox_Shuffle, 1, wxALL|wxEXPAND, 5);
	StaticText14 = new wxStaticText(ScrolledWindow_Fields, ID_STATICTEXT14, _("Priority:"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT14"));
	FlexGridSizer1->Add(StaticText14, 1, wxALL|wxALIGN_LEFT|wxALIGN_CENTER_VERTICAL, 5);
	SpinCtrl_Priority = new wxSpinCtrl(ScrolledWindow_Fields, ID_SPINCTRL2, _T("5"), wxDefaultPosition, wxDefaultSize, 0, 1, 10, 5, _T("ID_SPINCTRL2"));
	SpinCtrl_Priority->SetValue(_T("5"));
	FlexGridSizer1->Add(SpinCtrl_Priority, 1, wxALL|wxEXPAND, 5);
	StaticText_NextRunsLabel = new wxStaticText(ScrolledWindow_Fields, ID_STATICTEXT_NEXTRUNSLABEL, _("Next runs:"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT_NEXTRUNSLABEL"));
	FlexGridSizer1->Add(StaticText_NextRunsLabel, 1, wxALL|wxALIGN_LEFT|wxALIGN_TOP, 5);
	StaticText_NextRuns = new wxStaticText(ScrolledWindow_Fields, ID_STATICTEXT_NEXTRUNS, _("-\n-\n-"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT_NEXTRUNS"));
	StaticText_NextRuns->SetToolTip(_("The next three times this schedule starts, with the settings above"));
	FlexGridSizer1->Add(StaticText_NextRuns, 1, wxALL|wxEXPAND, 5);
	ScrolledWindow_Fields->SetSizer(FlexGridSizer1);
	FlexGridSizer1->Fit(ScrolledWindow_Fields);
	FlexGridSizer1->SetSizeHints(ScrolledWindow_Fields);
	BoxSizer_Main->Add(ScrolledWindow_Fields, 1, wxEXPAND, 0);
	FlexGridSizer3 = new wxFlexGridSizer(0, 2, 0, 0);
	Button_Ok = new wxButton(this, ID_BUTTON1, _("Ok"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_BUTTON1"));
	Button_Ok->SetDefault();
	FlexGridSizer3->Add(Button_Ok, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
	Button_Cancel = new wxButton(this, ID_BUTTON2, _("Cancel"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_BUTTON2"));
	FlexGridSizer3->Add(Button_Cancel, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
	BoxSizer_Main->Add(FlexGridSizer3, 0, wxALL|wxALIGN_CENTER_HORIZONTAL, 5);
	SetSizer(BoxSizer_Main);
	BoxSizer_Main->Fit(this);
	BoxSizer_Main->SetSizeHints(this);

	Connect(ID_TEXTCTRL3,wxEVT_COMMAND_TEXT_UPDATED,(wxObjectEventFunction)&ScheduleDialog::OnTextCtrl_NameText);
	Connect(ID_DATEPICKERCTRL1,wxEVT_DATE_CHANGED,(wxObjectEventFunction)&ScheduleDialog::OnDatePickerCtrl_StartChanged);
	Connect(ID_CHOICE_STARTHOLIDAY,wxEVT_COMMAND_CHOICE_SELECTED,(wxObjectEventFunction)&ScheduleDialog::OnChoice_HolidaySelect);
	Connect(ID_SPINCTRL_STARTHOLIDAYOFFSET,wxEVT_COMMAND_SPINCTRL_UPDATED,(wxObjectEventFunction)&ScheduleDialog::OnSpinCtrl_HolidayOffsetChange);
	Connect(ID_DATEPICKERCTRL2,wxEVT_DATE_CHANGED,(wxObjectEventFunction)&ScheduleDialog::OnDatePickerCtrl_EndChanged);
	Connect(ID_CHOICE_ENDHOLIDAY,wxEVT_COMMAND_CHOICE_SELECTED,(wxObjectEventFunction)&ScheduleDialog::OnChoice_HolidaySelect);
	Connect(ID_SPINCTRL_ENDHOLIDAYOFFSET,wxEVT_COMMAND_SPINCTRL_UPDATED,(wxObjectEventFunction)&ScheduleDialog::OnSpinCtrl_HolidayOffsetChange);
	Connect(ID_CHECKBOX8,wxEVT_COMMAND_CHECKBOX_CLICKED,(wxObjectEventFunction)&ScheduleDialog::OnCheckBox_DOWClick);
	Connect(ID_CHECKBOX7,wxEVT_COMMAND_CHECKBOX_CLICKED,(wxObjectEventFunction)&ScheduleDialog::OnCheckBox_DOWClick);
	Connect(ID_CHECKBOX6,wxEVT_COMMAND_CHECKBOX_CLICKED,(wxObjectEventFunction)&ScheduleDialog::OnCheckBox_DOWClick);
	Connect(ID_CHECKBOX5,wxEVT_COMMAND_CHECKBOX_CLICKED,(wxObjectEventFunction)&ScheduleDialog::OnCheckBox_DOWClick);
	Connect(ID_CHECKBOX4,wxEVT_COMMAND_CHECKBOX_CLICKED,(wxObjectEventFunction)&ScheduleDialog::OnCheckBox_DOWClick);
	Connect(ID_CHECKBOX3,wxEVT_COMMAND_CHECKBOX_CLICKED,(wxObjectEventFunction)&ScheduleDialog::OnCheckBox_DOWClick);
	Connect(ID_CHECKBOX2,wxEVT_COMMAND_CHECKBOX_CLICKED,(wxObjectEventFunction)&ScheduleDialog::OnCheckBox_DOWClick);
	Connect(ID_SPINCTRL3,wxEVT_COMMAND_SPINCTRL_UPDATED,(wxObjectEventFunction)&ScheduleDialog::OnSpinCtrl_NthDayChange);
	Connect(ID_SPINCTRL4,wxEVT_COMMAND_SPINCTRL_UPDATED,(wxObjectEventFunction)&ScheduleDialog::OnSpinCtrl_NthDayOffsetChange);
	Connect(ID_LISTBOX_SKIPDATES,wxEVT_COMMAND_LISTBOX_SELECTED,(wxObjectEventFunction)&ScheduleDialog::OnListBox_SkipDatesSelect);
	Connect(ID_BUTTON_ADDSKIP,wxEVT_COMMAND_BUTTON_CLICKED,(wxObjectEventFunction)&ScheduleDialog::OnButton_AddSkipDateClick);
	Connect(ID_BUTTON_REMOVESKIP,wxEVT_COMMAND_BUTTON_CLICKED,(wxObjectEventFunction)&ScheduleDialog::OnButton_RemoveSkipDateClick);
	Connect(ID_TEXTCTRL2,wxEVT_COMMAND_TEXT_UPDATED,(wxObjectEventFunction)&ScheduleDialog::OnTextCtrl_OnTimeText);
	Connect(ID_TEXTCTRL1,wxEVT_COMMAND_TEXT_UPDATED,(wxObjectEventFunction)&ScheduleDialog::OnTextCtrl_OffTimeText);
	Connect(ID_CHOICE_OFFACTION,wxEVT_COMMAND_CHOICE_SELECTED,(wxObjectEventFunction)&ScheduleDialog::OnChoice_OffActionSelect);
	Connect(ID_CHOICE1,wxEVT_COMMAND_CHOICE_SELECTED,(wxObjectEventFunction)&ScheduleDialog::OnChoice_FireFrequencySelect);
	Connect(ID_BUTTON1,wxEVT_COMMAND_BUTTON_CLICKED,(wxObjectEventFunction)&ScheduleDialog::OnButton_OkClick);
	Connect(ID_BUTTON2,wxEVT_COMMAND_BUTTON_CLICKED,(wxObjectEventFunction)&ScheduleDialog::OnButton_CancelClick);
	//*)

    Connect(ID_TEXTCTRL1, wxEVT_KILL_FOCUS, (wxObjectEventFunction)&ScheduleDialog::OnTextCtrl_OffKillFocus);
    Connect(ID_TEXTCTRL2, wxEVT_KILL_FOCUS, (wxObjectEventFunction)&ScheduleDialog::OnTextCtrl_OnKillFocus);
    // whether the dates may run past New Year (and which year a holiday end falls in) depends on every year
    CheckBox_EveryYear->Bind(wxEVT_CHECKBOX, [this](wxCommandEvent&) { ValidateWindow(); });

	// Allow schedule priorities to go to 11 which puts the schedule above queued playlists
	SpinCtrl_Priority->SetRange(1,Schedule::GetMaxSchedulePriority());

	Choice_FireFrequency->Append(_("Fire every 5 minutes"));
#ifdef _DEBUG
	Choice_FireFrequency->Append(_("Fire every 2 minutes"));
#endif


    TextCtrl_Name->SetValue(schedule->GetName());
    TextCtrl_OnTime->SetValue(schedule->GetStartTimeAsString());
    TextCtrl_OffTime->SetValue(schedule->GetEndTimeAsString());
    SpinCtrl_Priority->SetValue(schedule->GetPriority());
    SpinCtrl_MaxLoops->SetValue(schedule->GetLoops());
    DatePickerCtrl_Start->SetValue(schedule->GetEffectiveStartDate());
    DatePickerCtrl_End->SetValue(schedule->GetEffectiveEndDate());
    CheckBox_EveryYear->SetValue(schedule->GetEveryYear());
    CheckBox_Loop->SetValue(schedule->GetLoop());
    CheckBox_GracefullyInterrupt->SetValue(schedule->GetGracefullyInterrupt());
    CheckBox_Shuffle->SetValue(schedule->GetRandom());
    CheckBox_Mon->SetValue(schedule->IsOnDOW("Mon"));
    CheckBox_Tue->SetValue(schedule->IsOnDOW("Tue"));
    CheckBox_Wed->SetValue(schedule->IsOnDOW("Wed"));
    CheckBox_Thu->SetValue(schedule->IsOnDOW("Thu"));
    CheckBox_Fri->SetValue(schedule->IsOnDOW("Fri"));
    CheckBox_Sat->SetValue(schedule->IsOnDOW("Sat"));
    CheckBox_Sun->SetValue(schedule->IsOnDOW("Sun"));
    CheckBox_Enabled->SetValue(schedule->GetEnabled());
    SpinCtrl_NthDay->SetValue(schedule->GetNthDay());
    SpinCtrl_NthDayOffset->SetValue(schedule->GetNthDayOffset());
    if (!Choice_FireFrequency->SetStringSelection(schedule->GetFireFrequency())) {
        // eg "Fire every 2 minutes", only offered in debug builds: keep it rather than saving it back as "Fire once"
        Choice_FireFrequency->SetSelection(Choice_FireFrequency->Append(schedule->GetFireFrequency()));
    }
	SpinCtrl_OnOffsetMins->SetValue(schedule->GetOnOffsetMins());
	SpinCtrl_OffOffsetMins->SetValue(schedule->GetOffOffsetMins());
    // a hard stop wins if an edited file has both
    Choice_OffAction->SetSelection(schedule->IsHardStop() ? 1 : (schedule->IsStopAtEndOfLoop() ? 2 : 0));
    for (const auto& d : schedule->GetSkipDates()) {
        ListBox_SkipDates->Append(d.Format("%Y-%m-%d"));
    }

    // holiday choices: the first entry means "use the date"; then the holidays of the country chosen in the options
    // (and the one in use, even if it is another country's). The client data is the holiday id.
    auto fillHolidays = [](wxChoice* choice, const std::string& selected) {
        choice->Append(_("(use the date)"), new wxStringClientData(""));
        choice->SetSelection(0);
        for (const auto& h : Holidays::All()) {
            if (!Holidays::IsShown(h) && h.id != selected) continue;
            int i = choice->Append(h.name, new wxStringClientData(h.id));
            if (h.id == selected) choice->SetSelection(i);
        }
    };
    fillHolidays(Choice_StartHoliday, schedule->GetStartHoliday());
    fillHolidays(Choice_EndHoliday, schedule->GetEndHoliday());
    SpinCtrl_StartHolidayOffset->SetValue(schedule->GetStartHolidayOffset());
    SpinCtrl_EndHolidayOffset->SetValue(schedule->GetEndHolidayOffset());

    Choice_FireFrequency->SetToolTip("Times are relative to schedule start time.");

    SetEscapeId(Button_Cancel->GetId());

    ValidateWindow();
    SizeToScreen();
}

void ScheduleDialog::SetFieldsMinSize()
{
    // room for the scroll bar, so it never covers the fields when it shows
    const int scrollBar = wxSystemSettings::GetMetric(wxSYS_VSCROLL_X, this);
    const wxSize fields = ScrolledWindow_Fields->GetSizer()->GetMinSize();
    ScrolledWindow_Fields->SetMinSize(wxSize(fields.x + scrollBar, std::min(fields.y, FromDIP(200))));
    // only the minimum: wxSizer::SetSizeHints() would also shrink the dialog to it, so typing in a field that
    // shows or hides a row, or changes the next runs, collapsed the dialog and scrolled the field away (issue #69)
    SetMinClientSize(GetSizer()->ComputeFittingClientSize(this));
}

void ScheduleDialog::SizeToScreen()
{
    // On a small or scaled screen the dialog used to run off the bottom, taking Ok and Cancel with it (issue #32).
    // Now the fields scroll when the dialog is shorter than they need, with Ok and Cancel always showing below them.
    ScrolledWindow_Fields->SetScrollRate(0, FromDIP(10));
    SetFieldsMinSize();
    ScrolledWindow_Fields->FitInside();

    // the size with the fields at their full height
    wxSize want = ClientToWindowSize(GetSizer()->GetMinSize());
    want.y += ScrolledWindow_Fields->GetSizer()->GetMinSize().y - ScrolledWindow_Fields->GetMinSize().y;

    int display = wxDisplay::GetFromWindow(GetParent() != nullptr ? GetParent() : this);
    if (display == wxNOT_FOUND) display = 0;
    const wxRect area = wxDisplay(display).GetClientArea();
    SetSize(std::min(want.x, area.width), std::min(want.y, area.height));

    // centred on xSchedule, but kept on the screen
    CentreOnParent();
    wxRect r = GetRect();
    r.x = std::max(area.x, std::min(r.x, area.GetRight() - r.width + 1));
    r.y = std::max(area.y, std::min(r.y, area.GetBottom() - r.height + 1));
    Move(r.GetPosition());
}

void ScheduleDialog::LayoutFields()
{
    // a row shown or hidden changes how much there is to scroll, and can make the fields wider
    SetFieldsMinSize();
    if (GetSize().x < GetMinSize().x) SetSize(GetMinSize().x, GetSize().y);
    ScrolledWindow_Fields->FitInside();
    ScrolledWindow_Fields->Layout();
    Layout();
}

ScheduleDialog::~ScheduleDialog()
{
	//(*Destroy(ScheduleDialog)
	//*)
}

void ScheduleDialog::ValidateWindow()
{
    if (Choice_FireFrequency->GetStringSelection() == "Fire once")
    {
        SpinCtrl_MaxLoops->Enable();
        CheckBox_Loop->Enable();
    }
    else
    {
        SpinCtrl_MaxLoops->SetValue(0);
        CheckBox_Loop->SetValue(false);
        SpinCtrl_MaxLoops->Disable();
        CheckBox_Loop->Disable();
    }

    // a date that follows a holiday shows the holiday's date (plus the offset) in the year the date field is set to
    const std::string startHoliday = GetHolidayId(Choice_StartHoliday);
    const std::string endHoliday = GetHolidayId(Choice_EndHoliday);
    SpinCtrl_StartHolidayOffset->Enable(!startHoliday.empty());
    SpinCtrl_EndHolidayOffset->Enable(!endHoliday.empty());
    auto resolve = [](const std::string& id, wxDatePickerCtrl* picker, int offset, int yearAdjust) {
        if (id.empty()) return;
        // the field shows the holiday plus the offset, so take the year from before the offset
        wxDateTime d = Holidays::DateFor(id, (picker->GetValue() - wxDateSpan::Days(offset)).GetYear() + yearAdjust);
        if (d.IsValid()) {
            d += wxDateSpan::Days(offset);
            if (!picker->GetValue().IsSameDate(d)) picker->SetValue(d);
        }
    };
    resolve(startHoliday, DatePickerCtrl_Start, SpinCtrl_StartHolidayOffset->GetValue(), 0);
    resolve(endHoliday, DatePickerCtrl_End, SpinCtrl_EndHolidayOffset->GetValue(), 0);
    if (!endHoliday.empty() && !CheckBox_EveryYear->GetValue() && DatePickerCtrl_End->GetValue().GetDateOnly() < DatePickerCtrl_Start->GetValue().GetDateOnly()) {
        // a one off season that ends on a holiday ends on the first one after it starts
        resolve(endHoliday, DatePickerCtrl_End, SpinCtrl_EndHolidayOffset->GetValue(), 1);
    }

    // a season that repeats every year and follows a holiday can run past New Year whatever years the fields show
    const bool datesOk = (CheckBox_EveryYear->GetValue() && (!startHoliday.empty() || !endHoliday.empty())) ||
                         DatePickerCtrl_Start->GetValue().GetDateOnly() <= DatePickerCtrl_End->GetValue().GetDateOnly();

    if (TextCtrl_Name->GetValue() != "" &&
        datesOk &&
        TimesOk() &&
        (CheckBox_Mon->GetValue() ||
            CheckBox_Tue->GetValue() ||
            CheckBox_Wed->GetValue() ||
            CheckBox_Thu->GetValue() ||
            CheckBox_Fri->GetValue() ||
            CheckBox_Sat->GetValue() ||
            CheckBox_Sun->GetValue()
            ))
    {
        Button_Ok->Enable(true);
    }
    else
    {
        Button_Ok->Enable(false);
    }

	auto st = TextCtrl_OnTime->GetValue().Lower();
	if (Schedule::IsSunTime(st.ToStdString())) {
		if (!StaticText_OnOffsetMins->IsShown()) {
			StaticText_OnOffsetMins->Show();
			SpinCtrl_OnOffsetMins->Show();
			LayoutFields();
		}
	}
	else {
		if (StaticText_OnOffsetMins->IsShown()) {
			StaticText_OnOffsetMins->Hide();
			SpinCtrl_OnOffsetMins->Hide();
			SpinCtrl_OnOffsetMins->SetValue(0);
			LayoutFields();
		}
	}

	auto et = TextCtrl_OffTime->GetValue().Lower();
	if (Schedule::IsSunTime(et.ToStdString())) {
		if (!StaticText_OffOffsetMins->IsShown()) {
			StaticText_OffOffsetMins->Show();
			SpinCtrl_OffOffsetMins->Show();
			LayoutFields();
		}
	}
	else {
		if (StaticText_OffOffsetMins->IsShown()) {
			StaticText_OffOffsetMins->Hide();
			SpinCtrl_OffOffsetMins->Hide();
			SpinCtrl_OffOffsetMins->SetValue(0);
			LayoutFields();
		}
	}

    StaticText_NextDay->SetLabel(Schedule::GetNextNthDay(SpinCtrl_NthDay->GetValue(), SpinCtrl_NthDayOffset->GetValue()));

    wxArrayInt selected;
    Button_RemoveSkipDate->Enable(ListBox_SkipDates->GetSelections(selected) > 0);

    UpdateNextRuns();
}

bool ScheduleDialog::TimesOk() const
{
    return Schedule::IsValidTime(TextCtrl_OnTime->GetValue().ToStdString()) &&
           Schedule::IsValidTime(TextCtrl_OffTime->GetValue().ToStdString());
}

// the next three start times with the values in the dialog
void ScheduleDialog::UpdateNextRuns()
{
    Schedule preview(*_schedule);
    ApplyTo(&preview);

    wxString text;
    if (!Schedule::IsValidTime(TextCtrl_OnTime->GetValue().ToStdString())) {
        // an unreadable time leaves the old one in place, so the runs below would show a time that isn't in the field
        text = _("Enter an On Time such as 19:00, or sunset");
    } else if (!Schedule::IsValidTime(TextCtrl_OffTime->GetValue().ToStdString())) {
        text = _("Enter an Off Time such as 22:00, or sunrise");
    } else if (!preview.GetEnabled()) {
        text = _("Not enabled");
    } else {
        wxDateTime from = wxDateTime::Now();
        for (int i = 0; i < 3; ++i) {
            wxDateTime next = preview.GetNextStartAfter(from);
            if (next == wxDateTime((time_t)0)) break;
            if (!text.empty()) text += "\n";
            text += next.Format("%a %Y-%m-%d %H:%M");
            from = next;
        }
        if (text.empty()) text = _("None in the next year");
    }
    if (StaticText_NextRuns->GetLabel() != text) {
        StaticText_NextRuns->SetLabel(text);
        LayoutFields();
    }
}


void ScheduleDialog::OnDatePickerCtrl_StartChanged(wxDateEvent& event)
{
    ValidateWindow();
}

void ScheduleDialog::OnDatePickerCtrl_EndChanged(wxDateEvent& event)
{
    ValidateWindow();
}

void ScheduleDialog::OnTextCtrl_OnTimeText(wxCommandEvent& event)
{
    ValidateWindow();
}

void ScheduleDialog::OnTextCtrl_OffTimeText(wxCommandEvent& event)
{
    ValidateWindow();
}

void ScheduleDialog::OnButton_OkClick(wxCommandEvent& event)
{
    // the schedule only changes here, so Cancel leaves it untouched
    ApplyTo(_schedule);
    EndDialog(wxID_OK);
}

std::string ScheduleDialog::GetHolidayId(const wxChoice* choice)
{
    int sel = choice->GetSelection();
    if (sel == wxNOT_FOUND) return "";
    auto data = dynamic_cast<wxStringClientData*>(choice->GetClientObject(sel));
    return data == nullptr ? std::string() : data->GetData().ToStdString();
}

void ScheduleDialog::ApplyTo(Schedule* schedule) const
{
    schedule->SetName(TextCtrl_Name->GetValue().ToStdString());
    schedule->SetNthDay(SpinCtrl_NthDay->GetValue());
    schedule->SetNthDayOffset(SpinCtrl_NthDayOffset->GetValue());
    schedule->SetStartTime(TextCtrl_OnTime->GetValue().ToStdString());
    schedule->SetEndTime(TextCtrl_OffTime->GetValue().ToStdString());
    schedule->SetPriority(SpinCtrl_Priority->GetValue());
    schedule->SetLoops(SpinCtrl_MaxLoops->GetValue());
    schedule->SetStartDate(DatePickerCtrl_Start->GetValue());
    schedule->SetEndDate(DatePickerCtrl_End->GetValue());
    schedule->SetGracefullyInterrupt(CheckBox_GracefullyInterrupt->GetValue());
    schedule->SetEveryYear(CheckBox_EveryYear->GetValue());
    schedule->SetLoop(CheckBox_Loop->GetValue());
    schedule->SetRandom(CheckBox_Shuffle->GetValue());
    schedule->SetDOW(CheckBox_Mon->GetValue(),
        CheckBox_Tue->GetValue(),
        CheckBox_Wed->GetValue(),
        CheckBox_Thu->GetValue(),
        CheckBox_Fri->GetValue(),
        CheckBox_Sat->GetValue(),
        CheckBox_Sun->GetValue());
    schedule->SetEnabled(CheckBox_Enabled->GetValue());
    schedule->SetFireFrequency(Choice_FireFrequency->GetStringSelection().ToStdString());
    schedule->SetOnOffsetMins(SpinCtrl_OnOffsetMins->GetValue());
    schedule->SetOffOffsetMins(SpinCtrl_OffOffsetMins->GetValue());
    schedule->SetHardStop(Choice_OffAction->GetSelection() == 1);
    schedule->SetStopAtEndOfLoop(Choice_OffAction->GetSelection() == 2);
    std::vector<wxDateTime> skip;
    for (unsigned int i = 0; i < ListBox_SkipDates->GetCount(); ++i) {
        Schedule::ParseSkipDates(ListBox_SkipDates->GetString(i).ToStdString(), skip);
    }
    schedule->SetSkipDates(skip);
    const std::string startHoliday = GetHolidayId(Choice_StartHoliday);
    const std::string endHoliday = GetHolidayId(Choice_EndHoliday);
    schedule->SetStartHoliday(startHoliday);
    schedule->SetStartHolidayOffset(startHoliday.empty() ? 0 : SpinCtrl_StartHolidayOffset->GetValue());
    schedule->SetEndHoliday(endHoliday);
    schedule->SetEndHolidayOffset(endHoliday.empty() ? 0 : SpinCtrl_EndHolidayOffset->GetValue());
}

void ScheduleDialog::OnButton_CancelClick(wxCommandEvent& event)
{
    EndDialog(wxID_CANCEL);
}

void ScheduleDialog::OnCheckBox_DOWClick(wxCommandEvent& event)
{
    ValidateWindow();
}

void ScheduleDialog::OnTextCtrl_NameText(wxCommandEvent& event)
{
    ValidateWindow();
}

void ScheduleDialog::OnSpinCtrl_NthDayChange(wxSpinEvent& event)
{
    SpinCtrl_NthDayOffset->SetRange(0, SpinCtrl_NthDay->GetValue() - 1);
    if (SpinCtrl_NthDayOffset->GetValue() > SpinCtrl_NthDayOffset->GetMax())
    {
        SpinCtrl_NthDayOffset->SetValue(SpinCtrl_NthDayOffset->GetMax());
    }
    ValidateWindow();
}

void ScheduleDialog::OnSpinCtrl_NthDayOffsetChange(wxSpinEvent& event)
{
    ValidateWindow();
}

void ScheduleDialog::OnChoice_FireFrequencySelect(wxCommandEvent& event)
{
    ValidateWindow();
}

void ScheduleDialog::OnChoice_HolidaySelect(wxCommandEvent& event)
{
    ValidateWindow();
}

void ScheduleDialog::OnSpinCtrl_HolidayOffsetChange(wxSpinEvent& event)
{
    ValidateWindow();
}

void ScheduleDialog::OnListBox_SkipDatesSelect(wxCommandEvent& event)
{
    ValidateWindow();
}

void ScheduleDialog::OnButton_AddSkipDateClick(wxCommandEvent& event)
{
    const wxString date = DatePickerCtrl_Skip->GetValue().Format("%Y-%m-%d");
    if (ListBox_SkipDates->FindString(date) == wxNOT_FOUND) {
        ListBox_SkipDates->Append(date); // sorted, and ISO dates sort by date
    }
    ValidateWindow();
}

void ScheduleDialog::OnButton_RemoveSkipDateClick(wxCommandEvent& event)
{
    wxArrayInt selected;
    ListBox_SkipDates->GetSelections(selected);
    // from the end so the remaining indexes stay valid
    for (auto it = selected.rbegin(); it != selected.rend(); ++it) {
        ListBox_SkipDates->Delete(*it);
    }
    ValidateWindow();
}

void ScheduleDialog::OnChoice_OffActionSelect(wxCommandEvent& event)
{
    ValidateWindow();
}

void ScheduleDialog::OnTextCtrl_OnKillFocus(wxFocusEvent& event)
{
    wxDateTime dt;
    dt.ParseFormat(TextCtrl_OnTime->GetValue(), "%H:%M:%S");
    if (dt.GetSecond() != 0)
    {
        dt.SetSecond(0);
        TextCtrl_OnTime->SetValue(dt.Format("%H:%M:%S"));
    }
}

void ScheduleDialog::OnTextCtrl_OffKillFocus(wxFocusEvent& event)
{
    wxDateTime dt;
    dt.ParseFormat(TextCtrl_OffTime->GetValue(), "%H:%M:%S");
    if (dt.GetSecond() != 0)
    {
        dt.SetSecond(0);
        TextCtrl_OffTime->SetValue(dt.Format("%H:%M:%S"));
    }
}
