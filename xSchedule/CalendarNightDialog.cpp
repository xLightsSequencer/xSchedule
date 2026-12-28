/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

//(*InternalHeaders(CalendarNightDialog)
#include <wx/intl.h>
#include <wx/string.h>
//*)

#include "CalendarNightDialog.h"

#include "Schedule.h"
#include "ScheduleCalendar.h"
#include "ScheduleManager.h"
#include "xScheduleMain.h"

#include <wx/settings.h>
#include <wx/uilocale.h>

#include <algorithm>
#include <utility>
#include <vector>

//(*IdInit(CalendarNightDialog)
const wxWindowID CalendarNightDialog::ID_STATICTEXT1 = wxNewId();
const wxWindowID CalendarNightDialog::ID_STATICTEXT2 = wxNewId();
const wxWindowID CalendarNightDialog::ID_STATICTEXT3 = wxNewId();
const wxWindowID CalendarNightDialog::ID_LISTVIEW1 = wxNewId();
const wxWindowID CalendarNightDialog::ID_BUTTON1 = wxNewId();
//*)

BEGIN_EVENT_TABLE(CalendarNightDialog,wxDialog)
	//(*EventTable(CalendarNightDialog)
	//*)
END_EVENT_TABLE()

namespace {
constexpr size_t MaxRows = 2000;
}

