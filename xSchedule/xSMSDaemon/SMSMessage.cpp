#include "SMSMessage.h"

#include <wx/stdpaths.h>

#include <vector>

std::set<std::string> SMSMessage::_phoneBlacklist;
std::set<std::string> SMSMessage::_blacklist;
std::set<std::string> SMSMessage::_whitelist;
std::string SMSMessage::_showDir;
int SMSMessage::__nextId = 1;

void SMSMessage::SetShowDir(const std::string& showDir)
{
    if (showDir == _showDir) return;
    _showDir = showDir;
    // load them again from the new folder the next time they are needed
    _blacklist.clear();
    _phoneBlacklist.clear();
    _whitelist.clear();
}

wxFileName SMSMessage::FindList(const std::string& name)
{
    // the plugin runs inside xSchedule, so this is xSchedule's program folder
    const wxString exeDir = wxFileName(wxStandardPaths::Get().GetExecutablePath()).GetPath();

    std::vector<wxString> folders;
    if (!_showDir.empty()) folders.push_back(_showDir); // the user's own copy, kept with the show
    folders.push_back(exeDir);                          // Windows: installed next to xSchedule.exe
    folders.push_back(exeDir + wxFileName::GetPathSeparator() + ".." + wxFileName::GetPathSeparator() + "share" + wxFileName::GetPathSeparator() + "xSchedule"); // Linux: make install and the AppImage
    folders.push_back(wxGetCwd());                      // where older versions looked

    for (const auto& folder : folders) {
        wxFileName fn(folder, name);
        if (fn.FileExists()) {
            fn.Normalize(wxPATH_NORM_DOTS | wxPATH_NORM_ABSOLUTE);
            spdlog::info("SMS list {} loaded from {}.", name, fn.GetFullPath().ToStdString());
            return fn;
        }
    }

    std::string searched;
    for (const auto& folder : folders) {
        if (!searched.empty()) searched += ", ";
        searched += folder.ToStdString();
    }
    spdlog::error("SMS list {} not found. Looked in: {}.", name, searched);
    return wxFileName();
}
