/***************************************************************
 * This source file is part of xSchedule
 **************************************************************/

#include "JsonConfig.h"

#include <wx/app.h>
#include <wx/base64.h>
#include <wx/config.h>

#include <chrono>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <thread>
#include <vector>

#include <log.h>

using nlohmann::json;

namespace {
    std::string U8(const wxString& s) {
        return s.utf8_string();
    }

    wxString FromU8(const std::string& s) {
        return wxString::FromUTF8(s);
    }

    // a value as the text wxRegConfig would give for it
    bool AsString(const json& v, std::string& out) {
        if (v.is_string()) {
            out = v.get<std::string>();
        } else if (v.is_boolean()) {
            out = v.get<bool>() ? "1" : "0";
        } else if (v.is_number_integer()) {
            out = std::to_string(v.get<long long>());
        } else if (v.is_number()) {
            out = wxString::FromCDouble(v.get<double>()).utf8_string();
        } else {
            return false;
        }
        return true;
    }

    bool AsLongLong(const json& v, long long& out) {
        if (v.is_boolean()) {
            out = v.get<bool>() ? 1 : 0;
        } else if (v.is_number_integer()) {
            out = v.get<long long>();
        } else if (v.is_number()) {
            out = (long long)v.get<double>();
        } else if (v.is_string()) {
            const std::string s = v.get<std::string>();
            if (s.empty()) return false;
            char* end = nullptr;
            long long const r = std::strtoll(s.c_str(), &end, 10);
            if (end == s.c_str() || *end != '\0') return false;
            out = r;
        } else {
            return false;
        }
        return true;
    }

    size_t Count(const json& group, bool groups, bool recursive) {
        size_t n = 0;
        for (const auto& [k, v] : group.items()) {
            if (v.is_object()) {
                if (groups) ++n;
                if (recursive) n += Count(v, groups, true);
            } else if (!groups) {
                ++n;
            }
        }
        return n;
    }

    // An xSchedule build from the pixelpropshop fork kept settings.json in the xLights store's layout:
    // {"main": {...}, "tod": {...}, "bookmarks": {...}, "_meta": {...}}. "main" is the root here; the other sections
    // are groups of the same name, as XLightsConfigAdapter keeps them.
    bool ConvertForkLayout(json& data) {
        if (!data.contains("_meta") || !data.contains("main") || !data["main"].is_object()) return false;
        for (const auto& [k, v] : data.items()) {
            if (!v.is_object()) return false;
        }
        json converted = data["main"];
        for (const char* section : { "tod", "bookmarks" }) {
            if (data.contains(section) && !data[section].empty()) converted[section] = data[section];
        }
        data = converted;
        return true;
    }
}

// Reads a whole settings file. Another program (a backup or virus scanner, say) can have it open for a moment, so
// this tries for about a second (0.1 s per extra attempt) before giving up.
static bool ReadSettingsFile(const std::filesystem::path& file, std::string& content, int attempts = 11)
{
    for (int i = 0; i < attempts; ++i) {
        if (i > 0) std::this_thread::sleep_for(std::chrono::milliseconds(100));
        std::ifstream in(file, std::ios::binary);
        if (!in.is_open()) continue;
        content.clear();
        char buffer[16384];
        while (in.read(buffer, sizeof(buffer)) || in.gcount() > 0) {
            content.append(buffer, (size_t)in.gcount());
        }
        // a read that failed, or a file that was replaced meanwhile, must not pass for a complete one
        std::error_code ec;
        auto const size = std::filesystem::file_size(file, ec);
        if (!ec && !in.bad() && content.size() == size) return true;
    }
    return false;
}

JsonConfig::JsonConfig(const std::filesystem::path& file, const wxString& appName) :
    wxConfigBase(appName), _file(file)
{
}

JsonConfig::~JsonConfig()
{
    _alive.reset();
    std::lock_guard<std::recursive_mutex> lock(_lock);
    if (_dirty) Save();
}

