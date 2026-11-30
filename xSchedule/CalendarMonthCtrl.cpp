/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "CalendarMonthCtrl.h"

#include "../xlights/src-ui-wx/shared/utils/wxUtilities.h"

#include <wx/dcbuffer.h>
#include <wx/image.h>
#include <wx/renderer.h>
#include <wx/settings.h>

#include <algorithm>
#include <cmath>

wxDEFINE_EVENT(EVT_CALENDAR_NIGHT_SELECTED, wxCommandEvent);
wxDEFINE_EVENT(EVT_CALENDAR_NIGHT_ACTIVATED, wxCommandEvent);
wxDEFINE_EVENT(EVT_CALENDAR_SCHEDULE_ACTIVATED, wxCommandEvent);
wxDEFINE_EVENT(EVT_CALENDAR_NIGHT_MENU, wxCommandEvent);

namespace {

// relative luminance, as WCAG defines it
double Luminance(const wxColour& c)
{
    auto channel = [](unsigned char v) {
        double s = v / 255.0;
        return s <= 0.03928 ? s / 12.92 : std::pow((s + 0.055) / 1.055, 2.4);
    };
    return 0.2126 * channel(c.Red()) + 0.7152 * channel(c.Green()) + 0.0722 * channel(c.Blue());
}

double Contrast(const wxColour& a, const wxColour& b)
{
    double la = Luminance(a);
    double lb = Luminance(b);
    return (std::max(la, lb) + 0.05) / (std::min(la, lb) + 0.05);
}

// a between two colours: 0 is a, 1 is b
wxColour Mix(const wxColour& a, const wxColour& b, double t)
{
    auto m = [t](unsigned char x, unsigned char y) { return (unsigned char)std::lround(x + (y - x) * t); };
    return wxColour(m(a.Red(), b.Red()), m(a.Green(), b.Green()), m(a.Blue(), b.Blue()));
}

// text on a fill: whichever of the window's own text and background colours reads better
wxColour TextOn(const wxColour& fill)
{
    wxColour text = wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT);
    wxColour back = wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW);
    return Contrast(fill, text) >= Contrast(fill, back) ? text : back;
}

wxDateTime Day(const wxDateTime& d)
{
    return d.GetDateOnly();
}

} // namespace

CalendarMonthCtrl::CalendarMonthCtrl(wxWindow* parent, wxWindowID id, const wxPoint& pos, const wxSize& size, long style, const wxValidator& validator, const wxString& name)
{
    SetBackgroundStyle(wxBG_STYLE_PAINT);
    Create(parent, id, pos, size, style | wxWANTS_CHARS | wxFULL_REPAINT_ON_RESIZE | wxBORDER_NONE, validator, name);
    _month = wxDateTime::Today();
    _month.SetDay(1);
    _selected = wxDateTime::Today();

    Bind(wxEVT_PAINT, &CalendarMonthCtrl::OnPaint, this);
    Bind(wxEVT_LEFT_DOWN, &CalendarMonthCtrl::OnLeftDown, this);
    Bind(wxEVT_LEFT_DCLICK, &CalendarMonthCtrl::OnLeftDClick, this);
    Bind(wxEVT_CONTEXT_MENU, &CalendarMonthCtrl::OnContextMenu, this);
    Bind(wxEVT_MOTION, &CalendarMonthCtrl::OnMotion, this);
    Bind(wxEVT_KEY_DOWN, &CalendarMonthCtrl::OnKeyDown, this);
    Bind(wxEVT_SET_FOCUS, &CalendarMonthCtrl::OnFocus, this);
    Bind(wxEVT_KILL_FOCUS, &CalendarMonthCtrl::OnFocus, this);
    Bind(wxEVT_SYS_COLOUR_CHANGED, &CalendarMonthCtrl::OnSysColourChanged, this);
    Bind(wxEVT_DPI_CHANGED, &CalendarMonthCtrl::OnDPIChanged, this);
}

wxDateTime CalendarMonthCtrl::FirstShown(const wxDateTime& month)
{
    wxDateTime first = Day(month);
    first.SetDay(1);
    wxDateTime::WeekDay weekStart = wxDateTime::Sun;
    if (!wxDateTime::GetFirstWeekDay(&weekStart)) weekStart = wxDateTime::Sun;
    int back = ((int)first.GetWeekDay() - (int)weekStart + 7) % 7;
    return first - wxDateSpan::Days(back);
}

