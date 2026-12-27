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

//(*AppHeaders
#include "xSMSDaemonMain.h"
#include <wx/image.h>
//*)

#include "../JsonConfig.h"
#include "settings/XLightsConfigAdapter.h"
#include <wx/filename.h>
#include <wx/stdpaths.h>
#include <wx/debugrpt.h>
#include <wx/cmdline.h>
#include <wx/confbase.h>
#include <wx/config.h>
#include <wx/snglinst.h>

#ifdef __WXMSW__
#include <wx/msw/private.h>
#endif

#include "xSMSDaemonApp.h"

#include "spdlog/spdlog.h"
#include "spdlog/common.h"
#include "spdlog/sinks/rotating_file_sink.h"
#include <cwchar>
#include <wx/file.h>
#include <wx/msgdlg.h>

#include "../../xlights/src-core/xLightsVersion.h"

#ifdef _MSC_VER
// Taken from wx/version.h (as xLights does), so the library names follow
// whichever wxWidgets the dependency bundle ships.
#define WXWIDGETS_VERSION wxSTRINGIZE(wxMAJOR_VERSION) wxSTRINGIZE(wxMINOR_VERSION)
#ifdef _DEBUG
#pragma comment(lib, "wxbase" WXWIDGETS_VERSION "ud.lib")
#pragma comment(lib, "wxbase" WXWIDGETS_VERSION "ud_net.lib")
#pragma comment(lib, "wxmsw" WXWIDGETS_VERSION "ud_core.lib")
#pragma comment(lib, "wxscintillad.lib")
#pragma comment(lib, "wxregexud.lib")
#pragma comment(lib, "wxbase" WXWIDGETS_VERSION "ud_xml.lib")
#pragma comment(lib, "wxtiffd.lib")
#pragma comment(lib, "wxjpegd.lib")
#pragma comment(lib, "wxpngd.lib")
#pragma comment(lib, "wxzlibd.lib")
#pragma comment(lib, "wxmsw" WXWIDGETS_VERSION "ud_qa.lib")
#pragma comment(lib, "wxexpatd.lib")
#else
#pragma comment(lib, "wxbase" WXWIDGETS_VERSION "u.lib")
#pragma comment(lib, "wxbase" WXWIDGETS_VERSION "u_net.lib")
#pragma comment(lib, "wxmsw" WXWIDGETS_VERSION "u_core.lib")
#pragma comment(lib, "wxscintilla.lib")
#pragma comment(lib, "wxregexu.lib")
#pragma comment(lib, "wxbase" WXWIDGETS_VERSION "u_xml.lib")
#pragma comment(lib, "wxtiff.lib")
#pragma comment(lib, "wxjpeg.lib")
#pragma comment(lib, "wxpng.lib")
#pragma comment(lib, "wxzlib.lib")
#pragma comment(lib, "wxmsw" WXWIDGETS_VERSION "u_qa.lib")
#pragma comment(lib, "wxexpat.lib")
#endif
#pragma comment(lib, "libcurl.lib")
#pragma comment(lib, "iphlpapi.lib")
#pragma comment(lib, "WS2_32.Lib")
#pragma comment(lib, "comdlg32.lib")
#pragma comment(lib, "comctl32.lib")
#pragma comment(lib, "Rpcrt4.lib")
#pragma comment(lib, "uuid.lib")
#pragma comment(lib, "advapi32.lib")
#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
#pragma comment(lib, "odbc32.lib")
#pragma comment(lib, "odbccp32.lib")
#pragma comment(lib, "kernel32.lib")
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "winspool.lib")
#pragma comment(lib, "gdi32.lib")
#pragma comment(lib, "ImageHlp.Lib")
#endif

