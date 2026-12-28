#pragma once

/***************************************************************
 * This source file is part of xSchedule
 **************************************************************/

#include <wx/confbase.h>

#include <nlohmann/json.hpp>

#include <filesystem>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

// xSchedule's settings, kept in a JSON file instead of the registry (issue #38).
//
// JsonConfig is a wxConfigBase, installed with wxConfigBase::Set() at startup, so every wxConfigBase::Get() and
// the XLightsConfigAdapter on top of it read and write the file with no other change. Groups are JSON objects;
// entries keep their type (string, bool, integer or number).
//
// A change is saved straight away (several changes made by one event handler are saved together once it
// returns), so a crash doesn't lose settings, as it didn't with the registry.
class JsonConfig : public wxConfigBase {
public:
    // appName is what GetAppName() reports; the file is only read by Load()
    JsonConfig(const std::filesystem::path& file, const wxString& appName);
    ~JsonConfig() override;

    // false when the file doesn't exist. A damaged file is kept beside it as <file>.bad. A file that can't be opened,
    // because another program is using it, stays as it is: Save() then doesn't write over it.
    bool Load();
    bool Save();
    // there is a file, but Load() couldn't read it
    bool IsUnreadable() const { return _unreadable; }
    const std::filesystem::path& GetFile() const { return _file; }

    // copies every entry and group of another config (the registry, say) into this one
    void ImportFrom(wxConfigBase& from);

    // the whole tree, for tests
    nlohmann::json GetData() const;

    void SetPath(const wxString& strPath) override;
    const wxString& GetPath() const override { return _path; }

    bool GetFirstGroup(wxString& str, long& lIndex) const override;
    bool GetNextGroup(wxString& str, long& lIndex) const override;
    bool GetFirstEntry(wxString& str, long& lIndex) const override;
    bool GetNextEntry(wxString& str, long& lIndex) const override;
    size_t GetNumberOfEntries(bool bRecursive = false) const override;
    size_t GetNumberOfGroups(bool bRecursive = false) const override;

    bool HasGroup(const wxString& strName) const override;
    bool HasEntry(const wxString& strName) const override;
    EntryType GetEntryType(const wxString& name) const override;

    bool Flush(bool bCurrentOnly = false) override;

    bool RenameEntry(const wxString& oldName, const wxString& newName) override;
    bool RenameGroup(const wxString& oldName, const wxString& newName) override;
    bool DeleteEntry(const wxString& key, bool bDeleteGroupIfEmpty = true) override;
    bool DeleteGroup(const wxString& key) override;
    bool DeleteAll() override;

protected:
    bool DoReadString(const wxString& key, wxString* pStr) const override;
    bool DoReadLong(const wxString& key, long* pl) const override;
#ifdef wxHAS_LONG_LONG_T_DIFFERENT_FROM_LONG
    bool DoReadLongLong(const wxString& key, wxLongLong_t* pll) const override;
#endif
    bool DoReadDouble(const wxString& key, double* val) const override;
    bool DoReadBool(const wxString& key, bool* val) const override;
#if wxUSE_BASE64
    bool DoReadBinary(const wxString& key, wxMemoryBuffer* buf) const override;
#endif

    bool DoWriteString(const wxString& key, const wxString& value) override;
    bool DoWriteLong(const wxString& key, long value) override;
#ifdef wxHAS_LONG_LONG_T_DIFFERENT_FROM_LONG
    bool DoWriteLongLong(const wxString& key, wxLongLong_t value) override;
#endif
    bool DoWriteDouble(const wxString& key, double value) override;
    bool DoWriteBool(const wxString& key, bool value) override;
#if wxUSE_BASE64
    bool DoWriteBinary(const wxString& key, const wxMemoryBuffer& buf) override;
#endif

private:
    // a key relative to the current path, as the group names it lies in and its own name
    struct Location {
        std::vector<std::string> groups;
        std::string name;
    };
    Location Locate(const wxString& key) const;
    std::vector<std::string> PathOf(const wxString& groupKey) const;
    const nlohmann::json* FindGroup(const std::vector<std::string>& groups) const;
    nlohmann::json* MakeGroup(const std::vector<std::string>& groups);
    const nlohmann::json* FindEntry(const wxString& key) const;
    bool Set(const wxString& key, nlohmann::json value);
    void Changed();
    bool NextItem(bool groups, wxString& str, long& lIndex) const;

    std::filesystem::path _file;
    wxString _path; // "" at the root, "/a/b" below it, as wxFileConfig
    nlohmann::json _data = nlohmann::json::object();
    mutable std::recursive_mutex _lock;
    bool _dirty = false;
    bool _saveQueued = false;
    bool _importing = false;
    bool _unreadable = false;
    std::shared_ptr<bool> _alive = std::make_shared<bool>(true);
};

// Where xSchedule keeps its settings files: %APPDATA%\xSchedule, ~/.config/xSchedule (or $XDG_CONFIG_HOME/xSchedule)
// on Linux, ~/Library/Application Support/xSchedule on macOS. Created if missing.
std::filesystem::path GetXScheduleSettingsFolder();

// Makes fileName in the settings folder the application's config (wxConfigBase::Set). The first time, when there
// is no file yet, the settings kept in wxConfig under legacyAppName (the registry on Windows, ~/.<name> on Linux)
// are copied in; the old ones are left as they were, so an older version still finds them.
JsonConfig* InstallJsonConfig(const std::string& fileName, const std::string& legacyAppName);

// Empties a settings file (the installed config, if it is that file). The file is kept, empty, so the next start
// doesn't copy the old registry settings back in.
void WipeJsonConfig(const std::string& fileName, const std::string& appName);

// One of xSchedule's own settings, for a plugin with its own copy of wxWidgets (Windows). Falls back to the
// registry for an xSchedule from before settings.json. When the file is there but can't be read, it is def.
std::string ReadXScheduleSetting(const std::string& key, const std::string& def = "");
bool ReadXScheduleSettingBool(const std::string& key, bool def);
