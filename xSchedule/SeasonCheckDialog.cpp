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
#include "ScheduleManager.h"
#include "WindowGeometry.h"
#include "xScheduleMain.h"

#include <wx/dcclient.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <set>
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
constexpr std::array<const char*, 4> Columns = { "Night", "What", "Schedule", "Details" };
constexpr int ColumnMargin = 20;
constexpr int TimerMS = 10;
constexpr int BudgetMS = 5; // well under a frame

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

wxString Progress(int checked, int count)
{
    return wxString::Format("Checking... %d of %s", checked, Nights(count));
}

wxString Date(const wxDateTime& d)
{
    return d.Format("%a ") + d.FormatDate();
}

} // namespace

SeasonCheckDialog::SeasonCheckDialog(wxWindow* parent, const wxDateTime& from, std::function<void(wxUint32)> edit,
                                     std::function<void(const wxDateTime&)> openNight, wxWindowID id, const wxPoint& pos, const wxSize& size) :
    _edit(std::move(edit)), _openNight(std::move(openNight))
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
	ListView_Results = new SeasonResultsList(this, ID_LISTVIEW1, wxDefaultPosition, wxDLG_UNIT(this,wxSize(450,80)), wxLC_REPORT|wxLC_SINGLE_SEL|wxLC_VIRTUAL, wxDefaultValidator, _T("ID_LISTVIEW1"));
	FlexGridSizer1->Add(ListView_Results, 1, wxALL|wxEXPAND, 5);
	BoxSizer2 = new wxBoxSizer(wxHORIZONTAL);
	Button_Open = new wxButton(this, ID_BUTTON2, _("Open..."), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_BUTTON2"));
	BoxSizer2->Add(Button_Open, 0, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	BoxSizer2->Add(-1,-1,1, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	Button_Close = new wxButton(this, wxID_CANCEL, _("Close"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("wxID_CANCEL"));
	BoxSizer2->Add(Button_Close, 0, wxALL|wxALIGN_CENTER_VERTICAL, 5);
	FlexGridSizer1->Add(BoxSizer2, 0, wxALL|wxEXPAND, 0);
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

    for (const char* column : Columns) ListView_Results->AppendColumn(column);
    ListView_Results->SetTextSource([this](long item, long column) { return RowText(item, column); });
    _checkTimer.SetOwner(this);
    Bind(wxEVT_TIMER, [this](wxTimerEvent&) { ContinueCheck(); }, _checkTimer.GetId());

    Check();
    StaticText_Summary->Wrap(ListView_Results->GetMinSize().GetWidth());
    GetSizer()->SetSizeHints(this);
    OpenOnScreen(this, FromDIP(wxSize(815, 545)));
    ListView_Results->SetFocus();
    ValidateWindow();
}

SeasonCheckDialog::~SeasonCheckDialog()
{
	//(*Destroy(SeasonCheckDialog)
	//*)
    // the list goes after what its text comes from
    ListView_Results->SetTextSource(nullptr);
}

void SeasonCheckDialog::Check()
{
    // not kept: the show may have been loaded again since the last check
    ScheduleManager* manager = xScheduleFrame::GetScheduleManager();
    if (manager == nullptr) return;

    wxDateTime first = DatePickerCtrl_From->GetValue().GetDateOnly();
    wxDateTime last = DatePickerCtrl_To->GetValue().GetDateOnly();
    if (last < first) std::swap(first, last);
    const int count = std::min(MaxNights, ScheduleCalendar::DaysBetween(first, last) + 1);

    // from the start, also when a check is still running
    _checker.emplace(manager->GetCalendarShow(), first, count);
    _checking = true;
    _rows.clear();
    ListView_Results->DeleteAllItems();
    ListView_Results->SetItemCount(1); // how far it is
    // the last results can have left the column it is in out of sight
    const int width = ListView_Results->GetTextExtent(Progress(count, count)).GetWidth() + FromDIP(ColumnMargin);
    int right = width;
    for (int c = 0; c < 3; ++c) right += ListView_Results->GetColumnWidth(c);
    if (right > ListView_Results->GetClientSize().GetWidth() || ListView_Results->GetColumnWidth(3) < width) SizeColumns();
    SetTitle(wxString::Format("Check Season: %s", Nights(count)));
    _checkTimer.StartOnce(TimerMS);
}

void SeasonCheckDialog::ContinueCheck()
{
    if (!_checking) return;
    if (!_checker->IsDone()) {
        _checker->CheckFor(std::chrono::milliseconds(BudgetMS));
        ListView_Results->RefreshItem(0);
        // started again each time, so there is a pause for the frames however slow the computer is
        _checkTimer.StartOnce(TimerMS);
    } else {
        // in a turn of its own: filling the list takes a few milliseconds too
        _checking = false;
        ShowResults();
    }
}

void SeasonCheckDialog::ShowResults()
{
    const auto& check = _checker->GetResult();
    // song timing, a row per schedule and kind, opening its worst night
    for (size_t i = 0; i < check.timing.size(); ++i) _rows.push_back({ Row::Kind::Timing, i, i });
    for (size_t i = 0; i < check.clashes.size(); ++i) _rows.push_back({ Row::Kind::Clash, i, i });
    for (size_t i = 0; i < check.skipped.size(); ++i) _rows.push_back({ Row::Kind::Skipped, i, i });
    // nights without a show, a row for each run of them
    for (size_t i = 0; i < check.noShow.size();) {
        size_t j = i;
        while (j + 1 < check.noShow.size() && ScheduleCalendar::DaysBetween(check.noShow[j], check.noShow[j + 1]) == 1) ++j;
        _rows.push_back({ Row::Kind::NoShow, i, j });
        i = j + 1;
    }

    // the line saying how far it is may have been clicked, but nobody chose the row that takes its place
    if (const long sel = ListView_Results->GetFirstSelected(); sel >= 0) ListView_Results->Select(sel, false);
    ListView_Results->SetItemCount(std::max((long)_rows.size(), 1L)); // without any, a line saying so
    SizeColumns();
    ListView_Results->Refresh();
    ValidateWindow();
}

wxString SeasonCheckDialog::RowText(long item, long column) const
{
    if (!_checker.has_value() || item < 0) return "";
    if (_rows.empty()) {
        if (column != 3 || item != 0) return "";
        return _checking ? Progress(_checker->GetChecked(), _checker->GetCount()) : wxString("Nothing found");
    }
    if (item >= (long)_rows.size()) return "";

    const auto& show = _checker->GetShow();
    const auto& check = _checker->GetResult();
    const Row& row = _rows[item];
    auto name = [&show](int entry) -> wxString {
        return entry >= 0 && entry < (int)show.schedules.size() ? wxString(show.schedules[entry].schedule->GetName()) : wxString();
    };
    switch (row.kind) {
    case Row::Kind::Timing: {
        const auto& t = check.timing[row.first];
        if (column == 0) return Date(t.worstNight);
        if (column == 1) return KindName(t.kind);
        if (column == 2) return name(t.entry);
        ScheduleCalendar::Finding worst;
        worst.kind = t.kind;
        worst.entry = t.entry;
        worst.amountMS = t.worstMS;
        return Nights(t.nights) + ", worst: " + ScheduleCalendar::Describe(show, worst);
    }
    case Row::Kind::Clash: {
        const auto& c = check.clashes[row.first];
        if (column == 0) return Date(c.night);
        if (column == 1) return "Same priority";
        if (column == 2) return name(c.a) + " and " + name(c.b);
        return "On at the same time with the same priority: the one that starts first plays, the other waits";
    }
    case Row::Kind::Skipped: {
        const auto& s = check.skipped[row.first];
        if (column == 0) return Date(s.night);
        if (column == 1) return "Skipped";
        if (column == 2) return name(s.entry);
        return "A skip date of the schedule";
    }
    case Row::Kind::NoShow: {
        if (column == 0) return row.first == row.last ? Date(check.noShow[row.first]) : Date(check.noShow[row.first]) + " - " + Date(check.noShow[row.last]);
        if (column == 1) return "No show";
        if (column == 2) return "";
        return Nights((int)(row.last - row.first + 1)) + " with nothing on, between nights with a show";
    }
    }
    return "";
}

// Wide enough for the headers and every row. A virtual list only measures the rows on screen itself, so measure them
// here, but each text only once: there can be thousands of clashes and skipped nights of the same few schedules.
void SeasonCheckDialog::SizeColumns()
{
    const auto& check = _checker->GetResult();
    std::array<int, 4> width{};
    wxInfoDC dc(ListView_Results);
    dc.SetFont(ListView_Results->GetFont());
    auto measure = [&](long item, int column) {
        width[column] = std::max(width[column], dc.GetTextExtent(RowText(item, column)).GetWidth());
    };
    std::set<wxDateTime> nights;
    std::set<std::pair<int, int>> schedules; // the two of a clash; a skipped one and -1
    std::set<Row::Kind> kinds;
    // these rows only differ in the night and the schedules
    auto measureNew = [&](long item, const wxDateTime& night, int a, int b) {
        if (nights.insert(night).second) measure(item, 0);
        if (schedules.insert({ a, b }).second) measure(item, 2);
        if (!kinds.insert(_rows[item].kind).second) return;
        measure(item, 1);
        measure(item, 3);
    };
    for (long i = 0; i < std::max((long)_rows.size(), 1L); ++i) {
        if (i < (long)_rows.size() && _rows[i].kind == Row::Kind::Clash) {
            const auto& c = check.clashes[_rows[i].first];
            measureNew(i, c.night, c.a, c.b);
        } else if (i < (long)_rows.size() && _rows[i].kind == Row::Kind::Skipped) {
            const auto& s = check.skipped[_rows[i].first];
            measureNew(i, s.night, s.entry, -1);
        } else {
            for (int c = 0; c < 4; ++c) measure(i, c);
        }
    }
    // nor let the list size itself to the headers: wxLIST_AUTOSIZE_USEHEADER can take tens of milliseconds on Windows
    int left = ListView_Results->GetClientSize().GetWidth();
    for (int c = 0; c < 4; ++c) {
        int w = std::max(width[c], dc.GetTextExtent(Columns[c]).GetWidth()) + FromDIP(ColumnMargin);
        if (c == 3) w = std::max(w, left); // the last one takes what is left
        left -= w;
        if (ListView_Results->GetColumnWidth(c) != w) ListView_Results->SetColumnWidth(c, w);
    }
}

void SeasonCheckDialog::ValidateWindow()
{
    const long sel = ListView_Results->GetFirstSelected();
    Button_Open->Enable(sel >= 0 && sel < (long)_rows.size());
}

void SeasonCheckDialog::ActivateSelected()
{
    const long sel = ListView_Results->GetFirstSelected();
    if (sel < 0 || sel >= (long)_rows.size()) return;
    const auto& check = _checker->GetResult();
    const auto& schedules = _checker->GetShow().schedules;
    const Row row = _rows[sel];
    if (row.kind == Row::Kind::Clash || row.kind == Row::Kind::Skipped) {
        const int entry = row.kind == Row::Kind::Clash ? check.clashes[row.first].a : check.skipped[row.first].entry;
        const wxUint32 id = schedules[entry].schedule->GetId();
        if (_edit) _edit(id);
        // the schedule may have changed
    } else {
        const wxDateTime night = row.kind == Row::Kind::Timing ? check.timing[row.first].worstNight : check.noShow[row.first];
        // the night's dialog can edit schedules too
        if (_openNight) _openNight(night);
    }
    Check();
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