bool JsonConfig::Load()
{
    std::lock_guard<std::recursive_mutex> lock(_lock);
    std::error_code ec;
    _unreadable = false;
    // an error means that it can't tell, not that there is no file
    if (!std::filesystem::exists(_file, ec) && !ec) return false;

    std::string content;
    if (!ReadSettingsFile(_file, content)) {
        _unreadable = true;
        spdlog::error("Settings file {} could not be opened; is another program using it? It is left as it is: changed settings are not saved until the next start.", _file.string());
        return false;
    }
    json data = json::parse(content, nullptr, false);
    if (data.is_discarded() || !data.is_object()) {
        auto bad = _file;
        bad += ".bad";
        std::filesystem::rename(_file, bad, ec);
        if (ec) {
            _unreadable = true;
            spdlog::error("Settings file {} is damaged and could not be kept as {}: {}. Changed settings are not saved until the next start.", _file.string(), bad.string(), ec.message());
        } else {
            spdlog::error("Settings file {} could not be read; it was kept as {}.", _file.string(), bad.string());
        }
        return false;
    }
    bool const converted = ConvertForkLayout(data);
    _data = std::move(data);
    _path.clear();
    if (converted) {
        spdlog::info("Settings file {} was converted from an earlier layout.", _file.string());
        _dirty = true;
        Save();
    }
    return true;
}

bool JsonConfig::Save()
{
    std::lock_guard<std::recursive_mutex> lock(_lock);
    if (_file.empty() || _unreadable) return false;
    std::error_code ec;
    std::filesystem::create_directories(_file.parent_path(), ec);
    auto tmp = _file;
    tmp += ".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
        if (!out.is_open()) {
            spdlog::error("Unable to write settings file {}.", tmp.string());
            return false;
        }
        out << _data.dump(4) << "\n";
        // a full disk may only show once the last of the buffer is written
        out.close();
        if (out.fail()) {
            spdlog::error("Unable to write settings file {}.", tmp.string());
            std::filesystem::remove(tmp, ec);
            return false;
        }
    }
    std::filesystem::rename(tmp, _file, ec);
    if (ec) {
        spdlog::error("Unable to replace settings file {}: {}", _file.string(), ec.message());
        return false;
    }
    _dirty = false;
    return true;
}

json JsonConfig::GetData() const
{
    std::lock_guard<std::recursive_mutex> lock(_lock);
    return _data;
}

void JsonConfig::ImportFrom(wxConfigBase& from)
{
    std::lock_guard<std::recursive_mutex> lock(_lock);
    _importing = true;
    wxString const oldPath = from.GetPath();
    wxString const myPath = _path;

    std::function<void(const wxString&)> copy = [&](const wxString& group) {
        from.SetPath(group.empty() ? wxString("/") : group);
        SetPath(group);

        wxString name;
        long index = 0;
        for (bool more = from.GetFirstEntry(name, index); more; more = from.GetNextEntry(name, index)) {
            switch (from.GetEntryType(name)) {
            case wxConfigBase::Type_Boolean:
                Write(name, from.ReadBool(name, false));
                break;
            case wxConfigBase::Type_Integer:
                Write(name, from.ReadLong(name, 0));
                break;
            case wxConfigBase::Type_Float:
                Write(name, from.ReadDouble(name, 0.0));
                break;
            default: {
                wxString value;
                if (from.Read(name, &value)) Write(name, value);
                break;
            }
            }
        }

        std::vector<wxString> groups;
        index = 0;
        for (bool more = from.GetFirstGroup(name, index); more; more = from.GetNextGroup(name, index)) {
            groups.push_back(name);
        }
        for (const auto& g : groups) {
            copy(group + "/" + g);
        }
    };
    copy("");

    from.SetPath(oldPath.empty() ? wxString("/") : oldPath);
    SetPath(myPath);
    _importing = false;
}

// ---------------------------------------------------------------------------
// paths
// ---------------------------------------------------------------------------

void JsonConfig::SetPath(const wxString& strPath)
{
    std::lock_guard<std::recursive_mutex> lock(_lock);
    auto const groups = PathOf(strPath); // relative to the current path
    _path.clear();
    for (const auto& g : groups) {
        _path += "/" + FromU8(g);
    }
}

