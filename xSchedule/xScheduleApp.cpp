/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include "xScheduleApp.h"
#include "Diagnostics.h"

//(*AppHeaders
#include "xScheduleMain.h"
#include <wx/image.h>
//*)

#include <log.h>
#include "spdlog/async.h"
#include "spdlog/sinks/dup_filter_sink.h"
#include "spdlog/sinks/rotating_file_sink.h"
#include "spdlog/common.h"

#include <SpecialOptions.h>

#include <wx/file.h>
#include <wx/msgdlg.h>

#include "ScheduleManager.h"
#include "../xlights/src-core/outputs/OutputManager.h"
#include "../xlights/src-core/xLightsVersion.h"
#include "xScheduleVersion.h"
#include "../xlights/src-core/utils/UtilFunctions.h"
#include "../xlights/src-ui-wx/shared/utils/wxUtilities.h"
#include "../xlights/src-ui-wx/settings/XLightsConfigAdapter.h"
#include "../xlights/src-core/utils/AppCallbacks.h"
#include "../xlights/src-core/utils/ThreadUtils.h"
#include "../xlights/src-core/utils/FileUtils.h"
#include <atomic>
#include <chrono>
#include <map>
#include <thread>

#include <wx/cmdline.h>
#include <wx/confbase.h>
#include <wx/debugrpt.h>
#include <wx/filename.h>
#include <wx/dir.h>
#include <wx/snglinst.h>
#include <wx/stdpaths.h>
#include "JsonConfig.h"

#ifdef _MSC_VER
// Taken from wx/version.h (as xLights does), so the library names follow
// whichever wxWidgets the dependency bundle ships.
#define WXWIDGETS_VERSION wxSTRINGIZE(wxMAJOR_VERSION) wxSTRINGIZE(wxMINOR_VERSION)

    #pragma warning(push)
    #pragma warning(disable : 4081)

    #ifdef _DEBUG
        #pragma comment(lib, "wxbase"WXWIDGETS_VERSION"ud.lib")
        #pragma comment(lib, "wxbase"WXWIDGETS_VERSION"ud_net.lib")
        #pragma comment(lib, "wxmsw"WXWIDGETS_VERSION"ud_core.lib")
        #pragma comment(lib, "wxscintillad.lib")
        #pragma comment(lib, "wxregexud.lib")
        #pragma comment(lib, "wxbase"WXWIDGETS_VERSION"ud_xml.lib")
        #pragma comment(lib, "wxtiffd.lib")
        #pragma comment(lib, "wxjpegd.lib")
        #pragma comment(lib, "wxpngd.lib")
        #pragma comment(lib, "wxzlibd.lib")
        #pragma comment(lib, "wxwebpd.lib")
        #pragma comment(lib, "wxmsw" WXWIDGETS_VERSION "ud_qa.lib")
        #pragma comment(lib, "wxexpatd.lib")
        #pragma comment(lib, "msvcprtd.lib")
        #pragma comment(lib, "libzstdd_static_VS.lib")


    #else
        #pragma comment(lib, "wxbase"WXWIDGETS_VERSION"u.lib")
        #pragma comment(lib, "wxbase"WXWIDGETS_VERSION"u_net.lib")
        #pragma comment(lib, "wxmsw"WXWIDGETS_VERSION"u_core.lib")
        #pragma comment(lib, "wxscintilla.lib")
        #pragma comment(lib, "wxregexu.lib")
        #pragma comment(lib, "wxbase"WXWIDGETS_VERSION"u_xml.lib")
        #pragma comment(lib, "wxtiff.lib")
        #pragma comment(lib, "wxjpeg.lib")
        #pragma comment(lib, "wxpng.lib")
        #pragma comment(lib, "wxzlib.lib")
        #pragma comment(lib, "wxwebp.lib")
        #pragma comment(lib, "wxmsw" WXWIDGETS_VERSION "u_qa.lib")
        #pragma comment(lib, "wxexpat.lib")
        #pragma comment(lib, "libzstd_static_VS.lib")
        #pragma comment(lib, "msvcprt.lib")
    #endif

    #pragma comment(lib, "libcurl.lib")
    #pragma comment(lib, "z.lib")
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
    #pragma comment(lib, "winmm.lib")
    #pragma comment(lib, "ImageHlp.Lib")
    #pragma comment(lib, "avcodec.lib")
    #pragma comment(lib, "avdevice.lib")
    #pragma comment(lib, "avfilter.lib")
    #pragma comment(lib, "avformat.lib")
    #pragma comment(lib, "avutil.lib")
    #pragma comment(lib, "swresample.lib")
    #pragma comment(lib, "swscale.lib")
    #pragma comment(lib, "SDL2.lib")

    #pragma warning(pop)