// Schedules are told apart by colour, made rather than picked from a table so there is one for any number of
// schedules. Hues step round the colour wheel by the golden ratio (about 222 degrees), which keeps the schedules
// listed near each other far apart in hue however many there are. Saturation and brightness follow the theme: soft,
// light fills on a light window and deeper ones on a dark window, so the bars sit on the background like the rest of
// the control rather than glaring. Text on a bar is the window's own text or background colour, whichever contrasts
// more with the fill (TextOn).
wxColour CalendarMonthCtrl::ScheduleColour(int index)
{
    const double hue = std::fmod(0.58 + index * 0.6180339887498949, 1.0);
    const bool dark = IsDarkMode();
    wxImage::HSVValue hsv(hue, dark ? 0.55 : 0.38, dark ? 0.52 : 0.96);
    wxImage::RGBValue rgb = wxImage::HSVtoRGB(hsv);
    return wxColour(rgb.red, rgb.green, rgb.blue);
}

void CalendarMonthCtrl::SetNights(const wxDateTime& month, const std::vector<CalendarMonthNight>& nights)
{
    _month = Day(month);
    _month.SetDay(1);
    _nights = nights;
    _tip.clear();
    UnsetToolTip();
    Refresh();
}

void CalendarMonthCtrl::SetSelection(const wxDateTime& date)
{
    if (date.IsValid() && !Day(date).IsSameDate(_selected)) {
        _selected = Day(date);
        Refresh();
    }
}

wxSize CalendarMonthCtrl::DoGetBestClientSize() const
{
    // room for the day and two schedules in each night
    const int line = GetCharHeight();
    return wxSize(FromDIP(7 * 70), line * 2 + 6 * (line * 4));
}