std::vector<std::string> JsonConfig::PathOf(const wxString& groupKey) const
{
    wxString full;
    if (groupKey.empty()) {
        full = "/";
    } else if (groupKey[0] == wxCONFIG_PATH_SEPARATOR) {
        full = groupKey;
    } else {
        full = _path + "/" + groupKey;
    }
    wxArrayString parts;
    wxSplitPath(parts, full);
    std::vector<std::string> res;
    for (const auto& p : parts) {
        res.push_back(U8(p));
    }
    return res;
}

JsonConfig::Location JsonConfig::Locate(const wxString& key) const
{
    Location loc;
    int const slash = key.Find(wxCONFIG_PATH_SEPARATOR, true);
    if (slash == wxNOT_FOUND) {
        loc.groups = PathOf(_path.empty() ? wxString("/") : _path);
        loc.name = U8(key);
    } else {
        wxString const group = key.Left(slash);
        loc.groups = PathOf(group.empty() ? wxString("/") : group);
        loc.name = U8(key.Mid(slash + 1));
    }
    return loc;
}

const json* JsonConfig::FindGroup(const std::vector<std::string>& groups) const
{
    const json* g = &_data;
    for (const auto& name : groups) {
        auto it = g->find(name);
        if (it == g->end() || !it->is_object()) return nullptr;
        g = &*it;
    }
    return g;
}

json* JsonConfig::MakeGroup(const std::vector<std::string>& groups)
{
    json* g = &_data;
    for (const auto& name : groups) {
        json& child = (*g)[name];
        if (!child.is_object()) child = json::object();
        g = &child;
    }
    return g;
}

const json* JsonConfig::FindEntry(const wxString& key) const
{
    auto const loc = Locate(key);
    if (loc.name.empty()) return nullptr;
    const json* g = FindGroup(loc.groups);
    if (g == nullptr) return nullptr;
    auto it = g->find(loc.name);
    if (it == g->end() || it->is_object()) return nullptr;
    return &*it;
}

// ---------------------------------------------------------------------------
// enumeration and tests
// ---------------------------------------------------------------------------

bool JsonConfig::NextItem(bool groups, wxString& str, long& lIndex) const
{
    std::lock_guard<std::recursive_mutex> lock(_lock);
    const json* g = FindGroup(PathOf(_path.empty() ? wxString("/") : _path));
    if (g == nullptr) return false;
    long pos = 0;
    for (const auto& [k, v] : g->items()) {
        if (pos++ < lIndex) continue;
        if (v.is_object() == groups) {
            str = FromU8(k);
            lIndex = pos;
            return true;
        }
    }
    lIndex = pos;
    return false;
}

bool JsonConfig::GetFirstGroup(wxString& str, long& lIndex) const
{
    lIndex = 0;
    return NextItem(true, str, lIndex);
}

bool JsonConfig::GetNextGroup(wxString& str, long& lIndex) const
{
    return NextItem(true, str, lIndex);
}

bool JsonConfig::GetFirstEntry(wxString& str, long& lIndex) const
{
    lIndex = 0;
    return NextItem(false, str, lIndex);
}

bool JsonConfig::GetNextEntry(wxString& str, long& lIndex) const
{
    return NextItem(false, str, lIndex);
}

size_t JsonConfig::GetNumberOfEntries(bool bRecursive) const
{
    std::lock_guard<std::recursive_mutex> lock(_lock);
    const json* g = FindGroup(PathOf(_path.empty() ? wxString("/") : _path));
    return g != nullptr ? Count(*g, false, bRecursive) : 0;
}

size_t JsonConfig::GetNumberOfGroups(bool bRecursive) const
{
    std::lock_guard<std::recursive_mutex> lock(_lock);
    const json* g = FindGroup(PathOf(_path.empty() ? wxString("/") : _path));
    return g != nullptr ? Count(*g, true, bRecursive) : 0;
}

bool JsonConfig::HasGroup(const wxString& strName) const
{
    std::lock_guard<std::recursive_mutex> lock(_lock);
    if (strName.empty()) return false;
    return FindGroup(PathOf(strName)) != nullptr;
}

bool JsonConfig::HasEntry(const wxString& strName) const
{
    std::lock_guard<std::recursive_mutex> lock(_lock);
    return FindEntry(strName) != nullptr;
}

