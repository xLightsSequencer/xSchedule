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

#include <wx/filename.h>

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