#endif

IMPLEMENT_APP(xScheduleApp)

xScheduleApp::xScheduleApp() :
    xlBaseApp("xSchedule")
{
}

std::string DecodeOS(wxOperatingSystemId o)
{
    switch (o) {
    case wxOS_UNKNOWN:
        return "Call get get operating system failed.";
    case wxOS_MAC_OS:
        return "Apple Mac OS 8 / 9 / X with Mac paths.";
    case wxOS_MAC_OSX_DARWIN:
        return "Apple OS X with Unix paths.";
    case wxOS_MAC:
        return "An Apple Mac of some type.";
    case wxOS_WINDOWS_NT:
        return "Windows NT family(XP / Vista / 7 / 8 / 10).";
    case wxOS_WINDOWS:
        return "A Windows system of some type.";
    case wxOS_UNIX_LINUX:
        return "Linux.";
    case wxOS_UNIX_FREEBSD:
        return "FreeBSD.";
    case wxOS_UNIX_OPENBSD:
        return "OpenBSD.";
    case wxOS_UNIX_NETBSD:
        return "NetBSD.";
    case wxOS_UNIX_SOLARIS:
        return "Solaris.";
    case wxOS_UNIX_AIX:
        return "AIX.";
    case wxOS_UNIX_HPUX:
        return "HP / UX.";
    case wxOS_UNIX:
        return "Some flavour of Unix.";
    default:
        break;
    }

    return "Unknown Operating System.";
}

void DumpConfig()
{
    spdlog::info("Version: " + xschedule_version_string);
    spdlog::info("Bits: " + GetBitness());
    spdlog::info("Build Date: " + xschedule_build_date);
    spdlog::info("WX Version: " + std::string(wxString(wxVERSION_STRING).c_str()));

    spdlog::info("Machine configuration:");
    spdlog::info("  Total memory: " + std::to_string(GetPhysicalMemorySizeMB()) + " MB");
    wxMemorySize s = wxGetFreeMemory();
    if (s != -1) {
#if wxUSE_LONGLONG
        wxString msg = wxString::Format(_T("  Free Memory: %" wxLongLongFmtSpec "d."), s);
#else
        wxString msg = wxString::Format(_T("  Free Memory: %ld."), s);
#endif
        spdlog::info(msg.ToStdString());
    }
    spdlog::info("  Current directory: " + std::string(wxGetCwd().c_str()));
    spdlog::info("  Machine name: " + std::string(wxGetHostName().c_str()));
    spdlog::info("  OS: " + std::string(wxGetOsDescription().c_str()));
    int verMaj = -1;
    int verMin = -1;
    wxOperatingSystemId o = wxGetOsVersion(&verMaj, &verMin);
    spdlog::info("  OS: {} {}.{}", (const char*)DecodeOS(o).c_str(), verMaj, verMin);
    if (wxIsPlatform64Bit()) {
        spdlog::info("      64 bit");
    } else {
        spdlog::info("      NOT 64 bit");
    }
    if (wxIsPlatformLittleEndian()) {
        spdlog::info("      Little Endian");
    } else {
        spdlog::info("      Big Endian");
    }
    spdlog::info("  CPU Arch: {}", wxGetCpuArchitectureName().ToStdString());

#ifdef LINUX
    wxLinuxDistributionInfo l = wxGetLinuxDistributionInfo();
    spdlog::info("  " + std::string(l.Id.c_str()) + " " + std::string(l.Release.c_str()) + " " + std::string(l.CodeName.c_str()) + " " + std::string(l.Description.c_str()));
#endif
}