wxConfigBase::EntryType JsonConfig::GetEntryType(const wxString& name) const
{
    std::lock_guard<std::recursive_mutex> lock(_lock);
    const json* v = FindEntry(name);
    if (v == nullptr) return Type_Unknown;
    if (v->is_boolean()) return Type_Boolean;
    if (v->is_number_integer()) return Type_Integer;
    if (v->is_number()) return Type_Float;
    if (v->is_string()) return Type_String;
    return Type_Unknown;
}

// ---------------------------------------------------------------------------
// reading
// ---------------------------------------------------------------------------

bool JsonConfig::DoReadString(const wxString& key, wxString* pStr) const
{
    std::lock_guard<std::recursive_mutex> lock(_lock);
    const json* v = FindEntry(key);
    std::string s;
    if (v == nullptr || !AsString(*v, s)) return false;
    *pStr = FromU8(s);
    return true;
}

bool JsonConfig::DoReadLong(const wxString& key, long* pl) const
{
    std::lock_guard<std::recursive_mutex> lock(_lock);
    const json* v = FindEntry(key);
    long long r = 0;
    if (v == nullptr || !AsLongLong(*v, r)) return false;
    *pl = (long)r;
    return true;
}

#ifdef wxHAS_LONG_LONG_T_DIFFERENT_FROM_LONG
bool JsonConfig::DoReadLongLong(const wxString& key, wxLongLong_t* pll) const
{
    std::lock_guard<std::recursive_mutex> lock(_lock);
    const json* v = FindEntry(key);
    long long r = 0;
    if (v == nullptr || !AsLongLong(*v, r)) return false;
    *pll = r;
    return true;
}
#endif

bool JsonConfig::DoReadDouble(const wxString& key, double* val) const
{
    std::lock_guard<std::recursive_mutex> lock(_lock);
    const json* v = FindEntry(key);
    if (v == nullptr) return false;
    if (v->is_number()) {
        *val = v->get<double>();
        return true;
    }
    if (v->is_boolean()) {
        *val = v->get<bool>() ? 1.0 : 0.0;
        return true;
    }
    if (v->is_string()) {
        // written by an older version as text, in either the C or the user's locale
        wxString const s = FromU8(v->get<std::string>());
        return s.ToCDouble(val) || s.ToDouble(val);
    }
    return false;
}

bool JsonConfig::DoReadBool(const wxString& key, bool* val) const
{
    std::lock_guard<std::recursive_mutex> lock(_lock);
    const json* v = FindEntry(key);
    if (v == nullptr) return false;
    if (v->is_string()) {
        std::string const s = v->get<std::string>();
        if (s == "true") {
            *val = true;
            return true;
        }
        if (s == "false") {
            *val = false;
            return true;
        }
    }
    long long r = 0;
    if (!AsLongLong(*v, r)) return false;
    *val = r != 0;
    return true;
}

#if wxUSE_BASE64
bool JsonConfig::DoReadBinary(const wxString& key, wxMemoryBuffer* buf) const
{
    std::lock_guard<std::recursive_mutex> lock(_lock);
    const json* v = FindEntry(key);
    if (v == nullptr || !v->is_string()) return false;
    *buf = wxBase64Decode(FromU8(v->get<std::string>()));
    return true;
}
#endif

// ---------------------------------------------------------------------------
// writing
// ---------------------------------------------------------------------------

bool JsonConfig::Set(const wxString& key, json value)
{
    std::lock_guard<std::recursive_mutex> lock(_lock);
    auto const loc = Locate(key);
    if (loc.name.empty()) return false;
    json* g = MakeGroup(loc.groups);
    auto it = g->find(loc.name);
    if (it != g->end()) {
        if (it->is_object()) return false; // a group has that name
        if (*it == value && it->type() == value.type()) return true;
    }
    (*g)[loc.name] = std::move(value);
    Changed();
    return true;
}

