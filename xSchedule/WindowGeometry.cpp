/***************************************************************
 * This source file is part of xSchedule
 **************************************************************/

#include "WindowGeometry.h"

#include <algorithm>

#include <wx/config.h>
#include <wx/dialog.h>
#include <wx/display.h>
#include <wx/listctrl.h>
#include <wx/sizer.h>
#include <wx/scrolwin.h>
#include <wx/settings.h>
#include <wx/splitter.h>
#include <wx/toplevel.h>

#include "../xlights/src-ui-wx/shared/utils/wxUtilities.h"

#include <log.h>

namespace {
bool ReadRect(wxConfigBase* config, const std::string& key, wxRect& r)
{
    long x, y, w, h;
    if (!config->Read(key + "X", &x) || !config->Read(key + "Y", &y) ||
        !config->Read(key + "W", &w) || !config->Read(key + "H", &h)) {
        return false;
    }
    if (w <= 0 || h <= 0) return false;
    r = wxRect(x, y, w, h);
    return true;
}
}

bool ReadWindowGeometry(const std::string& key, const std::string& legacyKey, wxRect& saved, bool& dip)
{
    wxConfigBase* config = wxConfigBase::Get();
    if (config == nullptr) return false;

    dip = true;
    if (ReadRect(config, key, saved)) return true;

    // older versions saved physical pixels
    dip = false;
    return !legacyKey.empty() && ReadRect(config, legacyKey, saved);
}

wxSize FitWindowSize(wxSize size, const wxSize& need, const wxSize& screen)
{
    size.IncTo(need);
    size.DecToIfSpecified(screen);
    return size;
}

wxSize GetScreenSize(const wxTopLevelWindow* win)
{
    int d = wxDisplay::GetFromWindow(win);
    if (d == wxNOT_FOUND) d = 0;
    return d < (int)wxDisplay::GetCount() ? wxDisplay(d).GetClientArea().GetSize() : wxDefaultSize;
}

void LoadWindowGeometry(wxTopLevelWindow* win, const std::string& key, const std::string& legacyKey, const wxSize& defaultSize)
{
    if (win == nullptr) return;

    wxRect saved;
    bool dip = true;
    const bool haveSaved = ReadWindowGeometry(key, legacyKey, saved, dip);

    wxSize size = win->GetSize();
    if (haveSaved) {
        win->SetPosition(saved.GetPosition());
        size = dip ? win->FromDIP(saved.GetSize()) : saved.GetSize();
    } else if (defaultSize.IsFullySpecified()) {
        size = win->FromDIP(defaultSize);
    }

    // never smaller than the layout needs (the size may have been saved before controls were added, or at
    // another scale) ...
    wxSize need = win->GetMinSize();
    if (win->GetSizer() != nullptr) {
        need.IncTo(win->GetSizer()->ComputeFittingWindowSize(win));
    }

    // ... nor bigger than the screen it opens on
    size = FitWindowSize(size, need, GetScreenSize(win));

    win->SetSize(size);
    if (!haveSaved) {
        win->Centre();
    }
    EnsureWindowHeaderIsOnScreen(win);

    spdlog::debug("Window '{}' {},{} {}x{}{}.", key, win->GetPosition().x, win->GetPosition().y, size.x, size.y,
                  haveSaved ? (dip ? "" : " (from old settings)") : " (default)");
}

void FitListColumns(wxListCtrl* list)
{
    for (int c = 0; c < list->GetColumnCount(); ++c) {
        list->SetColumnWidth(c, wxLIST_AUTOSIZE_USEHEADER);
        const int header = list->GetColumnWidth(c);
        list->SetColumnWidth(c, wxLIST_AUTOSIZE);
        list->SetColumnWidth(c, std::max(header, list->GetColumnWidth(c) + list->FromDIP(8)));
    }
}

