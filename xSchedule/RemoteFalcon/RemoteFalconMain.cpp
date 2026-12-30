/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#define ZERO 0

#include "utils/CurlManager.h"

//(*InternalHeaders(RemoteFalconFrame)
#include <wx/intl.h>
#include <wx/string.h>
//*)

#include <wx/msgdlg.h>
#include <wx/config.h>
#include <wx/file.h>
#include <wx/bitmap.h>
#include <wx/protocol/http.h>
#include <wx/debugrpt.h>
#include <wx/dirdlg.h>
#include <wx/url.h>

#include "../xScheduleVersion.h"
#include "../WindowGeometry.h"
#include "../OpenTextFile.h"
#include "settings/XLightsConfigAdapter.h"
#include "RemoteFalconMain.h"
#include "RemoteFalconSettingsDialog.h"
#include "RemoteFalconOptions.h"
#include "xSchedule.h"
#include "RemoteFalcon.h"
#include "../PluginTurnOffPrompt.h"
#include "../PluginDialogs.h"

#include <nlohmann/json.hpp>

#include "../../xlights/include/xLights.xpm"
#include "../../xlights/include/xLights-16.xpm"
#include "../../xlights/include/xLights-32.xpm"
#include "../../xlights/include/xLights-64.xpm"
#include "../../xlights/include/xLights-128.xpm"

#include <log.h>

namespace {
// Lives as long as the worker, the only thread that uses it, so the request is not lost when the plugin is turned off and
// on again, unless the queue is cleared on start. Closing xSchedule or loading another show folder does lose it.
RemoteFalconKeptRequest __keptRequest;

void DropKeptRequest(const std::string& why)
{
    if (auto request = __keptRequest.Drop(); request.has_value()) {
        spdlog::warn("Remote Falcon: the request for {} was not played: {}.", *request, why);
    }
}

// Shared by the windows of a plugin that is turned off and on again, so what the old one still had to say (turn viewer
// control off) goes out before what the new one says. Ended by FinishCalls().
RemoteFalconWorker __worker;

// No new request before this: xSchedule remembers only one song to play at the end of a step, so another one would push
// it out. Shared for the same reason as the worker, and set by it.
std::atomic<RemoteFalconWorker::Clock::time_point> __nextRequest{ RemoteFalconWorker::Clock::time_point::min() };

// a request to get from Remote Falcon and play, with copies of all it needs, as it runs on the worker thread
struct RequestJob {
    RemoteFalcon remoteFalcon;
    std::shared_ptr<std::atomic<bool>> takeRequests;
    std::function<void(MESSAGE_LEVEL, const std::string&)> log;
    std::function<void(const std::string& error, const std::string& details)> logError;
    std::function<void()> wentWell;
    std::string playlist;
    std::string playing;
    bool voting = false;
    bool effect = false;
    EFFECT_MODE effectMode = EFFECT_MODE::EM_PLAY_IMMEDIATELY;
    bool interrupt = false;
    std::chrono::milliseconds leadTime{ 0 };
};
}

//helper functions
static const std::string NOT_REACHED = "Remote Falcon could not be reached.";

// what can go wrong again and again, as named in the log
static const std::string ASK_MODE = "mode";
static const std::string ASK_VIEWER_CONTROL = "viewer control";
static const std::string ASK_PLAYLIST = "playlist";
static const std::string ASK_REQUEST = "request";
static const std::string NO_PLAYLIST = "no playlist";
static const std::string ASK_COMMAND = "command"; // each is given once, so each error is logged

static bool IsHttpErrorCode(int responseCode)
{
    return responseCode != 0 && (responseCode < 200 || responseCode >= 300);
}

static std::string HttpError(int responseCode)
{
    return "Remote Falcon rejected the request (HTTP " + std::to_string(responseCode) + ")";
}

// Remote Falcon has been observed returning some fields (eg queuelength, leftms)
// as native JSON numbers rather than strings depending on the account/backend
// version. nlohmann's val.value(key, std::string()) still throws type_error.302
// in that case, so pull the value out ourselves and stringify whatever we find.
static std::string JsonAsString(const nlohmann::json& val, const std::string& key, const std::string& def = "")
{
    if (!val.is_object()) return def;
    auto it = val.find(key);
    if (it == val.end() || it->is_null()) return def;
    if (it->is_string()) return it->get<std::string>();
    if (it->is_boolean()) return it->get<bool>() ? "true" : "false";
    return it->dump();
}

enum wxbuildinfoformat {
    short_f, long_f };

wxString wxbuildinfo(wxbuildinfoformat format)
{
    wxString wxbuild(wxVERSION_STRING);

    if (format == long_f )
    {
#if defined(__WXMSW__)
        wxbuild << _T("-Windows");
#elif defined(__UNIX__)
        wxbuild << _T("-Linux");
#endif

#if wxUSE_UNICODE
        wxbuild << _T("-Unicode build");
#else
        wxbuild << _T("-ANSI build");
#endif // wxUSE_UNICODE
    }

    return wxbuild;
}

//(*IdInit(RemoteFalconFrame)
const long RemoteFalconFrame::ID_TEXTCTRL1 = wxNewId();
const long RemoteFalconFrame::ID_HYPERLINKCTRL1 = wxNewId();
const long RemoteFalconFrame::ID_BUTTON2 = wxNewId();
const long RemoteFalconFrame::ID_MNU_OPTIONS = wxNewId();
const long RemoteFalconFrame::ID_MNU_VIEWLOG = wxNewId();
const long RemoteFalconFrame::ID_MNU_RFWEBSITE = wxNewId();
const long RemoteFalconFrame::ID_MNU_VISITORPAGE = wxNewId();
const long RemoteFalconFrame::idMenuAbout = wxNewId();
const long RemoteFalconFrame::ID_TIMER1 = wxNewId();
//*)

