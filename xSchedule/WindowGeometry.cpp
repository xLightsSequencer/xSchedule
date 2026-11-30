/***************************************************************
 * This source file is part of xSchedule
 **************************************************************/

#include "WindowGeometry.h"

#include <wx/config.h>
#include <wx/display.h>
#include <wx/sizer.h>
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

void LoadWindowGeometry(wxTopLevelWindow* win, const std::string& key, const std::string& legacyKey, const wxSize& defaultSize)
{
    if (win == nullptr) return;

    wxConfigBase* config = wxConfigBase::Get();
    wxRect saved;
    bool haveSaved = false;
    bool dip = true;
    if (config != nullptr) {
        if (ReadRect(config, key, saved)) {
            haveSaved = true;
        } else if (!legacyKey.empty() && ReadRect(config, legacyKey, saved)) {
            // older versions saved physical pixels
            haveSaved = true;
            dip = false;
        }
    }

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
    size.IncTo(need);

    // ... nor bigger than the screen it opens on
    int d = wxDisplay::GetFromWindow(win);
    if (d == wxNOT_FOUND) d = 0;
    if (d < (int)wxDisplay::GetCount()) {
        size.DecToIfSpecified(wxDisplay(d).GetClientArea().GetSize());
    }

    win->SetSize(size);
    if (!haveSaved) {
        win->Centre();
    }
    EnsureWindowHeaderIsOnScreen(win);

    spdlog::debug("Window '{}' {},{} {}x{}{}.", key, win->GetPosition().x, win->GetPosition().y, size.x, size.y,
                  haveSaved ? (dip ? "" : " (from old settings)") : " (default)");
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
