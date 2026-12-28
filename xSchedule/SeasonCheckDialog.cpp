/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

//(*InternalHeaders(SeasonCheckDialog)
#include <wx/intl.h>
#include <wx/string.h>
//*)

#include "SeasonCheckDialog.h"
#include "Schedule.h"
#include "ScheduleCalendar.h"
#include "ScheduleManager.h"

#include <wx/utils.h>

#include <algorithm>
#include <utility>

//(*IdInit(SeasonCheckDialog)
const wxWindowID SeasonCheckDialog::ID_STATICTEXT1 = wxNewId();
const wxWindowID SeasonCheckDialog::ID_DATEPICKERCTRL1 = wxNewId();
const wxWindowID SeasonCheckDialog::ID_STATICTEXT2 = wxNewId();
const wxWindowID SeasonCheckDialog::ID_DATEPICKERCTRL2 = wxNewId();
const wxWindowID SeasonCheckDialog::ID_BUTTON1 = wxNewId();
const wxWindowID SeasonCheckDialog::ID_STATICTEXT3 = wxNewId();
const wxWindowID SeasonCheckDialog::ID_LISTVIEW1 = wxNewId();
const wxWindowID SeasonCheckDialog::ID_BUTTON2 = wxNewId();
//*)

BEGIN_EVENT_TABLE(SeasonCheckDialog,wxDialog)
	//(*EventTable(SeasonCheckDialog)
	//*)
END_EVENT_TABLE()

namespace {

constexpr int MaxNights = 366;

wxString KindName(ScheduleCalendar::Finding::Kind kind)
{
    switch (kind) {
    case ScheduleCalendar::Finding::Kind::RunsLate:
        return "Runs late";
    case ScheduleCalendar::Finding::Kind::StartsLate:
        return "Starts late";
    case ScheduleCalendar::Finding::Kind::CutOff:
        return "Cut off";
    case ScheduleCalendar::Finding::Kind::GoesDark:
        return "Goes dark";
    }
    return "";
}

wxString Nights(int n)
{
    return n == 1 ? wxString("1 night") : wxString::Format("%d nights", n);
}

} // namespace