wxDEFINE_EVENT(EVT_ADDMESSAGE, wxCommandEvent);

BEGIN_EVENT_TABLE(RemoteFalconFrame,wxFrame)
    //(*EventTable(RemoteFalconFrame)
    //*)
    EVT_COMMAND(wxID_ANY, EVT_ADDMESSAGE, RemoteFalconFrame::HandleAddMessage)
END_EVENT_TABLE()

bool RemoteFalconFrame::IsOptionsValid() const
{
    return _options.IsValid();
}

void RemoteFalconFrame::Ask(std::function<std::string(RemoteFalcon&, int*)> call, std::function<void(const Answer&)> onAnswer, CALL_KIND kind)
{
    // onAnswer runs on the main thread, and not at all if this window has gone by then
    __worker.Post([remoteFalcon = *_remoteFalcon, mailbox = _mailbox, call, onAnswer]() mutable {
        Answer answer;
        try {
            answer.text = call(remoteFalcon, &answer.code);
        } catch (const std::exception& ex) {
            answer.text = ex.what();
            answer.failed = true;
        }
        mailbox->Put([onAnswer, answer]() { onAnswer(answer); });
    }, kind);
}

void RemoteFalconFrame::SendPlaylists()
{
    if (!_running || _sendingPlaylist) return;

    std::string playlist = _playlist;
    std::string token = _options.GetToken();
    std::string plsteps = xSchedule::GetPlayListSteps(playlist);
    if (plsteps.find("' not found.") != std::string::npos) { // playlist not found, must have been removed
        return;
    }
    if (plsteps == _oldSteps) { // no need to send
        return;
    }

    AddMessage(_errors.IsFailing(ASK_PLAYLIST) ? MESSAGE_LEVEL::ML_DEBUG : MESSAGE_LEVEL::ML_INFO, "Uploading playlist to Remote Falcon.");
    _sendingPlaylist = true;
    Ask([playlist, plsteps](RemoteFalcon& rf, int* code) { return rf.SyncPlayLists(playlist, plsteps, code); },
        [this, playlist, token, plsteps](const Answer& answer) {
            _sendingPlaylist = false;
            const bool sent = LogSuccess(ASK_PLAYLIST, answer);
            const bool sameAccount = token == _options.GetToken();
            if (sent && sameAccount) {
                _oldSteps = plsteps;
            }
            if (playlist != _playlist || !sameAccount) { // the Options were changed in the meantime
                SendPlaylists();
            }
        },
        CALL_KIND::CK_BACKGROUND);
}

// Follows playlists that were renamed, and gives a choice that an older version saved its name
void RemoteFalconFrame::FollowPlaylists()
{
    const auto playlists = xSchedule::GetPlaylists();
    if (!playlists.empty()) { // or xSchedule didn't answer
        const bool named = _options.NamePlaylist(playlists);
        if (_options.RenamePlaylists(_playlistNames.Update(playlists)) || named) {
            SaveOptions();
        }
    }
}

// Returns true if the chosen playlist is there; if not, the window says so once
bool RemoteFalconFrame::CheckPlaylists()
{
    FollowPlaylists();
    if (_playlist != _options.GetPlaylistName()) {
        _playlist = _options.GetPlaylistName();
        AddMessage(MESSAGE_LEVEL::ML_INFO, "Playlist selected: " + _playlist);
    }

    if (_playlistNames.Has(_playlist)) {
        if (_errors.WentWell(NO_PLAYLIST)) {
            AddMessage(MESSAGE_LEVEL::ML_WARN, "The playlist " + _playlist + " is there again.");
        }
        return true;
    }
    LogError(NO_PLAYLIST, "The chosen playlist" + (_playlist.empty() ? "" : " " + _playlist) + " is not there any more, so no requests are taken. Choose another one in Edit, Options.");
    return false;
}

void RemoteFalconFrame::AddMessage(MESSAGE_LEVEL msgLevel, const std::string& msg)
{
    if (msgLevel <= _options.GetMessageLevel()) {
        // count before posting: the handler can run before wxPostEvent returns
        _toProcess++;
        wxCommandEvent e(EVT_ADDMESSAGE);
        e.SetString(msg);
        wxPostEvent(this, e);
    }
}

// Logs the same error to the same question only once, until that goes well again; details may differ each time
void RemoteFalconFrame::LogError(const std::string& what, const std::string& error, const std::string& details)
{
    if (what == ASK_COMMAND || _errors.IsNew(what, error)) {
        AddMessage(MESSAGE_LEVEL::ML_ERROR, "ERROR: " + error + (details.empty() ? "" : ": " + details));
    }
}

void RemoteFalconFrame::WentWell(const std::string& what)
{
    if (_errors.WentWell(what)) {
        AddMessage(MESSAGE_LEVEL::ML_WARN, "Remote Falcon answers again (" + what + ").");
    }
}

// Logs an answer that is no use. Returns true if it can be read.
bool RemoteFalconFrame::CheckAnswer(const std::string& what, const Answer& answer)
{
    if (answer.failed) {
        LogError(what, answer.text);
    } else if (answer.code == 0 && answer.text.empty()) {
        LogError(what, NOT_REACHED);
    } else if (IsHttpErrorCode(answer.code)) {
        LogError(what, HttpError(answer.code), answer.text);
    } else {
        return true;
    }
    return false;
}