void JsonConfig::Changed()
{
    _dirty = true;
    if (_importing) return; // the caller saves once at the end
    // the changes an event handler makes are saved together once it returns; with no event loop (at startup, at
    // exit, a plugin's own wxWidgets on Windows) straight away
    if (wxTheApp != nullptr && wxTheApp->IsMainLoopRunning()) {
        if (_saveQueued) return;
        _saveQueued = true;
        std::weak_ptr<bool> alive = _alive;
        wxTheApp->CallAfter([this, alive]() {
            if (alive.expired()) return;
            std::lock_guard<std::recursive_mutex> lock(_lock);
            _saveQueued = false;
            if (_dirty) Save();
        });
    } else {
        Save();
    }
}

bool JsonConfig::DoWriteString(const wxString& key, const wxString& value)
{
    return Set(key, U8(value));
}

bool JsonConfig::DoWriteLong(const wxString& key, long value)
{
    return Set(key, (long long)value);
}

#ifdef wxHAS_LONG_LONG_T_DIFFERENT_FROM_LONG
bool JsonConfig::DoWriteLongLong(const wxString& key, wxLongLong_t value)
{
    return Set(key, (long long)value);
}
#endif

bool JsonConfig::DoWriteDouble(const wxString& key, double value)
{
    return Set(key, value);
}

bool JsonConfig::DoWriteBool(const wxString& key, bool value)
{
    return Set(key, value);
}

#if wxUSE_BASE64
bool JsonConfig::DoWriteBinary(const wxString& key, const wxMemoryBuffer& buf)
{
    return Set(key, U8(wxBase64Encode(buf)));
}
#endif

bool JsonConfig::Flush(bool)
{
    std::lock_guard<std::recursive_mutex> lock(_lock);
    return !_dirty || Save();
}

// ---------------------------------------------------------------------------
// renaming and deleting
// ---------------------------------------------------------------------------

bool JsonConfig::RenameEntry(const wxString& oldName, const wxString& newName)
{
    std::lock_guard<std::recursive_mutex> lock(_lock);
    if (oldName.Contains("/") || newName.Contains("/")) return false;
    json* g = const_cast<json*>(FindGroup(PathOf(_path.empty() ? wxString("/") : _path)));
    if (g == nullptr) return false;
    auto it = g->find(U8(oldName));
    if (it == g->end() || it->is_object() || g->contains(U8(newName))) return false;
    json v = *it;
    g->erase(it);
    (*g)[U8(newName)] = std::move(v);
    Changed();
    return true;
}

bool JsonConfig::RenameGroup(const wxString& oldName, const wxString& newName)
{
    std::lock_guard<std::recursive_mutex> lock(_lock);
    if (oldName.Contains("/") || newName.Contains("/")) return false;
    json* g = const_cast<json*>(FindGroup(PathOf(_path.empty() ? wxString("/") : _path)));
    if (g == nullptr) return false;
    auto it = g->find(U8(oldName));
    if (it == g->end() || !it->is_object() || g->contains(U8(newName))) return false;
    json v = *it;
    g->erase(it);
    (*g)[U8(newName)] = std::move(v);
    Changed();
    return true;
}

bool JsonConfig::DeleteEntry(const wxString& key, bool bDeleteGroupIfEmpty)
{
    std::lock_guard<std::recursive_mutex> lock(_lock);
    auto const loc = Locate(key);
    json* g = const_cast<json*>(FindGroup(loc.groups));
    if (g == nullptr) return false;
    auto it = g->find(loc.name);
    if (it == g->end() || it->is_object()) return false;
    g->erase(it);
    if (bDeleteGroupIfEmpty && g->empty() && !loc.groups.empty()) {
        std::vector<std::string> parentPath(loc.groups.begin(), loc.groups.end() - 1);
        json* parent = const_cast<json*>(FindGroup(parentPath));
        if (parent != nullptr) parent->erase(loc.groups.back());
    }
    Changed();
    return true;
}

bool JsonConfig::DeleteGroup(const wxString& key)
{
    std::lock_guard<std::recursive_mutex> lock(_lock);
    auto const groups = PathOf(key);
    if (groups.empty()) return false;
    std::vector<std::string> parentPath(groups.begin(), groups.end() - 1);
    json* parent = const_cast<json*>(FindGroup(parentPath));
    if (parent == nullptr) return false;
    auto it = parent->find(groups.back());
    if (it == parent->end() || !it->is_object()) return false;
    parent->erase(it);
    Changed();
    return true;
}