// On Windows the plugin DLL links its own static copy of wxWidgets, so it runs its own wxApp, started by
// wxEntryStart() in xSchedule_Start. On Linux the plugin shares xSchedule's wxWidgets shared library: there is
// one wxTheApp (xSchedule's) and one event loop, so the plugin must not create an app or initialise or clean up
// wxWidgets; it opens its frame as one more top level window of xSchedule's app. (The plugin is also built with
// -fvisibility=hidden, so its own copies of the shared code, spdlog's registry etc. aren't replaced by xSchedule's,
// which the executable exports with -rdynamic.)
#ifdef __WXMSW__
IMPLEMENT_APP_NO_MAIN(xSMSDaemonApp)
#endif

static std::string __showDir;
static std::string __xScheduleURL;
static bool __started = false;
static p_xSchedule_Action __action;
static xSMSDaemonFrame* __frame = nullptr;

xSMSDaemonApp::xSMSDaemonApp() :
    xlBaseApp("xSMSDaemon")
{
}

p_xSchedule_Action xSMSDaemonApp::GetAction()
{
    return __action;
}

static void WipeSettings()
{
    spdlog::warn("------ Wiping xSMSDaemon settings ------");

#ifdef __WXMSW__
    WipeJsonConfig("xSMSDaemon.json", "xSMSDaemon");
#else
    // Hosted in xSchedule's wxWidgets, wxConfigBase::Get() is xSchedule's own config, which holds our settings
    // and which xSchedule has just wiped itself; DeleteAll() would also remove what xSchedule saved since.
#endif
}

static void CreateFrame()
{
    __frame = new xSMSDaemonFrame(0, __showDir, __xScheduleURL, __action);
    __frame->Show();
}