// logs the answer to a request to do something; returns true if it was done
bool RemoteFalconFrame::LogSuccess(const std::string& what, const Answer& answer)
{
    if (!CheckAnswer(what, answer)) return false;

    try {
        nlohmann::json const val = nlohmann::json::parse(answer.text);
        std::string message = JsonAsString(val, "message");
        if (val.is_object() && (message.empty() || message == "Success")) {
            WentWell(what);
            AddMessage(MESSAGE_LEVEL::ML_DEBUG, "    OK.");
            return true;
        }
        LogError(what, message.empty() ? answer.text : message);
    } catch (const std::exception& ex) {
        LogError(what, ex.what());
    }
    return false;
}

void RemoteFalconFrame::AskViewerControl(bool enable)
{
    const bool again = _errors.IsFailing(ASK_VIEWER_CONTROL) && _viewerControl.WasAsked(enable);
    AddMessage(again ? MESSAGE_LEVEL::ML_DEBUG : MESSAGE_LEVEL::ML_INFO, enable ? "Asking remote falcon to enable viewer control." : "Asking remote falcon to disable viewer control.");
    unsigned attempt = _viewerControl.Asked(enable);
    Ask([enable](RemoteFalcon& rf, int* code) { return rf.EnableViewerControl(enable, code); },
        [this, attempt](const Answer& answer) { _viewerControl.Answered(attempt, LogSuccess(ASK_VIEWER_CONTROL, answer), RemoteFalconWorker::Clock::now()); },
        CALL_KIND::CK_KEEP_LAST);
}

void RemoteFalconFrame::PurgeQueue()
{
    AddMessage(MESSAGE_LEVEL::ML_INFO, "Clearing remote falcon list of songs.");
    Ask([](RemoteFalcon& rf, int* code) {
            DropKeptRequest("the queue was cleared");
            return rf.PurgeQueue(code);
        },
        [this](const Answer& answer) {
            if (LogSuccess(ASK_COMMAND, answer)) {
                AddMessage(MESSAGE_LEVEL::ML_INFO, "Cleared remote falcon list of songs.");
            }
        });
}