void SaveWindowGeometry(wxTopLevelWindow* win, const std::string& key)
{
    wxConfigBase* config = wxConfigBase::Get();
    if (win == nullptr || config == nullptr) return;

    // a minimised window is off screen: keep what was saved before
    if (win->IsIconized()) return;

    const wxRect r = win->GetRect();
    const wxSize size = win->ToDIP(r.GetSize());
    config->Write(key + "X", (long)r.x);
    config->Write(key + "Y", (long)r.y);
    config->Write(key + "W", (long)size.x);
    config->Write(key + "H", (long)size.y);
}

void DeleteWindowGeometry(const std::string& key, const std::string& legacyKey)
{
    wxConfigBase* config = wxConfigBase::Get();
    if (config == nullptr) return;

    for (const auto& k : { key, legacyKey }) {
        if (k.empty()) continue;
        for (const char* c : { "X", "Y", "W", "H" }) {
            config->DeleteEntry(k + c);
        }
    }
}

wxRect FitOnScreen(wxRect r, const wxRect& area)
{
    r.width = std::min(r.width, area.width);
    r.height = std::min(r.height, area.height);
    r.x = std::max(area.x, std::min(r.x, area.x + area.width - r.width));
    r.y = std::max(area.y, std::min(r.y, area.y + area.height - r.height));
    return r;
}

void OpenOnScreen(wxTopLevelWindow* win, const wxSize& size)
{
    int display = wxDisplay::GetFromWindow(win->GetParent() != nullptr ? win->GetParent() : win);
    if (display == wxNOT_FOUND) display = 0;
    const wxRect area = wxDisplay(display).GetClientArea();

    wxSize want = size;
    want.IncTo(win->GetMinSize());
    win->SetSize(FitOnScreen(wxRect(area.GetPosition(), want), area).GetSize());
    win->CentreOnParent();
    win->Move(FitOnScreen(win->GetRect(), area).GetPosition());
}

bool LoadSashPosition(wxSplitterWindow* splitter, const std::string& key, const std::string& legacyKey, bool fromEnd)
{
    wxConfigBase* config = wxConfigBase::Get();
    if (splitter == nullptr || config == nullptr) return false;

    int pos = key.empty() ? 0 : config->ReadLong(key, 0);
    if (pos > 0) {
        pos = splitter->FromDIP(pos);
    } else if (!legacyKey.empty()) {
        // older versions saved physical pixels
        pos = config->ReadLong(legacyKey, 0);
    }
    if (pos <= 0) return false;

    // a negative sash position is measured from the end
    splitter->SetSashPosition(fromEnd ? -pos : pos);
    return true;
}

void SaveSashPosition(wxSplitterWindow* splitter, const std::string& key, bool fromEnd)
{
    wxConfigBase* config = wxConfigBase::Get();
    if (splitter == nullptr || config == nullptr) return;

    int pos = splitter->GetSashPosition();
    if (fromEnd) {
        const wxSize size = splitter->GetSize();
        pos = (splitter->GetSplitMode() == wxSPLIT_HORIZONTAL ? size.y : size.x) - pos;
    }
    if (pos > 0) {
        config->Write(key, (long)splitter->ToDIP(pos));
    }
}

void SizeToFields(wxDialog* dialog, wxScrolledWindow* fields, const wxSize& minFields)
{
    fields->SetScrollRate(dialog->FromDIP(10), dialog->FromDIP(10));

    // with room for the scroll bar, so that a dialog which is only too short doesn't scroll sideways as well
    wxSize all = fields->GetSizer()->GetMinSize();
    all.x += std::max(0, wxSystemSettings::GetMetric(wxSYS_VSCROLL_X, dialog));
    wxSize smallest = dialog->FromDIP(minFields);
    smallest.DecTo(all);

    fields->SetMinSize(smallest);
    dialog->SetMinClientSize(dialog->GetSizer()->ComputeFittingClientSize(dialog));
    OpenOnScreen(dialog, dialog->ClientToWindowSize(dialog->GetSizer()->GetMinSize()) + all - smallest);
}

std::string EditTitle(const std::string& task, const std::string& name)
{
    return name.empty() ? task : task + " - " + name;
}
