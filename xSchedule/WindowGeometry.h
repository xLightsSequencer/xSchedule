#pragma once

/***************************************************************
 * This source file is part of xSchedule
 **************************************************************/

#include <string>

#include <wx/gdicmn.h>

class wxSplitterWindow;
class wxTopLevelWindow;

// Saving and restoring window positions and sizes in xSchedule's config (wxConfigBase::Get()).
//
// Sizes are stored in DIPs (ToDIP) and restored with FromDIP, so a window keeps its apparent size when the
// display scale changes. Positions are screen coordinates, as wx uses them. A window never opens smaller than
// its sizer needs, nor larger than the screen it is on, and always with enough of its title bar on a screen.
//
// Keys are <key>X, <key>Y, <key>W and <key>H. Older versions saved physical pixels under other keys
// (<legacyKey>X/Y/W/H): when the new keys are missing those are read once as physical pixels.

// Restores the window saved under key. With nothing saved the window keeps its sizer-fitted size, or
// defaultSize (in DIPs) when given, and is centred.
void LoadWindowGeometry(wxTopLevelWindow* win, const std::string& key, const std::string& legacyKey = "", const wxSize& defaultSize = wxDefaultSize);
void SaveWindowGeometry(wxTopLevelWindow* win, const std::string& key);
// What is saved under key, or else under legacyKey. dip is false for the physical pixels of an older version.
bool ReadWindowGeometry(const std::string& key, const std::string& legacyKey, wxRect& saved, bool& dip);
// The size a window opens with: at least what its layout needs, at most the screen (wxDefaultSize when unknown).
wxSize FitWindowSize(wxSize size, const wxSize& need, const wxSize& screen);
// The room on the screen a window is on, without the taskbar. wxDefaultSize when unknown.
wxSize GetScreenSize(const wxTopLevelWindow* win);
void DeleteWindowGeometry(const std::string& key, const std::string& legacyKey = "");

// A splitter's sash position (or, when fromEnd, the size of the second pane), in DIPs.
// Returns false when nothing is saved under key or legacyKey.
bool LoadSashPosition(wxSplitterWindow* splitter, const std::string& key, const std::string& legacyKey = "", bool fromEnd = false);
void SaveSashPosition(wxSplitterWindow* splitter, const std::string& key, bool fromEnd = false);
