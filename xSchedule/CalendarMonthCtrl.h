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

#include <wx/control.h>
#include <wx/datetime.h>

#include <vector>

// A month of nights, six weeks of seven, each listing the schedules that start that night as a coloured bar.
// wxCalendarCtrl can only mark a day, not show what is on it, hence a control of our own; it draws with the system's
// colours and font and is driven like a native calendar: arrows move a day or a week, Page Up/Down a month, Enter
// (or a double-click) opens the night and a double-click on a bar edits that schedule.
//
// It only shows what it is given: the owner fills it with SetNights and answers its events.

struct CalendarMonthNight {
    struct Bar {
        wxUint32 scheduleId = 0;
        int colourIndex = 0; // the schedule's place in the show, which picks its colour
        wxString label;      // e.g. "6:00 PM Main show"
        wxString tip;
        bool runs = true;    // false for an inactive schedule or a skipped night: drawn as an outline
        bool skipped = false;
    };
    wxDateTime date;
    wxString holidays;
    wxString tip;          // the whole night, for the tooltip
    bool warning = false;  // something worth a look (schedules of the same priority overlapping)
    std::vector<Bar> bars;
};

// the selection changed (GetSelection)
wxDECLARE_EVENT(EVT_CALENDAR_NIGHT_SELECTED, wxCommandEvent);
// Enter or a double-click on a night (GetSelection)
wxDECLARE_EVENT(EVT_CALENDAR_NIGHT_ACTIVATED, wxCommandEvent);
// a double-click on a schedule's bar; the event's extra long is the schedule id
wxDECLARE_EVENT(EVT_CALENDAR_SCHEDULE_ACTIVATED, wxCommandEvent);
// a night was right-clicked (or the menu key pressed): it is now the selection
wxDECLARE_EVENT(EVT_CALENDAR_NIGHT_MENU, wxCommandEvent);

class CalendarMonthCtrl : public wxControl {
public:
    CalendarMonthCtrl(wxWindow* parent, wxWindowID id, const wxPoint& pos = wxDefaultPosition, const wxSize& size = wxDefaultSize, long style = 0,
                      const wxValidator& validator = wxDefaultValidator, const wxString& name = "CalendarMonthCtrl");

    // the first night shown for a month: the start of the week (in the computer's locale) the 1st falls in
    static wxDateTime FirstShown(const wxDateTime& month);
    static constexpr int NightsShown = 42;

    // the month shown and its nights, NightsShown of them from FirstShown(month)
    void SetNights(const wxDateTime& month, const std::vector<CalendarMonthNight>& nights);
    const wxDateTime& GetMonth() const { return _month; }
    void SetSelection(const wxDateTime& date);
    const wxDateTime& GetSelection() const { return _selected; }

    // a schedule's colour for the current background
    static wxColour ScheduleColour(int index);

    bool AcceptsFocus() const override { return true; }
    bool AcceptsFocusFromKeyboard() const override { return true; }
    bool HasTransparentBackground() override { return false; }

protected:
    wxSize DoGetBestClientSize() const override;

private:
    struct Hit {
        wxRect rect;
        int night = -1;
        int bar = -1;
    };

    void OnPaint(wxPaintEvent& event);
    void OnLeftDown(wxMouseEvent& event);
    void OnLeftDClick(wxMouseEvent& event);
    void OnContextMenu(wxContextMenuEvent& event);
    void OnMotion(wxMouseEvent& event);
    void OnKeyDown(wxKeyEvent& event);
    void OnFocus(wxFocusEvent& event);
    void OnSysColourChanged(wxSysColourChangedEvent& event);
    void OnDPIChanged(wxDPIChangedEvent& event);

    int NightAt(const wxPoint& pt) const;
    const Hit* BarAt(const wxPoint& pt) const;
    void MoveSelection(const wxDateTime& date);
    void Send(const wxEventType& type, long extra = 0);

    wxDateTime _month;
    wxDateTime _selected;
    std::vector<CalendarMonthNight> _nights;
    // where things were drawn, for the mouse
    std::vector<wxRect> _cells;
    std::vector<Hit> _bars;
    wxString _tip;
};