static void InitialiseLogging(bool fromMain)
{
    static bool loggingInitialised = false;

    if (!loggingInitialised) 
    {
        std::string const logFileName = "xSMSDaemon_spdlog.log";
    #ifdef __WXMSW__
        wxString dir;
        wxGetEnv("APPDATA", &dir);
        std::string const logFilePath = std::string(dir.c_str()) + "\\" + logFileName;
    #endif
    #ifdef __WXOSX__
        wxFileName home;
        home.AssignHomeDir();
        wxString const dir = home.GetFullPath();
        std::string const logFilePath = std::string(dir.c_str()) + "/Library/Logs/" + logFileName;
    #endif
    #ifdef __LINUX__
        std::string const logFilePath = (GetLogFileFolder() / logFileName).string(); // xSchedule's log folder
    #endif

        // wxStandardPaths::Get().Get()

        auto rotating_file_sink = std::make_shared<spdlog::sinks::rotating_file_sink_mt>(logFilePath, 1024 * 1024 * 10, 10);

        auto file_logger = std::make_shared<spdlog::logger>("xsmsdaemon", rotating_file_sink);
        auto curl_logger = std::make_shared<spdlog::logger>("curl", rotating_file_sink);
        spdlog::register_logger(curl_logger);

        loggingInitialised = true;
        spdlog::initialize_logger(file_logger);
        spdlog::set_default_logger(file_logger);
        spdlog::set_pattern("%Y-%m-%d %H:%M:%S.%e [%l] %v");
        spdlog::flush_on(spdlog::level::info);
        // wxOperatingSystemId os = wxGetOsVersion();
        // std::string osStr = DecodeOS(os);
        // std::string initFileName;

        wxDateTime now = wxDateTime::Now();
        int millis = wxGetUTCTimeMillis().GetLo() % 1000;
        wxString ts = wxString::Format("%04d-%02d-%02d_%02d-%02d-%02d-%03d", now.GetYear(), now.GetMonth() + 1, now.GetDay(), now.GetHour(), now.GetMinute(), now.GetSecond(), millis);
        // spdlog::info("Start Time: {}.", ts);

        spdlog::info("Start Time: {}.", ts.ToStdString());
        spdlog::info("Current working directory {}.", wxGetCwd().ToStdString());
    }
}

    // always called when the dll is found ... should not actually do anything
    bool xSMSDaemon_xSchedule_Load(char* showDir) {
        __showDir = std::string(showDir);
        return true;
    }

    void xSMSDaemon_xSchedule_GetVirtualWebFolder(char* buffer, size_t bufferSize) {
        memset(buffer, 0x00, bufferSize);
        strncpy(buffer, "xSMSDaemon", bufferSize - 1);
    }

    void xSMSDaemon_xSchedule_GetMenuLabel(char* buffer, size_t bufferSize) {
        memset(buffer, 0x00, bufferSize);
        strncpy(buffer, "SMS", bufferSize - 1);
    }

    bool xSMSDaemon_xSchedule_HandleWeb(const char* command, const wchar_t* parameters, const wchar_t* data, const wchar_t* reference, wchar_t* response, size_t responseSize) {
        // responseSize counts wchar_t elements, not bytes (wchar_t is 4 bytes on Linux)
        if (response == nullptr || responseSize < 2) return false;
        response[0] = 0;
        if (__frame == nullptr) return false;
        // one for the terminating 0, and xSchedule takes an answer that fills the rest as cut off
        const size_t maxChars = responseSize - 2;
        std::wstring resp;
        bool res = __frame->Action(std::string(command), std::wstring(parameters), std::wstring(data), std::wstring(reference), resp, maxChars);
        if (resp.size() > maxChars) {
            // cut off it would not be valid JSON
            res = false;
            resp = L"{\"result\":\"failed\",\"message\":\"The answer is too long.\"}";
            if (resp.size() > maxChars) return false;
        }
        wmemcpy(response, resp.c_str(), resp.size() + 1);
        return res;
    }

    // called when we want the plugin to actually interact with the user
    bool xSMSDaemon_xSchedule_Start(char* showDir, char* xScheduleURL, p_xSchedule_Action action) {
        if (__started) return true;

        __action = action;
        __showDir = std::string(showDir);
        __xScheduleURL = std::string(xScheduleURL);

        InitialiseLogging(false);

#ifdef __WXMSW__
        int argc = 0;
        char** argv = NULL;
        if (!wxEntryStart(argc, argv) || !wxTheApp || !wxTheApp->CallOnInit())
            return false;
#else
        spdlog::info("******* Starting xSMSDaemon.");
        CreateFrame();
#endif

        __started = true;
        return true;
    }

    // called when we want the plugin to exit
    void xSMSDaemon_xSchedule_Stop() {
        spdlog::debug("xSMSDaemon_xSchedule_Stop");

        if (!__started) return;

#ifdef __WXMSW__
        wxEntryCleanup();
#else
        // deleted right away, not with Destroy(): xSchedule may unload the library next, and this is never called
        // from one of the frame's own event handlers ("Stop plugin" is deferred by xSchedule)
        delete __frame;
#endif
        __frame = nullptr;

        __started = false;
    }

    void xSMSDaemon_xSchedule_WipeSettings() {
        WipeSettings();
    }

    // called just before xSchedule exits
    void xSMSDaemon_xSchedule_Unload() {
        spdlog::debug("xSMSDaemon_xSchedule_Unload");
    }

    void xSMSDaemon_xSchedule_NotifyStatus(const char* status) {
        // we dont care about status
    }

    bool xSMSDaemon_xSchedule_FireEvent(const char* eventType, const char* eventParameters)
    {
        // we dont care about events
		return false;
    }

    bool xSMSDaemon_xSchedule_SendCommand(const char* command, const char* parameters, char* msg, size_t bufferSize)
    {
        // we dont care about command
        memset(msg, 0x00, bufferSize);
        strncpy(msg, "Commands not supported by xSMSDaemon", bufferSize - 1);
        return false;
    }

    void xSMSDaemon_xSchedule_ManipulateBuffer(uint8_t* buffer, size_t bufferSize) {
        // we dont manipulate pixel data directly
    }

    extern "C" {
        bool WXEXPORT xSchedule_Load(char* showDir)
        {
            return xSMSDaemon_xSchedule_Load(showDir);
        }
        void WXEXPORT xSchedule_GetVirtualWebFolder(char* buffer, size_t bufferSize)
        {
            xSMSDaemon_xSchedule_GetVirtualWebFolder(buffer, bufferSize);
        }
        void WXEXPORT xSchedule_GetMenuLabel(char* buffer, size_t bufferSize)
        {
            xSMSDaemon_xSchedule_GetMenuLabel(buffer, bufferSize);
        }
        bool WXEXPORT xSchedule_HandleWeb(const char* command, const wchar_t* parameters, const wchar_t* data, const wchar_t* reference, wchar_t* response, size_t responseSize)
        {
            return xSMSDaemon_xSchedule_HandleWeb(command, parameters, data, reference, response, responseSize);
        }
        bool WXEXPORT xSchedule_Start(char* showDir, char* xScheduleURL, p_xSchedule_Action action)
        {
            return xSMSDaemon_xSchedule_Start(showDir, xScheduleURL, action);
        }
        void WXEXPORT xSchedule_Stop()
        {
            xSMSDaemon_xSchedule_Stop();
        }
        void WXEXPORT xSchedule_WipeSettings()
        {
            xSMSDaemon_xSchedule_WipeSettings();
        }
        void WXEXPORT xSchedule_Unload()
        {
            xSMSDaemon_xSchedule_Unload();
        }
        void WXEXPORT xSchedule_NotifyStatus(const char* status)
        {
            xSMSDaemon_xSchedule_NotifyStatus(status);
        }
        void WXEXPORT xSchedule_ManipulateBuffer(uint8_t* buffer, size_t bufferSize)
        {
            xSMSDaemon_xSchedule_ManipulateBuffer(buffer, bufferSize);
        }
        bool WXEXPORT xSchedule_FireEvent(const char* eventType, const char* eventParameter)
        {
            return xSMSDaemon_xSchedule_FireEvent(eventType, eventParameter);
        }
        bool WXEXPORT xSchedule_SendCommand(const char* command, const char* parameters, char* msg, size_t bufferSize)
        {
            return xSMSDaemon_xSchedule_SendCommand(command, parameters, msg, bufferSize);
        }
    }

