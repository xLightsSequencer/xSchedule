/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include <wx/wx.h>
#include <wx/dir.h> // Linux needs this
#include <wx/stdpaths.h>
#include <wx/filename.h>

#include "WebServer.h"
#include "CommandParameters.h"
#include "JSONEscape.h"
#include "xScheduleMain.h"
#include "ScheduleManager.h"
#include "xScheduleApp.h"
#include "ScheduleOptions.h"
#include "../xlights/src-core/utils/UtilFunctions.h"
#include "../xlights/src-ui-wx/shared/utils/wxUtilities.h"
#include "md5.h"
#include "UserButton.h"
#include "wxHTTPServer/pathutil.h"
#include "Diagnostics.h"

#include <log.h>
#include <nlohmann/json.hpp>

#include <chrono>
#include <map>
#include <random>

#undef WXUSINGDLL


//#define DETAILED_LOGGING

bool __apiOnly = false;
std::string __validPass = "";
std::string __defaultPage = "index.html";

static HttpLogins __logins;
static HttpLoginThrottle __loginThrottle;

static std::string ClientIP(HttpConnection& connection)
{
    return connection.Address().IPAddress().ToStdString();
}

void WebServer::GeneratePass()
{
    // The token is handed to every page served, so it must not be guessable either
    static const char chars[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ";
    std::random_device rd;
    std::uniform_int_distribution<int> dist(0, 35);
    std::string newPass;
    for (int i = 0; i < 32; ++i) {
        newPass += chars[dist(rd)];
    }
    __validPass = newPass;
}

static void RemoveFromValid(HttpConnection& connection)
{
    // one logged in entry per machine
    if (__logins.Remove(ClientIP(connection))) {
        spdlog::debug("Security: Removing ip {}.", ClientIP(connection));
    }
}

static void AddToValid(HttpConnection& connection)
{
    spdlog::debug("Security: Adding ip {}.", ClientIP(connection));
    __logins.Add(ClientIP(connection), std::chrono::steady_clock::now());
}

// Whether the client is logged in, without counting this as use of the login
static bool IsLoggedIn(const std::string& ip)
{
    return __logins.IsLoggedIn(ip, std::chrono::steady_clock::now());
}

static bool CheckLoggedIn(HttpConnection& connection)
{
    return __logins.Use(ClientIP(connection), std::chrono::steady_clock::now());
}

// The token "Allow unauthenticated pages" puts into served pages (see guestbuttons.html)
static bool IsValidPass(const std::string& pass)
{
    return __validPass != "" && HttpSecureEquals(pass, __validPass);
}

// The token only lets a page do what the guest buttons page does: list the buttons and press the ones whose label
// starts with GB_. It is given to anyone who loads a page, so it must not unlock the rest of the API.
static bool GuestMayQuery(const std::string& pass, const wxString& query)
{
    return IsValidPass(pass) && (query == "GetButtons" || query == "GetPlayingStatus");
}

static bool GuestMayCommand(const std::string& pass, const wxString& command, const wxString& parameters)
{
    if (!IsValidPass(pass) || command != "PressButton") {
        return false;
    }
    auto sm = xScheduleFrame::GetScheduleManager();
    UserButton* b = sm->GetOptions()->GetButton(sm->DecodeButton(CommandParameters::Single(parameters).ToStdString()));
    return b != nullptr && b->GetLabel().rfind("GB_", 0) == 0;
}

// The query parameters of a request URI, as it arrived (still percent-encoded)
std::map<wxString, wxString> ParseURI(const wxString& uri)
{
    // decoded text that is not valid UTF-8 is taken byte for byte
    auto toWx = [](const std::string& s) {
        wxString res = wxString::FromUTF8(s);
        return (res.empty() && !s.empty()) ? wxString::From8BitData(s.c_str(), s.size()) : res;
    };

    std::map<wxString, wxString> res;
    for (const auto& [key, value] : HttpParseQuery(uri.ToStdString(wxConvUTF8))) {
        res[toWx(key)] = toWx(value);
    }
    return res;
}

// Text from the request or from xSchedule (commands, references, messages naming playlists ...) for use inside a
// JSON string
static wxString JSONText(const wxString& s)
{
    return wxString::FromUTF8(JSONEscape(s.ToStdString(wxConvUTF8)));
}

wxString ProcessCommand(HttpConnection& connection, const wxString& command, const wxString& parameters, const wxString& data, const wxString& reference, const std::string& pass, const std::string& notAfter)
{
    wxStopWatch sw;

    if (!CheckLoggedIn(connection) && !GuestMayCommand(pass, command, parameters)) {
        return "{\"result\":\"not logged in\",\"command\":\"" +
            JSONText(command) + "\",\"reference\":\"" +
            JSONText(reference) + "\",\"ip\":\"" +
            connection.Address().IPAddress() + "\"}";
    }

#ifdef DETAILED_LOGGING
    spdlog::info("xScheduleCommand received command = '{}' parameters = '{}'", command.c_str(), parameters.c_str());
#endif

    wxString result;
    size_t rate = 0;
    wxString msg = "";
    Diagnostics::CommandSource source("the web interface or API (" + connection.Address().IPAddress().ToStdString() + ")");
    const bool late = CommandParameters::IsTooLate(notAfter, wxDateTime::Now().Format("%Y-%m-%d %H:%M:%S").ToStdString());
    if (late) {
        msg = "Not carried out: the command arrived after its NotAfter (" + wxString::FromUTF8(notAfter) + "), or that is not YYYY-MM-DD HH:MM:SS.";
    }
    if (!late && xScheduleFrame::GetScheduleManager()->Action(command, parameters, data, nullptr, nullptr, nullptr, rate, msg)) {
        wxCommandEvent event(EVT_FRAMEMS);
        event.SetInt(rate);
        wxPostEvent(wxGetApp().GetTopWindow(), event);

        result = "{\"result\":\"ok\",\"reference\":\"" +
            JSONText(reference) + "\",\"command\":\"" +
            JSONText(command) + "\"}";

#ifdef DETAILED_LOGGING
        spdlog::info("    Time {}.", sw.Time());
#endif
    }
    else {
        result = "{\"result\":\"failed\",\"command\":\"" +
            JSONText(command) + "\",\"reference\":\"" +
            JSONText(reference) + "\",\"message\":\"" +
            JSONText(msg) + "\"}";
        spdlog::info("Command command={} parameters={} result='{}'. Time {}.", command.ToStdString(), parameters.ToStdString(), msg.ToStdString(), sw.Time());
    }

    return result;
}

wxString ProcessPluginRequest(HttpConnection& connection, const wxString& plugin, const wxString& command, const wxString& parameters, const wxString& data, const wxString& reference, const std::string& pass)
{
    wxStopWatch sw;

    if (!CheckLoggedIn(connection)) {
        return "{\"result\":\"not logged in\",\"command\":\"" +
            JSONText(command) + "\",\"ip\":\"" +
            connection.Address().IPAddress() + "\"}";
    }

#ifdef DETAILED_LOGGING
    spdlog::info("xSchedule received plugin request command = '{}' parameters = '{}'", command.c_str(), parameters.c_str());
#endif

    return ((xScheduleFrame*)wxTheApp->GetTopWindow())->ProcessPluginRequest(plugin, command, parameters, data, reference);
}

wxString ProcessQuery(HttpConnection& connection, const wxString& query, const wxString& parameters, const wxString& reference, const std::string& pass)
{
    wxStopWatch sw;

    if (!CheckLoggedIn(connection) && !GuestMayQuery(pass, query)) {
        return "{\"result\":\"not logged in\",\"query\":\"" +
            JSONText(query) + "\",\"reference\":\"" +
            JSONText(reference) + "\",\"ip\":\"" +
            connection.Address().IPAddress() + "\"}";
    }

    // log everything but playing status
#ifndef DETAILED_LOGGING
    if (query != "GetPlayingStatus")
#endif
        spdlog::debug("xScheduleQuery received query = '{}' parameters = '{}'", query.ToStdString(), parameters.ToStdString());

    wxString result = "";
    wxString msg;
    if (xScheduleFrame::GetScheduleManager()->Query(query, parameters, result, msg, connection.Address().IPAddress(), reference)) {
#ifndef DETAILED_LOGGING
        if (query != "GetPlayingStatus")
#endif
            spdlog::debug("    data = '{}'. Time = {}.", result.ToStdString(), sw.Time());
    }
    else {
        result = "{\"result\":\"failed\",\"query\":\"" +
            JSONText(query) + "\",\"reference\":\"" +
            JSONText(reference) + "\",\"message\":\"" +
            JSONText(msg) + "\"}";
        spdlog::info("    data = '' : '{}'. Time = {}.", result.ToStdString(), sw.Time());
    }

    return result;
}

wxString ProcessXyzzy(HttpConnection& connection, const wxString& command, const wxString& parameters, const wxString& reference, const std::string& pass)
{
    wxStopWatch sw;

    // the game takes over a matrix, so it needs a login like everything else
    if (!CheckLoggedIn(connection)) {
        return "{\"result\":\"not logged in\",\"xyzzy\":\"" +
            JSONText(command) + "\",\"reference\":\"" +
            JSONText(reference) + "\",\"ip\":\"" +
            connection.Address().IPAddress() + "\"}";
    }

    wxString result;
    wxString msg;
    if (xScheduleFrame::GetScheduleManager()->DoXyzzy(command, parameters, msg, reference)) {
        result = msg;
#ifdef DETAILED_LOGGING
        spdlog::info("xyzzy command={} parameters={} result='{}'. Time {}.", command.c_str(), parameters.c_str(), msg.c_str(), sw.Time());
#endif
    }
    else {
        result = "{\"result\":\"failed\",\"xyzzy\":\"" +
            JSONText(command) + "\",\"reference\":\"" +
            JSONText(reference) + "\",\"message\":\"" +
            JSONText(msg) + "\"}";
        spdlog::info("xyzzy command={} parameters={} result='{}'. Time {}.", command.ToStdString(), parameters.ToStdString(), msg.ToStdString(), sw.Time());
    }

    return result;
}

wxString ProcessLogin(HttpConnection& connection, const wxString& credential, const wxString& reference)
{
    wxStopWatch sw;
    wxString result;
    if (__logins.GetPassword() != "" && __loginThrottle.IsLockedOut(ClientIP(connection), std::chrono::steady_clock::now())) {
        result = "{\"result\":\"failed\",\"command\":\"login\",\"message\":\"Too many failed logins. Try again later.\",\"reference\":\"" + JSONText(reference) + "\",\"ip\":\"" + connection.Address().IPAddress() + "\"}";
        spdlog::info("Security: Login refused for {}: too many failed logins.", ClientIP(connection));
    }
    else if (__logins.GetPassword() != "") {
        wxString cred = connection.Address().IPAddress() + __logins.GetPassword();

        // calculate md5 hash
        wxString hash = md5(cred);

        if (HttpSecureEquals(hash.ToStdString(), credential.ToStdString())) {
            // this is a valid login
            __loginThrottle.Succeeded(ClientIP(connection));
            AddToValid(connection);
            result = "{\"result\":\"ok\",\"reference\":\"" + JSONText(reference) + "\",\"command\":\"login\"}";

            // THIS SHOULD BE REMOVED
            //logger_base.debug("Security: Login %s success.", (const char *)credential.c_str());

            spdlog::debug("Security: Login success {}. Time {}.", connection.Address().IPAddress().ToStdString(), sw.Time());
        }
        else {
            // not a valid login
            // THIS SHOULD BE REMOVED
            //logger_base.debug("Security: Login failed - credential was %s for %s when it should have been %s.", (const char *)credential.c_str(), (const char *)cred.c_str(), (const char *)hash.c_str());

            RemoveFromValid(connection);
            __loginThrottle.Failed(ClientIP(connection), std::chrono::steady_clock::now());

            result = "{\"result\":\"failed\",\"command\":\"login\",\"message\":\"Login failed.\",\"reference\":\"" + JSONText(reference) + "\",\"ip\":\"" + connection.Address().IPAddress() + "\"}";
            spdlog::debug("Security: Login failed. data = '{}'. Time = {}.", result.ToStdString(), sw.Time());
        }
    }
    else {
        result = "{\"result\":\"ok\",\"command\":\"login\",\"reference\":\"" + JSONText(reference) + "\"}";
    }

    return result;
}

wxString ProcessStash(HttpConnection& connection, const wxString& command, const wxString& key, wxString& data, const wxString& reference, const std::string& pass)
{
    wxStopWatch sw;

    if (!CheckLoggedIn(connection)) {
        return "{\"result\":\"not logged in\",\"stash\":\"" +
            JSONText(command) + "\",\"reference\":\"" +
            JSONText(reference) + "\",\"ip\":\"" +
            connection.Address().IPAddress() + "\"}";
    }

    spdlog::debug("xScheduleStash received command = '{}' key = '{}'", command.ToStdString(), key.ToStdString());

    wxString result;
    if (wxString(command).Lower() == "store") {
        spdlog::debug("    data = '{}'", data.ToStdString());

        if (key == "GetModels") {
            result = "{\"result\":\"failed\",\"stash\":\"" +
                JSONText(command) + "\",\"reference\":\"" +
                JSONText(reference) + "\",\"message\":\"Unable to store under key 'GetModels'. This is a reserved key.\"}";
            spdlog::info("    data = '{}'. Time = {}.", data.ToStdString(), sw.Time());
        }
        else {
            // now store it in a file
            wxString msg = "";
            if (xScheduleFrame::GetScheduleManager()->StoreData(key, data, msg)) {
#ifdef DETAILED_LOGGING
                spdlog::info("    Time {}.", sw.Time());
#endif
                result = "{\"result\":\"ok\",\"reference\":\"" + JSONText(reference) + "\",\"stash\":\"" + JSONText(command) + "\"}";
            }
            else {
                result = "{\"result\":\"failed\",\"stash\":\"" +
                    JSONText(command) + "\",\"reference\":\"" +
                    JSONText(reference) + "\",\"message\":\"" +
                    JSONText(msg) + "\"}";
                spdlog::info("    data = '{}'. Time = {}.", data.ToStdString(), sw.Time());
            }
        }
    }
    else if (wxString(command).Lower() == "retrieve") {
        wxString msg = "";
        if (xScheduleFrame::GetScheduleManager()->RetrieveData(key, data, msg)) {
            spdlog::debug("    data = '{}'. Time = {}.", data.ToStdString(), sw.Time());
            result = "";
        }
        else {
            result = "{\"result\":\"failed\",\"stash\":\"" +
                JSONText(command) + "\",\"reference\":\"" +
                JSONText(reference) + "\",\"message\":\"" +
                JSONText(msg) + "\"}";
            spdlog::info("    data = '' : '{}'. Time = {}.", data.ToStdString(), sw.Time());
        }
    }
    else if (wxString(command).Lower() == "retrievejson") {
        wxString msg = "";
        if (xScheduleFrame::GetScheduleManager()->RetrieveData(key, data, msg)) {
            spdlog::debug("    data = '{}'. Time = {}.", data.ToStdString(), sw.Time());
            result = "{\"reference\":\"" + JSONText(reference) +
                "\",\"key\":\"" + JSONText(key) + "\",\"value\":[" + data + "]}";
        }
        else {
            result = "{\"result\":\"failed\",\"stash\":\"" +
                JSONText(command) + "\",\"reference\":\"" +
                JSONText(reference) + "\",\"message\":\"" +
                JSONText(msg) + "\"}";
            spdlog::info("    data = '' : '{}'. Time = {}.", data.ToStdString(), sw.Time());
        }
    }
    else {
        result = "{\"result\":\"failed\",\"stash\":\"" +
            JSONText(command) + "\",\"reference\":\"" +
            JSONText(reference) + "\",\"message\":\"Unknown stash command.\"}";
        spdlog::info("    '{}'. Time = {}.", data.ToStdString(), sw.Time());
    }
    return result;
}

wxString GetPluginRequest(const wxString& request)
{
    if (request == "") return "";

    auto plugin = request.AfterFirst('/').BeforeFirst('?');

    if (plugin == "") return "";

    return ((xScheduleFrame*)wxTheApp->GetTopWindow())->GetWebPluginRequest(plugin.ToStdString());
}

bool MyRequestHandler(HttpConnection& connection, HttpRequest& request)
{
    // the path only: the query can hold a password
    Diagnostics::Activity activity("answering a web request", request.URI().BeforeFirst('?').ToStdString());
    wxLogNull logNo; //kludge: avoid "error 0" message from wxWidgets after new file is written

    bool res = false;
    std::string plugin;

    spdlog::debug("Web request {}.", request.URI().ToStdString());

    xScheduleFrame::GetScheduleManager()->WebRequestReceived();

    wxString wwwroot = xScheduleFrame::GetScheduleManager()->GetOptions()->GetWWWRoot();

    // A page from another site must not be able to use the API with this machine's login (the web UI and apps
    // are not cross-site; files are still served, so the web UI can be shown in a frame elsewhere)
    wxString lowerURI = request.URI().Lower();
    bool api = lowerURI.StartsWith("/xschedulecommand") || lowerURI.StartsWith("/xyzzy") || lowerURI.StartsWith("/xschedulelogin") ||
               lowerURI.StartsWith("/xschedulestash") || lowerURI.StartsWith("/xschedulequery") || GetPluginRequest(lowerURI) != "";
    if (api && HttpIsCrossSiteRequest(request)) {
        spdlog::warn("Web request from a page on another site refused: {} Origin '{}' Referer '{}'.", request.URI().ToStdString(),
                     request["Origin"].ToStdString(), request["Referer"].ToStdString());
        HttpResponse response(connection, request, HttpStatus::Forbidden);
        response.MakeFromText("{\"result\":\"failed\",\"message\":\"Requests from pages on other sites are not allowed.\"}", "application/json");
        connection.SendResponse(response);
        return true;
    }

    if (request.URI().Lower().StartsWith("/xschedulecommand")) {
        std::map<wxString, wxString> parms = ParseURI(request.URI());
        wxString command = parms["Command"];
        wxString parameters = parms["Parameters"];
        wxString reference = parms["Reference"];

        wxString result = ProcessCommand(connection, command, parameters, request.Data(), reference, "", parms["NotAfter"].ToStdString(wxConvUTF8));

        HttpResponse response(connection, request, HttpStatus::OK);
        response.MakeFromText(result, "application/json");
        connection.SendResponse(response);

        res = true;
    }
    else if (request.URI().Lower().StartsWith("/xyzzy2")) {
        std::map<wxString, wxString> parms = ParseURI(request.URI().Lower());
        wxString command = parms["c"];
        wxString parameters = parms["p"];
        wxString reference = parms["r"];

        wxString result = ProcessXyzzy(connection, command + "2", parameters, reference, "");

        HttpResponse response(connection, request, HttpStatus::OK);
        response.MakeFromText(result, "application/json");
        connection.SendResponse(response);

        res = true;
    }
    else if (request.URI().Lower().StartsWith("/xyzzy")) {
        std::map<wxString, wxString> parms = ParseURI(request.URI().Lower());
        wxString command = parms["c"];
        wxString parameters = parms["p"];
        wxString reference = parms["r"];

        wxString result = ProcessXyzzy(connection, command, parameters, reference, "");

        HttpResponse response(connection, request, HttpStatus::OK);
        response.MakeFromText(result, "application/json");
        connection.SendResponse(response);

        res = true;
    }
    else if (request.URI().Lower().StartsWith("/xschedulelogin")) {
        std::map<wxString, wxString> parms = ParseURI(request.URI());
        wxString credential = parms["Credential"];
        wxString reference = parms["Reference"];

        wxString result = ProcessLogin(connection, credential, reference);

        HttpResponse response(connection, request, HttpStatus::OK);
        response.MakeFromText(result, "application/json");
        connection.SendResponse(response);

        res = true;
    }
    else if (request.URI().Lower().StartsWith("/xschedulestash")) {
        std::map<wxString, wxString> parms = ParseURI(request.URI());
        wxString command = parms["Command"];
        wxString key = parms["Key"];
        wxString reference = parms["Reference"];
        wxString data = request.Data();

        wxString result = ProcessStash(connection, command, key, data, reference, "");

        HttpResponse response(connection, request, HttpStatus::OK);
        if (result == "") {
            response.MakeFromText(data, "text/plain");
        }
        else {
            response.MakeFromText(result, "application/json");
        }
        connection.SendResponse(response);

        res = true;
    }
    else if (request.URI().Lower().StartsWith("/xschedulequery")) {
        std::map<wxString, wxString> parms = ParseURI(request.URI());
        wxString query = parms["Query"];
        wxString parameters = parms["Parameters"];
        wxString reference = parms["Reference"];

        wxString result = ProcessQuery(connection, query, parameters, reference, "");

        HttpResponse response(connection, request, HttpStatus::OK);
        response.MakeFromText(result, "application/json");
        connection.SendResponse(response);

        res = true;
    }
    else {
        plugin = GetPluginRequest(request.URI().Lower());
        if (plugin != "") {
            std::map<wxString, wxString> parms = ParseURI(request.URI());
            wxString command = parms["Command"];
            wxString parameters = parms["Parameters"];
            wxString reference = parms["Reference"];
            wxString data = request.Data();

            wxString result = ProcessPluginRequest(connection, plugin, command, parameters, data, reference, "");

            HttpResponse response(connection, request, HttpStatus::OK);
            response.MakeFromText(result, "application/json");
            connection.SendResponse(response);
            res = true;
        }
        else if (wwwroot != "" && !__apiOnly && (request.URI() == "" || request.URI() == "/" || request.URI() == "/" + wwwroot || request.URI() == "/" + wwwroot + "/")) {
            // Chris if you need this line to be this way on linux then use a #ifdef as the other works on windows
            //int port = connection.Server()->Context().Port;
            //wxString url = "http://" + request.Host() + ":" + wxString::Format(wxT("%i"), port) + "/" + wwwroot + "/index.html";
            wxString url = "http://" + request.Host() + "/" + wwwroot + "/" + __defaultPage;

            spdlog::debug("Redirecting to '{}'", url.ToStdString());

            HttpResponse response(connection, request, HttpStatus::PermanentRedirect);
            response.AddHeader("Location", url);
            //response.AddHeader("Connection", "Close");
            response.MakeFromText("Redirected to " + url + "\n", "text/plain");

            connection.SendResponse(response);

            res = true; // disable default processing
        }
        else if (wwwroot != "") {
            // Only the web root folder is served, and only when the web UI is enabled
            wxString rest;
            if (!__apiOnly && request.URI().StartsWith("/" + wwwroot, &rest) && (rest.empty() || rest[0] == '/' || rest[0] == '?')) {
#ifdef __WXMSW__
                wxString d = wxFileName(wxStandardPaths::Get().GetExecutablePath()).GetPath();
#elif __LINUX__
                wxString d = wxStandardPaths::Get().GetDataDir();
                if (!wxDir::Exists(d)) {
                    d = wxFileName(wxStandardPaths::Get().GetExecutablePath()).GetPath();
                }
#else
                wxString d = wxStandardPaths::Get().GetResourcesDir();
#endif

                // rejects "..", encoded traversal and anything else that would leave the web root
                std::string resolved = HttpResolvePath((d + "/" + wwwroot).utf8_string(), rest.utf8_string());
                wxString file = wxString::FromUTF8(resolved);

                spdlog::debug("File request received = '{}' : '{}'", file.ToStdString(), request.URI().ToStdString());

                HttpResponse response(connection, request, HttpStatus::OK);

                //response.AddHeader("Cache-Control", "max-age=14400");

                wxFileName fn(file);
                // wxFileName::FileExists is false for folders, which must not be served either
                if (resolved.empty() || !wxFileName::FileExists(file)) {
                    spdlog::debug("    404: file not found.");
                    response.MakeFromCode(HttpStatus::NotFound);
                }
                else if (__validPass != "" && (fn.GetExt().Lower().StartsWith("htm") || fn.GetExt().Lower() == "js")) {
                    // we should replace any tokens with our token values
                    wxFile f;
                    if (f.Open(file, wxFile::OpenMode::read)) {
                        wxString data;
                        if (f.ReadAll(&data)) {
                            data.Replace("!PASS!", __validPass);
                            wxString mime = "text/html";
                            if (fn.GetExt().Lower() == "js") {
                                mime = "text/javascript";
                            }
                            response.MakeFromText(data, mime);
                        }
                        else {
                            response.MakeFromFile(file);
                        }
                    }
                    else {
                        response.MakeFromFile(file);
                    }
                }
                else {
                    response.MakeFromFile(file);
                }

                connection.SendResponse(response);

                res = true; // disable default processing
            }
        }
    }

    if (res) {
        spdlog::debug("Web request handled");
    }
    else {
        spdlog::debug("Web request NOT handled");
    }

    return res; // lets the library's default processing
}

void MyMessageHandler(HttpConnection& connection, WebSocketMessage& message)
{
    Diagnostics::Activity activity("answering a web socket message");
    wxLogNull logNo; //kludge: avoid "error 0" message from wxWidgets after new file is written

    xScheduleFrame::GetScheduleManager()->WebRequestReceived();

    if (message.Type() == WebSocketMessage::Text) {
        wxString result;
        wxString text((char*)message.Content().GetData(), message.Content().GetDataLen());

        if (!text.empty()) {
            spdlog::debug("Received {}", text.ToStdString());

            try {
                nlohmann::json root = nlohmann::json::parse(text.ToStdString());

                // extract the type of request
                wxString const type = wxString::FromUTF8(root.value("Type", "").c_str()).Lower();

                if (type == "command") {
                    wxString const c = wxString::FromUTF8(root.value("Command", "").c_str());
                    wxString const p = wxString::FromUTF8(root.value("Parameters", "").c_str());
                    wxString const d = wxString::FromUTF8(root.value("Data", "").c_str());
                    wxString const r = wxString::FromUTF8(root.value("Reference", "").c_str());
                    wxString const pass = wxString::FromUTF8(root.value("Pass", "").c_str());
                    result = ProcessCommand(connection, c, p, d, r, pass.ToStdString(), root.value("NotAfter", ""));
                } else if (type == "query") {
                    wxString const q = wxString::FromUTF8(root.value("Query", "").c_str());
                    wxString const p = wxString::FromUTF8(root.value("Parameters", "").c_str());
                    wxString const r = wxString::FromUTF8(root.value("Reference", "").c_str());
                    wxString const pass = wxString::FromUTF8(root.value("Pass", "").c_str());
                    result = ProcessQuery(connection, q, p, r, pass.ToStdString());
                } else if (type == "xyzzy2") {
                    wxString const c = wxString::FromUTF8(root.value("c", "").c_str());
                    wxString const p = wxString::FromUTF8(root.value("p", "").c_str());
                    wxString const r = wxString::FromUTF8(root.value("r", "").c_str());
                    result = ProcessXyzzy(connection, c + "2", p, r, "");
                } else if (type == "xyzzy") {
                    wxString const c = wxString::FromUTF8(root.value("c", "").c_str());
                    wxString const p = wxString::FromUTF8(root.value("p", "").c_str());
                    wxString const r = wxString::FromUTF8(root.value("r", "").c_str());
                    result = ProcessXyzzy(connection, c, p, r, "");
                } else if (type == "login") {
                    wxString const c = wxString::FromUTF8(root.value("Credential", "").c_str());
                    wxString const r = wxString::FromUTF8(root.value("Reference", "").c_str());
                    result = ProcessLogin(connection, c, r);
                } else if (type == "stash") {
                    wxString const c = wxString::FromUTF8(root.value("Command", "").c_str());
                    wxString const k = wxString::FromUTF8(root.value("Key", "").c_str());
                    wxString d = wxString::FromUTF8(root.value("Data", "").c_str());
                    wxString const r = wxString::FromUTF8(root.value("Reference", "").c_str());
                    wxString const pass = wxString::FromUTF8(root.value("Pass", "").c_str());
                    result = ProcessStash(connection, c, k, d, r, pass.ToStdString());
                    if (result.IsEmpty()) {
                        result = d;
                    }
                } else {
                    std::string const plugin = ((xScheduleFrame*)wxTheApp->GetTopWindow())->GetWebPluginRequest(type.ToStdString());
                    if (!plugin.empty()) {
                        wxString const c = wxString::FromUTF8(root.value("Command", "").c_str());
                        wxString const p = wxString::FromUTF8(root.value("Parameters", "").c_str());
                        wxString const d = wxString::FromUTF8(root.value("Data", "").c_str());
                        wxString const r = wxString::FromUTF8(root.value("Reference", "").c_str());
                        wxString const pass = wxString::FromUTF8(root.value("Pass", "").c_str());
                        result = ProcessPluginRequest(connection, plugin, c, p, d, r, pass.ToStdString());
                    } else {
                        wxString r = wxString::FromUTF8(root.value("Reference", "").c_str());
                        WebSocketMessage wsm("{\"result\":\"failed\",\"reference\":\"" + JSONText(r) + "\",\"message\":\"Unknown request type or plugin not running.\"}");
                        connection.SendMessage(wsm);
                        return;
                    }
                }
            } catch (const nlohmann::json::parse_error& e) {
                spdlog::error("The JSON document is not well-formed: {}", text.ToStdString());
                spdlog::error("message: {}", e.what());
                spdlog::error("exception id: {}", e.id);
                spdlog::error("byte position of error: {}", e.byte);

                WebSocketMessage wsm("{\"result\":\"failed\",\"message\":\"JSON message not well formed.\"}");
                connection.SendMessage(wsm);
                return;

            } catch (std::exception& ex) {
                spdlog::error("The JSON document is not well-formed: {}", text.ToStdString());
                spdlog::error("    {}", ex.what());
                WebSocketMessage wsm("{\"result\":\"failed\",\"message\":\"JSON message not well formed.\"}");
                connection.SendMessage(wsm);
                return;
            }
        } else {
            result = "{\"result\":\"failed\",\"reference\":\"\",\"message\":\"Empty request.\"}";
        }

        WebSocketMessage wsm(result);
        connection.SendMessage(wsm);
    }
    else if (message.Type() == WebSocketMessage::Binary) {
        spdlog::debug("Received <binary>");
        WebSocketMessage wsm("{\"result\":\"failed\",\"message\":\"Binary web sockets not supported.\"}");
        connection.SendMessage(wsm);
    }
}

void WebServer::SendMessageToAllWebSockets(const wxString& message)
{
    static bool reentry = false;
    if (reentry) {
        return;
    }
    reentry = true;

    // only to clients that are logged in; sending is not use of the login, so it does not keep it alive
    for (const auto& it : _connections) {
        if (it.second->IsWebSocket() && IsLoggedIn(ClientIP(*it.second))) {
            WebSocketMessage wsm(message);
            it.second->SendMessage(wsm);
        }
    }

    reentry = false;
}

bool WebServer::KeepIdleWebSocket(HttpConnection& connection)
{
    return IsLoggedIn(ClientIP(connection));
}

bool WebServer::IsSomeoneListening() const
{
    for (auto it : _connections) {
        if (it.second->IsWebSocket()) {
            return true;
        }
    }
    return false;
}

void WebServer::SetAllowUnauthenticatedPagesToBypassLogin(bool allowUnauthPages)
{
    if (!allowUnauthPages) {
        __validPass = "";
    }
    else if (__validPass == "") {
        GeneratePass();
    }
}

WebServer::WebServer(int port, bool apionly, const wxString& password, int mins, bool allowUnauthPages, const std::string& defaultPage)
{
    __apiOnly = apionly; // put this in a global.
    SetPassword(password);
    SetPasswordTimeout(mins);
    if (defaultPage != "") __defaultPage = defaultPage;
    SetAllowUnauthenticatedPagesToBypassLogin(allowUnauthPages);

    wxLogNull logNo; //kludge: avoid "error 0" message from wxWidgets after new file is written

    HttpContext context;
    context.Port = port;
    context.RequestHandler = MyRequestHandler;
    context.MessageHandler = MyMessageHandler;

    // no message box when it fails: nobody may be there to close it, and the show must start
    Start(context);
}

WebServer::~WebServer()
{
    wxLogNull logNo; //kludge: avoid "error 0" message from wxWidgets after new file is written
    Stop();
}

void WebServer::SetAPIOnly(bool apiOnly)
{
    __apiOnly = apiOnly;
}

void WebServer::SetPasswordTimeout(int mins)
{
    __logins.SetTimeout(std::chrono::minutes(mins));
}

void WebServer::SetPassword(const wxString& password)
{
    if (!__logins.SetPassword(password.ToStdString())) {
        return;
    }
    spdlog::debug("Security: The password changed, everybody has to log in again.");

    // an open page would otherwise keep showing its last status
    const wxString message = "{\"result\":\"not logged in\"}";
    for (const auto& it : _connections) {
        if (it.second->IsWebSocket() && !IsLoggedIn(ClientIP(*it.second))) {
            WebSocketMessage wsm(message);
            it.second->SendMessage(wsm);
        }
    }
}

void WebServer::SetDefaultPage(const std::string& defaultPage)
{
    if (defaultPage != "") __defaultPage = defaultPage;
}
