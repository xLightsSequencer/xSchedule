/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "ShowBackups.h"

#include <wx/dir.h>
#include <wx/file.h>
#include <wx/filename.h>
#include <wx/log.h>
#include <wx/xml/xml.h>

#include "../xlights/src-core/utils/ExternalHooks.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>

namespace ShowBackups {

namespace {

std::string Join(const std::string& dir, const std::string& name)
{
    return (wxString(dir) + wxFileName::GetPathSeparator() + wxString(name)).ToStdString();
}

// xlights.xschedule -> xlights and .xschedule
void Split(const std::string& showFile, std::string& stem, std::string& ext)
{
    const auto dot = showFile.rfind('.');
    if (dot == std::string::npos || dot == 0) {
        stem = showFile;
        ext.clear();
    } else {
        stem = showFile.substr(0, dot);
        ext = showFile.substr(dot);
    }
}

bool Digits(const std::string& s, size_t pos, size_t len)
{
    if (pos + len > s.size()) return false;
    for (size_t i = pos; i < pos + len; ++i) {
        if (!std::isdigit((unsigned char)s[i])) return false;
    }
    return true;
}

int Number(const std::string& s, size_t pos, size_t len)
{
    return (int)std::strtol(s.substr(pos, len).c_str(), nullptr, 10);
}

bool ReadFile(const std::string& path, std::string& content)
{
    wxLogNull quiet;
    wxFile f;
    if (!f.Open(wxString(path), wxFile::read)) return false;
    const wxFileOffset len = f.Length();
    if (len < 0) return false;
    content.resize((size_t)len);
    if (len == 0) return true;
    const auto got = f.Read(content.data(), (size_t)len);
    return got >= 0 && (wxFileOffset)got == len;
}

// writes a temporary file beside the target and renames it into place, so an interrupted write never
// leaves a damaged file
bool WriteFile(const std::string& path, const std::string& content, std::string& error)
{
    wxLogNull quiet;
    wxTempFile out;
    if (!out.Open(wxString(path)) || !out.Write(content.data(), content.size()) || !out.Commit()) {
        out.Discard();
        error = "Could not write " + path + ".";
        return false;
    }
    return true;
}

} // namespace

std::string Folder(const std::string& showDir)
{
    return Join(showDir, "xScheduleBackups");
}

std::string NameFor(const std::string& showFile, const wxDateTime& when, int count)
{
    std::string stem;
    std::string ext;
    Split(showFile, stem, ext);
    std::string name = stem + "_" + when.Format("%Y-%m-%d_%H%M%S").ToStdString();
    if (count > 1) name += "_" + std::to_string(count);
    return name + ext;
}

bool ParseName(const std::string& showFile, const std::string& name, wxDateTime& when, int& count)
{
    std::string stem;
    std::string ext;
    Split(showFile, stem, ext);
    const std::string prefix = stem + "_";
    // prefix + YYYY-MM-DD_HHMMSS [+ _N] + ext
    constexpr size_t STAMP = 17;
    if (name.size() < prefix.size() + STAMP + ext.size()) return false;
    if (name.compare(0, prefix.size(), prefix) != 0) return false;
    if (name.compare(name.size() - ext.size(), ext.size(), ext) != 0) return false;

    const std::string middle = name.substr(prefix.size(), name.size() - prefix.size() - ext.size());
    if (!Digits(middle, 0, 4) || middle[4] != '-' || !Digits(middle, 5, 2) || middle[7] != '-' || !Digits(middle, 8, 2) ||
        middle[10] != '_' || !Digits(middle, 11, 6)) {
        return false;
    }
    int n = 1;
    if (middle.size() > STAMP) {
        const size_t digits = middle.size() - STAMP - 1;
        if (middle[STAMP] != '_' || digits == 0 || digits > 6 || !Digits(middle, STAMP + 1, digits)) return false;
        n = Number(middle, STAMP + 1, digits);
        if (n < 2) return false;
    }

    const int year = Number(middle, 0, 4);
    const int month = Number(middle, 5, 2);
    const int day = Number(middle, 8, 2);
    const int hour = Number(middle, 11, 2);
    const int minute = Number(middle, 13, 2);
    const int second = Number(middle, 15, 2);
    if (month < 1 || month > 12 || hour > 23 || minute > 59 || second > 59) return false;
    if (day < 1 || day > wxDateTime::GetNumberOfDays((wxDateTime::Month)(month - 1), year)) return false;

    when.Set((wxDateTime::wxDateTime_t)day, (wxDateTime::Month)(month - 1), year, (wxDateTime::wxDateTime_t)hour, (wxDateTime::wxDateTime_t)minute, (wxDateTime::wxDateTime_t)second);
    count = n;
    return when.IsValid();
}

std::vector<Backup> List(const std::string& showDir, const std::string& showFile)
{
    std::vector<Backup> res;
    const std::string folder = Folder(showDir);
    if (!wxDir::Exists(folder)) return res;

    wxLogNull quiet;
    wxDir dir(folder);
    if (!dir.IsOpened()) return res;

    wxString name;
    for (bool found = dir.GetFirst(&name, wxEmptyString, wxDIR_FILES); found; found = dir.GetNext(&name)) {
        Backup b;
        if (!ParseName(showFile, name.ToStdString(), b.when, b.count)) continue;
        b.file = Join(folder, name.ToStdString());
        const wxULongLong size = wxFileName::GetSize(wxString(b.file));
        b.size = size == wxInvalidSize ? 0 : size.GetValue();
        res.push_back(b);
    }
    std::sort(res.begin(), res.end(), [](const Backup& a, const Backup& b) {
        if (a.when != b.when) return a.when.IsLaterThan(b.when);
        return a.count > b.count;
    });
    return res;
}

size_t Prune(const std::string& showDir, const std::string& showFile, size_t keep)
{
    const auto backups = List(showDir, showFile);
    size_t removed = 0;
    wxLogNull quiet;
    for (size_t i = keep; i < backups.size(); ++i) {
        if (wxRemoveFile(wxString(backups[i].file))) ++removed;
    }
    return removed;
}

bool Take(const std::string& showDir, const std::string& showFile, const wxDateTime& now, std::string& error)
{
    const std::string show = Join(showDir, showFile);
    if (!FileExists(show)) return true;

    std::string current;
    if (!ReadFile(show, current)) {
        error = "Could not read " + show + ".";
        return false;
    }

    return Add(showDir, showFile, current, now, error);
}

bool Add(const std::string& showDir, const std::string& showFile, const std::string& content, const wxDateTime& now, std::string& error)
{
    const auto existing = List(showDir, showFile);
    if (!existing.empty()) {
        std::string newest;
        if (ReadFile(existing.front().file, newest) && newest == content) return true;
    }

    const std::string folder = Folder(showDir);
    if (!wxDir::Exists(folder)) {
        wxLogNull quiet;
        if (!wxFileName::Mkdir(folder, wxS_DIR_DEFAULT, wxPATH_MKDIR_FULL)) {
            error = "Could not create " + folder + ".";
            return false;
        }
    }

    int count = 1;
    while (FileExists(Join(folder, NameFor(showFile, now, count)))) ++count;
    if (!WriteFile(Join(folder, NameFor(showFile, now, count)), content, error)) return false;

    Prune(showDir, showFile, KEEP);
    return true;
}

bool Restore(const std::string& showDir, const std::string& showFile, const std::string& backupFile, const wxDateTime& now, std::string& error)
{
    // read it first: backing up the show can prune the oldest backup, which may be this one
    std::string content;
    if (!ReadFile(backupFile, content)) {
        error = "Could not read " + backupFile + ".";
        return false;
    }
    if (!Take(showDir, showFile, now, error)) return false;
    return WriteFile(Join(showDir, showFile), content, error);
}

bool CountContents(const std::string& file, int& playlists, int& schedules)
{
    playlists = 0;
    schedules = 0;
    wxLogNull quiet;
    wxXmlDocument doc;
    if (!doc.Load(wxString(file)) || doc.GetRoot() == nullptr) return false;
    for (wxXmlNode* n = doc.GetRoot()->GetChildren(); n != nullptr; n = n->GetNext()) {
        if (n->GetName() != "PlayList") continue;
        ++playlists;
        for (wxXmlNode* s = n->GetChildren(); s != nullptr; s = s->GetNext()) {
            if (s->GetName() == "Schedule") ++schedules;
        }
    }
    return true;
}

} // namespace ShowBackups