void CalendarMonthCtrl::OnPaint(wxPaintEvent&)
{
    wxAutoBufferedPaintDC dc(this);
    const wxColour back = wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOW);
    const wxColour text = wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT);
    const wxColour grey = wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT);
    const wxColour highlight = wxSystemSettings::GetColour(wxSYS_COLOUR_HIGHLIGHT);
    const wxColour highlightText = wxSystemSettings::GetColour(wxSYS_COLOUR_HIGHLIGHTTEXT);
    // grid lines and the other months' nights: the window colours blended, so they follow any theme
    const wxColour line = Mix(back, text, 0.2);
    const wxColour otherMonth = Mix(back, text, 0.05);
    const bool focused = HasFocus();

    dc.SetBackground(wxBrush(back));
    dc.Clear();
    _cells.clear();
    _bars.clear();
    if ((int)_nights.size() != NightsShown) return;

    const wxFont font = GetFont();
    const wxFont smallFont = font.Smaller();
    dc.SetFont(smallFont);
    const int smallH = dc.GetCharHeight();
    dc.SetFont(font);
    const int lineH = dc.GetCharHeight();
    // the grid's last lines inside the window
    const wxSize size = GetClientSize() - wxSize(1, 1);
    const int pad = FromDIP(3);
    const int headH = lineH + pad * 2;
    const int barH = smallH + FromDIP(2);
    const int barGap = FromDIP(2);
    const int radius = FromDIP(2);

    // weekday names
    dc.SetTextForeground(grey);
    const wxDateTime first = FirstShown(_month);
    for (int c = 0; c < 7; ++c) {
        wxString name = wxDateTime::GetWeekDayName((first + wxDateSpan::Days(c)).GetWeekDay(), wxDateTime::Name_Abbr);
        int x0 = c * size.x / 7;
        int x1 = (c + 1) * size.x / 7;
        wxSize ts = dc.GetTextExtent(name);
        dc.DrawText(name, x0 + (x1 - x0 - ts.x) / 2, (headH - ts.y) / 2);
    }

    const wxDateTime today = wxDateTime::Today();
    for (int i = 0; i < NightsShown; ++i) {
        const auto& n = _nights[i];
        const int c = i % 7;
        const int r = i / 7;
        const int x0 = c * size.x / 7;
        const int x1 = (c + 1) * size.x / 7;
        const int y0 = headH + r * (size.y - headH) / 6;
        const int y1 = headH + (r + 1) * (size.y - headH) / 6;
        const wxRect cell(x0, y0, x1 - x0, y1 - y0);
        _cells.push_back(cell);

        const bool inMonth = n.date.GetMonth() == _month.GetMonth();
        const bool selected = n.date.IsSameDate(_selected);
        wxColour fill = inMonth ? back : otherMonth;
        if (selected) fill = Mix(fill, highlight, focused ? 0.25 : 0.12);
        // one pixel wider and taller so neighbours share their lines
        dc.SetPen(wxPen(line));
        dc.SetBrush(wxBrush(fill));
        dc.DrawRectangle(cell.x, cell.y, cell.width + 1, cell.height + 1);
        if (selected) {
            dc.SetPen(wxPen(focused ? highlight : Mix(fill, text, 0.45), FromDIP(2)));
            dc.SetBrush(*wxTRANSPARENT_BRUSH);
            dc.DrawRectangle(wxRect(cell).Deflate(FromDIP(1)));
        }

        // the day, marked when it's today
        const bool isToday = n.date.IsSameDate(today);
        dc.SetFont(isToday ? font.Bold() : font);
        const wxString day = wxString::Format("%d", n.date.GetDay());
        wxSize ds = dc.GetTextExtent(day);
        int x = cell.x + pad * 2;
        int y = cell.y + pad;
        if (isToday) {
            wxRect mark(x - pad, y, ds.x + pad * 2, ds.y);
            dc.SetPen(*wxTRANSPARENT_PEN);
            dc.SetBrush(wxBrush(highlight));
            dc.DrawRoundedRectangle(mark, radius * 2);
            dc.SetTextForeground(highlightText);
        } else {
            dc.SetTextForeground(inMonth ? text : grey);
        }
        dc.DrawText(day, x, y);
        x += ds.x + pad * 2;

        int right = cell.GetRight() - pad * 2;
        if (n.warning) {
            const int d = FromDIP(7);
            dc.SetPen(*wxTRANSPARENT_PEN);
            dc.SetBrush(wxBrush(RedOrLightRed()));
            dc.DrawCircle(right - d / 2, y + lineH / 2, d / 2);
            right -= d + pad;
        }
        dc.SetFont(smallFont);
        if (!n.holidays.empty() && right > x) {
            dc.SetTextForeground(inMonth ? CyanOrBlue() : grey);
            dc.DrawText(wxControl::Ellipsize(n.holidays, dc, wxELLIPSIZE_END, right - x), x, y + (lineH - smallH) / 2);
        }

        // the schedules: as many bars as fit, then how many more
        y += lineH + pad;
        const int bottom = cell.GetBottom() - pad;
        const int fits = std::max(0, (bottom - y + barGap) / (barH + barGap));
        const int count = (int)n.bars.size();
        const int shown = count <= fits ? count : std::max(0, fits - 1);
        for (int b = 0; b < shown; ++b) {
            const auto& bar = n.bars[b];
            const wxRect br(cell.x + pad * 2, y, cell.width - pad * 4, barH);
            const wxColour colour = ScheduleColour(bar.colourIndex);
            if (bar.runs) {
                dc.SetPen(*wxTRANSPARENT_PEN);
                dc.SetBrush(wxBrush(colour));
                dc.SetTextForeground(TextOn(colour));
                dc.SetFont(smallFont);
            } else {
                dc.SetPen(wxPen(Mix(colour, text, 0.35), 1, wxPENSTYLE_SHORT_DASH));
                dc.SetBrush(*wxTRANSPARENT_BRUSH);
                dc.SetTextForeground(grey);
                dc.SetFont(bar.skipped ? smallFont.Strikethrough() : smallFont);
            }
            dc.DrawRoundedRectangle(br, radius);
            const int inset = FromDIP(4);
            dc.DrawText(wxControl::Ellipsize(bar.label, dc, wxELLIPSIZE_END, br.width - inset * 2), br.x + inset, br.y + (barH - smallH) / 2);
            _bars.push_back({ br, i, b });
            y += barH + barGap;
        }
        if (shown < count) {
            dc.SetFont(smallFont);
            dc.SetTextForeground(grey);
            dc.DrawText(wxString::Format(_("+%d more"), count - shown), cell.x + pad * 2, y);
        }

        if (selected && focused) {
            wxRendererNative::Get().DrawFocusRect(this, dc, wxRect(cell).Deflate(FromDIP(4)));
        }
    }
}

int CalendarMonthCtrl::NightAt(const wxPoint& pt) const
{
    for (size_t i = 0; i < _cells.size(); ++i) {
        if (_cells[i].Contains(pt)) return (int)i;
    }
    return -1;
}

const CalendarMonthCtrl::Hit* CalendarMonthCtrl::BarAt(const wxPoint& pt) const
{
    for (const auto& h : _bars) {
        if (h.rect.Contains(pt)) return &h;
    }
    return nullptr;
}

void CalendarMonthCtrl::Send(const wxEventType& type, long extra)
{
    wxCommandEvent e(type, GetId());
    e.SetEventObject(this);
    e.SetExtraLong(extra);
    ProcessWindowEvent(e);
}

void CalendarMonthCtrl::MoveSelection(const wxDateTime& date)
{
    if (Day(date).IsSameDate(_selected)) return;
    _selected = Day(date);
    Refresh();
    Send(EVT_CALENDAR_NIGHT_SELECTED);
}

