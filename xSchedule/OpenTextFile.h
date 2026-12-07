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

#include <wx/mimetype.h>
#include <wx/string.h>
#include <wx/utils.h>

// Opens a text file (Check Schedule results, a log) for the user to read.
//
// It asks the system to open the file in the user's chosen app first (ShellExecute on Windows, xdg-open on Linux). The
// command registered for .txt files is only the fallback: on Windows 11 it can name a Notepad that no longer starts
// ("Microsoft.UI.Windowing.Core.dll was not found", xSchedule issue #31), and it ignores the app the user picked.
// Returns false if neither worked.
inline bool OpenTextFile(const wxString& file)
{
    if (wxLaunchDefaultApplication(file)) return true;

    // no app for the file's own extension (such as .log): use the .txt one
    wxFileType* ft = wxTheMimeTypesManager->GetFileTypeFromExtension("txt");
    if (ft == nullptr) return false;
    wxString command = ft->GetOpenCommand(file);
    delete ft;
    return !command.empty() && wxExecute(command) != 0;
}
