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

#include <wx/artprov.h>
#include <wx/button.h>
#include <wx/dialog.h>
#include <wx/frame.h>
#include <wx/sizer.h>
#include <wx/statbmp.h>
#include <wx/stattext.h>

#include <functional>

#include "PluginDialogs.h"

// Asks whether to turn a plugin off when its window's close button is pressed. The question is modeless: a plugin
// runs its own copy of wxWidgets, and a modal loop in that copy never lets xSchedule's event loop run, so the show
// would send no frames until someone answered. "Turn off" hides the window and calls turnOff; "Keep running" (or
// closing the question) minimizes the window. The dialog is kept hidden for next time rather than destroyed, as the
// plugin's copy of wx never runs the idle processing that would delete it.
inline void AskToTurnOffPlugin(wxFrame* frame, const wxString& title, const wxString& message, std::function<void()> turnOff)
{
    const wxString name = "PluginTurnOffPrompt";
    wxDialog* dlg = nullptr;
    for (auto* child : frame->GetChildren()) {
        if (child->GetName() == name) {
            dlg = wxDynamicCast(child, wxDialog);
            break;
        }
    }

    if (dlg == nullptr) {
        dlg = new wxDialog(frame, wxID_ANY, title, wxDefaultPosition, wxDefaultSize, wxDEFAULT_DIALOG_STYLE, name);
        auto* top = new wxBoxSizer(wxHORIZONTAL);
        top->Add(new wxStaticBitmap(dlg, wxID_ANY, wxArtProvider::GetBitmapBundle(wxART_QUESTION, wxART_MESSAGE_BOX)), 0, wxALL, 10);
        top->Add(new wxStaticText(dlg, wxID_ANY, message), 1, wxALL | wxALIGN_CENTER_VERTICAL, 10);
        auto* buttons = new wxBoxSizer(wxHORIZONTAL);
        auto* turnOffButton = new wxButton(dlg, wxID_YES, "Turn off");
        auto* keepButton = new wxButton(dlg, wxID_NO, "Keep running");
        buttons->Add(turnOffButton, 0, wxALL, 5);
        buttons->Add(keepButton, 0, wxALL, 5);
        auto* all = new wxBoxSizer(wxVERTICAL);
        all->Add(top, 1, wxEXPAND);
        all->Add(buttons, 0, wxALIGN_RIGHT | wxALL, 5);
        dlg->SetSizerAndFit(all);
        keepButton->SetDefault();
        dlg->SetEscapeId(wxID_NO);

        auto keepRunning = [frame, dlg]() {
            dlg->Hide();
            frame->Iconize(true);
        };
        keepButton->Bind(wxEVT_BUTTON, [keepRunning](wxCommandEvent&) { keepRunning(); });
        dlg->Bind(wxEVT_CLOSE_WINDOW, [keepRunning, keys = PluginDialogs::KeepKeysWorking()](wxCloseEvent&) { keepRunning(); });
        turnOffButton->Bind(wxEVT_BUTTON, [frame, dlg, turnOff](wxCommandEvent&) {
            dlg->Hide();
            frame->Hide();
            turnOff();
        });
    }

    dlg->CentreOnParent();
    dlg->Show();
    dlg->Raise();
    dlg->FindWindow(wxID_NO)->SetFocus();
}