void CalendarMonthCtrl::OnLeftDown(wxMouseEvent& event)
{
    SetFocus();
    int i = NightAt(event.GetPosition());
    if (i >= 0 && i < (int)_nights.size()) MoveSelection(_nights[i].date);
    event.Skip();
}

void CalendarMonthCtrl::OnLeftDClick(wxMouseEvent& event)
{
    if (const Hit* h = BarAt(event.GetPosition()); h != nullptr && h->night < (int)_nights.size() && h->bar < (int)_nights[h->night].bars.size()) {
        Send(EVT_CALENDAR_SCHEDULE_ACTIVATED, (long)_nights[h->night].bars[h->bar].scheduleId);
        return;
    }
    int i = NightAt(event.GetPosition());
    if (i >= 0 && i < (int)_nights.size()) {
        MoveSelection(_nights[i].date);
        Send(EVT_CALENDAR_NIGHT_ACTIVATED);
    }
}

void CalendarMonthCtrl::OnContextMenu(wxContextMenuEvent& event)
{
    // from the mouse: the night under it; from the keyboard (no position): the selected night
    if (event.GetPosition() != wxDefaultPosition) {
        SetFocus();
        int i = NightAt(ScreenToClient(event.GetPosition()));
        if (i < 0 || i >= (int)_nights.size()) return;
        MoveSelection(_nights[i].date);
    }
    Send(EVT_CALENDAR_NIGHT_MENU);
}

void CalendarMonthCtrl::OnMotion(wxMouseEvent& event)
{
    wxString tip;
    if (const Hit* h = BarAt(event.GetPosition()); h != nullptr && h->night < (int)_nights.size() && h->bar < (int)_nights[h->night].bars.size()) {
        tip = _nights[h->night].bars[h->bar].tip;
    } else if (int i = NightAt(event.GetPosition()); i >= 0 && i < (int)_nights.size()) {
        tip = _nights[i].tip;
    }
    if (tip != _tip) {
        _tip = tip;
        if (tip.empty()) {
            UnsetToolTip();
        } else {
            SetToolTip(tip);
        }
    }
    event.Skip();
}

void CalendarMonthCtrl::OnKeyDown(wxKeyEvent& event)
{
    if (event.HasAnyModifiers() && event.GetKeyCode() != WXK_TAB) {
        event.Skip();
        return;
    }
    switch (event.GetKeyCode()) {
    case WXK_LEFT:
    case WXK_NUMPAD_LEFT:
        MoveSelection(_selected - wxDateSpan::Day());
        break;
    case WXK_RIGHT:
    case WXK_NUMPAD_RIGHT:
        MoveSelection(_selected + wxDateSpan::Day());
        break;
    case WXK_UP:
    case WXK_NUMPAD_UP:
        MoveSelection(_selected - wxDateSpan::Week());
        break;
    case WXK_DOWN:
    case WXK_NUMPAD_DOWN:
        MoveSelection(_selected + wxDateSpan::Week());
        break;
    case WXK_PAGEUP:
    case WXK_NUMPAD_PAGEUP:
        MoveSelection(_selected - wxDateSpan::Month());
        break;
    case WXK_PAGEDOWN:
    case WXK_NUMPAD_PAGEDOWN:
        MoveSelection(_selected + wxDateSpan::Month());
        break;
    case WXK_HOME:
    case WXK_NUMPAD_HOME: {
        wxDateTime d = _selected;
        d.SetDay(1);
        MoveSelection(d);
        break;
    }
    case WXK_END:
    case WXK_NUMPAD_END:
        MoveSelection(wxDateTime(wxDateTime::GetNumberOfDays(_selected.GetMonth(), _selected.GetYear()), _selected.GetMonth(), _selected.GetYear()));
        break;
    case WXK_RETURN:
    case WXK_NUMPAD_ENTER:
        Send(EVT_CALENDAR_NIGHT_ACTIVATED);
        break;
    case WXK_TAB:
        // wxWANTS_CHARS takes Tab too, so pass it on as navigation
        Navigate(event.ShiftDown() ? wxNavigationKeyEvent::IsBackward : wxNavigationKeyEvent::IsForward);
        break;
    default:
        event.Skip();
        break;
    }
}

void CalendarMonthCtrl::OnFocus(wxFocusEvent& event)
{
    Refresh();
    event.Skip();
}

void CalendarMonthCtrl::OnSysColourChanged(wxSysColourChangedEvent& event)
{
    // colours are read from the system on each paint, and the schedules' from IsDarkMode
    Refresh();
    event.Skip();
}

void CalendarMonthCtrl::OnDPIChanged(wxDPIChangedEvent& event)
{
    InvalidateBestSize();
    Refresh();
    event.Skip();
}