bool JsonConfig::DeleteAll()
{
    std::lock_guard<std::recursive_mutex> lock(_lock);
    // an empty file rather than none, so the next start doesn't copy the old registry settings back in
    _data = json::object();
    _path.clear();
    _dirty = true;
    _unreadable = false; // the settings in it are not wanted any more
    return Save();
}

// ---------------------------------------------------------------------------
// the settings folder
// ---------------------------------------------------------------------------

std::filesystem::path GetXScheduleSettingsFolder()
{
    std::filesystem::path dir;
#if defined(_WIN32) || defined(__WXMSW__)
    const char* appData = std::getenv("APPDATA");
    dir = std::filesystem::path(appData && *appData ? appData : ".") / "xSchedule";
#elif defined(__APPLE__)
    const char* home = std::getenv("HOME");
    dir = std::filesystem::path(home && *home ? home : ".") / "Library" / "Application Support" / "xSchedule";
#else
    const char* xdgConfig = std::getenv("XDG_CONFIG_HOME");
    if (xdgConfig && *xdgConfig) {
        dir = std::filesystem::path(xdgConfig) / "xSchedule";
    } else {
        const char* home = std::getenv("HOME");
        dir = std::filesystem::path(home && *home ? home : ".") / ".config" / "xSchedule";
    }
#endif
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
    return dir;
}

JsonConfig* InstallJsonConfig(const std::string& fileName, const std::string& legacyAppName)
{
    auto* config = new JsonConfig(GetXScheduleSettingsFolder() / fileName, legacyAppName);
    if (config->Load()) {
        spdlog::info("Settings file: {}", config->GetFile().string());
    } else {
        // the old settings stay where they were, so an older version still finds them
        wxConfig legacy(legacyAppName);
        config->ImportFrom(legacy);
        config->Save(); // not when there is a file that couldn't be read
        config->SetPath("/");
        spdlog::info("Settings file: {} ({}, {} settings copied from the {} {})", config->GetFile().string(), config->IsUnreadable() ? "not read" : "created", config->GetNumberOfEntries(true),
#ifdef __WXMSW__
                     "registry key",
#else
                     "config file of",
#endif
                     legacyAppName);
    }
    delete wxConfigBase::Set(config);
    return config;
}

std::string ReadXScheduleSetting(const std::string& key, const std::string& def)
{
    const auto file = GetXScheduleSettingsFolder() / "settings.json";
    std::error_code ec;
    if (std::filesystem::exists(file, ec)) {
        std::string content;
        // The plugins ask on the main thread, also during a show, so this waits 0.2 s at most for a file that is in use.
        // The old settings below could be years old: better the default.
        if (!ReadSettingsFile(file, content, 3)) {
            spdlog::warn("Settings file {} could not be read; the default for {} is used.", file.string(), key);
            return def;
        }
        json data = json::parse(content, nullptr, false);
        if (data.is_object()) {
            ConvertForkLayout(data);
            std::string value;
            if (data.contains(key) && AsString(data[key], value)) return value;
            return def;
        }
    }
    wxConfig legacy("xSchedule");
    wxString value;
    return legacy.Read(wxString(key), &value) ? value.ToStdString() : def;
}

bool ReadXScheduleSettingBool(const std::string& key, bool def)
{
    std::string const v = ReadXScheduleSetting(key, def ? "1" : "0");
    if (v == "true") return true;
    if (v == "false") return false;
    char* end = nullptr;
    long const r = std::strtol(v.c_str(), &end, 10);
    return end != v.c_str() ? r != 0 : def;
}

void WipeJsonConfig(const std::string& fileName, const std::string& appName)
{
    auto* installed = dynamic_cast<JsonConfig*>(wxConfigBase::Get(false));
    auto const file = GetXScheduleSettingsFolder() / fileName;
    if (installed != nullptr && installed->GetFile() == file) {
        installed->DeleteAll();
    } else {
        JsonConfig(file, appName).DeleteAll();
    }
}
