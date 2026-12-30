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

#include <wx/clntdata.h>
#include <wx/ctrlsub.h>
#include <wx/string.h>

#include <algorithm>
#include <string>

// A list of devices, ports or matrices holds only what is there now. The saved one may be unplugged, or the show is
// edited on another computer: it has to stay chosen all the same, or closing the window would save another one.
namespace SavedChoice {
    // Selects what was saved. When it isn't in the list it is added, marked as absent. When nothing was saved the
    // selection stays as it is, on "(Default)" or the first entry.
    inline void Select(wxItemContainer& choice, const std::string& saved, const wxString& absent = "not connected") {
        const wxString name(saved);
        int n = choice.FindString(name, true);
        if (n == wxNOT_FOUND) n = choice.FindString(name);
        if (n == wxNOT_FOUND) {
            if (saved.empty()) return;
            n = choice.Append(name + " (" + absent + ")", new wxStringClientData(name));
        }
        choice.SetSelection(n);
    }

    // true when the selected entry is one that Select() added
    inline bool IsAbsent(const wxItemContainer& choice) {
        const int n = choice.GetSelection();
        return n != wxNOT_FOUND && choice.HasClientObjectData() && choice.GetClientObject(n) != nullptr;
    }

    // The name to save: that of the selected entry, without the mark
    inline std::string Get(const wxItemContainer& choice) {
        if (!IsAbsent(choice)) return choice.GetStringSelection().ToStdString();
        return static_cast<wxStringClientData*>(choice.GetClientObject(choice.GetSelection()))->GetData().ToStdString();
    }

    // The port of a new item. Only Windows always lists COM1: elsewhere it would count as a saved port that isn't there.
    inline std::string NewItemPort() {
#ifdef _WIN32
        return "COM1";
#else
        return "NotConnected";
#endif
    }

    // Shows a saved number also when it is outside the range of the box, such as a position on a screen to the left
    template <class Spin>
    void SetValue(Spin& spin, int saved) {
        if (saved < spin.GetMin() || saved > spin.GetMax()) spin.SetRange(std::min(spin.GetMin(), saved), std::max(spin.GetMax(), saved));
        spin.SetValue(saved);
    }

    // The same for a number of channels, pixels or nodes. The box goes up to what the network has, which is too few
    // while the network file or a controller is missing.
    template <class Spin>
    void SetCount(Spin& spin, size_t saved) {
        SetValue(spin, (int)std::max<size_t>(1, saved));
    }
}
