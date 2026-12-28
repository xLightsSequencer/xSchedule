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

#include <wx/datetime.h>

#include <cstdint>
#include <string>
#include <vector>

// Copies of the show file as it was before each save, kept in the xScheduleBackups folder of the show folder.
// Backups are named after the show file and the time they were taken: xlights_2026-10-16_143012.xschedule,
// with _2, _3 ... added when more than one is taken in the same second. Only files named that way are listed
// or pruned; anything else in the folder is left alone.
namespace ShowBackups {

constexpr size_t KEEP = 50;

struct Backup {
    std::string file; // full path
    wxDateTime when;
    int count = 1;
    uint64_t size = 0;
};

std::string Folder(const std::string& showDir);
std::string NameFor(const std::string& showFile, const wxDateTime& when, int count = 1);
// true when name is one of showFile's backups, filling in when it was taken
bool ParseName(const std::string& showFile, const std::string& name, wxDateTime& when, int& count);

// newest first
std::vector<Backup> List(const std::string& showDir, const std::string& showFile);
// removes all but the newest keep backups, returning how many were removed
size_t Prune(const std::string& showDir, const std::string& showFile, size_t keep = KEEP);

// copies the show file into the backup folder. Does nothing when there is no show file or it matches the newest
// backup. Keeps only the newest KEEP backups.
bool Take(const std::string& showDir, const std::string& showFile, const wxDateTime& now, std::string& error);
// adds a show that isn't the show file as a backup taken now. Does nothing when it matches the newest backup.
bool Add(const std::string& showDir, const std::string& showFile, const std::string& content, const wxDateTime& now, std::string& error);
// puts a backup in place of the show file, backing up the show file first
bool Restore(const std::string& showDir, const std::string& showFile, const std::string& backupFile, const wxDateTime& now, std::string& error);

// the playlists and schedules a show file holds; false if it cannot be read
bool CountContents(const std::string& file, int& playlists, int& schedules);

} // namespace ShowBackups