SeasonCheckDialog::SeasonCheckDialog(wxWindow* parent, ScheduleManager* manager, const wxDateTime& from, std::function<void(wxUint32)> edit,
                                     std::function<void(const wxDateTime&)> openNight, wxWindowID id, const wxPoint& pos, const wxSize& size) :
    _manager(manager), _edit(std::move(edit)), _openNight(std::move(openNight))
{
	//(*Initialize(SeasonCheckDialog)
	wxBoxSizer* BoxSizer1;
	wxBoxSizer* BoxSizer2;
	wxFlexGridSizer* FlexGridSizer1;

	Create(parent, id, _("Check Season"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE|wxRESIZE_BORDER, _T("id"));
	SetClientSize(wxDefaultSize);
	Move(wxDefaultPosition);
	FlexGridSizer1 = new wxFlexGridSizer(0, 1, 0, 0);
	FlexGridSizer1->AddGrowableCol(0);
	FlexGridSizer1->AddGrowableRow(2);
	BoxSizer1 = new wxBoxSizer(wxHORIZONTAL);
	StaticText1 = new wxStaticText(this, ID_STATICTEXT1, _("From:"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT1"));
	BoxSizer1->Add(StaticText1, 0, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	DatePickerCtrl_From = new wxDatePickerCtrl(this, ID_DATEPICKERCTRL1, wxDefaultDateTime, wxDefaultPosition, wxDefaultSize, wxDP_DEFAULT|wxDP_SHOWCENTURY, wxDefaultValidator, _T("ID_DATEPICKERCTRL1"));
	BoxSizer1->Add(DatePickerCtrl_From, 0, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	StaticText2 = new wxStaticText(this, ID_STATICTEXT2, _("To:"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT2"));
	BoxSizer1->Add(StaticText2, 0, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	DatePickerCtrl_To = new wxDatePickerCtrl(this, ID_DATEPICKERCTRL2, wxDefaultDateTime, wxDefaultPosition, wxDefaultSize, wxDP_DEFAULT|wxDP_SHOWCENTURY, wxDefaultValidator, _T("ID_DATEPICKERCTRL2"));
	BoxSizer1->Add(DatePickerCtrl_To, 0, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	Button_Check = new wxButton(this, ID_BUTTON1, _("Check"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_BUTTON1"));
	Button_Check->SetDefault();
	BoxSizer1->Add(Button_Check, 0, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	FlexGridSizer1->Add(BoxSizer1, 0, wxALL|wxEXPAND, 0);
	StaticText_Summary = new wxStaticText(this, ID_STATICTEXT3, _("Nights without a show, same priority clashes, skipped nights and song timing, worked out from the schedules and the steps\' lengths. Double-click a row to open its night or edit its schedule."), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT3"));
	FlexGridSizer1->Add(StaticText_Summary, 1, wxALL|wxEXPAND, 5);
	ListView_Results = new wxListView(this, ID_LISTVIEW1, wxDefaultPosition, wxDLG_UNIT(this,wxSize(450,200)), wxLC_REPORT|wxLC_SINGLE_SEL, wxDefaultValidator, _T("ID_LISTVIEW1"));
	FlexGridSizer1->Add(ListView_Results, 1, wxALL|wxEXPAND, 5);
	BoxSizer2 = new wxBoxSizer(wxHORIZONTAL);
	Button_Open = new wxButton(this, ID_BUTTON2, _("Open..."), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_BUTTON2"));
	BoxSizer2->Add(Button_Open, 0, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	BoxSizer2->Add(-1,-1,1, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	Button_Close = new wxButton(this, wxID_CANCEL, _("Close"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("wxID_CANCEL"));
	BoxSizer2->Add(Button_Close, 0, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	FlexGridSizer1->Add(BoxSizer2, 0, wxALL|wxEXPAND, 5);
	SetSizer(FlexGridSizer1);
	FlexGridSizer1->Fit(this);
	FlexGridSizer1->SetSizeHints(this);

	Connect(ID_BUTTON1,wxEVT_COMMAND_BUTTON_CLICKED,(wxObjectEventFunction)&SeasonCheckDialog::OnButton_CheckClick);
	Connect(ID_LISTVIEW1,wxEVT_COMMAND_LIST_ITEM_SELECTED,(wxObjectEventFunction)&SeasonCheckDialog::OnListView_ResultsItemSelect);
	Connect(ID_LISTVIEW1,wxEVT_COMMAND_LIST_ITEM_DESELECTED,(wxObjectEventFunction)&SeasonCheckDialog::OnListView_ResultsItemDeselect);
	Connect(ID_LISTVIEW1,wxEVT_COMMAND_LIST_ITEM_ACTIVATED,(wxObjectEventFunction)&SeasonCheckDialog::OnListView_ResultsItemActivated);
	Connect(ID_BUTTON2,wxEVT_COMMAND_BUTTON_CLICKED,(wxObjectEventFunction)&SeasonCheckDialog::OnButton_OpenClick);
	//*)

    // three months from the night chosen in the calendar
    const wxDateTime first = from.IsValid() ? from.GetDateOnly() : wxDateTime::Today();
    DatePickerCtrl_From->SetValue(first);
    DatePickerCtrl_To->SetValue(first + wxDateSpan::Months(3) - wxDateSpan::Day());

    ListView_Results->AppendColumn("Night");
    ListView_Results->AppendColumn("What");
    ListView_Results->AppendColumn("Schedule");
    ListView_Results->AppendColumn("Details");

    Check();
    StaticText_Summary->Wrap(ListView_Results->GetSize().GetWidth());
    Layout();
    Fit();
    ListView_Results->SetFocus();
    ValidateWindow();
}

SeasonCheckDialog::~SeasonCheckDialog()
{
	//(*Destroy(SeasonCheckDialog)
	//*)
}

void SeasonCheckDialog::Check()
{
    wxDateTime first = DatePickerCtrl_From->GetValue().GetDateOnly();
    wxDateTime last = DatePickerCtrl_To->GetValue().GetDateOnly();
    if (last < first) std::swap(first, last);
    const int count = std::min(MaxNights, ScheduleCalendar::DaysBetween(first, last) + 1);

    const auto show = _manager->GetCalendarShow();
    ScheduleCalendar::SeasonCheck check;
    {
        wxBusyCursor busy;
        check = ScheduleCalendar::CheckSeason(show, first, count);
    }

    auto name = [&show](int entry) -> wxString {
        return entry >= 0 && entry < (int)show.schedules.size() ? wxString(show.schedules[entry].schedule->GetName()) : wxString();
    };
    auto id = [&show](int entry) -> wxUint32 {
        return entry >= 0 && entry < (int)show.schedules.size() ? show.schedules[entry].schedule->GetId() : 0;
    };
    auto date = [](const wxDateTime& d) { return d.Format("%a ") + d.FormatDate(); };

    _rows.clear();
    ListView_Results->Freeze();
    ListView_Results->DeleteAllItems();
    auto add = [this](const wxString& night, const wxString& what, const wxString& schedule, const wxString& details, const Row& row) {
        const long i = ListView_Results->InsertItem(ListView_Results->GetItemCount(), night);
        ListView_Results->SetItem(i, 1, what);
        ListView_Results->SetItem(i, 2, schedule);
        ListView_Results->SetItem(i, 3, details);
        ListView_Results->SetItemData(i, (long)_rows.size());
        _rows.push_back(row);
    };

    // song timing, a row per schedule and kind, opening its worst night
    for (const auto& t : check.timing) {
        ScheduleCalendar::Finding worst;
        worst.kind = t.kind;
        worst.entry = t.entry;
        worst.amountMS = t.worstMS;
        add(date(t.worstNight), KindName(t.kind), name(t.entry),
            Nights(t.nights) + ", worst: " + ScheduleCalendar::Describe(show, worst), { 0, t.worstNight });
    }
    for (const auto& c : check.clashes) {
        add(date(c.night), "Same priority", name(c.a) + " and " + name(c.b),
            "On at the same time with the same priority: the one that starts first plays, the other waits", { id(c.a), wxDateTime() });
    }
    for (const auto& s : check.skipped) {
        add(date(s.night), "Skipped", name(s.entry), "A skip date of the schedule", { id(s.entry), wxDateTime() });
    }
    // nights without a show, a row for each run of them
    for (size_t i = 0; i < check.noShow.size();) {
        size_t j = i;
        while (j + 1 < check.noShow.size() && ScheduleCalendar::DaysBetween(check.noShow[j], check.noShow[j + 1]) == 1) ++j;
        const wxString when = i == j ? date(check.noShow[i]) : date(check.noShow[i]) + " - " + date(check.noShow[j]);
        add(when, "No show", "", Nights((int)(j - i + 1)) + " with nothing on, between nights with a show", { 0, check.noShow[i] });
        i = j + 1;
    }
    if (_rows.empty()) {
        const long i = ListView_Results->InsertItem(0, "");
        ListView_Results->SetItem(i, 3, "Nothing found");
        ListView_Results->SetItemData(i, (long)_rows.size()); // past the rows: does nothing
    }

    for (int c = 0; c < ListView_Results->GetColumnCount(); ++c) {
        ListView_Results->SetColumnWidth(c, wxLIST_AUTOSIZE_USEHEADER);
        const int header = ListView_Results->GetColumnWidth(c);
        ListView_Results->SetColumnWidth(c, wxLIST_AUTOSIZE);
        ListView_Results->SetColumnWidth(c, std::max(header, ListView_Results->GetColumnWidth(c) + FromDIP(8)));
    }
    ListView_Results->Thaw();
    SetTitle(wxString::Format("Check Season: %s", Nights(count)));
}

void SeasonCheckDialog::ValidateWindow()
{
    const long sel = ListView_Results->GetFirstSelected();
    Button_Open->Enable(sel >= 0 && ListView_Results->GetItemData(sel) < _rows.size());
}

void SeasonCheckDialog::ActivateSelected()
{
    const long sel = ListView_Results->GetFirstSelected();
    if (sel < 0) return;
    const size_t index = ListView_Results->GetItemData(sel);
    if (index >= _rows.size()) return;
    const Row row = _rows[index];
    if (row.schedule != 0) {
        if (_edit) _edit(row.schedule);
        // the schedule may have changed
        Check();
    } else if (row.night.IsValid()) {
        // the night's dialog can edit schedules too
        if (_openNight) _openNight(row.night);
        Check();
    }
    ValidateWindow();
}

void SeasonCheckDialog::OnButton_CheckClick(wxCommandEvent& event)
{
    Check();
    ValidateWindow();
}

void SeasonCheckDialog::OnListView_ResultsItemSelect(wxListEvent& event)
{
    ValidateWindow();
}

void SeasonCheckDialog::OnListView_ResultsItemDeselect(wxListEvent& event)
{
    ValidateWindow();
}

void SeasonCheckDialog::OnListView_ResultsItemActivated(wxListEvent& event)
{
    ActivateSelected();
}

void SeasonCheckDialog::OnButton_OpenClick(wxCommandEvent& event)
{
    ActivateSelected();
}