int xSMSDaemonApp::OnExit()
{
        spdlog::info("xSMSDaemonApp::OnExit");

    return 0;
}

bool xSMSDaemonApp::OnInit()
{
    InitialiseLogging(false);

     spdlog::info("******* OnInit: xSMSDaemon started.");

#ifdef __WXMSW__
    // The plugin has its own copy of wxWidgets, so xSchedule turning dark mode on doesn't reach it. Follow
    // xSchedule: dark mode when Windows uses it, unless "Suppress Dark Mode" is ticked in xSchedule's options
    // (the SuppressDarkMode key at the root of xSchedule's config).
    if (!ReadXScheduleSettingBool("SuppressDarkMode", false)) {
        MSWEnableDarkMode();
    }

    // our own settings file next to xSchedule's, copied from our registry key the first time. (On Linux the
    // plugin runs in xSchedule's wxWidgets and keeps its settings in xSchedule's settings.json.)
    InstallJsonConfig("xSMSDaemon.json", "xSMSDaemon");
#endif

    //(*AppInitialize
    CreateFrame();

    return true;
}

#ifdef __WXMSW__
BOOL APIENTRY DllMain(HANDLE hModule,
    DWORD  ul_reason_for_call, LPVOID lpReserved)
{
    
    switch (ul_reason_for_call)
    {
    case DLL_PROCESS_ATTACH:
        InitialiseLogging(false);
        spdlog::info("xSMSDaemon process attach.");
        wxSetInstance((HINSTANCE)hModule);
        break;
    case DLL_THREAD_ATTACH: break;
    case DLL_THREAD_DETACH: break;
    case DLL_PROCESS_DETACH:
        spdlog::info("xSMSDaemon process detach.");
        break;
    }

    return TRUE;
}
#endif