void ApplyLogLevel(const std::string& setting)
{
    std::string level = "info";
    if (setting == "Errors") {
        level = "warn";
    } else if (setting == "Off") {
        level = "off";
    }

    // collected first: apply_all holds the registry lock, and reading special.options can log
    std::vector<std::shared_ptr<spdlog::logger>> loggers;
    spdlog::apply_all([&loggers](std::shared_ptr<spdlog::logger> l) { loggers.push_back(l); });
    for (const auto& l : loggers) {
        l->set_level(spdlog::level::from_str(SpecialOptions::GetOption(l->name() + "_logger", level)));
    }
}

// the sink every logger writes through, and the thread that writes it
static std::shared_ptr<spdlog::sinks::sink> __logSink;
static std::atomic<std::thread::id> __logThreadId;

void FlushLog()
{
    if (__logSink == nullptr) {
        return;
    }
    // called from the log thread (a crash inside a sink) it would wait on itself, or on a lock it holds
    if (std::this_thread::get_id() == __logThreadId.load()) {
        return;
    }

    // let the log thread write what is queued, but don't wait on it forever
    auto tp = spdlog::thread_pool();
    if (tp != nullptr) {
        auto const giveUp = std::chrono::steady_clock::now() + std::chrono::seconds(2);
        while (tp->queue_size() > 0 && std::chrono::steady_clock::now() < giveUp) {
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    }
    __logSink->flush();
}

void InitialiseLogging(bool fromMain)
{
    static bool loggingInitialised = false;

    if (!loggingInitialised) {
        std::string const logFilePath = GetLogFilePath().string();

        // The log is written by a thread of its own so logging never waits on the disk. If it falls behind, the
        // oldest queued lines are dropped rather than holding up whoever is logging (eg the frame timer).
        spdlog::init_thread_pool(8192, 1, [] {
            __logThreadId = std::this_thread::get_id();
            xlCrashHandler::SetupCrashHandlerForNonWxThread();
        });

        // the current file plus 3 old ones, 10 MB each
        auto rotating_file_sink = std::make_shared<spdlog::sinks::rotating_file_sink_mt>(logFilePath, 1024 * 1024 * 10, 3);
        // the same line repeated is written once every 10 seconds, followed by how many were skipped
        auto dup_filter_sink = std::make_shared<spdlog::sinks::dup_filter_sink_mt>(std::chrono::seconds(10));
        dup_filter_sink->add_sink(rotating_file_sink);
        __logSink = dup_filter_sink;

        auto makeLogger = [](const std::string& name) {
            return std::make_shared<spdlog::async_logger>(name, __logSink, spdlog::thread_pool(), spdlog::async_overflow_policy::overrun_oldest);
        };
        // the names the shared xLights code looks up (spdlog::get) must stay the same
        auto file_logger = makeLogger("xschedule");
        spdlog::register_logger(makeLogger("curl"));
        spdlog::register_logger(makeLogger("frame"));
        spdlog::register_logger(makeLogger("job"));

        loggingInitialised = true;
        spdlog::initialize_logger(file_logger);
        spdlog::set_default_logger(file_logger);
        // %N is the name of the thread that logged the line (see Diagnostics::ThreadName)
        Diagnostics::NameThread("main");
        spdlog::set_formatter(Diagnostics::MakeFormatter("%Y-%m-%d %H:%M:%S.%e [%l] [%N] %v"));
        // warnings and errors reach the disk straight away, the rest within a few seconds
        spdlog::flush_on(spdlog::level::warn);
        spdlog::flush_every(std::chrono::seconds(3));
        ApplyLogLevel("Normal"); // the show's setting is applied once it is loaded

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

void xScheduleApp::WipeSettings()
{
    spdlog::info("Wiping settings.");

    wxConfigBase* config = wxConfigBase::Get();
    config->DeleteAll();
}

int xScheduleApp::OnExit()
{
    if (_checker != nullptr) {
        delete _checker;
        _checker = nullptr;
    }
    Diagnostics::StopWatchdog();
    spdlog::info("xSchedule exiting.");
    // spdlog::shutdown() would leave a null default logger for anything still logging during teardown
    FlushLog();

    return 0;
}

bool xScheduleApp::OnInit()
{
    _checker = nullptr;

    // seed the random number generator
    srand(wxGetLocalTimeMillis().GetLo());

    wxLog::SetLogLevel(wxLOG_FatalError);

    // curl_global_init(CURL_GLOBAL_SSL);

    SetMainThreadId();
    InitialiseLogging(false);
    // settings.json in the settings folder, copied from the registry the first time (issue #38)
    InstallJsonConfig("settings.json", "xSchedule");
    // reports in the log when the main thread stops running frames
    Diagnostics::StartWatchdog();
    spdlog::info("******* OnInit: xSchedule started.");

    // bootstrap FileUtils::GetResourcesDir() - the shared xLights code (eg ControllerCaps
    // locating the controllers folder) relies on it being set
    GetResourcesDirectory();
#ifdef __LINUX__
    // when run from the build tree there is no share/xSchedule/controllers; fall back to
    // the repo's controllers folder next to bin/ (where ControllerCaps used to look)
    if (!wxDir::Exists(FileUtils::GetResourcesDir() + "/controllers")) {
        wxFileName exeParent(wxStandardPaths::Get().GetExecutablePath());
        exeParent.RemoveLastDir();
        if (wxDir::Exists(exeParent.GetPath() + "/controllers")) {
            FileUtils::SetResourcesDir(exeParent.GetPath().ToStdString());
        }
    }
#endif

    // hooks the shared xLights code uses to reach back into the application
    AppCallbacks::SetPostToMainThread([](std::function<void()> fn) {
        wxTheApp->CallAfter(std::move(fn));
    });
    AppCallbacks::SetHandleUnhandledException([] {
        wxTheApp->OnUnhandledException();
    });
    AppCallbacks::SetSetupThreadCrashHandler([] {
        xlCrashHandler::SetupCrashHandlerForNonWxThread();
    });
    AppCallbacks::SetDisplayMessageCallback([](AppCallbacks::DisplayMessageLevel level, const std::string& msg) {
        // an output that won't open is skipped and logged; see ScheduleManager::StartOutputToLights
        if (ScheduleManager::IsStartingOutputToLights()) return;
        // Always shown after the caller returns: a box opened inside a frame tick stops output until someone clicks
        // OK, and an unattended machine collects boxes inside boxes. Only one at a time, and the same message not
        // again for 10 minutes; the core has already logged them all.
        auto showBox = [level, msg]() {
            static bool showing = false;
            static std::map<std::string, std::chrono::steady_clock::time_point> shown;
            if (showing) return;
            auto now = std::chrono::steady_clock::now();
            for (auto it = shown.begin(); it != shown.end();) {
                if (now - it->second >= std::chrono::minutes(10)) {
                    it = shown.erase(it);
                } else {
                    ++it;
                }
            }
            if (shown.find(msg) != shown.end()) return;
            shown[msg] = now;
            showing = true;
            switch (level) {
            case AppCallbacks::DisplayMessageLevel::Error:
                wxMessageBox(msg, "Error", wxICON_ERROR | wxOK);
                break;
            case AppCallbacks::DisplayMessageLevel::Warning:
                wxMessageBox(msg, "Warning", wxICON_WARNING | wxOK);
                break;
            case AppCallbacks::DisplayMessageLevel::Info:
                wxMessageBox(msg, "Information", wxICON_INFORMATION | wxOK);
                break;
            }
            showing = false;
        };
        AppCallbacks::PostToMainThread(showBox);
    });

#ifdef __WXMSW__
    spdlog::debug("xSchedule module handle {:#x}", reinterpret_cast<uintptr_t>(::GetModuleHandle(nullptr)));
    spdlog::debug("xSchedule wxTheApp {:#x}", reinterpret_cast<uintptr_t>(wxTheApp));
    if (!IsSuppressDarkMode()) {
        MSWEnableDarkMode();
    }
#endif

    DumpConfig();

    static const wxCmdLineEntryDesc cmdLineDesc[] = {
        { wxCMD_LINE_SWITCH, "h", "help", "displays help on the command line parameters", wxCMD_LINE_VAL_NONE, wxCMD_LINE_OPTION_HELP },
        { wxCMD_LINE_OPTION, "s", "show", "specify show directory" },
        { wxCMD_LINE_OPTION, "p", "playlist", "specify the playlist to play" },
        { wxCMD_LINE_SWITCH, "w", "wipe", "wipe settings clean" },
        { wxCMD_LINE_SWITCH, "x", "exit", "exit silently if another instance is runnning" },
        { wxCMD_LINE_NONE }
    };

    bool parmfound = false;
    bool wipeSettings = false;
    bool exitIfRunning = false;
    wxString showDir;
    wxString playlist;
    wxCmdLineParser parser(cmdLineDesc, argc, argv);
    switch (parser.Parse()) {
    case -1:
        // help was given
        return false;
    case 0:
        if (parser.Found("w")) {
            parmfound = true;
            spdlog::info("-w: Wiping settings.");
            WipeSettings();
            wipeSettings = true;
        }
        if (parser.Found("x")) {
            spdlog::info("-x: Exit silently if another instance is running.");
            exitIfRunning = true;
        }
        if (parser.Found("s", &showDir)) {
            parmfound = true;
            spdlog::info("-s: Show directory set to {}.", (const char*)showDir.c_str());
        }
        if (parser.Found("p", &playlist)) {
            parmfound = true;
            spdlog::info("-p: Playlist to play {}.", (const char*)playlist.c_str());
        }
        if (!parmfound && parser.GetParamCount() > 0) {
            spdlog::info("Unrecognised command line parameter found.");
            wxMessageBox("Unrecognised command line parameter found.", _("Command Line Options")); // give positive feedback*/
        }
        break;
    default:
        wxMessageBox(_("Unrecognized command line parameters"), _("Command Line Error"));
        return false;
    }

    _checker = new wxSingleInstanceChecker();
    if (showDir == "") {
        if (_checker->IsAnotherRunning()) {
            spdlog::info("Another instance of xSchedule is running. Exiting.");
            delete _checker; // OnExit() won't be called if we return false
            _checker = nullptr;

            // WOuld be nice to switch focuse here to the existing instance ... but that doesnt work ... this only sees windows in this process
            // wxWindow* x = FindWindowByLabel(_("xLights Scheduler"));

            if (!exitIfRunning) {
                wxMessageBox("Another instance of xSchedule is already running. A second instance not allowed. Exiting.");
            }

            return false;
        }
    } else {
        _checker->CreateDefault();
    }

    //(*AppInitialize
    bool wxsOK = true;
    wxInitAllImageHandlers();
    if (wxsOK) {
        xScheduleFrame* Frame = new xScheduleFrame(0, showDir, playlist);
        Frame->Show();
        SetTopWindow(Frame);
        if (wipeSettings)
            Frame->GetPluginManager().WipeSettings();
    }
    //*)
    return wxsOK;
}
