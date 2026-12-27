/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "pathutil.h"

#include <log.h>

#include <wx/filename.h>

#include <cctype>
#include <vector>

static int HexValue(char c)
{
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

// Decodes %XX escapes. Returns false for a malformed escape.
static bool PercentDecode(const std::string& in, std::string& out)
{
    out.clear();
    out.reserve(in.size());
    for (size_t i = 0; i < in.size(); ++i) {
        if (in[i] == '%') {
            if (i + 2 >= in.size()) {
                return false;
            }
            int hi = HexValue(in[i + 1]);
            int lo = HexValue(in[i + 2]);
            if (hi < 0 || lo < 0) {
                return false;
            }
            out += (char)((hi << 4) | lo);
            i += 2;
        } else {
            out += in[i];
        }
    }
    return true;
}

std::string HttpResolvePath(const std::string& rootDir, const std::string& requestPath)
{
    if (rootDir.empty()) {
        return "";
    }

    std::string path = requestPath.substr(0, requestPath.find_first_of("?#"));

    std::string decoded;
    if (!PercentDecode(path, decoded)) {
        return "";
    }

    // Collapse the path ourselves, refusing to climb above the root, rather than handing ".." to the OS.
    std::vector<std::string> segments;
    std::string segment;
    for (size_t i = 0; i <= decoded.size(); ++i) {
        char c = i < decoded.size() ? decoded[i] : '/';
        if (c == '\0' || c == ':') {
            // NUL truncates paths; ':' is a drive letter or an NTFS stream on Windows
            return "";
        }
        if (c != '/' && c != '\\') {
            segment += c;
            continue;
        }
        if (segment.empty() || segment == ".") {
            // repeated separators and "." stay where they are
        } else if (segment == "..") {
            if (segments.empty()) {
                return "";
            }
            segments.pop_back();
        } else if (segment.back() == '.' || segment.back() == ' ') {
            // Windows drops trailing dots and spaces, so ".. " or "..." could act as ".."
            return "";
        } else {
            segments.push_back(segment);
        }
        segment.clear();
    }
    if (segments.empty()) {
        return "";
    }

    wxFileName root = wxFileName::DirName(wxString::FromUTF8(rootDir));
    root.Normalize(wxPATH_NORM_DOTS | wxPATH_NORM_ABSOLUTE);

    wxFileName file(root);
    for (size_t i = 0; i + 1 < segments.size(); ++i) {
        wxString dir = wxString::FromUTF8(segments[i]);
        if (dir.empty()) {
            return ""; // not valid UTF-8
        }
        file.AppendDir(dir);
    }
    wxString name = wxString::FromUTF8(segments.back());
    if (name.empty()) {
        return "";
    }
    file.SetFullName(name);
    file.Normalize(wxPATH_NORM_DOTS | wxPATH_NORM_ABSOLUTE);

    // Belt and braces: whatever the above produced must still sit below the root.
    wxString rootPath = root.GetPath(wxPATH_GET_VOLUME | wxPATH_GET_SEPARATOR);
    wxString filePath = file.GetFullPath();
    if (filePath.length() <= rootPath.length()) {
        return "";
    }
#ifdef __WXMSW__
    if (filePath.Left(rootPath.length()).CmpNoCase(rootPath) != 0) {
        return "";
    }
#else
    if (filePath.Left(rootPath.length()) != rootPath) {
        return "";
    }
#endif

    return filePath.utf8_string();
}

// Decodes the valid %XX escapes and keeps anything else as it is
static std::string QueryDecode(const std::string& in)
{
    std::string out;
    out.reserve(in.size());
    for (size_t i = 0; i < in.size(); ++i) {
        if (in[i] == '%' && i + 2 < in.size() && HexValue(in[i + 1]) >= 0 && HexValue(in[i + 2]) >= 0) {
            out += (char)((HexValue(in[i + 1]) << 4) | HexValue(in[i + 2]));
            i += 2;
        } else {
            out += in[i];
        }
    }
    return out;
}

std::map<std::string, std::string> HttpParseQuery(const std::string& uri)
{
    std::map<std::string, std::string> res;

    auto q = uri.find('?');
    if (q == std::string::npos) {
        return res;
    }
    // browsers never send a fragment, so a "#" is taken as part of a value
    std::string query = uri.substr(q + 1);

    size_t start = 0;
    while (start <= query.size()) {
        size_t end = query.find('&', start);
        if (end == std::string::npos) {
            end = query.size();
        }
        std::string pair = query.substr(start, end - start);
        auto eq = pair.find('=');
        if (eq != std::string::npos) {
            res[QueryDecode(pair.substr(0, eq))] = QueryDecode(pair.substr(eq + 1));
        }
        start = end + 1;
    }
    return res;
}

// The host name of a Host header ("name:port", "[v6]:port") or of the authority of a URL, lower case, without the port
static std::string HostName(std::string authority)
{
    auto at = authority.rfind('@');
    if (at != std::string::npos) {
        authority = authority.substr(at + 1);
    }
    std::string res;
    if (!authority.empty() && authority[0] == '[') {
        auto close = authority.find(']');
        res = close == std::string::npos ? authority : authority.substr(0, close + 1);
    } else {
        res = authority.substr(0, authority.find(':'));
    }
    for (auto& c : res) {
        c = (char)std::tolower((unsigned char)c);
    }
    return res;
}

// The host name of an absolute URL, "" when it has none
static std::string UrlHostName(const std::string& url)
{
    auto scheme = url.find("://");
    if (scheme == std::string::npos) {
        return "";
    }
    auto start = scheme + 3;
    auto end = url.find_first_of("/?#", start);
    return HostName(url.substr(start, end == std::string::npos ? std::string::npos : end - start));
}

static std::string Lower(std::string s)
{
    for (auto& c : s) {
        c = (char)std::tolower((unsigned char)c);
    }
    return s;
}

bool HttpIsCrossSite(const std::string& host, const std::string& origin, const std::string& referer, const std::string& fetchSite)
{
    // browsers only send this over https, so it is rarely there
    if (Lower(fetchSite) == "cross-site") {
        return true;
    }

    std::string page;
    if (!origin.empty()) {
        // "null" comes from sandboxed frames, local files and redirects: no page of ours sends it
        page = Lower(origin) == "null" ? "" : UrlHostName(origin);
    } else if (!referer.empty()) {
        page = UrlHostName(referer);
    } else {
        return false;
    }

    std::string ours = HostName(host);
    return page.empty() || ours.empty() || page != ours;
}

bool HttpSecureEquals(const std::string& a, const std::string& b)
{
    // the length is not the secret (credentials are fixed length hashes)
    if (a.size() != b.size()) {
        return false;
    }
    unsigned char diff = 0;
    for (size_t i = 0; i < a.size(); ++i) {
        diff |= (unsigned char)(a[i] ^ b[i]);
    }
    return diff == 0;
}

bool HttpLoginThrottle::IsLockedOut(const std::string& client, Clock::time_point now) const
{
    auto it = _clients.find(client);
    return it != _clients.end() && now < it->second.lockedUntil;
}

void HttpLoginThrottle::Failed(const std::string& client, Clock::time_point now)
{
    // forget clients that have not tried for a while, so the table cannot grow without limit
    if (_clients.size() > 1000) {
        for (auto it = _clients.begin(); it != _clients.end();) {
            if (now - it->second.last > std::chrono::hours(1)) {
                it = _clients.erase(it);
            } else {
                ++it;
            }
        }
    }

    auto& e = _clients[client];
    e.last = now;
    if (++e.failures >= _maxFailures) {
        e.failures = _maxFailures;
        e.lockedUntil = now + _lockout;
    }
}

void HttpLoginThrottle::Succeeded(const std::string& client)
{
    _clients.erase(client);
}

bool HttpLogins::SetPassword(const std::string& password)
{
    if (password == _password) {
        return false;
    }
    _password = password;
    _lastUse.clear();
    return true;
}

bool HttpLogins::IsLoggedIn(const std::string& client, Clock::time_point now)
{
    if (_password.empty()) {
        return true;
    }
    auto it = _lastUse.find(client);
    if (it == _lastUse.end()) {
        return false;
    }
    if (now - it->second > _timeout) {
        spdlog::debug("Security: Removing ip {} due to timeout.", client);
        _lastUse.erase(it);
        return false;
    }
    return true;
}

bool HttpLogins::Use(const std::string& client, Clock::time_point now)
{
    if (!IsLoggedIn(client, now)) {
        return false;
    }
    if (!_password.empty()) {
        _lastUse[client] = now;
    }
    return true;
}