CalendarNightDialog::CalendarNightDialog(wxWindow* parent, const wxDateTime& night, std::function<void(wxUint32)> edit, wxWindowID id, const wxPoint& pos, const wxSize& size) :
    _night(night.GetDateOnly()), _edit(std::move(edit))
{
	//(*Initialize(CalendarNightDialog)
	wxBoxSizer* BoxSizer1;
	wxFlexGridSizer* FlexGridSizer1;

	Create(parent, id, _("Night"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE|wxRESIZE_BORDER, _T("id"));
	SetClientSize(wxDefaultSize);
	Move(wxDefaultPosition);
	FlexGridSizer1 = new wxFlexGridSizer(0, 1, 0, 0);
	FlexGridSizer1->AddGrowableCol(0);
	FlexGridSizer1->AddGrowableRow(3);
	StaticText_Night = new wxStaticText(this, ID_STATICTEXT1, _("Night"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT1"));
	FlexGridSizer1->Add(StaticText_Night, 1, wxTOP|wxLEFT|wxRIGHT|wxEXPAND, 5);
	StaticText_Note = new wxStaticText(this, ID_STATICTEXT2, _("What plays, step by step, worked out from the schedules and the steps\' lengths. Double-click a row to edit its schedule."), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT2"));
	FlexGridSizer1->Add(StaticText_Note, 1, wxALL|wxEXPAND, 5);
	StaticText_Findings = new wxStaticText(this, ID_STATICTEXT3, _("Findings"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT3"));
	FlexGridSizer1->Add(StaticText_Findings, 1, wxLEFT|wxRIGHT|wxEXPAND, 5);
	ListView_Plays = new wxListView(this, ID_LISTVIEW1, wxDefaultPosition, wxDLG_UNIT(this,wxSize(450,200)), wxLC_REPORT|wxLC_SINGLE_SEL, wxDefaultValidator, _T("ID_LISTVIEW1"));
	FlexGridSizer1->Add(ListView_Plays, 1, wxALL|wxEXPAND, 5);
	BoxSizer1 = new wxBoxSizer(wxHORIZONTAL);
	Button_EditSchedule = new wxButton(this, ID_BUTTON1, _("Edit Schedule..."), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_BUTTON1"));
	BoxSizer1->Add(Button_EditSchedule, 0, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	BoxSizer1->Add(-1,-1,1, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	Button_Close = new wxButton(this, wxID_CANCEL, _("Close"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("wxID_CANCEL"));
	BoxSizer1->Add(Button_Close, 0, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	FlexGridSizer1->Add(BoxSizer1, 0, wxALL|wxEXPAND, 5);
	SetSizer(FlexGridSizer1);
	FlexGridSizer1->Fit(this);
	FlexGridSizer1->SetSizeHints(this);

	Connect(ID_LISTVIEW1,wxEVT_COMMAND_LIST_ITEM_SELECTED,(wxObjectEventFunction)&CalendarNightDialog::OnListView_PlaysItemSelect);
	Connect(ID_LISTVIEW1,wxEVT_COMMAND_LIST_ITEM_DESELECTED,(wxObjectEventFunction)&CalendarNightDialog::OnListView_PlaysItemDeselect);
	Connect(ID_LISTVIEW1,wxEVT_COMMAND_LIST_ITEM_ACTIVATED,(wxObjectEventFunction)&CalendarNightDialog::OnListView_PlaysItemActivated);
	Connect(ID_BUTTON1,wxEVT_COMMAND_BUTTON_CLICKED,(wxObjectEventFunction)&CalendarNightDialog::OnButton_EditScheduleClick);
	//*)

    StaticText_Night->SetFont(StaticText_Night->GetFont().Bold());
    SetTitle(_night.Format("%A, ") + _night.FormatDate());

    ListView_Plays->AppendColumn("Time");
    ListView_Plays->AppendColumn("Until");
    ListView_Plays->AppendColumn("Schedule");
    ListView_Plays->AppendColumn("Playlist");
    ListView_Plays->AppendColumn("Step");
    ListView_Plays->AppendColumn("Note");

    Fill();
    StaticText_Note->Wrap(ListView_Plays->GetSize().GetWidth());
    Layout();
    Fit();
    ListView_Plays->SetFocus();
    ValidateWindow();
}

CalendarNightDialog::~CalendarNightDialog()
{
	//(*Destroy(CalendarNightDialog)
	//*)
}

wxString CalendarNightDialog::FormatShortTime(const wxDateTime& t)
{
    static int twelveHour = -1;
    if (twelveHour < 0) {
        wxString fmt = wxUILocale::GetCurrent().GetInfo(wxLOCALE_TIME_FMT);
        twelveHour = fmt.Contains("%p") || fmt.Contains("%I") || fmt.Contains("%l") || fmt.Contains("%r") ? 1 : 0;
    }
    if (twelveHour == 0) return t.Format("%H:%M");
    const int h = t.GetHour() % 12 == 0 ? 12 : t.GetHour() % 12;
    return wxString::Format("%d:%02d ", h, t.GetMinute()) + t.Format("%p");
}

void CalendarNightDialog::Fill()
{
    // not kept: the show may have been loaded again since the last time
    ScheduleManager* manager = xScheduleFrame::GetScheduleManager();
    if (manager == nullptr) return;
    const auto show = manager->GetCalendarShow();
    const auto night = ScheduleCalendar::NightOf(show, _night, false);
    wxString heading = _night.Format("%A, ") + _night.FormatDate();
    if (!night.holidays.empty()) heading += " - " + wxString(night.holidays);
    StaticText_Night->SetLabel(heading);

    std::vector<ScheduleCalendar::Finding> findings;
    const auto plays = ScheduleCalendar::PlayByPlay(show, _night, MaxRows, &findings);

    // the timing problems in the night, each on a line of its own
    wxString found;
    for (const auto& f : findings) {
        if (!found.empty()) found += "\n";
        found += FormatShortTime(f.at) + "  " + ScheduleCalendar::Describe(show, f);
    }
    StaticText_Findings->SetLabel(found);
    StaticText_Findings->Show(!found.empty());

    ListView_Plays->Freeze();
    ListView_Plays->DeleteAllItems();
    for (const auto& p : plays) {
        const long i = ListView_Plays->InsertItem(ListView_Plays->GetItemCount(), p.start.FormatTime());
        ListView_Plays->SetItem(i, 1, p.end.FormatTime());
        if (p.kind == ScheduleCalendar::Play::Kind::Dark) {
            ListView_Plays->SetItem(i, 4, "(nothing playing)");
            ListView_Plays->SetItemTextColour(i, wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
            ListView_Plays->SetItemData(i, 0);
        } else {
            const auto& e = show.schedules[p.entry];
            ListView_Plays->SetItem(i, 2, e.schedule->GetName());
            ListView_Plays->SetItem(i, 3, show.playlists[e.playlist].name);
            ListView_Plays->SetItem(i, 4, p.step);
            ListView_Plays->SetItemData(i, (long)e.schedule->GetId());
        }
        ListView_Plays->SetItem(i, 5, p.note);
    }
    if (plays.size() >= MaxRows) {
        const long i = ListView_Plays->InsertItem(ListView_Plays->GetItemCount(), "...");
        ListView_Plays->SetItem(i, 5, wxString::Format("Only the first %d steps are shown", (int)MaxRows));
        ListView_Plays->SetItemData(i, 0);
    }
    // a night with nothing playing still says why: skipped, or nothing scheduled
    if (plays.empty()) {
        std::vector<std::pair<wxString, wxString>> rows;
        for (const auto& w : night.windows) {
            if (w.skipped) rows.emplace_back(show.schedules[w.entry].schedule->GetName(), "Skipped this night");
        }
        if (rows.empty()) rows.emplace_back("", "No schedule plays this night");
        for (const auto& [name, why] : rows) {
            const long i = ListView_Plays->InsertItem(ListView_Plays->GetItemCount(), "");
            ListView_Plays->SetItem(i, 2, name);
            ListView_Plays->SetItem(i, 5, why);
            ListView_Plays->SetItemData(i, 0);
        }
    }
    for (int c = 0; c < ListView_Plays->GetColumnCount(); ++c) {
        ListView_Plays->SetColumnWidth(c, wxLIST_AUTOSIZE_USEHEADER);
        const int header = ListView_Plays->GetColumnWidth(c);
        ListView_Plays->SetColumnWidth(c, wxLIST_AUTOSIZE);
        ListView_Plays->SetColumnWidth(c, std::max(header, ListView_Plays->GetColumnWidth(c) + FromDIP(8)));
    }
    ListView_Plays->Thaw();
}

void CalendarNightDialog::ValidateWindow()
{
    const long sel = ListView_Plays->GetFirstSelected();
    Button_EditSchedule->Enable(sel >= 0 && ListView_Plays->GetItemData(sel) != 0);
}

void CalendarNightDialog::EditSelected()
{
    const long sel = ListView_Plays->GetFirstSelected();
    if (sel < 0 || ListView_Plays->GetItemData(sel) == 0 || !_edit) return;
    _edit((wxUint32)ListView_Plays->GetItemData(sel));
    Fill();
    Layout();
    ValidateWindow();
}

void CalendarNightDialog::OnListView_PlaysItemSelect(wxListEvent& event)
{
    ValidateWindow();
}

void CalendarNightDialog::OnListView_PlaysItemDeselect(wxListEvent& event)
{
    ValidateWindow();
}

void CalendarNightDialog::OnListView_PlaysItemActivated(wxListEvent& event)
{
    EditSelected();
}

void CalendarNightDialog::OnButton_EditScheduleClick(wxCommandEvent& event)
{
    EditSelected();
}