RemoteFalconFrame::RemoteFalconFrame(wxWindow* parent, const std::string& showDir, const std::string& xScheduleURL, p_xSchedule_Action action, wxWindowID id)
{
    _toProcess = 0;
    _running = false;
    _showDir = showDir;

    //(*Initialize(RemoteFalconFrame)
    wxFlexGridSizer* FlexGridSizer2;
    wxFlexGridSizer* FlexGridSizer3;
    wxFlexGridSizer* FlexGridSizer4;
    wxMenu* Menu2;
    wxMenuBar* MenuBar1;
    wxMenuItem* MenuItem2;

    Create(parent, wxID_ANY, _("RemoteFalcon"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_FRAME_STYLE, _T("wxID_ANY"));
    FlexGridSizer1 = new wxFlexGridSizer(0, 1, 0, 0);
    FlexGridSizer1->AddGrowableCol(0);
    FlexGridSizer1->AddGrowableRow(0);
    FlexGridSizer4 = new wxFlexGridSizer(1, 1, 0, 0);
    FlexGridSizer4->AddGrowableCol(0);
    FlexGridSizer4->AddGrowableRow(0);
    TextCtrl_Log = new wxTextCtrl(this, ID_TEXTCTRL1, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxTE_MULTILINE|wxTE_READONLY, wxDefaultValidator, _T("ID_TEXTCTRL1"));
    FlexGridSizer4->Add(TextCtrl_Log, 1, wxALL|wxEXPAND, 5);
    FlexGridSizer1->Add(FlexGridSizer4, 0, wxEXPAND, 2);
    FlexGridSizer2 = new wxFlexGridSizer(0, 3, 0, 0);
    HyperlinkCtrl1 = new wxHyperlinkCtrl(this, ID_HYPERLINKCTRL1, _("https://remotefalcon.com"), _("https://remotefalcon.com"), wxDefaultPosition, wxDefaultSize, wxHL_CONTEXTMENU|wxHL_ALIGN_CENTRE, _T("ID_HYPERLINKCTRL1"));
    FlexGridSizer2->Add(HyperlinkCtrl1, 1, wxALL|wxEXPAND, 5);
    FlexGridSizer1->Add(FlexGridSizer2, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    FlexGridSizer3 = new wxFlexGridSizer(0, 3, 0, 0);
    Button_Pause = new wxButton(this, ID_BUTTON2, _("Stop"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_BUTTON2"));
    FlexGridSizer3->Add(Button_Pause, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    FlexGridSizer1->Add(FlexGridSizer3, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    SetSizer(FlexGridSizer1);
    MenuBar1 = new wxMenuBar();
    Menu5 = new wxMenu();
    MenuItem_Options = new wxMenuItem(Menu5, ID_MNU_OPTIONS, _("&Options"), wxEmptyString, wxITEM_NORMAL);
    Menu5->Append(MenuItem_Options);
    MenuBar1->Append(Menu5, _("&Edit"));
    Menu1 = new wxMenu();
    MenuItem_ViewLog = new wxMenuItem(Menu1, ID_MNU_VIEWLOG, _("View Log"), wxEmptyString, wxITEM_NORMAL);
    Menu1->Append(MenuItem_ViewLog);
    MenuItem_RFWeb = new wxMenuItem(Menu1, ID_MNU_RFWEBSITE, _("Remote Falcon Web Page"), wxEmptyString, wxITEM_NORMAL);
    Menu1->Append(MenuItem_RFWeb);
    MenuItem_VisitorWebPage = new wxMenuItem(Menu1, ID_MNU_VISITORPAGE, _("Visitor Web Page"), wxEmptyString, wxITEM_NORMAL);
    Menu1->Append(MenuItem_VisitorWebPage);
    MenuItem_VisitorWebPage->Enable(false);
    MenuBar1->Append(Menu1, _("Tools"));
    Menu2 = new wxMenu();
    MenuItem2 = new wxMenuItem(Menu2, idMenuAbout, _("About\tF1"), _("Show info about this application"), wxITEM_NORMAL);
    Menu2->Append(MenuItem2);
    MenuBar1->Append(Menu2, _("Help"));
    SetMenuBar(MenuBar1);
    Timer_UpdatePlaylist.SetOwner(this, ID_TIMER1);
    Timer_UpdatePlaylist.Start(10000, false);
    FlexGridSizer1->Fit(this);
    FlexGridSizer1->SetSizeHints(this);

    Connect(ID_HYPERLINKCTRL1,wxEVT_COMMAND_HYPERLINK,(wxObjectEventFunction)&RemoteFalconFrame::OnHyperlinkCtrl1Click);
    Connect(ID_BUTTON2,wxEVT_COMMAND_BUTTON_CLICKED,(wxObjectEventFunction)&RemoteFalconFrame::OnButton_PauseClick);
    Connect(ID_MNU_OPTIONS,wxEVT_COMMAND_MENU_SELECTED,(wxObjectEventFunction)&RemoteFalconFrame::OnMenuItem_OptionsSelected);
    Connect(ID_MNU_VIEWLOG,wxEVT_COMMAND_MENU_SELECTED,(wxObjectEventFunction)&RemoteFalconFrame::OnMenuItem_ViewLogSelected);
    Connect(ID_MNU_RFWEBSITE,wxEVT_COMMAND_MENU_SELECTED,(wxObjectEventFunction)&RemoteFalconFrame::OnMenuItem_RFWebSelected);
    Connect(ID_MNU_VISITORPAGE,wxEVT_COMMAND_MENU_SELECTED,(wxObjectEventFunction)&RemoteFalconFrame::OnMenuItem_VisitorWebPageSelected);
    Connect(idMenuAbout,wxEVT_COMMAND_MENU_SELECTED,(wxObjectEventFunction)&RemoteFalconFrame::OnAbout);
    Connect(ID_TIMER1,wxEVT_TIMER,(wxObjectEventFunction)&RemoteFalconFrame::OnTimer_UpdatePlaylistTrigger);
    Connect(wxID_ANY,wxEVT_CLOSE_WINDOW,(wxObjectEventFunction)&RemoteFalconFrame::OnClose);
    //*)

    // only start the timer when we start the service
    Timer_UpdatePlaylist.Stop();

    SetTitle("Remote Falcon " + GetXScheduleDisplayVersionString());

    xSchedule::Initialise(action);

    wxIconBundle icons;
    icons.AddIcon(wxIcon(xlights_16_xpm));
    icons.AddIcon(wxIcon(xlights_32_xpm));
    icons.AddIcon(wxIcon(xlights_64_xpm));
    icons.AddIcon(wxIcon(xlights_128_xpm));
    icons.AddIcon(wxIcon(xlights_xpm));
    SetIcons(icons);

    // sizes are saved in DIPs (older versions saved physical pixels under the legacy keys)
    LoadWindowGeometry(this, "RemoteFalconWindow", "RemoteFalconWindowPos", wxSize(800, 600));

    LoadOptions();

    _remoteFalcon = new RemoteFalcon(_options);

    Start();

    if (_options.GetClearQueueOnStart()) {
        PurgeQueue();
    }
    ValidateWindow();
}

RemoteFalconFrame::~RemoteFalconFrame()
{
    spdlog::debug("RemoteFalconFrame::~RemoteFalconFrame");

    Stop(true);

    if (_remoteFalcon != nullptr) {
        delete _remoteFalcon;
        _remoteFalcon = nullptr;
    }

    SaveWindowGeometry(this, "RemoteFalconWindow");
    wxConfigBase::Get()->Flush();

    //(*Destroy(RemoteFalconFrame)
    //*)
}

// Waits for the calls that are left, so call it only when the plugin is unloaded. After a few seconds only the one that
// matters afterwards is still made: turning viewer control off.
void RemoteFalconFrame::FinishCalls()
{
    __worker.Finish(std::chrono::seconds(5));
    DropKeptRequest("the plugin was closed");
}

void RemoteFalconFrame::OnQuit(wxCommandEvent& event)
{
    event.Skip();
}

void RemoteFalconFrame::OnAbout(wxCommandEvent& event)
{
    auto about = wxString::Format(wxT("RemoteFalcon v%s."), GetXScheduleDisplayVersionString());
    ShowPluginMessage(this, about, _("Welcome to..."));
}

void RemoteFalconFrame::ValidateWindow()
{
    Button_Pause->SetLabel(_running ? _("Stop") : _("Start"));

    if (IsOptionsValid())
    {
        Button_Pause->Enable();
    }
    else
    {
        Button_Pause->Disable();
    }
}

void RemoteFalconFrame::OnMenuItem_OptionsSelected(wxCommandEvent& event)
{
    FollowPlaylists(); // nothing does while the plugin is stopped
    auto* dlg = new RemoteFalconSettingsDialog(this, &_options);

    if (_running) Stop();
    // not modal: a modal loop in the plugin would stop the show (issue #98)
    ShowPluginDialog(dlg, dlg->Button_Ok->GetId(), [this](bool ok) {
        if (ok) {
            SaveOptions();
            LoadOptions();

            if (_remoteFalcon != nullptr && _remoteFalcon->GetToken() != _options.GetToken()) {
                _remoteFalcon->SetToken(_options.GetToken());
                _oldSteps = "";
                _viewerControl.ChangeAccount();
            }

            _playlist = _options.GetPlaylistName();
            AddMessage(MESSAGE_LEVEL::ML_INFO, "Playlist selected: " + _playlist);
        }
        if (!_stoppedByUser) Start(true);

        ValidateWindow();
    });
}

void RemoteFalconFrame::OnButton_CloseClick(wxCommandEvent& event)
{
    spdlog::debug("RemoteFalconFrame::OnButton_CloseClick");
    Stop();
    Close();
}

void RemoteFalconFrame::OnButton_PauseClick(wxCommandEvent& event)
{
    StartOrStopByUser(!_running);
}

// the button, and the enable command
void RemoteFalconFrame::StartOrStopByUser(bool start)
{
    _stoppedByUser = !start;
    if (start) {
        Start();
    } else {
        Stop();
    }
    ValidateWindow();
}

void RemoteFalconFrame::OnMenuItem_ViewLogSelected(wxCommandEvent& event)
{
    wxString fileName = "RemoteFalcon_spdlog.log";
#ifdef __WXMSW__
    wxString dir;
    wxGetEnv("APPDATA", &dir);
    wxString filename = dir + wxFileName::GetPathSeparator() + fileName;
#endif
#ifdef __LINUX__
    wxString filename = wxString::FromUTF8((GetLogFileFolder() / fileName.ToStdString()).string());
#endif
    wxString fn = "";
    if (wxFile::Exists(filename))
    {
        fn = filename;
    }
#ifdef __LINUX__
    else if (wxFile::Exists("/tmp/" + fileName))
    {
        fn = "/tmp/" + fileName; // where versions before 2026.09 logged
    }
#endif
    else if (wxFile::Exists(wxFileName(_showDir, fileName).GetFullPath()))
    {
        fn = wxFileName(_showDir, fileName).GetFullPath();
    }
    else if (wxFile::Exists(wxFileName(wxGetCwd(), fileName).GetFullPath()))
    {
        fn = wxFileName(wxGetCwd(), fileName).GetFullPath();
    }

    if (fn != "" && OpenTextFile(fn)) {
        spdlog::debug("Viewing log file {}.", (const char*)fn.c_str());
    } else {
        spdlog::warn("Unable to view log file {}.", (const char*)fn.c_str());
        ShowPluginMessage(this, _("Unable to show log file."), _("Error"));
    }
}

void RemoteFalconFrame::LoadOptions()
{
    _options.Load();
}

void RemoteFalconFrame::SaveOptions()
{
    _options.Save();
}

// keepViewerControlStopped: this is not the user starting the plugin, so a "viewer_control stop" still holds
void RemoteFalconFrame::Start(bool keepViewerControlStopped)
{
    if (!_options.IsValid()) return;
    if (_remoteFalcon == nullptr) return;
    _running = true;
    if (_takeRequests == nullptr || !*_takeRequests) {
        _takeRequests = std::make_shared<std::atomic<bool>>(true);
    }
    if (!keepViewerControlStopped) {
        _viewerControl.ClearCommand();
    }
    _modeQuestion.ResetPause();
    _viewerControl.ResetPause();
    _errors.Clear();

    _mode = "";
    _subdomain = "";
    MenuItem_VisitorWebPage->Enable(false);
    GetMode();

    const bool hasPlaylist = CheckPlaylists();
    SendPlaylists();

    if (hasPlaylist && _options.IsEnableDisable() && !_viewerControl.IsStoppedByCommand()) {
        AskViewerControl(true);
    }

    Timer_UpdatePlaylist.Start(10000);
    AddMessage(MESSAGE_LEVEL::ML_INFO, "Started.");
}

void RemoteFalconFrame::Stop(bool suppressMessage)
{
    spdlog::debug("RemoteFalconFrame::Stop");

    Timer_UpdatePlaylist.Stop();
    _running = false;

    // a request that is being fetched now is kept until the plugin is started again
    if (_takeRequests != nullptr) *_takeRequests = false;

    if (_options.IsEnableDisable() && IsOptionsValid()) {
        AskViewerControl(false);
    }

    if (!suppressMessage) {
        AddMessage(MESSAGE_LEVEL::ML_INFO, "Stopped.");
    }
}

void RemoteFalconFrame::SendPlayingSong(const std::string& playing)
{
    AddMessage(MESSAGE_LEVEL::ML_DEBUG, "Updating remote falcon with the playing song: " + playing);
    _sendingPlaying = true;
    Ask([playing](RemoteFalcon& rf, int*) { return rf.SendPlayingSong(playing); },
        [this](const Answer& answer) {
            _sendingPlaying = false;
            AddMessage(MESSAGE_LEVEL::ML_DEBUG, answer.text);
        },
        CALL_KIND::CK_BACKGROUND);
}

void RemoteFalconFrame::GetMode()
{
    AddMessage(MESSAGE_LEVEL::ML_DEBUG, "Fetching current playing mode ...");
    unsigned attempt = _modeQuestion.Asked();
    Ask([](RemoteFalcon& rf, int* code) { return rf.FetchRemotePreferences(code); },
        [this, attempt](const Answer& answer) {
            if (!_modeQuestion.IsLatest(attempt)) return; // the plugin was started again since, maybe for another account
            _modeQuestion.Answered(attempt, SetMode(answer), RemoteFalconWorker::Clock::now());
        });
}

// The mode stays empty until Remote Falcon can be reached
bool RemoteFalconFrame::SetMode(const Answer& answer)
{
    if (!CheckAnswer(ASK_MODE, answer)) {
        if (IsHttpErrorCode(answer.code)) {
            _mode = "jukebox";
        }
        return false;
    }
    AddMessage(MESSAGE_LEVEL::ML_DEBUG, answer.text);

    try {
        nlohmann::json const val = nlohmann::json::parse(answer.text);
        _mode = JsonAsString(val, "viewerControlMode");
        _subdomain = JsonAsString(val, "remoteSubdomain");
        std::string message = JsonAsString(val, "message");
        if (!message.empty()) {
            AddMessage(MESSAGE_LEVEL::ML_ERROR, "ERROR: " + message);
        }

        if (_mode.empty()) {
            AddMessage(MESSAGE_LEVEL::ML_ERROR, "ERROR: Unknown mode so defaulting to JUKEBOX.");
            _mode = "jukebox";
        }
        else {
            AddMessage(MESSAGE_LEVEL::ML_INFO, "MODE: " + _mode);
        }

        if (_subdomain.empty()) {
            MenuItem_VisitorWebPage->Enable(false);
            HyperlinkCtrl1->SetLabel("https://" + SpecialOptions::GetOption("RemoteFalconURL", "remotefalcon.com"));
            HyperlinkCtrl1->SetURL("https://" + SpecialOptions::GetOption("RemoteFalconURL", "remotefalcon.com"));
        }
        else {
            MenuItem_VisitorWebPage->Enable();
            HyperlinkCtrl1->SetLabel("https://" + _subdomain + "." + SpecialOptions::GetOption("RemoteFalconURL", "remotefalcon.com"));
            HyperlinkCtrl1->SetURL("https://" + _subdomain + "." + SpecialOptions::GetOption("RemoteFalconURL", "remotefalcon.com"));
            AddMessage(MESSAGE_LEVEL::ML_INFO, "SUBDOMAIN: " + _subdomain);
        }
        // the control keeps its size otherwise, too small for a longer address
        HyperlinkCtrl1->InvalidateBestSize();
        Layout();
        WentWell(ASK_MODE);
        return true;
    } catch (const std::exception& ex) {
        LogError(ASK_MODE, ex.what());
    }
    return false;
}

// Runs on the worker thread. Returns the name of the next request, "" if there is none.
static std::string FetchRequest(RequestJob& job)
{
    job.log(MESSAGE_LEVEL::ML_DEBUG, "Asking remote falcon for the " + std::string(job.effect ? "effect" : "song") + " we should be playing.");

    int responseCode = 0;
    std::string const answer = job.voting ? job.remoteFalcon.FetchHighestVotedPlaylist(&responseCode)
                                          : job.remoteFalcon.FetchCurrentPlaylistFromQueue(&responseCode);
    job.log(MESSAGE_LEVEL::ML_DEBUG, "    " + answer);

    if (responseCode == 0 && answer.empty()) {
        job.logError(NOT_REACHED, "");
        return "";
    }
    if (IsHttpErrorCode(responseCode)) {
        job.logError(HttpError(responseCode), answer);
        return "";
    }

    std::string const next = JsonAsString(nlohmann::json::parse(answer), job.voting ? "winningPlaylist" : "nextPlaylist");
    job.wentWell();
    return next == "null" ? "" : next;
}

// Runs on the worker thread. Remote Falcon has forgotten a request once it is fetched, so none may get lost here.
static void DoGetAndPlayRequest(RequestJob& job)
{
    if (!*job.takeRequests || RemoteFalconWorker::Clock::now() < __nextRequest.load()) return;

    const std::string token = job.remoteFalcon.GetToken();
    std::string next;
    if (auto kept = __keptRequest.Take(token, job.playlist); kept.has_value()) {
        next = *kept;
    } else {
        if (auto other = __keptRequest.Drop(); other.has_value()) {
            job.log(MESSAGE_LEVEL::ML_WARN, "The request for " + *other + " was for another Remote Falcon account or playlist, so it is dropped.");
        }
        next = FetchRequest(job);
    }

    if (next.empty()) return;
    if (!job.effect && next == job.playing) {
        job.log(MESSAGE_LEVEL::ML_INFO, "The request for " + next + " is dropped, as it is playing now.");
        return;
    }

    if (!*job.takeRequests) { // the plugin was stopped while we asked
        job.log(MESSAGE_LEVEL::ML_INFO, "The request for " + next + " is kept until the plugin is started again.");
        __keptRequest.Keep(token, job.playlist, next);
        return;
    }

    std::string result;
    std::chrono::milliseconds wait{ 0 };
    if (job.effect) {
        job.log(MESSAGE_LEVEL::ML_DEBUG, "Asking xSchedule to play effect " + next);
        result = xSchedule::PlayEffect(job.playlist, next, job.effectMode);
    } else if (job.interrupt) {
        job.log(MESSAGE_LEVEL::ML_DEBUG, "Asking xSchedule to immediately play " + next);
        result = xSchedule::EnqueuePlaylistStep(job.playlist, next);
    } else {
        job.log(MESSAGE_LEVEL::ML_DEBUG, "Asking xSchedule to play at end of step: " + next);
        result = xSchedule::EnqueuePlaylistStepAtEndOfStep(job.playlist, next);
        wait = job.leadTime + std::chrono::milliseconds(200); // until it plays
    }
    job.log(MESSAGE_LEVEL::ML_DEBUG, "    " + result);

    switch (GetRequestResult(result)) {
    case REQUEST_RESULT::RR_NOT_ASKED:
        job.log(MESSAGE_LEVEL::ML_WARN, "xSchedule was busy and did not take the request for " + next + ", so it is asked again.");
        __keptRequest.Keep(token, job.playlist, next);
        return;
    case REQUEST_RESULT::RR_REFUSED:
        job.log(MESSAGE_LEVEL::ML_WARN, "The request for " + next + " can't be played, so it is dropped: " + result);
        return;
    case REQUEST_RESULT::RR_TAKEN:
        __nextRequest = RemoteFalconWorker::Clock::now() + wait;
        return;
    }
}

void RemoteFalconFrame::GetAndPlayRequest(const std::string& playing)
{
    auto mailbox = _mailbox;
    RequestJob job{ *_remoteFalcon, _takeRequests };
    // the worker only passes "this" on: what is in the mailbox runs here, on the main thread
    job.log = [this, mailbox](MESSAGE_LEVEL level, const std::string& msg) {
        mailbox->Put([this, level, msg]() { AddMessage(level, msg); });
    };
    job.logError = [this, mailbox](const std::string& error, const std::string& details) {
        mailbox->Put([this, error, details]() { LogError(ASK_REQUEST, error, details); });
    };
    job.wentWell = [this, mailbox]() {
        mailbox->Put([this]() { WentWell(ASK_REQUEST); });
    };
    job.playlist = _playlist;
    job.playing = playing;
    job.voting = _mode == "voting";
    job.effect = _options.IsEffectPlaylist();
    job.effectMode = _options.GetEffectMode();
    job.interrupt = _options.GetImmediatelyInterrupt();
    job.leadTime = std::chrono::seconds(_options.GetLeadTime());

    _gettingRequest = true;
    __worker.Post([this, mailbox, job]() mutable {
        try {
            DoGetAndPlayRequest(job);
        } catch (const std::exception& ex) {
            job.logError(ex.what(), "");
        }
        mailbox->Put([this]() { _gettingRequest = false; });
    });
}

void RemoteFalconFrame::DoNotifyStatus(const std::string& status)
{
    static std::string _lastPlaying;

    const auto now = RemoteFalconWorker::Clock::now();
    if (_modeQuestion.IsDue(now)) {
        GetMode();
    }
    const bool hasPlaylist = CheckPlaylists();

    try {
        nlohmann::json const val = nlohmann::json::parse(status);

        if (!val.is_null()) {
            std::string playing;
            if (_options.IsSendPlayingEffect()) {
                auto effects = xSchedule::GetPlayingEffects();
                if (effects.size() > 0)
                    playing = effects.front();
            } else {
                playing = JsonAsString(val, "step");
            }

            if (_lastPlaying != playing && !_sendingPlaying) {
                SendPlayingSong(playing);
                _lastPlaying = playing;
            }

            auto trigger = JsonAsString(val, "trigger");

            // Only play songs if a schedule is playing
            const bool scheduled = trigger == "scheduled" || trigger == "queued";
            const std::string playlist = scheduled ? JsonAsString(val, "playlist") : "";

            // we can only play a song if the playlist playing allows, and a request that is fetched is gone, so none is
            // fetched without a playlist to play it from
            const bool requestsAllowed = hasPlaylist && scheduled && (_options.IsPlayDuring(playlist) || playlist == "Song Queue");

            if (auto enable = _viewerControl.GetNext(_options.IsEnableDisable(), requestsAllowed, now); enable.has_value()) {
                AskViewerControl(*enable);
            }

            // one request at a time, and none before we know the mode: whether to ask for the next song or the winning vote
            if (requestsAllowed && !_gettingRequest && now >= __nextRequest.load() && !_mode.empty()) {
                int queueLength = wxAtoi(JsonAsString(val, "queuelength"));
                auto lefts = wxAtol(JsonAsString(val, "leftms")) / 1000;

                if (_options.IsEffectPlaylist() ||
                    (queueLength == 0 && _options.GetImmediatelyInterrupt()) ||                                  // if immediately interrupt then we always ask for the next song
                    (queueLength == 1 && lefts <= _options.GetLeadTime()) ||                                     // if there is a song in the queue then dont ask until it is almost done
                    (queueLength == 0 && !_options.GetImmediatelyInterrupt() && lefts <= _options.GetLeadTime()) // if there is nothing in the queue but we are to gracefully interrupt then wait until the current song is almost done
                ) {
                    GetAndPlayRequest(playing);
                }
            }
        }
    } catch (const nlohmann::json::exception& ex) {
        AddMessage(MESSAGE_LEVEL::ML_ERROR, "ERROR: " + std::string(ex.what()));

    } catch (const std::exception& ex) {
        AddMessage(MESSAGE_LEVEL::ML_ERROR, "ERROR: " + std::string(ex.what()));
    }
}

void RemoteFalconFrame::NotifyStatus(const std::string& status)
{
    // the answers that came in since last time
    for (const auto& it : _mailbox->Take()) {
        it();
    }

    auto now = wxGetUTCTime();

    static auto __lastTime = wxGetUTCTime();

    // process this every 2 seconds
    if (now - __lastTime > 2) {
        if (_running) {
            DoNotifyStatus(status);
        } else if (auto enable = _viewerControl.GetRetry(RemoteFalconWorker::Clock::now()); enable.has_value() && IsOptionsValid()) {
            // stopped, but Remote Falcon has not heard yet that it is to turn viewer control off
            AskViewerControl(*enable);
        }
        __lastTime = now;
    }

    // the plugin has no event loop of its own, so deliver its pending log messages here. Pump once: waiting
    // for the count to reach zero hung xSchedule's main thread (and the show) whenever the count was off.
    if (_toProcess > 0) {
        ProcessPendingEvents();
    }
}

bool RemoteFalconFrame::SendCommand(const std::string& command, const std::string& parameters, std::string& msg)
{
    if (command == "Set playlist") {
        auto playlists = xSchedule::GetPlaylists();
        for (const auto& it : playlists) {
            if (it.first == parameters) {
                if (_running) Stop();
                _options.SetPlaylist(it.first, it.second);
                SaveOptions();
                LoadOptions();
                _playlist = parameters;
                AddMessage(MESSAGE_LEVEL::ML_INFO, "Playlist selected: " + parameters);
                if (!_stoppedByUser) Start(true);
                ValidateWindow();
                return true;
            }
        }
        msg = "Remote Falcon: Unknown playlist when trying to set playlist to " + parameters;
        return false;
    }
    // Interupt schedule
    else if (command == "interrupt_schedule") {
        if (parameters == "on") {
            _options.SetImmediatelyInterrupt(true);
            SaveOptions();
            LoadOptions();
            AddMessage(MESSAGE_LEVEL::ML_INFO, "Interrupt Schedule: " + parameters);

            return true;
        } else if (parameters == "off") {
            _options.SetImmediatelyInterrupt(false);
            SaveOptions();
            LoadOptions();
            AddMessage(MESSAGE_LEVEL::ML_INFO, "Interrupt Schedule: " + parameters);

            return true;
        } else {
            msg = "Remote Falcon: Interrupt unknown: " + parameters;
            return false;
        }
    }
    // Viewer Control
    else if (command == "viewer_control") {
        if (parameters == "start") {
            _viewerControl.SetCommand(true);
            AskViewerControl(true);
            return true;
        } else if (parameters == "stop") {
            _viewerControl.SetCommand(false);
            AskViewerControl(false);
            return true;
        } else {
            msg = "Remote Falcon: Viewer Control unknown: " + parameters;
            return false;
        }
        // Listener enable
    } else if (command == "enable") {
        if (parameters == "start") {
            AddMessage(MESSAGE_LEVEL::ML_INFO, "Asking remote falcon to start Listener.");
            StartOrStopByUser(true);
            return true;
        } else if (parameters == "stop") {
            AddMessage(MESSAGE_LEVEL::ML_INFO, "Asking remote falcon to stop Listener.");
            StartOrStopByUser(false);
            return true;
        } else {
            msg = "Remote Falcon: Listener unknown: " + parameters;
            return false;
        }
        //Managed PSA
    } else if (command == "managed_psa") {
        if (parameters == "on") {
            AddMessage(MESSAGE_LEVEL::ML_INFO, "Asking remote falcon to enable Managed PSA.");
            Ask([](RemoteFalcon& rf, int* code) { return rf.EnableMangaedPSA(true, code); },
                [this](const Answer& answer) { LogSuccess(ASK_COMMAND, answer); });
            return true;
        } else if (parameters == "off") {
            AddMessage(MESSAGE_LEVEL::ML_INFO, "Asking remote falcon to disable Managed PSA.");
            Ask([](RemoteFalcon& rf, int* code) { return rf.EnableMangaedPSA(false, code); },
                [this](const Answer& answer) { LogSuccess(ASK_COMMAND, answer); });
            return true;
        } else {
            msg = "Remote Falcon: Managed PSA unknown: " + parameters;
            return false;
        }
        //Purge Queue
    } else if (command == "purge_queue") {
        msg = "Remote Falcon: Purging Queue";
        PurgeQueue();
        return true;
    }   
    else         {
        msg = "Remote Falcon: Unknown command: " + command;
        return false;
    }
    return true;
}

void RemoteFalconFrame::OnClose(wxCloseEvent& event)
{
    spdlog::debug("RemoteFalconFrame::OnClose");
    if (event.CanVeto()) {
        event.Veto();
        // turning the plugin off by accident would stop taking requests mid-show, so ask first, without holding up
        // the show; xSchedule stops the plugin once the answer's handler has returned
        AskToTurnOffPlugin(this, "Turn off Remote Falcon?", "Remote Falcon will stop taking requests until you turn it on again in xSchedule's Plugins menu.",
                           []() { xSchedule::TurnOffPlugin("Remote Falcon"); });
    } else{
        event.Skip();
    }
}

void RemoteFalconFrame::HandleAddMessage(wxCommandEvent& event)
{
    // while not technically an issue this likely means we are in the middle of exiting
    if (_remoteFalcon == nullptr) return;

    DoAddMessage(event.GetString());
    if (_toProcess > 0) _toProcess--;
}

#define MAX_LOG_CHARS 10000
void RemoteFalconFrame::DoAddMessage(const std::string& msg)
{
    auto log = TextCtrl_Log->GetValue() + "\n" + msg;
    if (log.size() > MAX_LOG_CHARS) {
        log = log.substr(log.size() - MAX_LOG_CHARS, MAX_LOG_CHARS);
    }
    TextCtrl_Log->SetValue(log);
    TextCtrl_Log->SetScrollPos(wxVERTICAL, TextCtrl_Log->GetScrollRange(wxVERTICAL));
    TextCtrl_Log->SetInsertionPoint(-1);
}

void RemoteFalconFrame::OnTimer_UpdatePlaylistTrigger(wxTimerEvent& event)
{
    if (!_running) return;
    SendPlaylists();
}

void RemoteFalconFrame::OnMenuItem_RFWebSelected(wxCommandEvent& event)
{
    ::wxLaunchDefaultBrowser("https://" + SpecialOptions::GetOption("RemoteFalconURL", "remotefalcon.com"));
}

void RemoteFalconFrame::OnMenuItem_VisitorWebPageSelected(wxCommandEvent& event)
{
    ::wxLaunchDefaultBrowser("https://" + _subdomain + "." + SpecialOptions::GetOption("RemoteFalconURL", "remotefalcon.com"));
}

void RemoteFalconFrame::OnHyperlinkCtrl1Click(wxCommandEvent& event)
{
    ::wxLaunchDefaultBrowser(HyperlinkCtrl1->GetURL());
}
