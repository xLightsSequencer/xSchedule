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

#include <wx/button.h>
#include <wx/dialog.h>
#include <wx/sizer.h>
#include <wx/weakref.h>
#ifdef __WXMSW__
#include <wx/evtloop.h>
#include <wx/msw/wrapwin.h>
#endif

#include <functional>
#include <memory>
#include <vector>

// Dialogs in a plugin, without a modal loop. A plugin runs its own copy of wxWidgets, and a modal loop in that copy
// (ShowModal, wxMessageBox) never lets xSchedule's event loop run, so the show sends no frames until the dialog is
// closed (issue #98).
//
// ShowPluginDialog shows a dialog the way ShowModal would, but returns at once: the dialog's parent is disabled while
// it is open, and onClose(ok) runs when it closes, with ok true if the button okButtonId closed it. The dialog's own
// OK/Cancel handlers can stay as they are: EndDialog on a dialog that isn't modal hides it. Create the dialog with
// new. The plugin's copy of wx never runs the idle processing Destroy() relies on, so a closed dialog is deleted the
// next time a dialog is shown instead.
//
// On Windows, xSchedule's event loop doesn't know the plugin's windows, so it can't handle Esc, Enter and Tab for them.
// KeepKeysWorking lets the plugin's copy of wx do that, from the plugin's first dialog until the plugin is stopped.
//
// onClose doesn't run when the dialog is deleted together with its parent, because the plugin is being stopped.
namespace PluginDialogs {
inline std::vector<wxWeakRef<wxDialog>>& Closed()
{
    static std::vector<wxWeakRef<wxDialog>> closed;
    return closed;
}

inline void DeleteClosed()
{
    auto closed = std::move(Closed());
    Closed().clear();
    for (auto& d : closed) {
        // a weak reference: the dialog may already have gone with its parent
        if (d.get() != nullptr && !d->IsShown()) {
            delete d.get();
        }
    }
}

// a button's own handlers run before the dialog's, which close it, so the button is known by the time it hides
inline void WatchButtons(wxWindow* window, const std::shared_ptr<int>& pressed)
{
    for (auto* child : window->GetChildren()) {
        if (auto* button = wxDynamicCast(child, wxButton); button != nullptr) {
            button->Bind(wxEVT_BUTTON, [pressed](wxCommandEvent& event) {
                *pressed = event.GetId();
                event.Skip();
            });
        }
        WatchButtons(child, pressed);
    }
}

#ifdef __WXMSW__
// sees each message as xSchedule's event loop takes it, and does what the plugin's own event loop would do with a key
inline LRESULT CALLBACK OnMessage(int code, WPARAM removed, LPARAM lParam)
{
    auto* msg = reinterpret_cast<MSG*>(lParam);
    if (code == HC_ACTION && removed == PM_REMOVE && msg->message >= WM_KEYFIRST && msg->message <= WM_KEYLAST) {
        // a menu, or moving the window with the keyboard, has a loop of its own in Windows and needs the keys itself
        GUITHREADINFO info{ sizeof(info) };
        const bool busy = ::GetGUIThreadInfo(::GetCurrentThreadId(), &info) &&
                          (info.flags & (GUI_INMENUMODE | GUI_POPUPMENUMODE | GUI_SYSTEMMENUMODE | GUI_INMOVESIZE)) != 0;
        wxWindow* focus = busy ? nullptr : wxWindow::FindFocus();
        if (focus != nullptr && wxDynamicCast(wxGetTopLevelParent(focus), wxDialog) != nullptr && wxGUIEventLoop().PreProcessMessage(msg)) {
            msg->message = WM_NULL;
        }
    }
    return ::CallNextHookEx(nullptr, code, removed, lParam);
}
#endif

// one for all dialogs of the plugin, for as long as one of them holds it
inline std::shared_ptr<void> KeepKeysWorking()
{
    std::shared_ptr<void> keys;
#ifdef __WXMSW__
    static std::weak_ptr<void> current;
    keys = current.lock();
    if (keys == nullptr) {
        keys.reset(::SetWindowsHookExW(WH_GETMESSAGE, OnMessage, nullptr, ::GetCurrentThreadId()), [](void* hook) {
            if (hook != nullptr) ::UnhookWindowsHookEx(static_cast<HHOOK>(hook));
        });
        current = keys;
    }
#endif
    return keys;
}
} // namespace PluginDialogs

inline void ShowPluginDialog(wxDialog* dlg, int okButtonId, std::function<void(bool ok)> onClose = nullptr)
{
    PluginDialogs::DeleteClosed();

    auto pressed = std::make_shared<int>(wxID_NONE);
    PluginDialogs::WatchButtons(dlg, pressed);

    wxWindow* parent = dlg->GetParent();
    if (parent != nullptr) {
        parent->Disable();
    }

    auto closed = std::make_shared<bool>(false);
    dlg->Bind(wxEVT_SHOW, [dlg, parent, pressed, closed, okButtonId, onClose, keys = PluginDialogs::KeepKeysWorking()](wxShowEvent& event) {
        event.Skip();
        // Windows also sends this when the owner is minimised; Hide() has already cleared IsShown() when it is closed
        if (event.IsShown() || dlg->IsShown() || *closed) return;
        *closed = true;
        // the plugin is being stopped and its window takes this dialog with it: nothing is left for onClose to work with
        if (parent != nullptr && parent->IsBeingDeleted()) return;

        if (parent != nullptr) {
            parent->Enable();
            parent->Raise();
        }
        const wxWeakRef<wxDialog> weak(dlg);
        if (onClose) {
            onClose(*pressed == okButtonId);
        }
        // not before onClose: that can show another dialog, which deletes the closed ones, and this one is still in use
        PluginDialogs::Closed().push_back(weak);
    });

    dlg->CentreOnParent();
    dlg->Show();
    dlg->Raise();
}

// a message with an OK button, in place of wxMessageBox
inline void ShowPluginMessage(wxWindow* parent, const wxString& message, const wxString& title)
{
    auto* dlg = new wxDialog(parent, wxID_ANY, title);
    auto* sizer = new wxBoxSizer(wxVERTICAL);
    sizer->Add(dlg->CreateTextSizer(message), 1, wxALL | wxEXPAND, 10);
    sizer->Add(dlg->CreateButtonSizer(wxOK), 0, wxALL | wxEXPAND, 10);
    dlg->SetSizerAndFit(sizer);
    dlg->SetEscapeId(wxID_OK);
    ShowPluginDialog(dlg, wxID_OK);
}
