/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/


// When defined web status is sent every frame ... great for finding issues with connectivity to web clients.
// Must be commented out in release builds
// #define WEBOVERLOAD

//(*InternalHeaders(xScheduleFrame)
#include <wx/intl.h>
#include <wx/string.h>
//*)

#include <wx/msgdlg.h>
#include <wx/config.h>
#include <wx/file.h>
#include <wx/dir.h>
#include <wx/filename.h>
#include <wx/bitmap.h>
#include <wx/protocol/http.h>
#include <wx/debugrpt.h>
#include <wx/numdlg.h>
#include <wx/modalhook.h>
#include <wx/weakref.h>

#include "xScheduleMain.h"
#include "CommandParameters.h"
#include "PlayList/RunCommandTrigger.h"
#include "Diagnostics.h"

#include <wx/dcmemory.h>
#include <wx/graphics.h>
#include "xScheduleConfig.h"
#include "settings/XLightsConfigAdapter.h"
#include "WindowGeometry.h"
#include "OpenTextFile.h"
#include "xScheduleApp.h"
#include "PlayList/PlayList.h"
#include "MyTreeItemData.h"
#include "ScheduleManager.h"
#include "Schedule.h"
#include "Holidays.h"
#include "CalendarMonthCtrl.h"
#include "CalendarNightDialog.h"
#include "SeasonCheckDialog.h"
#include "ScheduleCalendar.h"
#include "ScheduleOptions.h"
#include "OptionsDialog.h"
#include "WebServer.h"
#include "PlayList/PlayListStep.h"
#include "../xlights/src-core/xLightsVersion.h"
#include "xScheduleVersion.h"
#include "../xlights/src-core/outputs/OutputManager.h"
#include "RunningSchedule.h"
#include "UserButton.h"
#include "OutputProcessingDialog.h"
#include <wx/clipbrd.h>
#include "BackgroundPlaylistDialog.h"
#include "ReportSecrets.h"
#include "RestoreBackupDialog.h"
#include "ShowBackups.h"
#include "MatricesDialog.h"
#include "SerialPing.h"
#include "VirtualMatricesDialog.h"
#include "FPPRemotesDialog.h"
#include "ConfigureOSC.h"
#include "ConfigureTest.h"
#include "Pinger.h"
#include "EventsDialog.h"
#include "../xlights/src-core/outputs/IPOutput.h"
#include "PlayList/PlayListItemOSC.h"
#include "../xlights/src-core/utils/UtilFunctions.h"
#include "../xlights/src-ui-wx/shared/utils/wxUtilities.h"
#include "../xlights/src-core/utils/ip_utils.h"
#include "ConfigureMIDITimecodeDialog.h"
#include "City.h"
#include "events/ListenerManager.h"
#include "ExtraIPsDialog.h"
#include "MainWindowRules.h"
#include "SyncFPP.h"
#include "../xlights/src-core/media/VideoReader.h"
#include "../xlights/src-core/utils/SpecialOptions.h"
#include "../xlights/src-core/outputs/Output.h"
#include "../xlights/src-core/media/AudioManager.h"
#include "../xlights/src-core/outputs/ControllerEthernet.h"
#include "../xlights/src-core/outputs/ControllerSerial.h"
#include "RemoteModeConfigDialog.h"
#include "utils/ExternalHooks.h"
#include "utils/CurlManager.h"
#include <nlohmann/json.hpp>

#include <algorithm>
#include <chrono>

#include "../xlights/include/xs_save.xpm"
#include "../xlights/include/xs_otlon.xpm"
#include "../xlights/include/xs_otloff.xpm"
#include "../xlights/include/xs_otlautoon.xpm"
#include "../xlights/include/xs_otlautooff.xpm"
#include "../xlights/include/xs_scheduled.xpm"
#include "../xlights/include/xs_queued.xpm"
#include "../xlights/include/xs_notscheduled.xpm"
#include "../xlights/include/xs_inactive.xpm"
#include "../xlights/include/xs_pllooped.xpm"
#include "../xlights/include/xs_plnotlooped.xpm"
#include "../xlights/include/xs_plsteplooped.xpm"
#include "../xlights/include/xs_plstepnotlooped.xpm"
#include "../xlights/include/xs_playing.xpm"
#include "../xlights/include/xs_idle.xpm"
#include "../xlights/include/xs_paused.xpm"
#include "../xlights/include/xs_random.xpm"
#include "../xlights/include/xs_notrandom.xpm"
#include "../xlights/include/xs_volume_down.xpm"
#include "../xlights/include/xs_volume_up.xpm"
#include "../xlights/include/toolbar/backward-32.xpm"
#include "../xlights/include/toolbar/backward-48.xpm"
#include "../xlights/include/toolbar/backward-64.xpm"
#include "../xlights/include/toolbar/play-32.xpm"
#include "../xlights/include/toolbar/play-48.xpm"
#include "../xlights/include/toolbar/play-64.xpm"
#include "../xlights/include/toolbar/pause-32.xpm"
#include "../xlights/include/toolbar/pause-48.xpm"
#include "../xlights/include/toolbar/pause-64.xpm"
#include "../xlights/include/toolbar/stop-32.xpm"
#include "../xlights/include/toolbar/stop-48.xpm"
#include "../xlights/include/toolbar/stop-64.xpm"
#include "../xlights/include/toolbar/forward-32.xpm"
#include "../xlights/include/toolbar/forward-48.xpm"
#include "../xlights/include/toolbar/forward-64.xpm"
#include "../xlights/include/xs_brightness_down.xpm"
#include "../xlights/include/xs_brightness_up.xpm"
#include "../xlights/include/xs_falcon.xpm"

#include <wx/srchctrl.h>
#include <algorithm>
#include <cmath>

#include "../xlights/include/xLights.xpm"
#include "../xlights/include/xLights-16.xpm"
#include "../xlights/include/xLights-32.xpm"
#include "../xlights/include/xLights-64.xpm"
#include "../xlights/include/xLights-128.xpm"

#include "../xlights/include/slow.xpm"
#include "../xlights/include/web_icon.xpm"
#include "../xlights/include/no_web_icon.xpm"

#include <log.h>

ScheduleManager* xScheduleFrame::__schedule = nullptr;

std::string FormatTime(size_t timems, bool ms = false) {
    if (ms) {
        return wxString::Format(wxT("%i:%02i.%03i"), (int)(timems / 60000), (int)((timems % 60000) / 1000), (int)(timems % 1000)).ToStdString();
    } else {
        return wxString::Format(wxT("%i:%02i"), (int)(timems / 60000), (int)((timems % 60000) / 1000)).ToStdString();
    }
}

using namespace MainWindowRules;

static void SetLabelIfChanged(wxStaticText* label, const wxString& text)
{
    if (label->GetLabel() != text) {
        label->SetLabel(text);
    }
}

// Changes a row of the tree only where it shows something else. With hundreds of schedules, setting every row can take
// longer than a frame, and no light frames go out in that time.
static void SetTreeRowIfChanged(wxTreeCtrl* tree, const wxTreeItemId& row, const wxString& text, const wxColour& back, const wxColour& fore)
{
    if (tree->GetItemText(row) != text) {
        tree->SetItemText(row, text);
    }
    if (tree->GetItemBackgroundColour(row) != back) {
        tree->SetItemBackgroundColour(row, back);
    }
    if (tree->GetItemTextColour(row) != fore) {
        tree->SetItemTextColour(row, fore);
    }
}

static wxColour StatusFill(const wxColour& light)
{
    return MainWindowRules::RowFill(light, IsDarkMode());
}

static void SetPercentIfChanged(wxButton* button, int value)
{
    const wxString text = wxString::Format("%d%%", value);
    if (button->GetLabel() != text) {
        button->SetLabel(text);
    }
}

// a playlist as the tree shows it: its name and, if it has one, its length
static std::string PlayListLabel(PlayList* playlist)
{
    const size_t ms = playlist->GetLengthMS();
    return playlist->GetNameNoTime() + (ms == 0 ? std::string() : " [" + FormatTime(ms) + "]");
}

// helper functions
enum class wxbuildinfoformat {
    short_f, long_f };

wxString wxbuildinfo(wxbuildinfoformat format)
{
    wxString wxbuild(wxVERSION_STRING);

    if (format == wxbuildinfoformat::long_f)     {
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

//(*IdInit(xScheduleFrame)
const wxWindowID xScheduleFrame::ID_BITMAPBUTTON12 = wxNewId();
const wxWindowID xScheduleFrame::ID_BITMAPBUTTON13 = wxNewId();
const wxWindowID xScheduleFrame::ID_BITMAPBUTTON14 = wxNewId();
const wxWindowID xScheduleFrame::ID_BITMAPBUTTON15 = wxNewId();
const wxWindowID xScheduleFrame::ID_BITMAPBUTTON1 = wxNewId();
const wxWindowID xScheduleFrame::ID_BITMAPBUTTON3 = wxNewId();
const wxWindowID xScheduleFrame::ID_BITMAPBUTTON6 = wxNewId();
const wxWindowID xScheduleFrame::ID_BITMAPBUTTON2 = wxNewId();
const wxWindowID xScheduleFrame::ID_BITMAPBUTTON4 = wxNewId();
const wxWindowID xScheduleFrame::ID_BITMAPBUTTON5 = wxNewId();
const wxWindowID xScheduleFrame::ID_BITMAPBUTTON7 = wxNewId();
const wxWindowID xScheduleFrame::ID_BITMAPBUTTON10 = wxNewId();
const wxWindowID xScheduleFrame::ID_BUTTON10 = wxNewId();
const wxWindowID xScheduleFrame::ID_BITMAPBUTTON11 = wxNewId();
const wxWindowID xScheduleFrame::ID_BITMAPBUTTON8 = wxNewId();
const wxWindowID xScheduleFrame::ID_BUTTON11 = wxNewId();
const wxWindowID xScheduleFrame::ID_BITMAPBUTTON9 = wxNewId();
const wxWindowID xScheduleFrame::ID_PANEL2 = wxNewId();
const wxWindowID xScheduleFrame::ID_STATICTEXT11 = wxNewId();
const wxWindowID xScheduleFrame::ID_STATICTEXT12 = wxNewId();
const wxWindowID xScheduleFrame::ID_GAUGE1 = wxNewId();
const wxWindowID xScheduleFrame::ID_STATICTEXT13 = wxNewId();
const wxWindowID xScheduleFrame::ID_PANEL9 = wxNewId();
const wxWindowID xScheduleFrame::ID_SEARCHCTRL1 = wxNewId();
const wxWindowID xScheduleFrame::ID_TREECTRL1 = wxNewId();
const wxWindowID xScheduleFrame::ID_BUTTON1 = wxNewId();
const wxWindowID xScheduleFrame::ID_BUTTON2 = wxNewId();
const wxWindowID xScheduleFrame::ID_BUTTON5 = wxNewId();
const wxWindowID xScheduleFrame::ID_BUTTON3 = wxNewId();
const wxWindowID xScheduleFrame::ID_BUTTON4 = wxNewId();
const wxWindowID xScheduleFrame::ID_PANEL6 = wxNewId();
const wxWindowID xScheduleFrame::ID_LISTVIEW2 = wxNewId();
const wxWindowID xScheduleFrame::ID_PANEL7 = wxNewId();
const wxWindowID xScheduleFrame::ID_SPLITTERWINDOW2 = wxNewId();
const wxWindowID xScheduleFrame::ID_PANEL3 = wxNewId();
const wxWindowID xScheduleFrame::ID_LISTVIEW1 = wxNewId();
const wxWindowID xScheduleFrame::ID_LISTVIEW3 = wxNewId();
const wxWindowID xScheduleFrame::ID_BUTTON6 = wxNewId();
const wxWindowID xScheduleFrame::ID_BUTTON7 = wxNewId();
const wxWindowID xScheduleFrame::ID_BUTTON8 = wxNewId();
const wxWindowID xScheduleFrame::ID_BUTTON9 = wxNewId();
const wxWindowID xScheduleFrame::ID_STATICTEXT9 = wxNewId();
const wxWindowID xScheduleFrame::ID_CHECKBOX1 = wxNewId();
const wxWindowID xScheduleFrame::ID_CUSTOM3 = wxNewId();
const wxWindowID xScheduleFrame::ID_STATICTEXT10 = wxNewId();
const wxWindowID xScheduleFrame::ID_PANEL8 = wxNewId();
const wxWindowID xScheduleFrame::ID_NOTEBOOK1 = wxNewId();
const wxWindowID xScheduleFrame::ID_PANEL5 = wxNewId();
const wxWindowID xScheduleFrame::ID_SPLITTERWINDOW1 = wxNewId();
const wxWindowID xScheduleFrame::ID_SCROLLEDWINDOW1 = wxNewId();
const wxWindowID xScheduleFrame::ID_STATICTEXT1 = wxNewId();
const wxWindowID xScheduleFrame::ID_STATICTEXT3 = wxNewId();
const wxWindowID xScheduleFrame::ID_STATICTEXT6 = wxNewId();
const wxWindowID xScheduleFrame::ID_STATICTEXT4 = wxNewId();
const wxWindowID xScheduleFrame::ID_STATICTEXT8 = wxNewId();
const wxWindowID xScheduleFrame::ID_STATICTEXT5 = wxNewId();
const wxWindowID xScheduleFrame::ID_STATICTEXT7 = wxNewId();
const wxWindowID xScheduleFrame::ID_STATICTEXT2 = wxNewId();
const wxWindowID xScheduleFrame::ID_STATICBITMAP2 = wxNewId();
const wxWindowID xScheduleFrame::ID_STATICBITMAP1 = wxNewId();
const wxWindowID xScheduleFrame::ID_PANEL4 = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_SHOWFOLDER = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_USEXLIGHTSFOLDER = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_SAVE = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_RESTOREBACKUP = wxNewId();
const wxWindowID xScheduleFrame::idMenuQuit = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_MNUADDPLAYLIST = wxNewId();
const wxWindowID xScheduleFrame::ID_MENUITEM1 = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_BACKGROUND = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_MATRICES = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_VIRTUALMATRICES = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_EDITEVENTS = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_OPTIONS = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_VIEW_LOG = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_CHECK_SCHEDULE = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_WEBINTERFACE = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_IMPORT = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_RESETWINDOWS = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_CRASH = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_TEST = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_FPP_BROADCASTMASTER = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_FPP_MULTICAST = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_FPP_UNICASTMASTER = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_FPP_UNICASTCSVMASTER = wxNewId();
const wxWindowID xScheduleFrame::IDM_MNU_ARTNETMASTER = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_OSCMASTER = wxNewId();
const wxWindowID xScheduleFrame::MNU_MIDITIMECODE_MASTER = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_MASTER = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_MODENORMAL = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_FPPREMOTE = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_FPPCSVREMOTE = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_ARTNETTIMECODESLAVE = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_OSCREMOTE = wxNewId();
const wxWindowID xScheduleFrame::MNU_MIDITIMECODEREMOTE = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_SMPTE = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_REMOTECONFIGURE = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_REMOTE = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_EDITFPPREMOTE = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_OSCOPTION = wxNewId();
const wxWindowID xScheduleFrame::MNU_CONFIGUREMIDITIMECODE = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_CONFIGURE_TEST = wxNewId();
const wxWindowID xScheduleFrame::idMenuAbout = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_UPDATE = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_DONATE = wxNewId();
const wxWindowID xScheduleFrame::ID_MNU_DOWNLOAD = wxNewId();
const wxWindowID xScheduleFrame::ID_STATUSBAR1 = wxNewId();
const wxWindowID xScheduleFrame::ID_TIMER1 = wxNewId();
const wxWindowID xScheduleFrame::ID_TIMER2 = wxNewId();
//*)

const long xScheduleFrame::ID_MNU_EDIT_ADDITIONAL_IPS = wxNewId();
const long xScheduleFrame::ID_MNU_ADDPLAYLIST = wxNewId();
const long xScheduleFrame::ID_MNU_ADDADVPLAYLIST = wxNewId();
const long xScheduleFrame::ID_MNU_DUPLICATEPLAYLIST = wxNewId();
const long xScheduleFrame::ID_MNU_SCHEDULEPLAYLIST = wxNewId();
const long xScheduleFrame::ID_MNU_DELETE = wxNewId();
const long xScheduleFrame::ID_MNU_EDIT = wxNewId();
const long xScheduleFrame::ID_MNU_EDITADV = wxNewId();
const long xScheduleFrame::ID_BUTTON_USER = wxNewId();

wxDEFINE_EVENT(EVT_FRAMEMS, wxCommandEvent);
wxDEFINE_EVENT(EVT_STATUSMSG, wxCommandEvent);
wxDEFINE_EVENT(EVT_RUNACTION, wxCommandEvent);
wxDEFINE_EVENT(EVT_CHANGESHOWFOLDER, wxCommandEvent);
wxDEFINE_EVENT(EVT_SCHEDULECHANGED, wxCommandEvent);
wxDEFINE_EVENT(EVT_SLOWFRAMEPROCESSING, wxCommandEvent);
wxDEFINE_EVENT(EVT_SYNC, wxCommandEvent);
wxDEFINE_EVENT(EVT_DOCHECKSCHEDULE, wxCommandEvent);
wxDEFINE_EVENT(EVT_DOACTION, wxCommandEvent);
wxDEFINE_EVENT(EVT_STOP, wxCommandEvent);
wxDEFINE_EVENT(EVT_QUIT, wxCommandEvent);
wxDEFINE_EVENT(EVT_XYZZY, wxCommandEvent);
wxDEFINE_EVENT(EVT_XYZZYEVENT, wxCommandEvent);

BEGIN_EVENT_TABLE(xScheduleFrame,wxFrame)
    //(*EventTable(xScheduleFrame)
    //*)
    EVT_COMMAND(wxID_ANY, EVT_FRAMEMS, xScheduleFrame::RateNotification)
    EVT_COMMAND(wxID_ANY, EVT_STATUSMSG, xScheduleFrame::StatusMsgNotification)
    EVT_COMMAND(wxID_ANY, EVT_RUNACTION, xScheduleFrame::RunAction)
    EVT_COMMAND(wxID_ANY, EVT_CHANGESHOWFOLDER, xScheduleFrame::ChangeShowFolder)
    EVT_COMMAND(wxID_ANY, EVT_SCHEDULECHANGED, xScheduleFrame::ScheduleChange)
    EVT_COMMAND(wxID_ANY, EVT_SLOWFRAMEPROCESSING, xScheduleFrame::SlowFrameProcessing)
    EVT_COMMAND(wxID_ANY, EVT_SYNC, xScheduleFrame::Sync)
    EVT_COMMAND(wxID_ANY, EVT_DOCHECKSCHEDULE, xScheduleFrame::DoCheckSchedule)
    EVT_COMMAND(wxID_ANY, EVT_DOACTION, xScheduleFrame::DoAction)
    EVT_COMMAND(wxID_ANY, EVT_STOP, xScheduleFrame::DoStop)
    EVT_COMMAND(wxID_ANY, EVT_QUIT, xScheduleFrame::CloseByCommand)
    EVT_COMMAND(wxID_ANY, EVT_XYZZY, xScheduleFrame::DoXyzzy)
    EVT_COMMAND(wxID_ANY, EVT_XYZZYEVENT, xScheduleFrame::DoXyzzyEvent)
    END_EVENT_TABLE()

// Number of MS after a slow event to show the slow icon for
#define SLOW_FOR_MS 1500

xScheduleFrame::xScheduleFrame(wxWindow* parent, const std::string& showdir, const std::string& playlist, wxWindowID id)
{
    OutputManager::SetInteractive(false);
    __schedule = nullptr;
    _statusSetAt = wxDateTime::Now();
    _nowebicon = wxBitmap(no_web_icon_24);
    _webicon = wxBitmap(web_icon_24);
    _slowicon = wxBitmap(slow_32);

    //(*Initialize(xScheduleFrame)
    wxBoxSizer* BoxSizer1;
    wxBoxSizer* BoxSizer2;
    wxBoxSizer* BoxSizer3;
    wxBoxSizer* BoxSizer4;
    wxFlexGridSizer* FlexGridSizer10;
    wxFlexGridSizer* FlexGridSizer2;
    wxFlexGridSizer* FlexGridSizer3;
    wxFlexGridSizer* FlexGridSizer5;
    wxFlexGridSizer* FlexGridSizer7;
    wxFlexGridSizer* FlexGridSizer8;
    wxFlexGridSizer* FlexGridSizer9;
    wxMenu* Menu1;
    wxMenu* Menu2;
    wxMenuBar* MenuBar1;
    wxMenuItem* MenuItem1;
    wxMenuItem* MenuItem2;

    Create(parent, id, _("xSchedule"), wxDefaultPosition, wxDefaultSize, wxDEFAULT_FRAME_STYLE, _T("id"));
    SetClientSize(wxSize(696,233));
    FlexGridSizer1 = new wxFlexGridSizer(0, 1, 0, 0);
    FlexGridSizer1->AddGrowableCol(0);
    FlexGridSizer1->AddGrowableRow(2);
    Panel2 = new wxPanel(this, ID_PANEL2, wxDefaultPosition, wxDefaultSize, wxBORDER_RAISED|wxTAB_TRAVERSAL, _T("ID_PANEL2"));
    FlexGridSizer5 = new wxFlexGridSizer(0, 17, 0, 0);
    BitmapButton_Prior = new wxBitmapButton(Panel2, ID_BITMAPBUTTON12, wxNullBitmap, wxDefaultPosition, wxDLG_UNIT(Panel2,wxSize(16,16)), wxBU_AUTODRAW|wxBORDER_NONE, wxDefaultValidator, _T("ID_BITMAPBUTTON12"));
    BitmapButton_Prior->SetToolTip(_("Prior step"));
    FlexGridSizer5->Add(BitmapButton_Prior, 1, wxLEFT|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 10);
    BitmapButton_PlayPause = new wxBitmapButton(Panel2, ID_BITMAPBUTTON13, wxNullBitmap, wxDefaultPosition, wxDLG_UNIT(Panel2,wxSize(16,16)), wxBU_AUTODRAW|wxBORDER_NONE, wxDefaultValidator, _T("ID_BITMAPBUTTON13"));
    BitmapButton_PlayPause->SetToolTip(_("Play selected playlist"));
    FlexGridSizer5->Add(BitmapButton_PlayPause, 1, wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 10);
    BitmapButton_Stop = new wxBitmapButton(Panel2, ID_BITMAPBUTTON14, wxNullBitmap, wxDefaultPosition, wxDLG_UNIT(Panel2,wxSize(16,16)), wxBU_AUTODRAW|wxBORDER_NONE, wxDefaultValidator, _T("ID_BITMAPBUTTON14"));
    BitmapButton_Stop->SetToolTip(_("Stop"));
    FlexGridSizer5->Add(BitmapButton_Stop, 1, wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 10);
    BitmapButton_Next = new wxBitmapButton(Panel2, ID_BITMAPBUTTON15, wxNullBitmap, wxDefaultPosition, wxDLG_UNIT(Panel2,wxSize(16,16)), wxBU_AUTODRAW|wxBORDER_NONE, wxDefaultValidator, _T("ID_BITMAPBUTTON15"));
    BitmapButton_Next->SetToolTip(_("Next step"));
    FlexGridSizer5->Add(BitmapButton_Next, 1, wxRIGHT|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 10);
    BitmapButton_OutputToLights = new wxBitmapButton(Panel2, ID_BITMAPBUTTON1, wxNullBitmap, wxDefaultPosition, wxDLG_UNIT(Panel2,wxSize(16,16)), wxBU_AUTODRAW|wxBORDER_NONE, wxDefaultValidator, _T("ID_BITMAPBUTTON1"));
    FlexGridSizer5->Add(BitmapButton_OutputToLights, 1, wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    BitmapButton_Playing = new wxBitmapButton(Panel2, ID_BITMAPBUTTON3, wxNullBitmap, wxDefaultPosition, wxDLG_UNIT(Panel2,wxSize(16,16)), wxBU_AUTODRAW|wxBORDER_NONE, wxDefaultValidator, _T("ID_BITMAPBUTTON3"));
    FlexGridSizer5->Add(BitmapButton_Playing, 1, wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    BitmapButton_IsScheduled = new wxBitmapButton(Panel2, ID_BITMAPBUTTON6, wxNullBitmap, wxDefaultPosition, wxDLG_UNIT(Panel2,wxSize(16,16)), wxBU_AUTODRAW|wxBORDER_NONE, wxDefaultValidator, _T("ID_BITMAPBUTTON6"));
    FlexGridSizer5->Add(BitmapButton_IsScheduled, 1, wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    BitmapButton_Random = new wxBitmapButton(Panel2, ID_BITMAPBUTTON2, wxNullBitmap, wxDefaultPosition, wxDLG_UNIT(Panel2,wxSize(16,16)), wxBU_AUTODRAW|wxBORDER_NONE, wxDefaultValidator, _T("ID_BITMAPBUTTON2"));
    FlexGridSizer5->Add(BitmapButton_Random, 1, wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    BitmapButton_PLLoop = new wxBitmapButton(Panel2, ID_BITMAPBUTTON4, wxNullBitmap, wxDefaultPosition, wxDLG_UNIT(Panel2,wxSize(16,16)), wxBU_AUTODRAW|wxBORDER_NONE, wxDefaultValidator, _T("ID_BITMAPBUTTON4"));
    FlexGridSizer5->Add(BitmapButton_PLLoop, 1, wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    BitmapButton_StepLoop = new wxBitmapButton(Panel2, ID_BITMAPBUTTON5, wxNullBitmap, wxDefaultPosition, wxDLG_UNIT(Panel2,wxSize(16,16)), wxBU_AUTODRAW|wxBORDER_NONE, wxDefaultValidator, _T("ID_BITMAPBUTTON5"));
    FlexGridSizer5->Add(BitmapButton_StepLoop, 1, wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    BitmapButton_Unsaved = new wxBitmapButton(Panel2, ID_BITMAPBUTTON7, wxNullBitmap, wxDefaultPosition, wxDLG_UNIT(Panel2,wxSize(16,16)), wxBU_AUTODRAW|wxBORDER_NONE, wxDefaultValidator, _T("ID_BITMAPBUTTON7"));
    FlexGridSizer5->Add(BitmapButton_Unsaved, 1, wxRIGHT|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    BitmapButton_BrightnessDown = new wxBitmapButton(Panel2, ID_BITMAPBUTTON10, wxNullBitmap, wxDefaultPosition, wxDLG_UNIT(Panel2,wxSize(16,16)), wxBU_AUTODRAW|wxBORDER_NONE, wxDefaultValidator, _T("ID_BITMAPBUTTON10"));
    FlexGridSizer5->Add(BitmapButton_BrightnessDown, 1, wxTOP|wxBOTTOM|wxLEFT|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    Button_Brightness = new wxButton(Panel2, ID_BUTTON10, _("100%"), wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT, wxDefaultValidator, _T("ID_BUTTON10"));
    Button_Brightness->SetToolTip(_("Brightness. Click to switch the lights off, click again to restore"));
    FlexGridSizer5->Add(Button_Brightness, 1, wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    BitmapButton_BrightnessUp = new wxBitmapButton(Panel2, ID_BITMAPBUTTON11, wxNullBitmap, wxDefaultPosition, wxDLG_UNIT(Panel2,wxSize(16,16)), wxBU_AUTODRAW|wxBORDER_NONE, wxDefaultValidator, _T("ID_BITMAPBUTTON11"));
    FlexGridSizer5->Add(BitmapButton_BrightnessUp, 1, wxTOP|wxBOTTOM|wxRIGHT|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    BitmapButton_VolumeDown = new wxBitmapButton(Panel2, ID_BITMAPBUTTON8, wxNullBitmap, wxDefaultPosition, wxDLG_UNIT(Panel2,wxSize(16,16)), wxBU_AUTODRAW|wxBORDER_NONE, wxDefaultValidator, _T("ID_BITMAPBUTTON8"));
    FlexGridSizer5->Add(BitmapButton_VolumeDown, 1, wxTOP|wxBOTTOM|wxLEFT|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    Button_Volume = new wxButton(Panel2, ID_BUTTON11, _("100%"), wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT, wxDefaultValidator, _T("ID_BUTTON11"));
    Button_Volume->SetToolTip(_("Volume. Click to mute, click again to unmute"));
    FlexGridSizer5->Add(Button_Volume, 1, wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    BitmapButton_VolumeUp = new wxBitmapButton(Panel2, ID_BITMAPBUTTON9, wxNullBitmap, wxDefaultPosition, wxDLG_UNIT(Panel2,wxSize(16,16)), wxBU_AUTODRAW|wxBORDER_NONE, wxDefaultValidator, _T("ID_BITMAPBUTTON9"));
    FlexGridSizer5->Add(BitmapButton_VolumeUp, 1, wxTOP|wxBOTTOM|wxRIGHT|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    Panel2->SetSizer(FlexGridSizer5);
    FlexGridSizer1->Add(Panel2, 1, wxALL|wxEXPAND, 0);
    Panel_NowPlaying = new wxPanel(this, ID_PANEL9, wxDefaultPosition, wxDefaultSize, wxTAB_TRAVERSAL, _T("ID_PANEL9"));
    FlexGridSizer10 = new wxFlexGridSizer(0, 1, 0, 0);
    FlexGridSizer10->AddGrowableCol(0);
    BoxSizer3 = new wxBoxSizer(wxHORIZONTAL);
    StaticText_NowPlayingStep = new wxStaticText(Panel_NowPlaying, ID_STATICTEXT11, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxST_NO_AUTORESIZE|wxST_ELLIPSIZE_END, _T("ID_STATICTEXT11"));
    StaticText_NowPlayingStep->SetMinSize(wxSize(120,-1));
    BoxSizer3->Add(StaticText_NowPlayingStep, 1, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    StaticText_NowPlayingTime = new wxStaticText(Panel_NowPlaying, ID_STATICTEXT12, wxEmptyString, wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT12"));
    BoxSizer3->Add(StaticText_NowPlayingTime, 0, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    FlexGridSizer10->Add(BoxSizer3, 1, wxEXPAND, 0);
    Gauge_NowPlaying = new wxGauge(Panel_NowPlaying, ID_GAUGE1, 1000, wxDefaultPosition, wxDLG_UNIT(Panel_NowPlaying,wxSize(-1,6)), 0, wxDefaultValidator, _T("ID_GAUGE1"));
    FlexGridSizer10->Add(Gauge_NowPlaying, 1, wxLEFT|wxRIGHT|wxEXPAND, 5);
    StaticText_NowPlayingDetail = new wxStaticText(Panel_NowPlaying, ID_STATICTEXT13, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxST_NO_AUTORESIZE|wxST_ELLIPSIZE_END, _T("ID_STATICTEXT13"));
    StaticText_NowPlayingDetail->SetMinSize(wxSize(120,-1));
    FlexGridSizer10->Add(StaticText_NowPlayingDetail, 1, wxALL|wxEXPAND, 5);
    Panel_NowPlaying->SetSizer(FlexGridSizer10);
    FlexGridSizer1->Add(Panel_NowPlaying, 1, wxALL|wxEXPAND, 0);
    SplitterWindow1 = new wxSplitterWindow(this, ID_SPLITTERWINDOW1, wxDefaultPosition, wxDefaultSize, wxSP_3D, _T("ID_SPLITTERWINDOW1"));
    SplitterWindow1->SetMinimumPaneSize(10);
    SplitterWindow1->SetSashGravity(0.5);
    Panel3 = new wxPanel(SplitterWindow1, ID_PANEL3, wxDefaultPosition, wxDefaultSize, wxTAB_TRAVERSAL, _T("ID_PANEL3"));
    FlexGridSizer2 = new wxFlexGridSizer(0, 1, 0, 0);
    FlexGridSizer2->AddGrowableCol(0);
    FlexGridSizer2->AddGrowableRow(0);
    SplitterWindow2 = new wxSplitterWindow(Panel3, ID_SPLITTERWINDOW2, wxDefaultPosition, wxDefaultSize, wxSP_3D, _T("ID_SPLITTERWINDOW2"));
    SplitterWindow2->SetMinimumPaneSize(10);
    SplitterWindow2->SetSashGravity(1);
    Panel6 = new wxPanel(SplitterWindow2, ID_PANEL6, wxDefaultPosition, wxDefaultSize, wxTAB_TRAVERSAL, _T("ID_PANEL6"));
    FlexGridSizer7 = new wxFlexGridSizer(0, 1, 0, 0);
    FlexGridSizer7->AddGrowableCol(0);
    FlexGridSizer7->AddGrowableRow(1);
    SearchCtrl_TreeFilter = new wxSearchCtrl(Panel6, ID_SEARCHCTRL1, wxEmptyString, wxDefaultPosition, wxDefaultSize, 0);
    SearchCtrl_TreeFilter->SetDescriptiveText(_("Filter playlists and schedules"));
    SearchCtrl_TreeFilter->ShowCancelButton(true);
    FlexGridSizer7->Add(SearchCtrl_TreeFilter, 0, wxLEFT|wxRIGHT|wxTOP|wxEXPAND, 5);
    TreeCtrl_PlayListsSchedules = new wxTreeCtrl(Panel6, ID_TREECTRL1, wxDefaultPosition, wxDefaultSize, wxTR_DEFAULT_STYLE, wxDefaultValidator, _T("ID_TREECTRL1"));
    TreeCtrl_PlayListsSchedules->SetMinSize(wxDLG_UNIT(Panel6,wxSize(170,28)));
    FlexGridSizer7->Add(TreeCtrl_PlayListsSchedules, 1, wxALL|wxEXPAND|wxFIXED_MINSIZE, 5);
    BoxSizer1 = new wxBoxSizer(wxHORIZONTAL);
    Button_Add = new wxButton(Panel6, ID_BUTTON1, _("Add"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_BUTTON1"));
    BoxSizer1->Add(Button_Add, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    Button_Edit = new wxButton(Panel6, ID_BUTTON2, _("Edit"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_BUTTON2"));
    BoxSizer1->Add(Button_Edit, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    Button_Clone = new wxButton(Panel6, ID_BUTTON5, _("Clone"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_BUTTON5"));
    BoxSizer1->Add(Button_Clone, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    Button_Delete = new wxButton(Panel6, ID_BUTTON3, _("Delete"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_BUTTON3"));
    BoxSizer1->Add(Button_Delete, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    Button_Schedule = new wxButton(Panel6, ID_BUTTON4, _("Schedule"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_BUTTON4"));
    BoxSizer1->Add(Button_Schedule, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    FlexGridSizer7->Add(BoxSizer1, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    Panel6->SetSizer(FlexGridSizer7);
    Panel7 = new wxPanel(SplitterWindow2, ID_PANEL7, wxDefaultPosition, wxDefaultSize, wxTAB_TRAVERSAL, _T("ID_PANEL7"));
    FlexGridSizer8 = new wxFlexGridSizer(0, 1, 0, 0);
    FlexGridSizer8->AddGrowableCol(0);
    FlexGridSizer8->AddGrowableRow(0);
    ListView_Ping = new wxListView(Panel7, ID_LISTVIEW2, wxDefaultPosition, wxDefaultSize, wxLC_REPORT|wxLC_SINGLE_SEL|wxLC_NO_SORT_HEADER|wxVSCROLL, wxDefaultValidator, _T("ID_LISTVIEW2"));
    ListView_Ping->SetMinSize(wxDLG_UNIT(Panel7,wxSize(60,24)));
    FlexGridSizer8->Add(ListView_Ping, 1, wxALL|wxEXPAND, 5);
    Panel7->SetSizer(FlexGridSizer8);
    SplitterWindow2->SplitHorizontally(Panel6, Panel7);
    FlexGridSizer2->Add(SplitterWindow2, 1, wxALL|wxEXPAND, 5);
    Panel3->SetSizer(FlexGridSizer2);
    Panel5 = new wxPanel(SplitterWindow1, ID_PANEL5, wxDefaultPosition, wxDefaultSize, wxTAB_TRAVERSAL, _T("ID_PANEL5"));
    FlexGridSizer3 = new wxFlexGridSizer(0, 1, 0, 0);
    FlexGridSizer3->AddGrowableCol(0);
    FlexGridSizer3->AddGrowableRow(0);
    Notebook_Running = new wxNotebook(Panel5, ID_NOTEBOOK1, wxDefaultPosition, wxDefaultSize, 0, _T("ID_NOTEBOOK1"));
    ListView_Running = new wxListView(Notebook_Running, ID_LISTVIEW1, wxDefaultPosition, wxDefaultSize, wxLC_REPORT|wxLC_SINGLE_SEL|wxLC_NO_SORT_HEADER, wxDefaultValidator, _T("ID_LISTVIEW1"));
    ListView_Running->SetMinSize(wxDLG_UNIT(Notebook_Running,wxSize(170,40)));
    ListView_Upcoming = new wxListView(Notebook_Running, ID_LISTVIEW3, wxDefaultPosition, wxDefaultSize, wxLC_REPORT|wxLC_SINGLE_SEL|wxLC_NO_SORT_HEADER, wxDefaultValidator, _T("ID_LISTVIEW3"));
    Panel_Calendar = new wxPanel(Notebook_Running, ID_PANEL8, wxDefaultPosition, wxDefaultSize, wxTAB_TRAVERSAL, _T("ID_PANEL8"));
    FlexGridSizer9 = new wxFlexGridSizer(0, 1, 0, 0);
    FlexGridSizer9->AddGrowableCol(0);
    FlexGridSizer9->AddGrowableRow(2);
    BoxSizer2 = new wxBoxSizer(wxHORIZONTAL);
    Button_CalendarPrevious = new wxButton(Panel_Calendar, ID_BUTTON6, _("<"), wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT, wxDefaultValidator, _T("ID_BUTTON6"));
    Button_CalendarPrevious->SetToolTip(_("Previous month (Page Up)"));
    BoxSizer2->Add(Button_CalendarPrevious, 0, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    Button_CalendarNext = new wxButton(Panel_Calendar, ID_BUTTON7, _(">"), wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT, wxDefaultValidator, _T("ID_BUTTON7"));
    Button_CalendarNext->SetToolTip(_("Next month (Page Down)"));
    BoxSizer2->Add(Button_CalendarNext, 0, wxTOP|wxBOTTOM|wxRIGHT|wxALIGN_CENTER_VERTICAL, 5);
    Button_CalendarToday = new wxButton(Panel_Calendar, ID_BUTTON8, _("Today"), wxDefaultPosition, wxDefaultSize, wxBU_EXACTFIT, wxDefaultValidator, _T("ID_BUTTON8"));
    BoxSizer2->Add(Button_CalendarToday, 0, wxTOP|wxBOTTOM|wxRIGHT|wxALIGN_CENTER_VERTICAL, 5);
    StaticText_CalendarMonth = new wxStaticText(Panel_Calendar, ID_STATICTEXT9, _("Month"), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT9"));
    BoxSizer2->Add(StaticText_CalendarMonth, 1, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    FlexGridSizer9->Add(BoxSizer2, 1, wxEXPAND, 0);
    BoxSizer4 = new wxBoxSizer(wxHORIZONTAL);
    CheckBox_CalendarInactive = new wxCheckBox(Panel_Calendar, ID_CHECKBOX1, _("Show inactive"), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_CHECKBOX1"));
    CheckBox_CalendarInactive->SetValue(false);
    CheckBox_CalendarInactive->SetToolTip(_("Also show disabled schedules"));
    BoxSizer4->Add(CheckBox_CalendarInactive, 1, wxALL|wxALIGN_CENTER_VERTICAL, 5);
    Button_CalendarCheck = new wxButton(Panel_Calendar, ID_BUTTON9, _("Check Season..."), wxDefaultPosition, wxDefaultSize, 0, wxDefaultValidator, _T("ID_BUTTON9"));
    Button_CalendarCheck->SetToolTip(_("Check a range of nights for nights without a show, clashes, skipped nights and song timing"));
    BoxSizer4->Add(Button_CalendarCheck, 0, wxTOP|wxBOTTOM|wxRIGHT|wxALIGN_CENTER_VERTICAL, 5);
    FlexGridSizer9->Add(BoxSizer4, 1, wxEXPAND, 0);
    Calendar_Month = new CalendarMonthCtrl(Panel_Calendar,ID_CUSTOM3,wxDefaultPosition,wxDefaultSize,0,wxDefaultValidator,_T("ID_CUSTOM3"));
    Calendar_Month->SetMinSize(wxDLG_UNIT(Panel_Calendar,wxSize(160,90)));
    FlexGridSizer9->Add(Calendar_Month, 1, wxLEFT|wxRIGHT|wxEXPAND, 5);
    StaticText_CalendarNight = new wxStaticText(Panel_Calendar, ID_STATICTEXT10, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxST_NO_AUTORESIZE|wxST_ELLIPSIZE_END, _T("ID_STATICTEXT10"));
    FlexGridSizer9->Add(StaticText_CalendarNight, 1, wxALL|wxEXPAND, 5);
    Panel_Calendar->SetSizer(FlexGridSizer9);
    Notebook_Running->AddPage(ListView_Running, _("Running playlist"), true);
    Notebook_Running->AddPage(ListView_Upcoming, _("Upcoming"), false);
    Notebook_Running->AddPage(Panel_Calendar, _("Calendar"), false);
    FlexGridSizer3->Add(Notebook_Running, 1, wxALL|wxEXPAND, 5);
    Panel5->SetSizer(FlexGridSizer3);
    SplitterWindow1->SplitVertically(Panel3, Panel5);
    FlexGridSizer1->Add(SplitterWindow1, 1, wxALL|wxEXPAND, 0);
    ScrolledWindow_Buttons = new wxScrolledWindow(this, ID_SCROLLEDWINDOW1, wxDefaultPosition, wxDefaultSize, wxVSCROLL|wxTAB_TRAVERSAL, _T("ID_SCROLLEDWINDOW1"));
    FlexGridSizer4 = new wxFlexGridSizer(0, 0, 0, 0);
    ScrolledWindow_Buttons->SetSizer(FlexGridSizer4);
    FlexGridSizer1->Add(ScrolledWindow_Buttons, 1, wxALL|wxEXPAND, 0);
    Panel4 = new wxPanel(this, ID_PANEL4, wxDefaultPosition, wxDefaultSize, wxBORDER_RAISED|wxTAB_TRAVERSAL, _T("ID_PANEL4"));
    FlexGridSizer6 = new wxFlexGridSizer(0, 10, 0, 0);
    FlexGridSizer6->AddGrowableCol(0);
    StaticText_ShowDir = new wxStaticText(Panel4, ID_STATICTEXT1, wxEmptyString, wxDefaultPosition, wxDefaultSize, wxST_NO_AUTORESIZE|wxST_ELLIPSIZE_MIDDLE, _T("ID_STATICTEXT1"));
    StaticText_ShowDir->SetMinSize(wxSize(120,-1));
    FlexGridSizer6->Add(StaticText_ShowDir, 1, wxALL|wxEXPAND, 5);
    StaticText_IP = new wxStaticText(Panel4, ID_STATICTEXT3, wxEmptyString, wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT3"));
    FlexGridSizer6->Add(StaticText_IP, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    StaticText_RemoteWarning = new wxStaticText(Panel4, ID_STATICTEXT6, wxEmptyString, wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT6"));
    FlexGridSizer6->Add(StaticText_RemoteWarning, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    StaticText_PacketsPerSec = new wxStaticText(Panel4, ID_STATICTEXT4, _("Packets/Sec: 0          "), wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT4"));
    FlexGridSizer6->Add(StaticText_PacketsPerSec, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    StaticText3 = new wxStaticText(Panel4, ID_STATICTEXT8, wxEmptyString, wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT8"));
    FlexGridSizer6->Add(StaticText3, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    StaticText_SyncTime = new wxStaticText(Panel4, ID_STATICTEXT5, wxEmptyString, wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT5"));
    FlexGridSizer6->Add(StaticText_SyncTime, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    StaticText_SequenceTime = new wxStaticText(Panel4, ID_STATICTEXT7, wxEmptyString, wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT7"));
    FlexGridSizer6->Add(StaticText_SequenceTime, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    StaticText_Time = new wxStaticText(Panel4, ID_STATICTEXT2, wxEmptyString, wxDefaultPosition, wxDefaultSize, 0, _T("ID_STATICTEXT2"));
    FlexGridSizer6->Add(StaticText_Time, 1, wxALL|wxALIGN_RIGHT|wxALIGN_CENTER_VERTICAL, 5);
    StaticBitmap_Slow = new wxStaticBitmap(Panel4, ID_STATICBITMAP2, wxNullBitmap, wxDefaultPosition, wxSize(24,24), 0, _T("ID_STATICBITMAP2"));
    FlexGridSizer6->Add(StaticBitmap_Slow, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    StaticBitmap_WebIcon = new wxStaticBitmap(Panel4, ID_STATICBITMAP1, wxNullBitmap, wxDefaultPosition, wxSize(24,24), 0, _T("ID_STATICBITMAP1"));
    FlexGridSizer6->Add(StaticBitmap_WebIcon, 1, wxALL|wxALIGN_CENTER_HORIZONTAL|wxALIGN_CENTER_VERTICAL, 5);
    Panel4->SetSizer(FlexGridSizer6);
    FlexGridSizer1->Add(Panel4, 1, wxALL|wxEXPAND, 0);
    SetSizer(FlexGridSizer1);
    MenuBar1 = new wxMenuBar();
    Menu1 = new wxMenu();
    MenuItem_ShowFolder = new wxMenuItem(Menu1, ID_MNU_SHOWFOLDER, _("Select Show &Folder"), wxEmptyString, wxITEM_NORMAL);
    Menu1->Append(MenuItem_ShowFolder);
    MenuItem_UsexLightsFolder = new wxMenuItem(Menu1, ID_MNU_USEXLIGHTSFOLDER, _("Switch to xLights Folder"), _("Switch to xLights Show Folder"), wxITEM_NORMAL);
    Menu1->Append(MenuItem_UsexLightsFolder);
    MenuItem_Save = new wxMenuItem(Menu1, ID_MNU_SAVE, _("&Save"), wxEmptyString, wxITEM_NORMAL);
    Menu1->Append(MenuItem_Save);
    MenuItem_RestoreBackup = new wxMenuItem(Menu1, ID_MNU_RESTOREBACKUP, _("Restore from &Backup..."), _("Put the show back as it was before an earlier save"), wxITEM_NORMAL);
    Menu1->Append(MenuItem_RestoreBackup);
    MenuItem1 = new wxMenuItem(Menu1, idMenuQuit, _("Quit\tAlt-F4"), _("Quit the application"), wxITEM_NORMAL);
    Menu1->Append(MenuItem1);
    MenuBar1->Append(Menu1, _("&File"));
    Menu5 = new wxMenu();
    MenuItem_AddPlayList = new wxMenuItem(Menu5, ID_MNU_MNUADDPLAYLIST, _("&Add Playlist"), wxEmptyString, wxITEM_NORMAL);
    Menu5->Append(MenuItem_AddPlayList);
    Menu_OutputProcessing = new wxMenuItem(Menu5, ID_MENUITEM1, _("&Output Processing"), wxEmptyString, wxITEM_NORMAL);
    Menu5->Append(Menu_OutputProcessing);
    MenuItem_BackgroundPlaylist = new wxMenuItem(Menu5, ID_MNU_BACKGROUND, _("&Background Playlist"), wxEmptyString, wxITEM_CHECK);
    Menu5->Append(MenuItem_BackgroundPlaylist);
    MenuItem_Matrices = new wxMenuItem(Menu5, ID_MNU_MATRICES, _("&Matrices"), wxEmptyString, wxITEM_NORMAL);
    Menu5->Append(MenuItem_Matrices);
    MenuItem_VirtualMatrices = new wxMenuItem(Menu5, ID_MNU_VIRTUALMATRICES, _("&Virtual Matrices"), wxEmptyString, wxITEM_NORMAL);
    Menu5->Append(MenuItem_VirtualMatrices);
    MenuItem_EditEvents = new wxMenuItem(Menu5, ID_MNU_EDITEVENTS, _("&Events"), wxEmptyString, wxITEM_NORMAL);
    Menu5->Append(MenuItem_EditEvents);
    MenuItem_Options = new wxMenuItem(Menu5, ID_MNU_OPTIONS, _("&Options"), wxEmptyString, wxITEM_NORMAL);
    Menu5->Append(MenuItem_Options);
    MenuBar1->Append(Menu5, _("&Edit"));
    ToolsMenu = new wxMenu();
    MenuItem_ViewLog = new wxMenuItem(ToolsMenu, ID_MNU_VIEW_LOG, _("&View Log"), wxEmptyString, wxITEM_NORMAL);
    ToolsMenu->Append(MenuItem_ViewLog);
    MenuItem_CheckSchedule = new wxMenuItem(ToolsMenu, ID_MNU_CHECK_SCHEDULE, _("&Check Schedule"), wxEmptyString, wxITEM_NORMAL);
    ToolsMenu->Append(MenuItem_CheckSchedule);
    MenuItem_WebInterface = new wxMenuItem(ToolsMenu, ID_MNU_WEBINTERFACE, _("&Web Interface"), wxEmptyString, wxITEM_NORMAL);
    ToolsMenu->Append(MenuItem_WebInterface);
    MenuItem_ImportxLights = new wxMenuItem(ToolsMenu, ID_MNU_IMPORT, _("Import xLights Playlist"), wxEmptyString, wxITEM_NORMAL);
    ToolsMenu->Append(MenuItem_ImportxLights);
    MenuItem_ResetWindowLocations = new wxMenuItem(ToolsMenu, ID_MNU_RESETWINDOWS, _("Reset Window Locations"), wxEmptyString, wxITEM_NORMAL);
    ToolsMenu->Append(MenuItem_ResetWindowLocations);
    MenuItem_Crash = new wxMenuItem(ToolsMenu, ID_MNU_CRASH, _("Crash"), _("Crash xSchedule"), wxITEM_NORMAL);
    ToolsMenu->Append(MenuItem_Crash);
    MenuBar1->Append(ToolsMenu, _("&Tools"));
    Menu4 = new wxMenu();
    MenuItem_ModeTest = new wxMenuItem(Menu4, ID_MNU_TEST, _("Test"), wxEmptyString, wxITEM_CHECK);
    Menu4->Append(MenuItem_ModeTest);
    MenuItem3 = new wxMenu();
    MenuItem_ModeFPPBroadcastMaster = new wxMenuItem(MenuItem3, ID_MNU_FPP_BROADCASTMASTER, _("FPP Broadcast"), wxEmptyString, wxITEM_CHECK);
    MenuItem3->Append(MenuItem_ModeFPPBroadcastMaster);
    MenuItem_ModeFPPMulticastMaster = new wxMenuItem(MenuItem3, ID_MNU_FPP_MULTICAST, _("FPP Multicast (Preferred)"), wxEmptyString, wxITEM_CHECK);
    MenuItem3->Append(MenuItem_ModeFPPMulticastMaster);
    MenuItem_ModeFPPUnicastMaster = new wxMenuItem(MenuItem3, ID_MNU_FPP_UNICASTMASTER, _("FPP Unicast"), wxEmptyString, wxITEM_CHECK);
    MenuItem3->Append(MenuItem_ModeFPPUnicastMaster);
    MenuItem_ModeFPPUnicastCSVMaster = new wxMenuItem(MenuItem3, ID_MNU_FPP_UNICASTCSVMASTER, _("FPP Unicast CSV"), wxEmptyString, wxITEM_CHECK);
    MenuItem3->Append(MenuItem_ModeFPPUnicastCSVMaster);
    MenuItem_ModeArtNetMaster = new wxMenuItem(MenuItem3, IDM_MNU_ARTNETMASTER, _("ARTNet Timecode"), wxEmptyString, wxITEM_CHECK);
    MenuItem3->Append(MenuItem_ModeArtNetMaster);
    MenuItem_ModeOSCMaster = new wxMenuItem(MenuItem3, ID_MNU_OSCMASTER, _("OSC"), wxEmptyString, wxITEM_CHECK);
    MenuItem3->Append(MenuItem_ModeOSCMaster);
    MenuItem_ModeMIDIMaster = new wxMenuItem(MenuItem3, MNU_MIDITIMECODE_MASTER, _("MIDI Timecode"), wxEmptyString, wxITEM_CHECK);
    MenuItem3->Append(MenuItem_ModeMIDIMaster);
    Menu4->Append(ID_MNU_MASTER, _("Master"), MenuItem3, wxEmptyString);
    Menu6 = new wxMenu();
    MenuItem_ModeRemoteDisabled = new wxMenuItem(Menu6, ID_MNU_MODENORMAL, _("Disabled"), wxEmptyString, wxITEM_RADIO);
    Menu6->Append(MenuItem_ModeRemoteDisabled);
    MenuItem_ModeFPPRemote = new wxMenuItem(Menu6, ID_MNU_FPPREMOTE, _("FPP"), wxEmptyString, wxITEM_RADIO);
    Menu6->Append(MenuItem_ModeFPPRemote);
    MenuItem_ModeFPPCSVRemote = new wxMenuItem(Menu6, ID_MNU_FPPCSVREMOTE, _("FPP CSV"), wxEmptyString, wxITEM_RADIO);
    Menu6->Append(MenuItem_ModeFPPCSVRemote);
    MenuItem_ModeArtNetSlave = new wxMenuItem(Menu6, ID_MNU_ARTNETTIMECODESLAVE, _("ARTNet Timecode"), wxEmptyString, wxITEM_RADIO);
    Menu6->Append(MenuItem_ModeArtNetSlave);
    MenuItem_ModeOSCRemote = new wxMenuItem(Menu6, ID_MNU_OSCREMOTE, _("OSC"), wxEmptyString, wxITEM_RADIO);
    Menu6->Append(MenuItem_ModeOSCRemote);
    MenuItem_ModeMIDISlave = new wxMenuItem(Menu6, MNU_MIDITIMECODEREMOTE, _("MIDI Timecode"), wxEmptyString, wxITEM_RADIO);
    Menu6->Append(MenuItem_ModeMIDISlave);
    MenuItem_SMPTE = new wxMenuItem(Menu6, ID_MNU_SMPTE, _("SMPTE LTC"), wxEmptyString, wxITEM_RADIO);
    Menu6->Append(MenuItem_SMPTE);
    MenuItem_RemoteLatency = new wxMenuItem(Menu6, ID_MNU_REMOTECONFIGURE, _("Configure"), wxEmptyString, wxITEM_NORMAL);
    Menu6->Append(MenuItem_RemoteLatency);
    Menu4->Append(ID_MNU_REMOTE, _("Remote"), Menu6, wxEmptyString);
    MenuItem_EditFPPRemotes = new wxMenuItem(Menu4, ID_MNU_EDITFPPREMOTE, _("Configure FPP Remotes"), _("Edit remotes to unicast sync packets to"), wxITEM_NORMAL);
    Menu4->Append(MenuItem_EditFPPRemotes);
    MenuItem_ConfigureOSC = new wxMenuItem(Menu4, ID_MNU_OSCOPTION, _("Configure OSC"), wxEmptyString, wxITEM_NORMAL);
    Menu4->Append(MenuItem_ConfigureOSC);
    MenuItem5MenuItem_ConfigureMIDITimecode = new wxMenuItem(Menu4, MNU_CONFIGUREMIDITIMECODE, _("Configure MIDI Timecode"), wxEmptyString, wxITEM_NORMAL);
    Menu4->Append(MenuItem5MenuItem_ConfigureMIDITimecode);
    MenuItem_ConfigureTest = new wxMenuItem(Menu4, ID_MNU_CONFIGURE_TEST, _("Configure Test"), wxEmptyString, wxITEM_NORMAL);
    Menu4->Append(MenuItem_ConfigureTest);
    MenuBar1->Append(Menu4, _("&Modes"));
    Menu_Plugins = new wxMenu();
    MenuBar1->Append(Menu_Plugins, _("Plugins"));
    Menu2 = new wxMenu();
    MenuItem2 = new wxMenuItem(Menu2, idMenuAbout, _("About\tF1"), _("Show info about this application"), wxITEM_NORMAL);
    Menu2->Append(MenuItem2);
    MenuItem_Download = new wxMenuItem(Menu2, ID_MNU_DOWNLOAD, _("Download"), wxEmptyString, wxITEM_NORMAL);
    Menu2->Append(MenuItem_Download);
    MenuItem_Donate = new wxMenuItem(Menu2, ID_MNU_DONATE, _("Donate"), _("Donate to the xLights project."), wxITEM_NORMAL);
    Menu2->Append(MenuItem_Donate);
    MenuItem_Update = new wxMenuItem(Menu2, ID_MNU_UPDATE, _("Check for Updates"), _("Check for newer xSchedule updates"), wxITEM_NORMAL);
    Menu2->Append(MenuItem_Update);
    MenuBar1->Append(Menu2, _("Help"));
    SetMenuBar(MenuBar1);
    StatusBar1 = new wxStatusBar(this, ID_STATUSBAR1, 0, _T("ID_STATUSBAR1"));
    int __wxStatusBarWidths_1[1] = { -1 };
    int __wxStatusBarStyles_1[1] = { wxSB_NORMAL };
    StatusBar1->SetFieldsCount(1,__wxStatusBarWidths_1);
    StatusBar1->SetStatusStyles(1,__wxStatusBarStyles_1);
    SetStatusBar(StatusBar1);
    DirDialog1 = new wxDirDialog(this, _("Select show folder ..."), wxEmptyString, wxDD_DEFAULT_STYLE, wxDefaultPosition, wxDefaultSize, _T("wxDirDialog"));
    _timer.SetOwner(this, ID_TIMER1);
    _timer.Start(500000, false);
    _timerSchedule.SetOwner(this, ID_TIMER2);
    _timerSchedule.Start(50000, false);
    FileDialog1 = new wxFileDialog(this, _("Select file"), wxEmptyString, _("xlights_schedule.xml"), _("xlights_schedule.xml"), wxFD_DEFAULT_STYLE|wxFD_OPEN|wxFD_FILE_MUST_EXIST, wxDefaultPosition, wxDefaultSize, _T("wxFileDialog"));
    Layout();

    Connect(ID_BITMAPBUTTON12, wxEVT_COMMAND_BUTTON_CLICKED, (wxObjectEventFunction)&xScheduleFrame::OnBitmapButton_PriorClick);
    Connect(ID_BITMAPBUTTON13, wxEVT_COMMAND_BUTTON_CLICKED, (wxObjectEventFunction)&xScheduleFrame::OnBitmapButton_PlayPauseClick);
    Connect(ID_BITMAPBUTTON14, wxEVT_COMMAND_BUTTON_CLICKED, (wxObjectEventFunction)&xScheduleFrame::OnBitmapButton_StopClick);
    Connect(ID_BITMAPBUTTON15, wxEVT_COMMAND_BUTTON_CLICKED, (wxObjectEventFunction)&xScheduleFrame::OnBitmapButton_NextClick);
    Connect(ID_BITMAPBUTTON1, wxEVT_COMMAND_BUTTON_CLICKED, (wxObjectEventFunction)&xScheduleFrame::OnBitmapButton_OutputToLightsClick);
    Connect(ID_BITMAPBUTTON3, wxEVT_COMMAND_BUTTON_CLICKED, (wxObjectEventFunction)&xScheduleFrame::OnBitmapButton_PlayingClick);
    Connect(ID_BITMAPBUTTON6, wxEVT_COMMAND_BUTTON_CLICKED, (wxObjectEventFunction)&xScheduleFrame::OnBitmapButton_IsScheduledClick);
    Connect(ID_BITMAPBUTTON2, wxEVT_COMMAND_BUTTON_CLICKED, (wxObjectEventFunction)&xScheduleFrame::OnBitmapButton_RandomClick);
    Connect(ID_BITMAPBUTTON4, wxEVT_COMMAND_BUTTON_CLICKED, (wxObjectEventFunction)&xScheduleFrame::OnBitmapButton_PLLoopClick);
    Connect(ID_BITMAPBUTTON5, wxEVT_COMMAND_BUTTON_CLICKED, (wxObjectEventFunction)&xScheduleFrame::OnBitmapButton_StepLoopClick);
    Connect(ID_BITMAPBUTTON7, wxEVT_COMMAND_BUTTON_CLICKED, (wxObjectEventFunction)&xScheduleFrame::OnBitmapButton_UnsavedClick);
    Connect(ID_BITMAPBUTTON10, wxEVT_COMMAND_BUTTON_CLICKED, (wxObjectEventFunction)&xScheduleFrame::OnBitmapButton_BrightnessDownClick);
    Connect(ID_BUTTON10, wxEVT_COMMAND_BUTTON_CLICKED, (wxObjectEventFunction)&xScheduleFrame::OnButton_BrightnessClick);
    Connect(ID_BITMAPBUTTON11, wxEVT_COMMAND_BUTTON_CLICKED, (wxObjectEventFunction)&xScheduleFrame::OnBitmapButton_BrightnessUpClick);
    Connect(ID_BITMAPBUTTON8, wxEVT_COMMAND_BUTTON_CLICKED, (wxObjectEventFunction)&xScheduleFrame::OnBitmapButton_VolumeDownClick);
    Connect(ID_BUTTON11, wxEVT_COMMAND_BUTTON_CLICKED, (wxObjectEventFunction)&xScheduleFrame::OnButton_VolumeClick);
    Connect(ID_BITMAPBUTTON9, wxEVT_COMMAND_BUTTON_CLICKED, (wxObjectEventFunction)&xScheduleFrame::OnBitmapButton_VolumeUpClick);
    Connect(ID_SEARCHCTRL1, wxEVT_COMMAND_TEXT_UPDATED, (wxObjectEventFunction)&xScheduleFrame::OnSearchCtrl_TreeFilterText);
    Connect(ID_SEARCHCTRL1, wxEVT_COMMAND_SEARCHCTRL_CANCEL_BTN, (wxObjectEventFunction)&xScheduleFrame::OnSearchCtrl_TreeFilterCancel);
    Connect(ID_TREECTRL1, wxEVT_COMMAND_TREE_ITEM_ACTIVATED, (wxObjectEventFunction)&xScheduleFrame::OnTreeCtrl_PlayListsSchedulesItemActivated);
    Connect(ID_TREECTRL1, wxEVT_COMMAND_TREE_SEL_CHANGED, (wxObjectEventFunction)&xScheduleFrame::OnTreeCtrl_PlayListsSchedulesSelectionChanged);
    Connect(ID_TREECTRL1, wxEVT_COMMAND_TREE_KEY_DOWN, (wxObjectEventFunction)&xScheduleFrame::OnTreeCtrl_PlayListsSchedulesKeyDown);
    Connect(ID_TREECTRL1, wxEVT_COMMAND_TREE_ITEM_MENU, (wxObjectEventFunction)&xScheduleFrame::OnTreeCtrl_PlayListsSchedulesItemMenu);
    Connect(ID_BUTTON1, wxEVT_COMMAND_BUTTON_CLICKED, (wxObjectEventFunction)&xScheduleFrame::OnButton_AddClick);
    Connect(ID_BUTTON2, wxEVT_COMMAND_BUTTON_CLICKED, (wxObjectEventFunction)&xScheduleFrame::OnButton_EditClick);
    Connect(ID_BUTTON5, wxEVT_COMMAND_BUTTON_CLICKED, (wxObjectEventFunction)&xScheduleFrame::OnButton_CloneClick);
    Connect(ID_BUTTON3, wxEVT_COMMAND_BUTTON_CLICKED, (wxObjectEventFunction)&xScheduleFrame::OnButton_DeleteClick);
    Connect(ID_BUTTON4, wxEVT_COMMAND_BUTTON_CLICKED, (wxObjectEventFunction)&xScheduleFrame::OnButton_ScheduleClick);
    Connect(ID_LISTVIEW2, wxEVT_COMMAND_LIST_ITEM_ACTIVATED, (wxObjectEventFunction)&xScheduleFrame::OnListView_PingItemActivated);
    Connect(ID_LISTVIEW2, wxEVT_COMMAND_LIST_ITEM_RIGHT_CLICK, (wxObjectEventFunction)&xScheduleFrame::OnListView_PingItemRClick);
    Connect(ID_LISTVIEW1, wxEVT_COMMAND_LIST_ITEM_ACTIVATED, (wxObjectEventFunction)&xScheduleFrame::OnListView_RunningItemActivated);
    Connect(ID_BUTTON6, wxEVT_COMMAND_BUTTON_CLICKED, (wxObjectEventFunction)&xScheduleFrame::OnButton_CalendarPreviousClick);
    Connect(ID_BUTTON7, wxEVT_COMMAND_BUTTON_CLICKED, (wxObjectEventFunction)&xScheduleFrame::OnButton_CalendarNextClick);
    Connect(ID_BUTTON8, wxEVT_COMMAND_BUTTON_CLICKED, (wxObjectEventFunction)&xScheduleFrame::OnButton_CalendarTodayClick);
    Connect(ID_CHECKBOX1, wxEVT_COMMAND_CHECKBOX_CLICKED, (wxObjectEventFunction)&xScheduleFrame::OnCheckBox_CalendarInactiveClick);
    Connect(ID_BUTTON9, wxEVT_COMMAND_BUTTON_CLICKED, (wxObjectEventFunction)&xScheduleFrame::OnButton_CalendarCheckClick);
    Connect(ID_NOTEBOOK1, wxEVT_COMMAND_NOTEBOOK_PAGE_CHANGED, (wxObjectEventFunction)&xScheduleFrame::OnNotebook_RunningPageChanged);
    Connect(ID_MNU_SHOWFOLDER, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_ShowFolderSelected);
    Connect(ID_MNU_USEXLIGHTSFOLDER, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_UsexLightsFolderSelected);
    Connect(ID_MNU_SAVE, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_SaveSelected);
    Connect(ID_MNU_RESTOREBACKUP, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_RestoreBackupSelected);
    Connect(idMenuQuit, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnQuit);
    Connect(ID_MNU_MNUADDPLAYLIST, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_AddPlayListSelected);
    Connect(ID_MENUITEM1, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenu_OutputProcessingSelected);
    Connect(ID_MNU_BACKGROUND, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_BackgroundPlaylistSelected);
    Connect(ID_MNU_MATRICES, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_MatricesSelected);
    Connect(ID_MNU_VIRTUALMATRICES, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_VirtualMatricesSelected);
    Connect(ID_MNU_EDITEVENTS, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_EditEventsSelected);
    Connect(ID_MNU_OPTIONS, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_OptionsSelected);
    Connect(ID_MNU_VIEW_LOG, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_ViewLogSelected);
    Connect(ID_MNU_CHECK_SCHEDULE, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_CheckScheduleSelected);
    Connect(ID_MNU_WEBINTERFACE, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_WebInterfaceSelected);
    Connect(ID_MNU_IMPORT, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_ImportxLightsSelected);
    Connect(ID_MNU_RESETWINDOWS, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_ResetWindowLocationsSelected);
    Connect(ID_MNU_CRASH, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_CrashSelected);
    Connect(ID_MNU_TEST, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_TestSelected);
    Connect(ID_MNU_FPP_BROADCASTMASTER, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_FPPMasterSelected);
    Connect(ID_MNU_FPP_MULTICAST, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_ModeFPPMulticastMasterSelected);
    Connect(ID_MNU_FPP_UNICASTMASTER, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_ModeFPPUnicastMasterSelected);
    Connect(ID_MNU_FPP_UNICASTCSVMASTER, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_ModeFPPUnicastCSVMasterSelected);
    Connect(IDM_MNU_ARTNETMASTER, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_ARTNetTimeCodeMasterSelected);
    Connect(ID_MNU_OSCMASTER, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_OSCMasterSelected);
    Connect(MNU_MIDITIMECODE_MASTER, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_MIDITimeCodeMasterSelected);
    Connect(ID_MNU_MODENORMAL, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_StandaloneSelected);
    Connect(ID_MNU_FPPREMOTE, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_FPPRemoteSelected);
    Connect(ID_MNU_FPPCSVREMOTE, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_ModeFPPCSVRemoteSelected);
    Connect(ID_MNU_ARTNETTIMECODESLAVE, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_ARTNetTimeCodeSlaveSelected);
    Connect(ID_MNU_OSCREMOTE, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_OSCRemoteSelected);
    Connect(MNU_MIDITIMECODEREMOTE, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_MIDITimeCodeSlaveSelected);
    Connect(ID_MNU_SMPTE, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_SMPTESelected);
    Connect(ID_MNU_REMOTECONFIGURE, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_RemoteLatencySelected);
    Connect(ID_MNU_EDITFPPREMOTE, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_EditFPPRemotesSelected);
    Connect(ID_MNU_OSCOPTION, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_ConfigureOSCSelected);
    Connect(MNU_CONFIGUREMIDITIMECODE, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem5MenuItem_ConfigureMIDITimecodeSelected);
    Connect(ID_MNU_CONFIGURE_TEST, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_ConfigureTestSelected);
    Connect(idMenuAbout, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnAbout);
    Connect(ID_MNU_DOWNLOAD, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_DownloadSelected);
    Connect(ID_MNU_UPDATE, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_UpdateSelected);
    Connect(ID_MNU_DONATE, wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnMenuItem_DonateSelected);
    Connect(ID_TIMER1, wxEVT_TIMER, (wxObjectEventFunction)&xScheduleFrame::On_timerTrigger);
    Connect(ID_TIMER2, wxEVT_TIMER, (wxObjectEventFunction)&xScheduleFrame::On_timerScheduleTrigger);
    Connect(wxID_ANY, wxEVT_CLOSE_WINDOW, (wxObjectEventFunction)&xScheduleFrame::OnClose);
    Connect(wxEVT_SIZE, (wxObjectEventFunction)&xScheduleFrame::OnResize);
    //*)

    Connect(ID_LISTVIEW1, wxEVT_COMMAND_LIST_ITEM_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnListView_RunningItemSelected);

    Connect(wxID_ANY, EVT_FRAMEMS, (wxObjectEventFunction)&xScheduleFrame::RateNotification);
    Connect(wxID_ANY, EVT_STATUSMSG, (wxObjectEventFunction)&xScheduleFrame::StatusMsgNotification);
    Connect(wxID_ANY, EVT_RUNACTION, (wxObjectEventFunction)&xScheduleFrame::RunAction);
    Connect(wxID_ANY, EVT_CHANGESHOWFOLDER, (wxObjectEventFunction)&xScheduleFrame::ChangeShowFolder);
    Connect(wxID_ANY, EVT_SCHEDULECHANGED, (wxObjectEventFunction)&xScheduleFrame::ScheduleChange);
    Connect(wxID_ANY, EVT_SLOWFRAMEPROCESSING, (wxObjectEventFunction)&xScheduleFrame::SlowFrameProcessing);
    Connect(wxID_ANY, EVT_SYNC, (wxObjectEventFunction)&xScheduleFrame::Sync);
    Connect(wxID_ANY, EVT_DOCHECKSCHEDULE, (wxObjectEventFunction)&xScheduleFrame::DoCheckSchedule);
    Connect(wxID_ANY, EVT_DOACTION, (wxObjectEventFunction)&xScheduleFrame::DoAction);
    Connect(wxID_ANY, EVT_STOP, (wxObjectEventFunction)&xScheduleFrame::DoStop);
    Connect(wxID_ANY, EVT_QUIT, (wxObjectEventFunction)&xScheduleFrame::CloseByCommand);
    wxTheApp->Bind(wxEVT_QUERY_END_SESSION, &xScheduleFrame::OnQueryEndSession, this);
    Connect(wxID_ANY, EVT_XYZZY, (wxObjectEventFunction)&xScheduleFrame::DoXyzzy);
    Connect(wxID_ANY, EVT_XYZZYEVENT, (wxObjectEventFunction)&xScheduleFrame::DoXyzzyEvent);
    Connect(wxID_ANY, wxEVT_CHAR_HOOK, (wxObjectEventFunction)&xScheduleFrame::OnKeyDown);

    ListView_Ping->Connect(wxEVT_MOTION, (wxObjectEventFunction)&xScheduleFrame::OnListView_PingMouseMove, nullptr, this);

    std::string const userEmail = ReadXLightsSetting("xLightsUserEmail");
    if (userEmail != "noone@nowhere.xlights.org" && userEmail != "")
        spdlog::debug("User email address: <email>{}</email>", userEmail);

    _timer.SetName("xSchedule frame timer");
    _timerSchedule.SetName("xSchedule schedule timer");

    SetTitle("xLights Scheduler " + GetXScheduleDisplayVersionString());

    // the widest text these show, so the toolbar doesn't move when the number gets shorter
    Button_Brightness->SetMinSize(Button_Brightness->GetBestSize());
    Button_Volume->SetMinSize(Button_Volume->GetBestSize());

    StaticText_NowPlayingStep->SetFont(StaticText_NowPlayingStep->GetFont().Bold());

    StaticText_RemoteWarning->SetForegroundColour(RedOrLightRed());
    StaticText_RemoteWarning->SetFont(wxFont(14, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL,
        wxFONTWEIGHT_BOLD, false, wxEmptyString, wxFONTENCODING_DEFAULT));

    // Force initialise sockets
    wxIPV4address localaddr;
    localaddr.AnyAddress();
    auto sckt = new wxDatagramSocket(localaddr, wxSOCKET_BROADCAST);
    delete sckt;

    wxIconBundle icons;
    icons.AddIcon(wxIcon(xlights_16_xpm));
    icons.AddIcon(wxIcon(xlights_32_xpm));
    icons.AddIcon(wxIcon(xlights_64_xpm));
    icons.AddIcon(wxIcon(xlights_128_xpm));
    icons.AddIcon(wxIcon(xlights_xpm));
    SetIcons(icons);

    // No pane gets smaller than its search box, buttons and a few rows need (the splitters only honour an explicit
    // minimum on their panes), and the window doesn't get smaller than its toolbar and panes.
    Panel6->SetMinSize(Panel6->GetSizer()->GetMinSize());
    Panel7->SetMinSize(Panel7->GetSizer()->GetMinSize());
    SplitterWindow2->InvalidateBestSize(); // it still knows the size it had without those
    Panel3->SetMinSize(Panel3->GetSizer()->GetMinSize());
    Panel5->SetMinSize(Panel5->GetSizer()->GetMinSize());
    SplitterWindow1->InvalidateBestSize();
    GetSizer()->SetSizeHints(this);

    LoadWindowLayout();

    ListView_Running->AppendColumn("Step");
    ListView_Running->AppendColumn("Offset", wxLIST_FORMAT_RIGHT);
    ListView_Running->AppendColumn("Offset - Remote", wxLIST_FORMAT_RIGHT);
    ListView_Running->AppendColumn("Duration", wxLIST_FORMAT_RIGHT);
    ListView_Running->AppendColumn("");

    ListView_Upcoming->AppendColumn("When");
    ListView_Upcoming->AppendColumn("Schedule");
    ListView_Upcoming->AppendColumn("Playlist");
    ListView_Upcoming->AppendColumn("Status");

    _calendarMonth = wxDateTime::Today();
    _calendarMonth.SetDay(1);
    StaticText_CalendarMonth->SetFont(StaticText_CalendarMonth->GetFont().Bold());
    Calendar_Month->Bind(EVT_CALENDAR_NIGHT_SELECTED, [this](wxCommandEvent&) {
        ShowCalendarMonth(Calendar_Month->GetSelection());
    });
    Calendar_Month->Bind(EVT_CALENDAR_NIGHT_MENU, [this](wxCommandEvent&) {
        ShowCalendarNightMenu(Calendar_Month->GetSelection());
    });
    Calendar_Month->Bind(EVT_CALENDAR_NIGHT_ACTIVATED, [this](wxCommandEvent&) {
        OpenCalendarNight(Calendar_Month->GetSelection());
    });
    Calendar_Month->Bind(EVT_CALENDAR_SCHEDULE_ACTIVATED, [this](wxCommandEvent& e) {
        EditScheduleById((wxUint32)e.GetExtraLong());
    });

    _treeFilterTimer.SetOwner(this);
    Bind(wxEVT_TIMER, [this](wxTimerEvent&) {
        TreeCtrl_PlayListsSchedules->Freeze();
        UpdateTree();
        NextTriggers nextTriggers;
        RefreshTreeStates(nextTriggers);
        TreeCtrl_PlayListsSchedules->Thaw();
        UpdateUI(true, &nextTriggers);
    }, _treeFilterTimer.GetId());

    ListView_Ping->AppendColumn("Controller");
    ListView_Ping->AppendColumn("Failures", wxLIST_FORMAT_RIGHT);
    ListView_Ping->SetColumnWidth(1, wxLIST_AUTOSIZE_USEHEADER);
    if (ListView_Ping->GetColumnWidth(1) > FromDIP(80))
        ListView_Ping->SetColumnWidth(1, FromDIP(80));

    _otlon = wxBitmap(xs_otlon);
    _otloff = wxBitmap(xs_otloff);
    _otlautooff = wxBitmap(xs_otlautooff);
    _otlautoon = wxBitmap(xs_otlautoon);
    _save = wxBitmap(xs_save);
    _scheduled = wxBitmap(xs_scheduled);
    _queued = wxBitmap(xs_queued);
    _notscheduled = wxBitmap(xs_notscheduled);
    _inactive = wxBitmap(xs_inactive);
    _pllooped = wxBitmap(xs_pllooped);
    _plnotlooped = wxBitmap(xs_plnotlooped);
    _plsteplooped = wxBitmap(xs_plsteplooped);
    _plstepnotlooped = wxBitmap(xs_plstepnotlooped);
    _playing = wxBitmap(xs_playing);
    _idle = wxBitmap(xs_idle);
    _paused = wxBitmap(xs_paused);
    _random = wxBitmap(xs_random);
    _notrandom = wxBitmap(xs_notrandom);
    _volumeup = wxBitmap(xs_volume_up);
    // the playback buttons use the xLights toolbar icons, with larger versions for high DPI displays
    auto bundle = [](const char* const* b32, const char* const* b48, const char* const* b64) {
        wxVector<wxBitmap> bitmaps;
        bitmaps.push_back(wxBitmap(b32));
        bitmaps.push_back(wxBitmap(b48));
        bitmaps.push_back(wxBitmap(b64));
        return wxBitmapBundle::FromBitmaps(bitmaps);
    };
    _transportPlay = bundle(play_32_xpm, play_48_xpm, play_64_xpm);
    _transportPause = bundle(pause_32_xpm, pause_48_xpm, pause_64_xpm);
    BitmapButton_Prior->SetBitmap(bundle(backward_32_xpm, backward_48_xpm, backward_64_xpm));
    BitmapButton_PlayPause->SetBitmap(_transportPlay);
    BitmapButton_Stop->SetBitmap(bundle(stop_32_xpm, stop_48_xpm, stop_64_xpm));
    BitmapButton_Next->SetBitmap(bundle(forward_32_xpm, forward_48_xpm, forward_64_xpm));
    _volumedown = wxBitmap(xs_volume_down);
    _brightnessup = wxBitmap(xs_brightness_up);
    _brightnessdown = wxBitmap(xs_brightness_down);
    _falconremote = wxBitmap(xs_falcon);

    BitmapButton_BrightnessUp->SetToolTip("Increase Brightness");
    BitmapButton_BrightnessDown->SetToolTip("Decrease Brightness");
    BitmapButton_BrightnessDown->SetBitmap(_brightnessdown);
    BitmapButton_BrightnessUp->SetBitmap(_brightnessup);

    BitmapButton_VolumeUp->SetToolTip("Increase Volume");
    BitmapButton_VolumeDown->SetToolTip("Decrease Volume");
    BitmapButton_VolumeDown->SetBitmap(_volumedown);
    BitmapButton_VolumeUp->SetBitmap(_volumeup);

    spdlog::debug("Loading show folder.");
    if (showdir == "")     {
        LoadShowDir();
    }
    else     {
        _showDir = showdir;
    }

    while (!wxDir::Exists(_showDir))     {
        SelectShowFolder();
    }

    spdlog::debug("Loading schedule.");
    LoadSchedule();

    if (__schedule == nullptr)     {
        spdlog::error("Error loading schedule. Closing xSchedule.");
        Close();
    }

    VideoReader::InitHWAcceleration();

    __schedule->GetListenerManager()->ProcessPacket("State", "Startup");

    // Uncomment this to run the MatrixMapper tests
    //MatrixMapper::Test(__schedule->GetOutputManager());

    // Uncomment this to run the sunrise/sunset tests
    // City::Test();

    // Uncomment this to run the schedule date tests

    wxFrame::SendSizeEvent();
    size_t rate = 50;

    if (playlist != "")     {
        auto p = __schedule->GetPlayList(playlist);
        __schedule->PlayPlayList(p, rate, true);
        UpdateUI();
    }

    if (rate == 0) rate = 50;
    _useHalfFrames = rate > 1000 / 30; // slower than 30 fps
    _timer.Start(_useHalfFrames ? rate / 2 : rate, false, "FrameTimer");
    _timerSchedule.Start(500, false, "ScheduleTimer");

    StaticBitmap_WebIcon->SetBitmap(_nowebicon);
    StaticBitmap_Slow->SetBitmap(_nowebicon);
    _webIconDisplayed = false;
    _slowDisplayed = false;

    // This is for keith ... I like my debug version to be distinctive so I can tell it apart from the prior version
#ifndef NDEBUG
    spdlog::debug("xSchedule Crash Menu item not removed.");
#ifdef _MSC_VER
    SetBackgroundColour(StatusFill(wxColour(146, 244, 155)));
#endif
#else
    // only keep the crash option if the EnableCrash.txt file exists
    if (!wxFile::Exists("EnableCrash.txt"))     {
        MenuItem_Crash->GetMenu()->Remove(MenuItem_Crash);
        MenuItem_Crash = nullptr;
    }
    else     {
        spdlog::debug("xSchedule Crash Menu item not removed.");
    }
#endif

    //Menu6->Remove(MenuItem_SMPTE);

    RemoteWarning();

    UpdateUI(true);

    spdlog::debug("Loading plugins.");
    _pluginManager.Initialise(_showDir);
    RebuildPluginsMenu();
    spdlog::debug("Plugins loaded.");

#if !defined(_DEBUG)
    if (IsCheckForUpdatesAtStartup()) {
        CheckForUpdate(false);
    } else {
        spdlog::info("Update check at startup is turned off.");
    }
#endif
}

void xScheduleFrame::LoadWindowLayout()
{
    // sizes are saved in DIPs (older versions saved physical pixels under the legacy keys)
    LoadWindowGeometry(this, "xsMainWindow", "xsWindowPos", wxSize(1000, 700));
    if (!LoadSashPosition(SplitterWindow1, "xsSashPositionVDIP", "xsSashPositionV")) {
        SplitterWindow1->SetSashPosition(FromDIP(500));
    }
    // The controller (ping) list keeps its height: the splitter's gravity gives all size changes to the
    // tree above it, and a negative sash position is measured from the bottom, so the saved height is
    // restored once the window has its final size.
    if (!LoadSashPosition(SplitterWindow2, "xsControllerPaneHeightDIP", "xsControllerPaneHeight", true) &&
        !LoadSashPosition(SplitterWindow2, "", "xsSashPositionH")) {
        SplitterWindow2->SetSashPosition(-FromDIP(150));
    }
}

void xScheduleFrame::LoadSchedule()
{
    wxASSERT(wxThread::IsMain());
    Diagnostics::Activity activity("loading the show folder");

    // reset our special options
    SpecialOptions::StashShowDir(_showDir);
    SpecialOptions::GetOption("", "");
    spdlog::info("Special options file: {}", _showDir + GetPathSeparator() + "special.options");

    if (_f != nullptr)
    {
        wxLog::SetActiveTarget(nullptr);
        fclose(_f);
		_f = nullptr;
        wxLog::SetLogLevel(wxLogLevelValues::wxLOG_Error);
    }

    if (SpecialOptions::GetOption("wxLogging", "false") == "true")
    {
        _f = fopen("log.txt", "w");
        wxLog::SetLogLevel(wxLogLevelValues::wxLOG_Debug);
        wxLog::SetActiveTarget(new wxLogStderr(_f));
    }
	else
	{
        wxLog::SetActiveTarget(new wxLogStderr());
	}

    spdlog::debug("Loading schedule.");

    if (_pinger != nullptr)
    {
        __schedule->SetPinger(nullptr);
        delete _pinger;
        _pinger = nullptr;
    }
    ListView_Ping->ClearAll();
    ListView_Ping->AppendColumn("Controller");
    ListView_Ping->AppendColumn("Failures", wxLIST_FORMAT_RIGHT);
    ListView_Ping->SetColumnWidth(1, wxLIST_AUTOSIZE_USEHEADER);
    if (ListView_Ping->GetColumnWidth(1) > FromDIP(80))
        ListView_Ping->SetColumnWidth(1, FromDIP(80));

    if (__schedule != nullptr)
    {
        // ask before tearing the old schedule down: the destructor must not run a modal loop part way through
        PromptToSaveSchedule(false);
        spdlog::debug("LoadSchedule: deleting existing ScheduleManager.");
        _serialPings.clear();
        delete __schedule;
        __schedule = nullptr;
        spdlog::debug("LoadSchedule: existing ScheduleManager deleted.");
    }

    spdlog::debug("LoadSchedule: constructing new ScheduleManager for '{}'.", _showDir);
    __schedule = new ScheduleManager(this, _showDir);
    // the show's log level, now that its options and special.options are known
    ApplyLogLevel(__schedule->GetOptions()->GetLogLevel());
    spdlog::debug("LoadSchedule: new ScheduleManager constructed.");

    _pinger = new Pinger(__schedule->GetListenerManager(), __schedule->GetOutputManager());
    __schedule->SetPinger(_pinger);

    if (__schedule == nullptr) return;

    if (_webServer != nullptr)
    {
        delete _webServer;
        _webServer = nullptr;
    }
    _webServer = new WebServer(__schedule->GetOptions()->GetWebServerPort(), __schedule->GetOptions()->GetAPIOnly(),
                               __schedule->GetOptions()->GetPassword(), __schedule->GetOptions()->GetPasswordTimeout(),
                               __schedule->GetOptions()->GetAllowUnauth(), __schedule->GetOptions()->GetDefaultPage());

    UpdateShowDirLabel();
    UpdateWebAddressLabel(true);

    spdlog::debug("Adding IPs to ping.");
    AddIPs();

    spdlog::debug("Update the playlist tree.");
    UpdateTree();

    spdlog::debug("Creating buttons.");
    CreateButtons();

    if (__schedule->IsShowFileUnreadable()) {
        // new options and the default buttons count as changes: don't offer to save them over the damaged file
        __schedule->ClearDirty();
    }

    spdlog::debug("Schedule loaded.");
}

// The address of the web page, or why there is none; the web server keeps trying a port that is not available.
// Finding our own address can take a while, so it isn't looked up again when only the web server's state changed.
void xScheduleFrame::UpdateWebAddressLabel(bool findAddress)
{
    if (findAddress) {
        _ourIP = __schedule->GetOurIP();
    }
    _webAddressShown = _webServer == nullptr || _webServer->IsListening();
    const std::string port = std::to_string(__schedule->GetOptions()->GetWebServerPort());
    StaticText_IP->SetLabel(_webAddressShown ? "    " + _ourIP + ":" + port + "   " : "    Web server: port " + port + " is not available   ");
    FlexGridSizer6->Layout();
}

void xScheduleFrame::UpdateShowDirLabel()
{
    if (wxFile::Exists(_showDir + "/xlights_networks.xml"))
    {
        StaticText_ShowDir->SetLabel(_showDir);
        StaticText_ShowDir->SetToolTip(_showDir);
        if (__schedule->ShowDirectoriesMatch())
        {
            StaticText_ShowDir->SetForegroundColour(wxSystemSettings::GetColour(wxSYS_COLOUR_WINDOWTEXT));
            StaticText_ShowDir->SetFont(wxFont(10, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL,
                wxFONTWEIGHT_NORMAL, false, wxEmptyString, wxFONTENCODING_DEFAULT));
            MenuItem_UsexLightsFolder->Enable(false);
        }
        else
        {
            StaticText_ShowDir->SetForegroundColour(CyanOrBlue());
            StaticText_ShowDir->SetFont(wxFont(12, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL,
                wxFONTWEIGHT_BOLD, false, wxEmptyString, wxFONTENCODING_DEFAULT));
            MenuItem_UsexLightsFolder->Enable(true);
        }
    }
    else
    {
        StaticText_ShowDir->SetLabel(_showDir + " : Missing xlights_networks.xml");
        StaticText_ShowDir->SetToolTip(StaticText_ShowDir->GetLabel());
        StaticText_ShowDir->SetForegroundColour(RedOrLightRed());
        StaticText_ShowDir->SetFont(wxFont(14, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL,
            wxFONTWEIGHT_BOLD, false, wxEmptyString, wxFONTENCODING_DEFAULT));
        MenuItem_UsexLightsFolder->Enable(true);
    }

    if (__schedule->IsShowFileUnreadable())
    {
        const std::string problem = ScheduleManager::GetScheduleFile() + " could not be read. Use File > Restore from Backup.";
        StaticText_ShowDir->SetLabel(problem);
        StaticText_ShowDir->SetToolTip(_showDir + "\n" + problem);
        StaticText_ShowDir->SetForegroundColour(RedOrLightRed());
        StaticText_ShowDir->SetFont(wxFont(14, wxFONTFAMILY_DEFAULT, wxFONTSTYLE_NORMAL,
            wxFONTWEIGHT_BOLD, false, wxEmptyString, wxFONTENCODING_DEFAULT));
    }
}

void xScheduleFrame::RebuildPluginsMenu()
{
    wxConfigBase* config = wxConfigBase::Get();

    // remove any menu items (and their event bindings) left over from a previous show folder
    auto oldItems = Menu_Plugins->GetMenuItems();
    for (auto item : oldItems) {
        Disconnect(item->GetId(), wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnPluginMenu);
        Menu_Plugins->Delete(item);
    }

    for (auto it : _pluginManager.GetPlugins()) {
        // created as a check item: on GTK, SetCheckable() on an existing item doesn't turn it into one
        wxMenuItem* mi = Menu_Plugins->AppendCheckItem(_pluginManager.GetId(it), _pluginManager.GetMenuLabel(it));
        Connect(_pluginManager.GetId(it), wxEVT_COMMAND_MENU_SELECTED, (wxObjectEventFunction)&xScheduleFrame::OnPluginMenu);
        if (config->ReadBool(_("Plugin") + it, false)) {
            if (_pluginManager.StartPlugin(it, _showDir, __schedule->GetOptions()->GetOurURL())) {
                mi->Check(true);
            }
        }
    }

    if (Menu_Plugins->GetMenuItemCount() == 0) {
        Menu_Plugins->Append(wxID_ANY, "No plugins found")->Enable(false);
    }
}

void xScheduleFrame::AddIPs()
{
    if (_pinger != nullptr)
    {
        //_pinger->RemoveNonOutputIPs();

        auto fppremotes = __schedule->GetOptions()->GetFPPRemotes();
        for (const auto& it : fppremotes)
        {
            _pinger->AddIP(it, "FPPRemote");
        }

        if (__schedule->GetOptions()->GetOSCOptions() != nullptr)
        {
            _pinger->AddIP(__schedule->GetOptions()->GetOSCOptions()->GetIPAddress(), "OSCTarget");
        }

        auto plis = __schedule->GetPlayListIps();
        for (const auto& it : plis)
        {
            if (it->GetTitle() == "OSC")
            {
                PlayListItemOSC* osc = (PlayListItemOSC*)it;
                _pinger->AddIP(osc->GetIP(), "OSC Play List Item");
            }
        }

        auto extras = __schedule->GetOptions()->GetExtraIPs();
        for (auto it : *extras)
        {
            _pinger->AddIP(it->GetIP(), it->GetDescription());
        }
    }
}

xScheduleFrame::~xScheduleFrame()
{
    spdlog::debug("xScheduleFrame destructor start.");
    // closing down is not a stall
    Diagnostics::FramesPaused();
    wxTheApp->Unbind(wxEVT_QUERY_END_SESSION, &xScheduleFrame::OnQueryEndSession, this);

    // stop the timers immediately
    _timer.Stop();
    _timerSchedule.Stop();

    // give them plenty of time to stop
    wxMilliSleep(100);

    _pluginManager.StopPlugins();
    _pluginManager.Uninitialise();

    if (_pinger != nullptr)
    {
        delete _pinger;
        _pinger = nullptr;
    }

    wxConfigBase* config = wxConfigBase::Get();
    if (config != nullptr)
    {
        SaveWindowGeometry(this, "xsMainWindow");
        SaveSashPosition(SplitterWindow1, "xsSashPositionVDIP");
        SaveSashPosition(SplitterWindow2, "xsControllerPaneHeightDIP", true);
        config->Flush();
    }

    //(*Destroy(xScheduleFrame)
    DirDialog1->Destroy();
    FileDialog1->Destroy();
    //*)

    if (_webServer != nullptr)
    {
        delete _webServer;
        _webServer = nullptr;
    }

    if (__schedule != nullptr)
    {
        delete __schedule;
        __schedule = nullptr;
    }

    if (_f != nullptr)
    {
        fclose(_f);
    }

    spdlog::debug("xScheduleFrame destructor end.");
}

void xScheduleFrame::OnQuit(wxCommandEvent& event)
{
    spdlog::debug("OnQuit called.");

    //__schedule->GetListenerManager()->ProcessPacket("State", "Shutdown");

    Close(); // asks in OnClose
}

bool xScheduleFrame::IsWindowOpen()
{
    return wxModalDialogHook::GetOpenCount() > 0;
}

std::string xScheduleFrame::WindowOpenMessage()
{
    return "A window is open on the show computer. Close it first.";
}

// for the command; the menu item is OnQuit
void xScheduleFrame::CloseByCommand(wxCommandEvent& event)
{
    if (IsWindowOpen()) { // opened after the command was accepted
        spdlog::warn("xSchedule was not closed by a command. {}", WindowOpenMessage());
        return;
    }
    Close(true); // without asking
}

// The computer shuts down or the user logs off. A question would hold that up.
void xScheduleFrame::OnQueryEndSession(wxCloseEvent& event)
{
    if (IsWindowOpen()) {
        SaveScheduleUnattended("the computer shuts down");
    } else {
        Close(true);
    }
}

void xScheduleFrame::OnAbout(wxCommandEvent& event)
{
    auto about = wxString::Format(wxT("xSchedule v%s, the xLights scheduler."), GetXScheduleDisplayVersionString());
    wxMessageBox(about, _("Welcome to..."));
}

void xScheduleFrame::OnMenuItem_DownloadSelected(wxCommandEvent& event)
{
    ::wxLaunchDefaultBrowser("https://github.com/xLightsSequencer/xSchedule");
}

void xScheduleFrame::OnMenuItem_DonateSelected(wxCommandEvent& event)
{
    ::wxLaunchDefaultBrowser("https://www.paypal.com/donate/?hosted_button_id=BB6366BT755H6");
}

void xScheduleFrame::OnMenuItem_UpdateSelected(wxCommandEvent& event)
{
    bool update_found = CheckForUpdate(true);
    if (!update_found) {
        DisplayInfo("Update check complete: No update found", this);
    }
}

bool xScheduleFrame::IsCheckForUpdatesAtStartup()
{
    wxConfigBase* config = wxConfigBase::Get();
    return config == nullptr || config->ReadBool("xsCheckForUpdates", true);
}

void xScheduleFrame::SetCheckForUpdatesAtStartup(bool check)
{
    wxConfigBase* config = wxConfigBase::Get();
    if (config != nullptr) {
        config->Write("xsCheckForUpdates", check);
        config->Flush();
    }
}

bool xScheduleFrame::CheckForUpdate(bool showMessageBoxes)
{
    bool found_update = false;
    std::string githubTagURL = "https://api.github.com/repos/xLightsSequencer/xSchedule/releases?per_page=6";
    int rc = 0;
    spdlog::info("Checking for xSchedule updates at {}", githubTagURL);

    bool didConnect = false;
    std::string resp;
    nlohmann::json val;
    int maxRetries = showMessageBoxes ? 3 : 1;
    for (int retry = 0; retry < maxRetries && !didConnect; retry++) {
        resp = CurlManager::INSTANCE.doGet(githubTagURL, rc);
        spdlog::info("xSchedule update check: HTTP {} response length {}", rc, resp.size());
        if (rc == 200 && !resp.empty()) {
            try {
                val = nlohmann::json::parse(resp, nullptr, false);
                if (!val.is_discarded()) {
                    didConnect = true;
                    spdlog::info("xSchedule update check: {} releases found", (int)val.size());
                }
            } catch (...) {
                spdlog::info("xSchedule update check: JSON parse exception");
            }
        } else {
            wxSleep(1);
        }
    }
    if (!didConnect) {
        spdlog::info("xSchedule version update check failed. Unable to connect.");
        if (showMessageBoxes) {
            wxMessageBox("Unable to connect.", "xSchedule version update check failed");
        }
        return false;
    }

    wxString skipver;
    wxConfigBase* config = wxConfigBase::Get();
    if (!showMessageBoxes && config != nullptr) {
        config->Read("xsSkipVersion", &skipver);
    }

#if defined(LINUX) && defined(__aarch64__)
    const std::string ASSET_EXT = "-aarch64.AppImage";
#elif defined(LINUX)
    const std::string ASSET_EXT = "-x86_64.AppImage";
#else
    const std::string ASSET_EXT = "exe";
#endif

    std::string downloadURL;
    std::string urlVersion;
    for (int x = 0; x < (int)val.size() && downloadURL.empty(); x++) {
        if (val[x].contains("name")) {
            std::string verName = val[x].contains("tag_name") ? val[x]["tag_name"].get<std::string>() : val[x]["name"].get<std::string>();
            bool prerelease = val[x].value("prerelease", false) || val[x].value("draft", false);
            if (verName != "nightly" && !prerelease && val[x].contains("assets")) {
                for (int a = 0; a < (int)val[x]["assets"].size(); a++) {
                    std::string url = val[x]["assets"][a]["browser_download_url"].get<std::string>();
                    if (url.ends_with(ASSET_EXT)) {
                        downloadURL = url;
                        urlVersion = verName;
                    }
                }
            }
        }
    }

    std::string currentVersion = xschedule_version_string;
    spdlog::info("xSchedule current version: '{}'. Latest available: '{}'. Skip version: '{}'.",
                 currentVersion, urlVersion, skipver.ToStdString());

    if (!downloadURL.empty()) {
        if ((urlVersion != skipver) && (urlVersion != currentVersion) && IsVersionOlder(urlVersion, currentVersion)) {
            found_update = true;
            // not modal: nobody may be there to answer it, and an open modal window makes commands such as "Close xSchedule" fail
            static wxWeakRef<wxDialog> notice;
            if (notice != nullptr) {
                notice->Destroy(); // from an earlier check
            }
            auto* dlg = new wxDialog(this, wxID_ANY, "xSchedule Update Available");
            notice = dlg;
            wxBoxSizer* vs = new wxBoxSizer(wxVERTICAL);
            wxStaticText* lbl = new wxStaticText(dlg, wxID_ANY,
                "You are currently running xSchedule " + currentVersion + "\n" +
                "Whereas the current release is " + urlVersion,
                wxDefaultPosition, wxDefaultSize, wxALIGN_CENTRE_HORIZONTAL);
            vs->Add(lbl, 0, wxALL | wxALIGN_CENTER_HORIZONTAL, 10);
            wxBoxSizer* hs = new wxBoxSizer(wxHORIZONTAL);
            wxButton* btnDownload = new wxButton(dlg, wxID_OK, "Download new release");
            wxButton* btnIgnore = new wxButton(dlg, wxID_NO, "Ignore this version");
            wxButton* btnSkip = new wxButton(dlg, wxID_CANCEL, "Skip this time");
            btnSkip->SetDefault();
            hs->Add(btnDownload, 1, wxALL, 5);
            hs->Add(btnIgnore, 1, wxALL, 5);
            hs->Add(btnSkip, 1, wxALL, 5);
            vs->Add(hs, 0, wxALL | wxALIGN_CENTER_HORIZONTAL, 5);
            dlg->SetSizerAndFit(vs);
            dlg->Centre();
            // Esc and the close box press "Skip this time"
            dlg->Bind(wxEVT_BUTTON, [dlg, downloadURL, urlVersion](wxCommandEvent& event) {
                wxString skip;
                if (event.GetId() == wxID_OK) {
                    spdlog::info("User downloading xSchedule update to version {}.", urlVersion);
                    wxLaunchDefaultBrowser(downloadURL);
                } else if (event.GetId() == wxID_NO) {
                    spdlog::info("User ignoring xSchedule update to version {}.", urlVersion);
                    skip = urlVersion;
                } else {
                    spdlog::info("User skipping xSchedule update to version {}.", urlVersion);
                }
                if (wxConfigBase* config = wxConfigBase::Get(); config != nullptr) {
                    config->Write("xsSkipVersion", skip);
                    config->Flush();
                }
                dlg->Destroy();
            });
            // at startup the main window isn't shown yet
            dlg->CallAfter([dlg]() { dlg->Show(); });
        }
    } else {
        spdlog::info("xSchedule version update check: no release has a '{}' download.", ASSET_EXT);
        if (showMessageBoxes) {
            wxMessageBox("No release has a download for this computer yet.", "xSchedule version update check");
        }
    }
    return found_update;
}

bool xScheduleFrame::IsPlayList(wxTreeItemId id) const
{
    if (!id.IsOk()) return false;

    return (TreeCtrl_PlayListsSchedules->GetItemParent(id) == TreeCtrl_PlayListsSchedules->GetRootItem());
}

bool xScheduleFrame::IsSchedule(wxTreeItemId id) const
{
    if (!id.IsOk()) return false;

    return (TreeCtrl_PlayListsSchedules->GetItemParent(id) != TreeCtrl_PlayListsSchedules->GetRootItem() && TreeCtrl_PlayListsSchedules->GetItemParent(id) != nullptr);
}

void xScheduleFrame::OnTreeCtrl_PlayListsSchedulesItemMenu(wxTreeEvent& event)
{
    wxTreeItemId treeitem = TreeCtrl_PlayListsSchedules->HitTest(event.GetPoint());
    TreeCtrl_PlayListsSchedules->SelectItem(treeitem);

    wxMenu mnu;
    mnu.Append(ID_MNU_ADDPLAYLIST, "Add Playlist");
    if (!__schedule->GetOptions()->IsAdvancedMode())
    {
        mnu.Append(ID_MNU_ADDADVPLAYLIST, "Add Advanced Playlist");
    }
    wxMenuItem* sched = mnu.Append(ID_MNU_SCHEDULEPLAYLIST, "Schedule");
    if (!IsPlayList(treeitem))
    {
        sched->Enable(false);
    }

    wxMenuItem* del = mnu.Append(ID_MNU_DELETE, "Delete");
    wxMenuItem* duplicate = mnu.Append(ID_MNU_DUPLICATEPLAYLIST, "Duplicate");
    wxMenuItem* edit = mnu.Append(ID_MNU_EDIT, "Edit");
    if (!__schedule->GetOptions()->IsAdvancedMode())
    {
        if (IsPlayList(treeitem))
        {
            mnu.Append(ID_MNU_EDITADV, "Edit Advanced");
        }
    }

    if (!IsPlayList(treeitem) && !IsSchedule(treeitem))
    {
        del->Enable(false);
        edit->Enable(false);
    }

    if (!IsPlayList(treeitem))
    {
        duplicate->Enable(false);
    }

    mnu.Connect(wxEVT_MENU, (wxObjectEventFunction)&xScheduleFrame::OnTreeCtrlMenu, nullptr, this);
    PopupMenu(&mnu);
    ValidateWindow();
}

void xScheduleFrame::OnTreeCtrlMenu(wxCommandEvent &event)
{
    wxTreeItemId treeitem = TreeCtrl_PlayListsSchedules->GetSelection();
    if (event.GetId() == ID_MNU_ADDPLAYLIST)
    {
        AddPlayList();
    }
    else if (event.GetId() == ID_MNU_ADDADVPLAYLIST)
    {
        AddPlayList(true);
    }
    else if (event.GetId() == ID_MNU_SCHEDULEPLAYLIST)
    {
        AddSchedule();
    }
    else if (event.GetId() == ID_MNU_DELETE)
    {
        DeleteSelectedItem();
    }
    else if (event.GetId() == ID_MNU_EDIT)
    {
        EditSelectedItem();
    }
    else if (event.GetId() == ID_MNU_EDITADV)
    {
        EditSelectedItem(true);
    }
    else if (event.GetId() == ID_MNU_DUPLICATEPLAYLIST)
    {
        PlayList* playlist = (PlayList*)((MyTreeItemData*)TreeCtrl_PlayListsSchedules->GetItemData(treeitem))->GetData();

        PlayList* newpl = CopyPlayList(playlist);

        wxTreeItemId  newitem = TreeCtrl_PlayListsSchedules->AppendItem(TreeCtrl_PlayListsSchedules->GetRootItem(), PlayListLabel(newpl), -1, -1, new MyTreeItemData(newpl));
        TreeCtrl_PlayListsSchedules->Expand(newitem);
        TreeCtrl_PlayListsSchedules->EnsureVisible(newitem);
    }
    UpdateUI(true);
}

// Adds a copy of a playlist to the show, under a name of its own. Its schedules aren't copied: both would play.
PlayList* xScheduleFrame::CopyPlayList(PlayList* playlist)
{
    PlayList* newpl = new PlayList(*playlist, true);
    if (playlist->GetRawName() != "") {
        std::vector<std::string> taken;
        for (const auto& it : __schedule->GetPlayLists()) taken.push_back(it->GetNameNoTime());
        newpl->SetName(CopyName(playlist->GetRawName(), taken));
    }
    __schedule->AddPlayList(newpl);
    if (!playlist->GetSchedules().empty()) {
        SetTempMessage("'" + newpl->GetNameNoTime() + "' is a copy without the schedules.");
    }
    return newpl;
}

void xScheduleFrame::DeleteSelectedItem()
{
    wxTreeItemId treeitem = TreeCtrl_PlayListsSchedules->GetSelection();
    if (treeitem.IsOk() && (IsPlayList(treeitem) || IsSchedule(treeitem)))
    {
        void* data = ((MyTreeItemData*)TreeCtrl_PlayListsSchedules->GetItemData(treeitem))->GetData();
        const bool isPlayList = IsPlayList(treeitem);
        const RunningSchedule* running = isPlayList ? nullptr : __schedule->GetRunningSchedule((Schedule*)data);
        const bool playing = isPlayList ? __schedule->IsPlaying((PlayList*)data) : running != nullptr && running->GetPlayList()->IsRunning();
        const std::string question = isPlayList ? DeleteQuestion(true, ((PlayList*)data)->GetNameNoTime(), ((PlayList*)data)->GetSchedules().size(), playing)
                                                : DeleteQuestion(false, ((Schedule*)data)->GetName(), 0, playing);
        if (wxMessageBox(question, isPlayList ? "Delete Playlist" : "Delete Schedule", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) == wxYES)
        {
            wxTreeItemId parent = TreeCtrl_PlayListsSchedules->GetItemParent(treeitem);
            if (IsPlayList(treeitem))
            {
                PlayList* playlist = (PlayList*)((MyTreeItemData*)TreeCtrl_PlayListsSchedules->GetItemData(treeitem))->GetData();
                __schedule->RemovePlayList(playlist);
                delete playlist;

                TreeCtrl_PlayListsSchedules->Delete(treeitem);
            }
            else if (IsSchedule(treeitem))
            {
                PlayList* playlist = (PlayList*)((MyTreeItemData*)TreeCtrl_PlayListsSchedules->GetItemData(TreeCtrl_PlayListsSchedules->GetItemParent(treeitem)))->GetData();
                Schedule* schedule = (Schedule*)((MyTreeItemData*)TreeCtrl_PlayListsSchedules->GetItemData(treeitem))->GetData();
                playlist->RemoveSchedule(schedule);
                delete schedule;
                TreeCtrl_PlayListsSchedules->Delete(treeitem);
            }
            TreeCtrl_PlayListsSchedules->SelectItem(parent);
            UpdateSchedule(); // ends it if it was playing
        }
    }
}

void xScheduleFrame::OnTreeCtrl_PlayListsSchedulesSelectionChanged(wxTreeEvent& event)
{
    UpdateUI(true);
}

void xScheduleFrame::DoPaste()
{
    wxTextDataObject clip;
    if (wxTheClipboard->Open())
    {
        wxTheClipboard->GetData(clip);
        wxTheClipboard->Close();
    }
    std::string _copybuffer = clip.GetText().ToStdString();

    if (_copybuffer != "")
    {
        wxArrayString copy = wxSplit(_copybuffer, ',');

        if (copy[0] == "PL")
        {
            if (copy.Count() == 2)
            {
                PlayList* playlist = __schedule->GetPlayList(wxAtoi(copy[1]));
                if (playlist != nullptr)
                {
                    CopyPlayList(playlist);
                    UpdateTree();
                }
            }
        }
        else if (copy[0] == "SC")
        {
            if (copy.Count() == 3)
            {
                PlayList* playlist = __schedule->GetPlayList(wxAtoi(copy[1]));
                if (playlist != nullptr)
                {
                    Schedule* schedule = playlist->GetSchedule(wxAtoi(copy[2]));
                    if (schedule != nullptr)
                    {
                        wxTreeItemId treeitem = TreeCtrl_PlayListsSchedules->GetSelection();
                        PlayList* to = nullptr;
                        if (IsSchedule(treeitem))
                        {
                            to = (PlayList*)((MyTreeItemData*)TreeCtrl_PlayListsSchedules->GetItemData(TreeCtrl_PlayListsSchedules->GetItemParent(treeitem)))->GetData();
                        }
                        else if (IsPlayList(treeitem))
                        {
                            to = (PlayList*)((MyTreeItemData*)TreeCtrl_PlayListsSchedules->GetItemData(treeitem))->GetData();
                        }

                        if (to != nullptr)
                        {
                            to->AddSchedule(new Schedule(*schedule, true));
                            UpdateTree();
                        }
                    }
                }
            }
        }
    }
}

void xScheduleFrame::DoCopy()
{
    std::string copybuffer = "";
    wxTreeItemId treeitem = TreeCtrl_PlayListsSchedules->GetSelection();
    if (IsPlayList(treeitem))
    {
        PlayList* playlist = (PlayList*)((MyTreeItemData*)TreeCtrl_PlayListsSchedules->GetItemData(treeitem))->GetData();
        copybuffer = "PL," + wxString::Format(wxT("%i"), playlist->GetId());
    }
    else if (IsSchedule(treeitem))
    {
        PlayList* playlist = (PlayList*)((MyTreeItemData*)TreeCtrl_PlayListsSchedules->GetItemData(TreeCtrl_PlayListsSchedules->GetItemParent(treeitem)))->GetData();
        Schedule* schedule = (Schedule*)((MyTreeItemData*)TreeCtrl_PlayListsSchedules->GetItemData(treeitem))->GetData();
        copybuffer = "SC," + wxString::Format(wxT("%i"), playlist->GetId()) + "," + wxString::Format(wxT("%i"), schedule->GetId());
    }

    if (wxTheClipboard->Open())
    {
        wxTheClipboard->Clear();
        wxTheClipboard->SetData(new wxTextDataObject(copybuffer));
        wxTheClipboard->Flush();
        wxTheClipboard->Close();
    }
}

void xScheduleFrame::OnTreeCtrl_PlayListsSchedulesKeyDown(wxTreeEvent& event)
{
}

bool xScheduleFrame::SaveSchedule()
{
    const bool unreadable = __schedule->IsShowFileUnreadable();
    if (unreadable &&
        wxMessageBox(ScheduleManager::GetScheduleFile() + " could not be read when this show was opened, so its playlists and schedules are not loaded. "
                     "Saving now replaces the file with what is open in xSchedule.\n\n"
                     "To get the show back, choose No and use File > Restore from Backup.\n\nReplace the file?",
                     "Show file could not be read", wxYES_NO | wxNO_DEFAULT | wxICON_WARNING, this) != wxYES) {
        return false;
    }
    if (__schedule->Save()) {
        if (unreadable) {
            UpdateShowDirLabel();
        }
        return true;
    }
    wxMessageBox("The schedule could not be saved to " + __schedule->GetShowDir() + ".\n\nCheck the folder is writable and has free space. "
                 "Your changes are still open in xSchedule. See the log for details.",
                 "Save failed", wxOK | wxICON_ERROR, this);
    return false;
}

bool xScheduleFrame::PromptToSaveSchedule(bool canCancel, const std::string& before)
{
    if (__schedule == nullptr || !__schedule->IsDirty()) {
        return true;
    }
    const int answer = wxMessageBox(before + "Unsaved changes to the schedule. Save now?", "Unsaved changes", canCancel ? wxYES_NO | wxCANCEL : wxYES_NO, this);
    if (canCancel && answer == wxCANCEL) {
        return false;
    }
    if (answer == wxYES) {
        if (!SaveSchedule() && canCancel &&
            wxMessageBox("The schedule was not saved. Continue anyway and lose the changes?", "Save failed", wxYES_NO | wxICON_WARNING, this) != wxYES) {
            return false;
        }
    }
    // answered: don't ask again when the schedule is unloaded
    __schedule->ClearDirty();
    return true;
}

bool xScheduleFrame::ConfirmClose()
{
    if (__schedule == nullptr) {
        return true;
    }
    const bool playing = __schedule->GetRunningPlayList() != nullptr || !__schedule->GetEventPlayLists().empty();
    const std::string stops = "A show is playing. Closing xSchedule stops it.";
    if (__schedule->IsDirty()) {
        return PromptToSaveSchedule(true, playing ? stops + "\n\n" : "");
    }
    return !playing || wxMessageBox(stops, "Close xSchedule", wxOK | wxCANCEL | wxCANCEL_DEFAULT | wxICON_QUESTION, this) == wxOK;
}

void xScheduleFrame::SaveScheduleUnattended(const std::string& reason)
{
    if (__schedule == nullptr || !__schedule->IsDirty()) {
        return;
    }
    std::string why;
    if (__schedule->IsShowFileUnreadable()) {
        why = "the show file could not be read, so it is left as it is";
    }
    else if (__schedule->IsShowFileChangedOutside()) {
        why = "the show file was changed outside xSchedule, so it is left as it is";
    }
    else if (!__schedule->Save()) {
        why = "the show file could not be written";
    }

    std::string error;
    if (why.empty()) {
        spdlog::info("Unsaved changes to the schedule were saved without asking, because {}.", reason);
    }
    else if (__schedule->SaveToBackups(error)) {
        spdlog::warn("Unsaved changes to the schedule are not in the show: {}. The show with them is the newest backup of {}: open that show folder first, then File > Restore from Backup.", why, __schedule->GetShowDir());
    }
    else {
        spdlog::error("Unsaved changes to the schedule are lost: {}, and no backup could be made of them. {}", why, error);
    }
    // dealt with: don't ask about them when the schedule is unloaded
    __schedule->ClearDirty();
}

void xScheduleFrame::OnMenuItem_SaveSelected(wxCommandEvent& event)
{
    SaveSchedule();
    UpdateUI();
}

bool xScheduleFrame::SelectShowFolder()
{
    DirDialog1->SetPath(_showDir);
    if (DirDialog1->ShowModal() == wxID_OK)
    {
        _showDir = DirDialog1->GetPath().ToStdString();
        SaveShowDir();
        return true;
    }
    return false;
}

void xScheduleFrame::OnMenuItem_ShowFolderSelected(wxCommandEvent& event)
{
    spdlog::debug("ShowFolderSelected: menu item invoked.");
    if (SelectShowFolder())
    {
        spdlog::debug("ShowFolderSelected: new show folder '{}' selected.", _showDir);
        ReloadShow();
    }
    ValidateWindow();
    spdlog::debug("ShowFolderSelected: complete.");
}

// loads the show folder again: stops the plugins and timers, reloads the schedule and starts them again
void xScheduleFrame::ReloadShow(bool unattended)
{
    // also those a command or playlist item started, which the settings don't know about
    std::vector<std::string> running;
    for (const auto& it : _pluginManager.GetPlugins()) {
        if (_pluginManager.IsStarted(it)) running.push_back(it);
    }
    spdlog::debug("ReloadShow: stopping plugins.");
    _pluginManager.StopPlugins();
    spdlog::debug("ReloadShow: plugins stopped. Uninitialising plugins.");
    _pluginManager.Uninitialise();
    spdlog::debug("ReloadShow: plugins uninitialised. Stopping timers.");
    _timerSchedule.Stop();
    _timer.Stop();
    spdlog::debug("ReloadShow: timers stopped. Loading schedule.");
    // only now, as a plugin may still have changed the show while it stopped; it goes to the folder it was loaded from
    if (unattended) SaveScheduleUnattended("a command changes the show folder");
    LoadSchedule();
    spdlog::debug("ReloadShow: schedule loaded. Restarting timers.");
    wxASSERT(__schedule != nullptr);
    _useHalfFrames = true;
    _timer.Start(50 / 2, false);
    _timerSchedule.Start(500, false);
    spdlog::debug("ReloadShow: timers restarted. Initialising plugins.");
    _pluginManager.Initialise(_showDir);
    RebuildPluginsMenu();
    for (const auto& it : running) {
        _pluginManager.StartPlugin(it, _showDir, __schedule->GetOptions()->GetOurURL());
    }
    PluginStateChanged();
    spdlog::debug("ReloadShow: plugins initialised.");
}

void xScheduleFrame::OnMenuItem_RestoreBackupSelected(wxCommandEvent& event)
{
    if (__schedule == nullptr) return;

    const std::string showFile = ScheduleManager::GetScheduleFile();
    RestoreBackupDialog dlg(this, _showDir, showFile);
    if (dlg.ShowModal() != wxID_OK) return;

    std::string question = "Put the show back as it was on " + dlg.GetChosenWhen() + "?\n\nThe show as it is now is backed up first.";
    if (__schedule->IsDirty()) question += " Changes you haven't saved will be lost.";
    question += " Anything playing stops while the show reloads.";
    if (wxMessageBox(question, "Restore from Backup", wxYES_NO | wxNO_DEFAULT | wxICON_QUESTION, this) != wxYES) return;

    std::string error;
    if (!ShowBackups::Restore(_showDir, showFile, dlg.GetChosen(), wxDateTime::Now(), error)) {
        spdlog::error("Restoring the show from {} failed: {}", dlg.GetChosen(), error);
        wxMessageBox("The backup was not restored.\n\n" + error, "Restore from Backup", wxOK | wxICON_ERROR, this);
        return;
    }
    spdlog::info("Restored the show from {}.", dlg.GetChosen());
    // the restored show replaces the loaded one, so there is nothing to offer to save when it is unloaded
    __schedule->ClearDirty();
    ReloadShow();
    ValidateWindow();
}

void xScheduleFrame::SaveShowDir() const
{
    wxConfigBase* config = wxConfigBase::Get();
    auto sd = wxString(_showDir);
    spdlog::debug("Saving show folder location {}.", sd.ToStdString());
    if (!config->Write(_("SchedulerLastDir"), sd))
    {
        spdlog::error("Error saving 'SchedulerLastDir'.");
    }
    config->Flush();
}

void xScheduleFrame::LoadShowDir()
{    
    wxConfigBase* config = wxConfigBase::Get();
    spdlog::debug("Config: AppName '{}' Path '{}' Entries {} Groups {} Style {} Vendor '{}'.", 
        config->GetAppName().ToStdString(), config->GetPath().ToStdString(), (int)config->GetNumberOfEntries(), (int)config->GetNumberOfGroups(), config->GetStyle(), config->GetVendorName().ToStdString());

    // get the show directory
    wxString showDir = ScheduleManager::xScheduleShowDir();
    if (showDir == "")
    {
        spdlog::debug("Could not read show folder from 'SchedulerLastDir'.");
        showDir = ScheduleManager::xLightsShowDir();
        if (showDir == "")
        {
            spdlog::debug("Could not read show folder from 'xLights::LastDir'.");
            DirDialog1->SetPath(_showDir);

            if (DirDialog1->ShowModal() == wxID_OK)
            {
                _showDir = DirDialog1->GetPath().ToStdString();
                spdlog::debug("User selected show folder '{}'.", _showDir);
                SaveShowDir();
            }
            else
            {
                _showDir = ".";
            }
        }
        else
        {
            spdlog::debug("Read show folder from 'xLights::LastDir' location {}.", showDir.ToStdString());
            _showDir = showDir.ToStdString();
            SaveShowDir();
        }
    }
    else
    {
        spdlog::debug("Read show folder from 'SchedulerLastDir' location {}.", showDir.ToStdString());
        _showDir = showDir.ToStdString();
    }
}

// Setting a label repaints (and on some platforms re-measures) it even when the text is unchanged, and
// these are updated on every frame or second.
static std::string FormatWhen(const wxDateTime& when)
{
    if (!when.IsValid()) return "Never";

    const wxDateTime today = wxDateTime::Today();
    // whole calendar days, so the 23 and 25 hour days around daylight saving changes don't shift the day
    const long days = std::lround(when.GetDateOnly().GetJDN() - today.GetJDN());
    if (days == 0) return ("Today " + when.Format("%H:%M")).ToStdString();
    if (days == 1) return ("Tomorrow " + when.Format("%H:%M")).ToStdString();
    if (days > 1 && days < 7) return when.Format("%a %H:%M").ToStdString();
    if (when.GetYear() == today.GetYear()) return when.Format("%a %d %b %H:%M").ToStdString();
    return when.Format("%d %b %Y %H:%M").ToStdString();
}

// Schedule end times come back as "YYYY-MM-DD HH:MM"; today's show just the time.
static std::string FormatEndTime(const std::string& end)
{
    wxDateTime dt;
    wxString::const_iterator parsedTo;
    if (!dt.ParseFormat(wxString(end), "%Y-%m-%d %H:%M", &parsedTo)) return end;
    if (dt.GetDateOnly() == wxDateTime::Today()) return dt.Format("%H:%M").ToStdString();
    return FormatWhen(dt);
}

void xScheduleFrame::UpdateTree() const
{
    TreeCtrl_PlayListsSchedules->Freeze();

    void* selected = nullptr;
    wxTreeItemId oldSelection = TreeCtrl_PlayListsSchedules->GetSelection();
    if (oldSelection.IsOk() && TreeCtrl_PlayListsSchedules->GetItemData(oldSelection) != nullptr) {
        selected = ((MyTreeItemData*)TreeCtrl_PlayListsSchedules->GetItemData(oldSelection))->GetData();
    }

    TreeCtrl_PlayListsSchedules->DeleteAllItems();

    wxTreeItemId root = TreeCtrl_PlayListsSchedules->AddRoot("Playlists");

    auto pls = __schedule->GetPlayLists();

    const wxString filter = SearchCtrl_TreeFilter->GetValue().Trim().Trim(false).Lower();
    auto matches = [&filter](const std::string& name) {
        return filter.empty() || wxString(name).Lower().Contains(filter);
    };

    wxTreeItemId newSelection;
    for (const auto& it : pls)
    {
        const bool playlistMatches = matches(it->GetNameNoTime());
        auto schedules = it->GetSchedules();
        if (!playlistMatches && std::none_of(schedules.begin(), schedules.end(), [&](Schedule* sc) { return matches(sc->GetName()); })) {
            continue;
        }

        auto pl = TreeCtrl_PlayListsSchedules->AppendItem(root, PlayListLabel(it), -1, -1, new MyTreeItemData(it));
        if (it == selected) newSelection = pl;

        for (const auto& it2 : schedules)
        {
            if (playlistMatches || matches(it2->GetName())) {
                auto sc = TreeCtrl_PlayListsSchedules->AppendItem(pl, GetScheduleName(it2, __schedule->GetRunningSchedules()), -1, -1, new MyTreeItemData(it2));
                if (it2 == selected) newSelection = sc;
            }
        }
        TreeCtrl_PlayListsSchedules->Expand(pl);
    }
    TreeCtrl_PlayListsSchedules->Expand(root);
    if (newSelection.IsOk()) {
        TreeCtrl_PlayListsSchedules->SelectItem(newSelection);
    }

    TreeCtrl_PlayListsSchedules->Thaw();
    TreeCtrl_PlayListsSchedules->Refresh();
}

std::string xScheduleFrame::GetScheduleName(Schedule* schedule, const std::list<RunningSchedule*>& active, NextTriggers* nextTriggers) const
{
    for (const auto& it : active)
    {
        if (it->GetSchedule()->GetId() == schedule->GetId())
        {
            if (it->IsStopped())
            {
                return schedule->GetName() + " [Stopped]";
            }
        }
    }

    const std::string next = nextTriggers != nullptr ? schedule->GetNextTriggerTime(nextTriggers->Get(schedule)) : schedule->GetNextTriggerTime();
    if (next == "NOW!")
    {
        for (const auto& it : active)
        {
            if (it->GetSchedule()->GetId() == schedule->GetId())
            {
                // a running show that was deactivated and is still finishing has no end time; it starts afresh after that
                const Schedule* s = it->GetSchedule()->IsActive() ? it->GetSchedule() : schedule;
                return schedule->GetName() + " [NOW until " + s->GetNextEndTime() + "]"; // +wxString::Format(" Id:%i", schedule->GetId()).ToStdString();
            }
        }
    }

    return schedule->GetName() + " [" + next + "]"; // +wxString::Format(" Id:%i", schedule->GetId()).ToStdString();
}

void xScheduleFrame::OnTreeCtrl_PlayListsSchedulesItemActivated(wxTreeEvent& event)
{
    EditSelectedItem();
    UpdateUI(true);
}

// a line in the log every 10 minutes (the first after a minute) to show how a long running show is doing
void xScheduleFrame::LogHealth()
{
    auto now = std::chrono::steady_clock::now();
    if (_healthStart == std::chrono::steady_clock::time_point()) {
        _healthStart = now;
        _healthNext = now + std::chrono::minutes(1);
    }
    if (now < _healthNext) return;
    _healthNext = now + std::chrono::minutes(10);

    auto mins = std::chrono::duration_cast<std::chrono::minutes>(now - _healthStart).count();
    std::string playing = "nothing";
    if (PlayList* p = __schedule->GetRunningPlayList(); p != nullptr) {
        playing = p->GetNameNoTime() + (p->GetRunningStep() != nullptr ? " / " + p->GetRunningStep()->GetNameNoTime() : std::string());
    }
    ListenerManager* listeners = __schedule->GetListenerManager();
    spdlog::info("Health: up {}d {}h {}m; {}; {}; output to lights {}; playing {}; web connections {}; listeners {}.",
                 mins / 1440, (mins / 60) % 24, mins % 60, Diagnostics::ProcessStats(), Diagnostics::TakeFrameStats(),
                 __schedule->IsOutputToLights() ? "on" : "off", playing,
                 _webServer != nullptr ? _webServer->GetConnectionCount() : 0,
                 listeners != nullptr ? listeners->Describe() : std::string("none"));
}

void xScheduleFrame::On_timerTrigger(wxTimerEvent& event)
{
    static int last = -1;
    static uint32_t shortFramesSkipped = 0;
    static uint32_t longFrames = 0;

    if (__schedule == nullptr) {
        Diagnostics::FramesPaused();
        return;
    }
    Diagnostics::Activity activity("running a frame");

    // Use a monotonic clock: local time jumps back an hour when daylight saving ends, which made every
    // tick look premature (and skipped) until the clock caught up, stopping output for an hour.
    auto steadyMS = []() { return (long long)std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count(); };
    static long long lastms = steadyMS() - 25;
    long long now = steadyMS();
    long long elapsed = (now - lastms);

    auto logger_frame = spdlog::get("frame");

    logger_frame->trace("Timer: Start frame elapsed {} now {} last {}", elapsed, now, lastms);

    if (elapsed < _timer.GetInterval() / 2)
    {
        // this is premature ... maybe it is a backed up timer event ... lets skip it
        ++shortFramesSkipped;
        // log slow and fast frames infrequently
        if (shortFramesSkipped % 200 == 1) {
            logger_frame->warn("Timer: Frame event fire interval {}ms less than 1/2 frame time {}ms. {} events skipped.", elapsed, _timer.GetInterval() / 2, shortFramesSkipped);
        }
        else {
            logger_frame->debug("Timer: Frame event fire interval {}ms less than 1/2 frame time {}ms. {} events skipped.", elapsed, _timer.GetInterval() / 2, shortFramesSkipped);
        }
        return;
    }

    if (elapsed > _timer.GetInterval() * 4)
    {
        if (lastms != 0 && __schedule->IsOutputToLights())
        {
            ++longFrames;
            // log slow and fast frames infrequently
            if (longFrames % 200 == 1) {
                logger_frame->warn("Timer: Frame interval greater than 200%% of what it should have been [{}] {} : So far {}", _timer.GetInterval() * 2, (int)(now - lastms), longFrames);
            }
            else {
                logger_frame->debug("Timer: Frame interval greater than 200%% of what it should have been [{}] {} : So far {}", _timer.GetInterval() * 2, (int)(now - lastms), longFrames);
            }
            _lastSlow = wxGetUTCTimeMillis();
        }
    }
    lastms = now;

    wxDateTime frameStart = wxDateTime::UNow();

    int rate = __schedule->Frame(_timerOutputFrame, this);

#ifndef WEBOVERLOAD
    if (last != wxDateTime::Now().GetSecond() && _timerOutputFrame)
#endif
    {
        // This log message must be commented out before release!!!
        //spdlog::debug("    Check schedule");

        // update the UI every second
        last = wxDateTime::Now().GetSecond();
        wxCommandEvent event2(EVT_SCHEDULECHANGED);
        wxPostEvent(this, event2);
    }

    CorrectTimer(rate);

    wxDateTime frameEnd = wxDateTime::UNow();
    long ms = (frameEnd - frameStart).GetMilliseconds().ToLong();
    Diagnostics::FrameDone(ms);
    LogHealth();

    if (ms > _timer.GetInterval())
    {
        // we took too long so next frame has to be an output frame
        _timerOutputFrame = true;
        logger_frame->debug("Timer: Frame took too long {} > {} so next frame forced to be output", ms, _timer.GetInterval());
    } else if (!_useHalfFrames) {
        // every frame is an output frame
        _timerOutputFrame = true;
    }
    else
    {
        // output only occurs on alternate timer events
        _timerOutputFrame = !_timerOutputFrame;
    }

    wxCommandEvent event3(EVT_SLOWFRAMEPROCESSING);
    wxPostEvent(this, event3);

    logger_frame->trace("Timer: End Frame: Time {}", ms);
}

void xScheduleFrame::RefreshTreeStates(NextTriggers& nextTriggers)
{
    Diagnostics::Activity activity("updating the playlist tree");
    PlayList* nextpl = nullptr;
    Schedule* nextsch = nullptr;
    __schedule->GetNextScheduledPlayList(&nextpl, &nextsch, nextTriggers);

    // highlight the state of all schedule items in the tree
    wxTreeItemIdValue tid;
    auto root = TreeCtrl_PlayListsSchedules->GetRootItem();
    if (root.IsOk()) {
        for (auto it = TreeCtrl_PlayListsSchedules->GetFirstChild(root, tid); it != nullptr; it = TreeCtrl_PlayListsSchedules->GetNextChild(root, tid)) {
            wxTreeItemIdValue tid2;
            for (auto it2 = TreeCtrl_PlayListsSchedules->GetFirstChild(it, tid2); it2 != nullptr; it2 = TreeCtrl_PlayListsSchedules->GetNextChild(it, tid2)) {
                Schedule* schedule = (Schedule*)((MyTreeItemData*)TreeCtrl_PlayListsSchedules->GetItemData(it2))->GetData();

                wxColour back = wxSystemSettings::GetColour(wxSYS_COLOUR_LISTBOX);
                const bool active = __schedule->IsScheduleActive(schedule);
                if (active) {
                    RunningSchedule* rs = __schedule->GetRunningSchedule();
                    if (rs != nullptr && rs->GetPlayList()->IsRunning() && rs->GetSchedule()->GetId() == schedule->GetId()) {
                        back = StatusFill(ROW_PLAYING);
                    }
                    else {
                        RunningSchedule* r = __schedule->GetRunningSchedule(schedule);
                        wxASSERT(r != nullptr);
                        if (r == nullptr || r->IsStopped()) {
                            // stopped
                            back = StatusFill(ROW_STOPPED);
                        }
                        else {
                            // waiting
                            back = StatusFill(ROW_WAITING);
                        }
                    }
                }

                // the next schedule is blue, but not on a coloured row: blue can't be read there
                const bool next = !active && nextsch != nullptr && schedule->GetId() == nextsch->GetId();
                const wxColour fore = next ? CyanOrBlue() : wxSystemSettings::GetColour(wxSYS_COLOUR_LISTBOXTEXT);

                SetTreeRowIfChanged(TreeCtrl_PlayListsSchedules, it2, GetScheduleName(schedule, __schedule->GetRunningSchedules(), &nextTriggers), back, fore);
            }
        }
    }
}

void xScheduleFrame::UpdateSchedule()
{
    if (__schedule == nullptr) return;
    Diagnostics::Activity activity("checking the schedules");

    wxASSERT(wxThread::IsMain());
    auto logger_frame = spdlog::get("frame");

    wxStopWatch sw;
    logger_frame->debug("Updating the schedule.");

    int rate = __schedule->CheckSchedule();

    logger_frame->debug("Schedule checked {}ms", sw.Time());

    // no Freeze and Thaw of the tree here: with hundreds of schedules they take longer than a frame, and a row that
    // changes is redrawn by itself
    NextTriggers nextTriggers;
    RefreshTreeStates(nextTriggers);

    logger_frame->debug("    Tree updated {}ms", sw.Time());

    UpdateUpcoming(nextTriggers);
    UpdateCalendar();

    CorrectTimer(rate);

    // Ensure I am firing on the minute
    if (wxDateTime::Now().GetSecond() != 0)     {
        int time = (60 - wxDateTime::Now().GetSecond()) * 1000;
        if (time == 0) time = 1;
        _timerSchedule.Start(time, false);
    }
    else if (_timerSchedule.GetInterval() != 60000)     {
        _timerSchedule.Start(60000, false);
    }

    logger_frame->debug("    Timers sorted {}ms", sw.Time());

    UpdateUI(false, &nextTriggers);

    logger_frame->debug("    Schedule updated {}ms", sw.Time());
}

void xScheduleFrame::On_timerScheduleTrigger(wxTimerEvent& event)
{
    if (__schedule == nullptr) return;

    if (__schedule->IsFPPRemoteOrMaster()) {
        SyncFPP::Ping(__schedule->IsSlave(), __schedule->GetForceLocalIP());
    }
    UpdateSchedule();
}

void xScheduleFrame::ValidateWindow()
{
    if (__schedule->GetOptions()->GetAPIOnly()) {
        MenuItem_WebInterface->Enable(false);
    }
    else     {
        MenuItem_WebInterface->Enable(true);
    }

    wxTreeItemId treeitem = TreeCtrl_PlayListsSchedules->GetSelection();
    if (IsPlayList(treeitem) || IsSchedule(treeitem)) {
        Button_Clone->Enable();
        Button_Delete->Enable();
        Button_Edit->Enable();
    }
    else     {
        Button_Clone->Enable(false);
        Button_Delete->Enable(false);
        Button_Edit->Enable(false);
    }

    if (IsPlayList(treeitem))     {
        Button_Schedule->Enable();
    }
    else     {
        Button_Schedule->Disable();
    }

    if (__schedule->GetBackgroundPlayList() == nullptr) {
        MenuItem_BackgroundPlaylist->Check(false);
    }
    else     {
        MenuItem_BackgroundPlaylist->Check();
    }
}

void xScheduleFrame::OnMenuItem_OptionsSelected(wxCommandEvent& event)
{
    OptionsDialog dlg(this, __schedule->GetCommandManager(), __schedule->GetOptions());

    int oldport = __schedule->GetOptions()->GetWebServerPort();

    if (dlg.ShowModal() == wxID_OK) {
        if (oldport != __schedule->GetOptions()->GetWebServerPort() || _webServer == nullptr) {
            if (_webServer != nullptr) {
                delete _webServer;
            }
            _webServer = new WebServer(__schedule->GetOptions()->GetWebServerPort(), __schedule->GetOptions()->GetAPIOnly(),
                __schedule->GetOptions()->GetPassword(), __schedule->GetOptions()->GetPasswordTimeout(), __schedule->GetOptions()->GetAllowUnauth(), __schedule->GetOptions()->GetDefaultPage());
        }
        else {
            _webServer->SetAPIOnly(__schedule->GetOptions()->GetAPIOnly());
            _webServer->SetPassword(__schedule->GetOptions()->GetPassword());
            _webServer->SetPasswordTimeout(__schedule->GetOptions()->GetPasswordTimeout());
            _webServer->SetAllowUnauthenticatedPagesToBypassLogin(__schedule->GetOptions()->GetAllowUnauth());
            _webServer->SetDefaultPage(__schedule->GetOptions()->GetDefaultPage());
        }

        for (const auto c : __schedule->GetOutputManager()->GetControllers()) {
            c->TempDisable(false);
        }

        __schedule->GetSyncManager()->ReloadOptions();

        Schedule::SetLocation(__schedule->GetOptions()->GetLocation());
        Holidays::SetCountry(Holidays::ResolveCountry(__schedule->GetOptions()->GetHolidayCountry(), __schedule->GetOptions()->GetCity()));
        __schedule->GetOutputManager()->SetParallelTransmission(__schedule->GetOptions()->IsParallelTransmission());
        OutputManager::SetRetryOpen(__schedule->GetOptions()->IsRetryOpen());
        __schedule->GetOutputManager()->SetSyncEnabled(__schedule->GetOptions()->IsSync());

        UpdateWebAddressLabel(true);

        VideoReader::SetHardwareAcceleratedVideo(__schedule->GetOptions()->IsHardwareAcceleratedVideo());
        ApplyLogLevel(__schedule->GetOptions()->GetLogLevel());

        __schedule->OptionsChanged();
        __schedule->StartListeners(); // the SMPTE input or the local IP may have changed

        CreateButtons();
    }

    AddIPs();

    UpdateUI();
}

static constexpr int BUTTON_BORDER = 5;

void xScheduleFrame::CreateButton(const std::string& label, const wxColor& c)
{
    wxButton* b = new wxButton(ScrolledWindow_Buttons, ID_BUTTON_USER, wxControl::EscapeMnemonics(label));
    // The colour chosen in Options shows as a swatch beside the label: a native button can't be recoloured
    // on every platform. Black is the default, meaning no colour.
    if (c.IsOk() && c != *wxBLACK) {
        const wxSize size = b->FromDIP(wxSize(6, 16));
        wxBitmap swatch(size, 32);
        swatch.UseAlpha();
        {
            wxMemoryDC dc(swatch);
            dc.SetBackground(*wxTRANSPARENT_BRUSH);
            dc.Clear();
            std::unique_ptr<wxGraphicsContext> gc(wxGraphicsContext::Create(dc));
            if (gc != nullptr) {
                gc->SetPen(*wxTRANSPARENT_PEN);
                gc->SetBrush(wxBrush(c));
                gc->DrawRoundedRectangle(0, 0, size.x, size.y, size.x / 2.0);
            }
        }
        b->SetBitmap(swatch);
        b->SetBitmapMargins(b->FromDIP(4), 0);
    }
    FlexGridSizer4->Add(b, 1, wxALL | wxALIGN_CENTER_HORIZONTAL | wxALIGN_CENTER_VERTICAL, BUTTON_BORDER);
    Connect(ID_BUTTON_USER, wxEVT_COMMAND_BUTTON_CLICKED, (wxObjectEventFunction)&xScheduleFrame::OnButton_UserClick);
}

void xScheduleFrame::CreateButtons()
{
    auto buttons = ScrolledWindow_Buttons->GetChildren();
    for (auto it : buttons) {
        Disconnect(it->GetId(), wxEVT_COMMAND_BUTTON_CLICKED, (wxObjectEventFunction)&xScheduleFrame::OnButton_UserClick);
        FlexGridSizer4->Detach(it);
        delete it;
    }

    auto bs = __schedule->GetOptions()->GetButtons();

    // create some default buttons
    if (bs.size() == 0) {
        __schedule->GetOptions()->AddButton("Play Selected", "Play selected playlist", "", '~', "green", __schedule->GetCommandManager());
        __schedule->GetOptions()->AddButton("Stop All", "Stop all now", "", '~', "red", __schedule->GetCommandManager());
        __schedule->GetOptions()->AddButton("Reset All Schedules", "Restart all schedules", "", '~', "default", __schedule->GetCommandManager());
        __schedule->GetOptions()->AddButton("Next Step", "Next step in current playlist", "", '~', "default", __schedule->GetCommandManager());
        __schedule->GetOptions()->AddButton("End Gracefully", "Jump to play once at end at end of current step and then stop", "", '~', "red", __schedule->GetCommandManager());
        __schedule->GetOptions()->AddButton("Add 10 Mins To Schedule", "Add to the current schedule n minutes", "10", '~', "default", __schedule->GetCommandManager());

        bs = __schedule->GetOptions()->GetButtons();
    }

    for (auto it : bs) {
        // only show not hidden buttons
        if (!wxString(it->GetLabel()).StartsWith("HIDE_") && __schedule->GetCommand(it->GetCommand()) != nullptr) {
            CreateButton(it->GetLabel(), it->GetColor());
        }
    }

    LayoutButtons();
    Layout();
    if (!IsMaximized() && !IsIconized()) {
        // a size that was saved with fewer buttons can be too small now
        wxSize size = GetSize();
        size.IncTo(GetMinSize());
        if (size != GetSize()) SetSize(size);
    }

    UpdateUI();
}

void xScheduleFrame::RateNotification(wxCommandEvent& event)
{
    CorrectTimer(event.GetInt());
}

void xScheduleFrame::StatusMsgNotification(wxCommandEvent& event)
{
    SetTempMessage(event.GetString().ToStdString());
}

void xScheduleFrame::RunAction(wxCommandEvent& event)
{
    const auto [command, parameters] = CommandParameters::SplitAction(event.GetString());

    if (!command.empty()) {
        size_t rate = 0;
        wxString msg;
        __schedule->Action(command, parameters, "", nullptr, nullptr, nullptr, rate, msg);
        if (msg != "") {
            SetTempMessage(msg);
        }
        // a playlist that paused at the end of its step for this command carries on now if the command didn't
        // start anything else (e.g. the song was already queued), rather than at the next schedule check
        wxCommandEvent check(EVT_DOCHECKSCHEDULE);
        wxPostEvent(this, check);
    }
}

// for the command; the menu item is OnMenuItem_ShowFolderSelected
void xScheduleFrame::ChangeShowFolder(wxCommandEvent& event)
{
    if (IsWindowOpen()) { // opened after the command was accepted
        spdlog::warn("The show folder was not changed by a command. {}", WindowOpenMessage());
        return;
    }

    auto newShowFolder = event.GetString();

    if (newShowFolder == "") {
        newShowFolder = __schedule->GetShowDir();
    }
    spdlog::debug("Changing show folder to {}.", newShowFolder.ToStdString());
    _showDir = newShowFolder.ToStdString();
    SaveShowDir();
    ReloadShow(true);
    ValidateWindow();
}

void xScheduleFrame::OnSearchCtrl_TreeFilterText(wxCommandEvent& event)
{
    // wait for a pause in typing before rebuilding the tree
    _treeFilterTimer.StartOnce(250);
}

void xScheduleFrame::OnSearchCtrl_TreeFilterCancel(wxCommandEvent& event)
{
    SearchCtrl_TreeFilter->Clear();
}

void xScheduleFrame::UpdateUpcoming(NextTriggers& nextTriggers)
{
    if (__schedule == nullptr) return;

    enum Kind {
        Playing,
        Waiting,
        Stopped,
        Later,
        Disabled
    };
    struct Row {
        Kind kind = Later;
        wxDateTime when;
        bool next = false;
        std::string whenText;
        std::string schedule;
        std::string playlist;
        std::string status;
    };

    PlayList* nextpl = nullptr;
    Schedule* nextsch = nullptr;
    __schedule->GetNextScheduledPlayList(&nextpl, &nextsch, nextTriggers);
    RunningSchedule* current = __schedule->GetRunningSchedule();

    std::vector<Row> rows;
    for (const auto& pl : __schedule->GetPlayLists()) {
        for (const auto& sc : pl->GetSchedules()) {
            Row r;
            r.schedule = sc->GetName();
            r.playlist = pl->GetNameNoTime();
            if (!sc->GetEnabled()) {
                r.kind = Disabled;
                r.whenText = "-";
                r.status = "Disabled";
            }
            else if (__schedule->IsScheduleActive(sc)) {
                r.whenText = "Now until " + FormatEndTime(sc->GetNextEndTime());
                RunningSchedule* rs = __schedule->GetRunningSchedule(sc);
                if (current != nullptr && current->GetSchedule()->GetId() == sc->GetId() && current->GetPlayList()->IsRunning()) {
                    r.kind = Playing;
                    r.status = "Playing";
                }
                else if (rs == nullptr || rs->IsStopped()) {
                    r.kind = Stopped;
                    r.status = "Stopped";
                }
                else {
                    r.kind = Waiting;
                    r.status = "Waiting - lower priority";
                }
            }
            else {
                r.when = nextTriggers.Get(sc);
                if (r.when.IsValid() && r.when != wxDateTime((time_t)0)) { // the epoch means "no upcoming run"
                    r.kind = Later;
                    r.whenText = FormatWhen(r.when);
                    r.next = nextsch != nullptr && nextsch->GetId() == sc->GetId();
                    r.status = r.next ? "Next" : "";
                }
                else {
                    r.kind = Disabled;
                    r.whenText = "Never";
                }
            }
            rows.push_back(r);
        }
    }

    std::stable_sort(rows.begin(), rows.end(), [](const Row& a, const Row& b) {
        if (a.kind != b.kind) return a.kind < b.kind;
        if (a.kind == Later) return a.when < b.when;
        return false;
    });

    std::string signature;
    for (const auto& r : rows) {
        signature += r.whenText + "|" + r.schedule + "|" + r.playlist + "|" + r.status + "\n";
    }
    if (signature == _upcomingSignature) return;
    _upcomingSignature = signature;

    ListView_Upcoming->Freeze();
    ListView_Upcoming->DeleteAllItems();
    long i = 0;
    for (const auto& r : rows) {
        ListView_Upcoming->InsertItem(i, r.whenText);
        ListView_Upcoming->SetItem(i, 1, r.schedule);
        ListView_Upcoming->SetItem(i, 2, r.playlist);
        ListView_Upcoming->SetItem(i, 3, r.status);
        switch (r.kind) {
        case Playing:
            ListView_Upcoming->SetItemBackgroundColour(i, StatusFill(ROW_PLAYING));
            break;
        case Waiting:
            ListView_Upcoming->SetItemBackgroundColour(i, StatusFill(ROW_WAITING));
            break;
        case Stopped:
            ListView_Upcoming->SetItemBackgroundColour(i, StatusFill(ROW_STOPPED));
            break;
        case Later:
            if (r.next) ListView_Upcoming->SetItemTextColour(i, CyanOrBlue());
            break;
        case Disabled:
            ListView_Upcoming->SetItemTextColour(i, wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
            break;
        }
        ++i;
    }
    for (int c = 0; c < 4; ++c) {
        ListView_Upcoming->SetColumnWidth(c, wxLIST_AUTOSIZE_USEHEADER);
    }
    ListView_Upcoming->Thaw();
}

void xScheduleFrame::UpdateCalendar(bool force)
{
    if (__schedule == nullptr) return;
    if (!force && Notebook_Running->GetCurrentPage() != Panel_Calendar) return;

    const bool inactive = CheckBox_CalendarInactive->IsChecked();
    const auto show = __schedule->GetCalendarShow();
    const auto nights = ScheduleCalendar::NightsFrom(show, CalendarMonthCtrl::FirstShown(_calendarMonth), CalendarMonthCtrl::NightsShown, inactive);

    auto range = [](const ScheduleCalendar::Window& w) {
        return CalendarNightDialog::FormatShortTime(w.start) + " - " + CalendarNightDialog::FormatShortTime(w.end);
    };

    std::vector<CalendarMonthNight> cells;
    std::string signature = _calendarMonth.FormatISODate().ToStdString() + (inactive ? "+" : "-") + wxDateTime::Today().FormatISODate().ToStdString();
    wxString summary;
    for (const auto& n : nights) {
        CalendarMonthNight c;
        c.date = n.date;
        c.holidays = n.holidays;
        c.warning = !n.samePriority.empty();
        c.tip = n.date.Format("%A, ") + n.date.FormatDate();
        if (!n.holidays.empty()) c.tip += "\n" + wxString(n.holidays);
        wxString nightSummary;
        for (const auto& w : n.windows) {
            const auto& e = show.schedules[w.entry];
            const Schedule* s = e.schedule;
            CalendarMonthNight::Bar b;
            b.scheduleId = s->GetId();
            b.colourIndex = w.entry;
            b.label = CalendarNightDialog::FormatShortTime(w.start) + " " + s->GetName();
            b.runs = w.Competes();
            b.skipped = w.skipped;
            wxString state = w.skipped ? " (skipped this night)" : !w.enabled ? " (inactive)" : "";
            b.tip = wxString(s->GetName()) + state + "\n" + range(w) + "\nPlaylist " + show.playlists[e.playlist].name +
                    wxString::Format(", priority %d", s->GetPriority()) + "\nDouble-click to edit the schedule";
            c.tip += "\n" + range(w) + "  " + s->GetName() + state;
            nightSummary += (nightSummary.empty() ? "" : ",  ") + wxString(s->GetName()) + " " + range(w) + state;
            c.bars.push_back(b);
            signature += std::to_string(b.scheduleId) + b.label.ToStdString() + b.tip.ToStdString();
        }
        for (const auto& [a, b] : n.samePriority) {
            c.tip += "\n" + wxString(show.schedules[n.windows[a].entry].schedule->GetName()) + " and " + show.schedules[n.windows[b].entry].schedule->GetName() +
                     " overlap at the same priority: the one that starts first plays";
        }
        c.tip += "\nDouble-click to see what plays";
        signature += c.tip.ToStdString() + "|";
        if (n.date.IsSameDate(Calendar_Month->GetSelection())) {
            summary = n.date.Format("%a ") + n.date.FormatDate() + ":  " + (nightSummary.empty() ? wxString("no schedules") : nightSummary);
        }
        cells.push_back(std::move(c));
    }

    if (signature != _calendarSignature) {
        _calendarSignature = signature;
        Calendar_Month->SetNights(_calendarMonth, cells);
    }
    SetLabelIfChanged(StaticText_CalendarMonth, _calendarMonth.Format("%B %Y"));
    SetLabelIfChanged(StaticText_CalendarNight, wxControl::EscapeMnemonics(summary));
    StaticText_CalendarNight->SetToolTip(summary);
}

void xScheduleFrame::ShowCalendarMonth(const wxDateTime& date)
{
    Calendar_Month->SetSelection(date);
    wxDateTime month = date.GetDateOnly();
    month.SetDay(1);
    _calendarMonth = month;
    UpdateCalendar(true);
}

void xScheduleFrame::OpenCalendarNight(const wxDateTime& night)
{
    if (__schedule == nullptr) return;
    CalendarNightDialog dlg(this, night, [this](wxUint32 id) { EditScheduleById(id); });
    dlg.ShowModal();
}

void xScheduleFrame::OnButton_CalendarCheckClick(wxCommandEvent& event)
{
    if (__schedule == nullptr) return;
    SeasonCheckDialog dlg(this, Calendar_Month->GetSelection(), [this](wxUint32 id) { EditScheduleById(id); },
                          [this](const wxDateTime& night) {
                              ShowCalendarMonth(night);
                              OpenCalendarNight(night);
                          });
    dlg.ShowModal();
}

// right-click on a night: open it, or add a schedule for it to a playlist
void xScheduleFrame::ShowCalendarNightMenu(const wxDateTime& night)
{
    if (__schedule == nullptr) return;
    const auto playlists = __schedule->GetPlayLists();

    wxMenu menu;
    const int openId = wxWindow::NewControlId();
    menu.Append(openId, "Open " + night.Format("%a ") + night.FormatDate() + "...");
    std::vector<std::pair<int, PlayList*>> addIds;
    wxMenu* add = new wxMenu();
    for (auto* pl : playlists) {
        addIds.emplace_back(wxWindow::NewControlId(), pl);
        add->Append(addIds.back().first, wxControl::EscapeMnemonics(pl->GetNameNoTime()) + "...");
    }
    wxMenuItem* addItem = menu.AppendSubMenu(add, "Add a Schedule for This Night");
    addItem->Enable(!addIds.empty());

    const int chosen = Calendar_Month->GetPopupMenuSelectionFromUser(menu);
    if (chosen == openId) {
        OpenCalendarNight(night);
    } else {
        for (const auto& [mid, pl] : addIds) {
            if (mid == chosen) {
                AddScheduleTo(pl, night);
                break;
            }
        }
    }
    for (const auto& [mid, pl] : addIds) wxWindow::UnreserveControlId(mid);
    wxWindow::UnreserveControlId(openId);
}

void xScheduleFrame::EditScheduleById(wxUint32 id)
{
    if (__schedule == nullptr) return;
    Schedule* schedule = __schedule->GetScheduleById(id);
    if (schedule == nullptr) return;
    std::string playListName;
    for (const auto& pl : __schedule->GetPlayLists()) {
        for (const auto& s : pl->GetSchedules()) {
            if (s == schedule) playListName = pl->GetRawName();
        }
    }
    if (schedule->Configure(this, playListName) != nullptr) {
        auto rs = __schedule->GetRunningSchedule(schedule);
        if (rs != nullptr) rs->Update(*schedule);
    }
    UpdateSchedule();
    UpdateCalendar(true);
}

void xScheduleFrame::OnButton_CalendarPreviousClick(wxCommandEvent& event)
{
    ShowCalendarMonth(Calendar_Month->GetSelection() - wxDateSpan::Month());
}

void xScheduleFrame::OnButton_CalendarNextClick(wxCommandEvent& event)
{
    ShowCalendarMonth(Calendar_Month->GetSelection() + wxDateSpan::Month());
}

void xScheduleFrame::OnButton_CalendarTodayClick(wxCommandEvent& event)
{
    ShowCalendarMonth(wxDateTime::Today());
}

void xScheduleFrame::OnCheckBox_CalendarInactiveClick(wxCommandEvent& event)
{
    UpdateCalendar(true);
}

void xScheduleFrame::OnNotebook_RunningPageChanged(wxNotebookEvent& event)
{
    UpdateCalendar();
    event.Skip();
}

void xScheduleFrame::GetActionSelection(PlayList*& playlist, PlayListStep*& step, Schedule*& schedule)
{
    playlist = nullptr;
    step = nullptr;
    schedule = nullptr;

    wxTreeItemId treeitem = TreeCtrl_PlayListsSchedules->GetSelection();
    if (IsPlayList(treeitem)) {
        playlist = (PlayList*)((MyTreeItemData*)TreeCtrl_PlayListsSchedules->GetItemData(treeitem))->GetData();
    }
    else if (IsSchedule(treeitem)) {
        schedule = (Schedule*)((MyTreeItemData*)TreeCtrl_PlayListsSchedules->GetItemData(treeitem))->GetData();
        playlist = (PlayList*)((MyTreeItemData*)TreeCtrl_PlayListsSchedules->GetItemData(TreeCtrl_PlayListsSchedules->GetItemParent(treeitem)))->GetData();
    }
    if (playlist == nullptr && __schedule->GetRunningPlayList() != nullptr) playlist = __schedule->GetPlayList(__schedule->GetRunningPlayList()->GetId());

    if (playlist != nullptr) {
        int selected = ListView_Running->GetFirstSelected();
        if (selected >= 0) {
            int stepid = (int)ListView_Running->GetItemData(selected);
            if (stepid >= 0) {
                step = playlist->GetStep(stepid);
            }
        }
    }
}

void xScheduleFrame::OnButton_UserClick(wxCommandEvent& event)
{
    PlayList* playlist = nullptr;
    PlayListStep* step = nullptr;
    Schedule* schedule = nullptr;
    GetActionSelection(playlist, step, schedule);

    size_t rate = _timer.GetInterval();
    wxString msg = "";
    const wxString label = ((wxButton*)event.GetEventObject())->GetLabelText();
    Diagnostics::CommandSource source("button " + label.ToStdString());
    __schedule->Action(label, playlist, step, schedule, rate, msg);

    CorrectTimer(rate);

    UpdateSchedule();
    UpdateUI();
}

void xScheduleFrame::RunCommand(const std::string& command)
{
    PlayList* playlist = nullptr;
    PlayListStep* step = nullptr;
    Schedule* schedule = nullptr;
    GetActionSelection(playlist, step, schedule);

    size_t rate = _timer.GetInterval();
    wxString msg = "";
    Diagnostics::CommandSource source("the main window");
    if (!__schedule->Action(command, "", "", playlist, step, schedule, rate, msg) && msg != "") {
        SetTempMessage(msg.ToStdString());
    }

    CorrectTimer(rate);

    UpdateSchedule();
    UpdateUI();
}

void xScheduleFrame::OnBitmapButton_PriorClick(wxCommandEvent& event)
{
    RunCommand("Prior step in current playlist");
}

void xScheduleFrame::OnBitmapButton_PlayPauseClick(wxCommandEvent& event)
{
    PlayList* p = __schedule->GetRunningPlayList();
    RunCommand(p != nullptr && p->IsRunning() ? "Pause" : "Play selected playlist");
}

void xScheduleFrame::OnBitmapButton_StopClick(wxCommandEvent& event)
{
    RunCommand("Stop");
}

void xScheduleFrame::OnBitmapButton_NextClick(wxCommandEvent& event)
{
    RunCommand("Next step in current playlist");
}

void xScheduleFrame::SetTempMessage(const std::string& msg)
{
    _statusSetAt = wxDateTime::Now();
    StatusBar1->SetStatusText(msg);
}

// returns the name of the plugin associated with the given web folder or blank if not running
std::string xScheduleFrame::GetWebPluginRequest(const std::string& request)
{
    for (auto it : _pluginManager.GetPlugins()) {
        if (wxString(_pluginManager.GetVirtualWebFolder(it)).Lower() == request) {
            return it;
        }
    }
    return "";
}

void xScheduleFrame::ManipulateBuffer(uint8_t* buffer, size_t bufferSize)
{
    _pluginManager.ManipulateBuffer(buffer, bufferSize);
}

void xScheduleFrame::TurnOffPlugin(const std::string& label)
{
    std::string plugin = _pluginManager.GetPluginFromLabel(label);
    if (plugin.empty()) {
        spdlog::warn("Request to turn off unknown plugin '{}'.", label);
        return;
    }
    spdlog::debug("Plugin '{}' asked to be turned off.", plugin);
    _pluginManager.StopPlugin(plugin);
    wxConfigBase::Get()->Write(_("Plugin") + plugin, false);
    PluginStateChanged();
}

void xScheduleFrame::PluginStateChanged()
{
    auto menuItems = Menu_Plugins->GetMenuItems();

    for (const auto& it : menuItems) {
        if (!it->IsCheckable()) continue;
        auto label = it->GetItemLabelText();
        auto plugin = _pluginManager.GetPluginFromLabel(label);

        if (plugin != "" && _pluginManager.IsStarted(plugin)) {
            it->Check(true);
        }
        else {
            it->Check(false);
        }
    }
}

wxString xScheduleFrame::ProcessPluginRequest(const wxString& plugin, const wxString& command, const wxString& parameters, const wxString& data, const wxString& reference)
{
    std::wstring res;
    _pluginManager.HandleWeb(plugin.ToStdString(), command.ToStdString(), parameters, data, reference, res);
    return wxString(res);
}

void xScheduleFrame::OnMenuItem_ViewLogSelected(wxCommandEvent& event)
{
    FlushLog();
    [[maybe_unused]] wxString dir;
    wxString fileName = "xschedule_spdlog.log";
#ifdef __WXMSW__
    wxGetEnv("APPDATA", &dir);
    wxString filename = dir + "/" + fileName;
#endif
#ifdef __LINUX__
    wxString filename = wxString::FromUTF8((GetLogFileFolder() / fileName.ToStdString()).string());
#endif
    wxString fn = "";
    if (wxFile::Exists(filename)) {
        fn = filename;
    }
#ifdef __LINUX__
    else if (wxFile::Exists("/tmp/" + fileName)) {
        fn = "/tmp/" + fileName; // where versions before 2026.09 logged
    }
#endif
    else if (wxFile::Exists(wxFileName(_showDir, fileName).GetFullPath())) {
        fn = wxFileName(_showDir, fileName).GetFullPath();
    }
    else if (wxFile::Exists(wxFileName(wxGetCwd(), fileName).GetFullPath())) {
        fn = wxFileName(wxGetCwd(), fileName).GetFullPath();
    }

    if (fn != "" && OpenTextFile(fn)) {
        spdlog::debug("Viewing log file {}.", fn.ToStdString());
    } else {
        spdlog::warn("Unable to view log file {}.", fn.ToStdString());
        wxMessageBox(wxString::Format("Unable to show log file '%s'.", fn), _("Error"));
    }
}

// Puts the user buttons in as many columns as fit. When they need more rows than there is room for, they scroll.
void xScheduleFrame::LayoutButtons()
{
    const auto buttons = ScrolledWindow_Buttons->GetChildren();
    std::vector<int> widths;
    int rowHeight = 0;
    for (const auto& it : buttons) {
        const wxSize size = it->GetBestSize() + wxSize(2 * BUTTON_BORDER, 2 * BUTTON_BORDER);
        widths.push_back(size.x);
        rowHeight = std::max(rowHeight, size.y);
    }
    const int widest = widths.empty() ? 0 : *std::max_element(widths.begin(), widths.end());
    const int scrollBar = wxSystemSettings::GetMetric(wxSYS_VSCROLL_X, this);

    // the smallest window still has room for the panes and two rows of buttons, but is never larger than the screen
    SplitterWindow1->SetMinSize(wxDefaultSize);
    auto needed = [&](int rows) {
        ScrolledWindow_Buttons->SetMinSize(wxSize(widest + scrollBar, rows * rowHeight));
        return FlexGridSizer1->CalcMin();
    };
    const wxSize panes = needed(0);
    const wxSize smallest = ClientToWindowSize(needed(std::min(2, ButtonRows(widths.size(), ButtonColumns(widths, panes.x)))));
    const wxSize smallestOnScreen = FitWindowSize(smallest, wxDefaultSize, GetScreenSize(this));
    SetMinSize(smallestOnScreen);
    const int least = smallestOnScreen.y < smallest.y ? 1 : 2;

    // the buttons get at most a quarter of the window
    const wxSize client = GetClientSize();
    const int room = std::min(client.y / 4, client.y - panes.y);
    int columns = ButtonColumns(widths, client.x);
    int shown = VisibleButtonRows(ButtonRows(widths.size(), columns), rowHeight, room, least);
    if (shown < ButtonRows(widths.size(), columns)) {
        columns = ButtonColumns(widths, client.x - scrollBar);
        shown = VisibleButtonRows(ButtonRows(widths.size(), columns), rowHeight, room, least);
    }
    FlexGridSizer4->SetCols(columns);
    FlexGridSizer4->SetRows(ButtonRows(widths.size(), columns));
    ScrolledWindow_Buttons->SetScrollRate(0, rowHeight);
    ScrolledWindow_Buttons->SetMinSize(wxSize(widest + scrollBar, shown * rowHeight));
    ScrolledWindow_Buttons->FitInside();

    // a sizer cuts off what is at the bottom when there is too little room, so the panes give way instead
    const int missing = FlexGridSizer1->CalcMin().y - client.y;
    if (missing > 0) SplitterWindow1->SetMinSize(wxSize(-1, std::max(1, SplitterWindow1->GetBestSize().y - missing)));
}

void xScheduleFrame::OnResize(wxSizeEvent& event)
{
    LayoutButtons();
    Layout();
}

void xScheduleFrame::OnListView_PingMouseMove(wxMouseEvent& event)
{
    int flags = wxLIST_HITTEST_ONITEM;
    long item = ListView_Ping->HitTest(event.GetPosition(), flags, nullptr);
    if (item != wxNOT_FOUND) {
        auto p = _pinger->GetPingerByIndex(item);
        if (p != nullptr) {
            if (ListView_Ping->GetToolTipText() != p->GetIP()) {
                ListView_Ping->SetToolTip(p->GetIP());
            }
        }
        else {
            bool found = false;
            auto itemtext = ListView_Ping->GetItemText(item);
            for (const auto& it : __schedule->GetOutputManager()->GetControllers()) {
                if (it->GetName() == itemtext.ToStdString()) {
                    auto serial = dynamic_cast<ControllerSerial*>(it);
                    if (serial != nullptr) {
                        auto port = serial->GetPort();
                        if (ListView_Ping->GetToolTipText() != port) {
                            ListView_Ping->SetToolTip(port);
                        }
                        found = true;
                        break;
                    }
                }
            }
            if (!found) {
                if (ListView_Ping->GetToolTipText() != "") {
                    ListView_Ping->SetToolTip("");
                }
            }
        }
    }
    else {
        if (ListView_Ping->GetToolTipText() != "") {
            ListView_Ping->SetToolTip("");
        }
    }
    event.Skip();
}

void xScheduleFrame::OnListView_RunningItemSelected(wxListEvent& event)
{
    UpdateUI(false);
}

void xScheduleFrame::OnListView_RunningItemActivated(wxListEvent& event)
{
    int selected = ListView_Running->GetFirstSelected();

    PlayList* p = __schedule->GetRunningPlayList();

    if (selected >= 0 && p != nullptr && p->GetRunningStep()->GetId() != ListView_Running->GetItemData(selected))
    {
        size_t rate = 0;
        wxString msg;
        Diagnostics::CommandSource source("the main window");
        __schedule->Action("Jump to specified step in current playlist", PlayListStep::GetStepNameWithId((int)ListView_Running->GetItemData(selected)), "", p, nullptr, nullptr, rate, msg);
    }
}

void xScheduleFrame::UpdateStatus(bool force, NextTriggers* nextTriggers)
{
    wxASSERT(wxThread::IsMain());

    wxStopWatch sw;
    auto logger_frame = spdlog::get("frame");
    logger_frame->debug("            Update Status");

    ListView_Running->Freeze();

    // other messages stay for 5 seconds, a notice about the loaded show comes back after them
    const wxString notice = __schedule->GetLoadNotice();
    if (StatusBar1->GetStatusText() != notice && (wxDateTime::Now() - _statusSetAt).GetMilliseconds() > 5000) {
        StatusBar1->SetStatusText(notice);
    }

    logger_frame->debug("            Status Text {}ms", sw.Time());

    static int lastcc = -1;
    static int lastid = -1;
    static int lastrunning = -1;
    static int laststeps = -1;
    // ids (+1, so 0 means none) of the steps last highlighted as running and next
    static wxUIntPtr laststep = 0;
    static wxUIntPtr lastnext = 0;
    PlayList* p = __schedule->GetRunningPlayList();

    if (p == nullptr) {
        wxTreeItemId treeitem = TreeCtrl_PlayListsSchedules->GetSelection();
        if (treeitem.IsOk() && IsPlayList(treeitem)) {
            p = (PlayList*)((MyTreeItemData*)TreeCtrl_PlayListsSchedules->GetItemData(treeitem))->GetData();
        }
    }

    logger_frame->debug("            Got selected playlist {}ms", sw.Time());

    if (p == nullptr) {
        ListView_Running->DeleteAllItems();
        lastcc = -1;
        lastid = -1;
        lastrunning = -1;
        laststeps = -1;
        laststep = 0;
        lastnext = 0;
    }
    else {
        bool rebuilt = false;
        if (force ||
            (int)p->GetId() != lastid ||
            p->GetChangeCount() != lastcc ||
            (int)p->IsRunning() != lastrunning ||
            (int)p->GetSteps().size() != laststeps) {
            lastcc = p->GetChangeCount();
            lastid = p->GetId();
            lastrunning = (int)p->IsRunning();
            laststeps = p->GetSteps().size();
            rebuilt = true;

            ListView_Running->DeleteAllItems();

            int i = 0;
            for (const auto& it : p->GetSteps()) {
                if (!it->GetEveryStep()) {
                    ListView_Running->InsertItem(i, it->GetNameNoTime());
                    ListView_Running->SetItem(i, 1, it->GetStartTime(p));
                    ListView_Running->SetItem(i, 2, it->GetRemoteStartTime(p));
                    ListView_Running->SetItem(i, 3, FormatTime(it->GetLengthMS()));
                    ListView_Running->SetItem(i, 4, it->GetFSEQTimeStamp());
                    ListView_Running->SetItemData(i, it->GetId());
                    ++i;
                }
            }
        }

        PlayListStep* step = p->GetRunningStep();
        PlayListStep* next = nullptr;

        if (!p->IsRandom()) {
            next = p->PeekNextStep();
        }

        bool currenthighlighted = false;
        bool nexthighlighted = false;

        // This runs every second: the rows are only recoloured, and the columns sized (which measures every
        // row), when the list is rebuilt or the running or next step changes. Otherwise only the running
        // step's status text is updated.
        wxUIntPtr stepid = step != nullptr ? (wxUIntPtr)step->GetId() + 1 : 0;
        wxUIntPtr nextid = next != nullptr ? (wxUIntPtr)next->GetId() + 1 : 0;
        bool recolour = rebuilt || stepid != laststep || nextid != lastnext;
        laststep = stepid;
        lastnext = nextid;

        if (step != nullptr && !recolour) {
            long row = ListView_Running->FindItem(-1, (wxUIntPtr)step->GetId());
            if (row >= 0) {
                currenthighlighted = true;
                std::string status = step->GetStatus();
                if (ListView_Running->GetItemText(row, 4) != status) {
                    ListView_Running->SetItem(row, 4, status);
                }
            }
        }
        else if (step != nullptr) {
            for (int i = 0; i < ListView_Running->GetItemCount(); ++i) {
                if (!currenthighlighted && ListView_Running->GetItemData(i) == step->GetId()) {
                    currenthighlighted = true;
                    ListView_Running->SetItem(i, 4, step->GetStatus());
                    if (step->GetAudioManager() != nullptr && AudioManager::GetAudioManager()->IsNoAudio()) {
                        ListView_Running->SetItemBackgroundColour(i, StatusFill(ROW_NO_AUDIO));
                        const std::string noaudio = "Audio not playing due to no audio device found.";
                        if (ListView_Running->GetToolTipText() != noaudio) ListView_Running->SetToolTip(noaudio);
                    }
                    else {
                        ListView_Running->SetItemBackgroundColour(i, StatusFill(ROW_PLAYING));
                        if (ListView_Running->GetToolTipText() != "") ListView_Running->UnsetToolTip();
                    }
                }
                else {
                    if (next != nullptr && !nexthighlighted && next->GetId() == ListView_Running->GetItemData(i)) {
                        nexthighlighted = true;
                        ListView_Running->SetItemBackgroundColour(i, StatusFill(ROW_WAITING));
                    }
                    else {
                        ListView_Running->SetItemBackgroundColour(i, wxSystemSettings::GetColour(wxSYS_COLOUR_LISTBOX));
                    }
                    ListView_Running->SetItem(i, 4, "");
                }
            }
        }

        if (!currenthighlighted)             {
            if (ListView_Running->GetToolTipText() != "") ListView_Running->UnsetToolTip();
        }

        if (recolour) {
            ListView_Running->SetColumnWidth(0, wxLIST_AUTOSIZE);
            if (ListView_Running->GetColumnWidth(0) < ListView_Running->FromDIP(50))
                ListView_Running->SetColumnWidth(0, ListView_Running->FromDIP(50));
            ListView_Running->SetColumnWidth(1, wxLIST_AUTOSIZE);
            if (ListView_Running->GetColumnWidth(1) < ListView_Running->FromDIP(80))
                ListView_Running->SetColumnWidth(1, ListView_Running->FromDIP(80));
            ListView_Running->SetColumnWidth(2, wxLIST_AUTOSIZE);
            if (ListView_Running->GetColumnWidth(2) < ListView_Running->FromDIP(80))
                ListView_Running->SetColumnWidth(2, ListView_Running->FromDIP(80));
            ListView_Running->SetColumnWidth(3, wxLIST_AUTOSIZE);
            if (ListView_Running->GetColumnWidth(3) < ListView_Running->FromDIP(80))
                ListView_Running->SetColumnWidth(3, ListView_Running->FromDIP(80));
            ListView_Running->SetColumnWidth(4, wxLIST_AUTOSIZE);
            if (ListView_Running->GetColumnWidth(4) < ListView_Running->FromDIP(250))
                ListView_Running->SetColumnWidth(4, ListView_Running->FromDIP(250));
        }
    }

    ListView_Running->Thaw();

    logger_frame->debug("            Updated running listview {}ms", sw.Time());

    static int saved = -1;
    static int otl = -1;
    static int scheduled = -1;
    static int random = -1;
    static int plloop = -1;
    static int steploop = -1;
    static int playing = -1;

    if (__schedule->IsOutputToLights()) {
        if (__schedule->GetManualOutputToLights() == -1) {
            if (otl != 2)
                BitmapButton_OutputToLights->SetBitmap(_otlautoon);
            otl = 2;
        }
        else {
            if (otl != 1)
                BitmapButton_OutputToLights->SetBitmap(_otlon);
            otl = 1;
        }
    }
    else {
        if (__schedule->GetManualOutputToLights() == -1) {
            if (otl != 3)
                BitmapButton_OutputToLights->SetBitmap(_otlautooff);
            otl = 3;
        }
        else {
            if (otl != 0)
                BitmapButton_OutputToLights->SetBitmap(_otloff);
            otl = 0;
        }
    }
    const std::string lights = LightsTooltip(__schedule->IsOutputToLights(), __schedule->GetManualOutputToLights());
    if (BitmapButton_OutputToLights->GetToolTipText() != lights)
        BitmapButton_OutputToLights->SetToolTip(lights);

    if (__schedule->IsDirty()) {
        if (saved != 1)
            BitmapButton_Unsaved->SetBitmap(_save);
        if (BitmapButton_Unsaved->GetToolTipText() != "Unsaved changes.")
            BitmapButton_Unsaved->SetToolTip("Unsaved changes.");
        saved = 1;
    }
    else {
        if (saved != 0)
            BitmapButton_Unsaved->SetBitmap(_inactive);
        saved = 0;
    }

    // playback buttons: play/pause shows what a click does
    const int transport = (p == nullptr || !p->IsRunning()) ? 0 : (p->IsPaused() ? 2 : 1);
    if (transport != _transportState) {
        BitmapButton_PlayPause->SetBitmap(transport == 1 ? _transportPause : _transportPlay);
        BitmapButton_PlayPause->SetToolTip(transport == 0 ? "Play selected playlist" : (transport == 1 ? "Pause" : "Resume"));
        _transportState = transport;
    }
    // some commands don't work on a queued song or when following a remote, just like the user buttons
    auto usable = [&](const char* name) {
        Command* c = __schedule->GetCommand(name);
        wxString msg;
        PlayList* playlist = nullptr;
        PlayListStep* step = nullptr;
        Schedule* schedule = nullptr;
        GetActionSelection(playlist, step, schedule);
        return c != nullptr && c->IsValid("", playlist, step, schedule, __schedule, msg, __schedule->IsQueuedPlaylistRunning());
    };
    BitmapButton_Prior->Enable(transport != 0 && usable("Prior step in current playlist"));
    BitmapButton_PlayPause->Enable(usable(transport == 0 ? "Play selected playlist" : "Pause"));
    BitmapButton_Stop->Enable(transport != 0 && usable("Stop"));
    BitmapButton_Next->Enable(transport != 0 && usable("Next step in current playlist"));

    if (p == nullptr || !p->IsRunning()) {
        if (scheduled != 0)
            BitmapButton_IsScheduled->SetBitmap(_inactive);
        BitmapButton_IsScheduled->SetToolTip("");
        scheduled = 0;

        if (playing != 0)
            BitmapButton_Playing->SetBitmap(_idle);
        if (BitmapButton_Playing->GetToolTipText() != "Idle.")
            BitmapButton_Playing->SetToolTip("Idle.");
        playing = 0;

        if (plloop != 2)
            BitmapButton_PLLoop->SetBitmap(_inactive);
        plloop = 2;
        BitmapButton_PLLoop->SetToolTip("");

        if (steploop != 2)
            BitmapButton_StepLoop->SetBitmap(_inactive);
        steploop = 2;
        BitmapButton_StepLoop->SetToolTip("");

        if (random != 2)
            BitmapButton_Random->SetBitmap(_inactive);
        BitmapButton_Random->SetToolTip("");
        random = 2;
    }
    else {
        if (__schedule->IsSlave()) {
            if (scheduled != 13)
                BitmapButton_IsScheduled->SetBitmap(_falconremote);
            scheduled = 13;
        }
        else if (__schedule->IsCurrentPlayListScheduled()) {
            if (scheduled != 1)
                BitmapButton_IsScheduled->SetBitmap(_scheduled);
            if (BitmapButton_IsScheduled->GetToolTipText() != "Scheduled playlist playing.")
                BitmapButton_IsScheduled->SetToolTip("Scheduled playlist playing.");
            scheduled = 1;
        }
        else if (__schedule->IsQueuedPlaylistRunning()) {
            if (scheduled != 4)
                BitmapButton_IsScheduled->SetBitmap(_queued);
            if (BitmapButton_IsScheduled->GetToolTipText() != "Queued playlist playing.")
                BitmapButton_IsScheduled->SetToolTip("Queued playlist playing.");
            scheduled = 4;
        }
        else {
            if (scheduled != 2)
                BitmapButton_IsScheduled->SetBitmap(_notscheduled);
            if (BitmapButton_IsScheduled->GetToolTipText() != "Manually started playlist playing.")
                BitmapButton_IsScheduled->SetToolTip("Manually started playlist playing.");
            scheduled = 2;
        }

        if (p->IsPaused()) {
            if (playing != 2)
                BitmapButton_Playing->SetBitmap(_paused);
            if (BitmapButton_Playing->GetToolTipText() != "Paused.")
                BitmapButton_Playing->SetToolTip("Paused.");
            playing = 2;
        }
        else {
            if (playing != 1)
                BitmapButton_Playing->SetBitmap(_playing);
            if (BitmapButton_Playing->GetToolTipText() != "Playing.")
                BitmapButton_Playing->SetToolTip("Playing.");
            playing = 1;
        }

        if (p->IsLooping()) {
            if (plloop != 1)
                BitmapButton_PLLoop->SetBitmap(_pllooped);
            if (BitmapButton_PLLoop->GetToolTipText() != "Playlist looping.")
                BitmapButton_PLLoop->SetToolTip("Playlist looping.");
            plloop = 1;
        }
        else {
            if (plloop != 0)
                BitmapButton_PLLoop->SetBitmap(_plnotlooped);
            if (BitmapButton_PLLoop->GetToolTipText() != "Playlist not looping.")
                BitmapButton_PLLoop->SetToolTip("Playlist not looping.");
            plloop = 0;
        }

        if (p->IsStepLooping()) {
            if (steploop != 1)
                BitmapButton_StepLoop->SetBitmap(_plsteplooped);
            if (BitmapButton_StepLoop->GetToolTipText() != "Playlist step looping.")
                BitmapButton_StepLoop->SetToolTip("Playlist step looping.");
            steploop = 1;
        }
        else {
            if (steploop != 0)
                BitmapButton_StepLoop->SetBitmap(_plstepnotlooped);
            if (BitmapButton_StepLoop->GetToolTipText() != "Playlist step not looping.")
                BitmapButton_StepLoop->SetToolTip("Playlist step not looping.");
            steploop = 0;
        }

        if (p->IsRandom()) {
            if (random != 1)
                BitmapButton_Random->SetBitmap(_random);
            if (BitmapButton_Random->GetToolTipText() != "Randomly choosing steps.")
                BitmapButton_Random->SetToolTip("Randomly choosing steps.");
            random = 1;
        }
        else {
            if (random != 0)
                BitmapButton_Random->SetBitmap(_notrandom);
            if (BitmapButton_Random->GetToolTipText() != "Sequentially played steps.")
                BitmapButton_Random->SetToolTip("Sequentially played steps.");
            random = 0;
        }
    }

    logger_frame->debug("            Updated toolbar {}ms", sw.Time());

    // update each button based on current status

    PlayList* playlist = nullptr;
    Schedule* schedule = nullptr;

    wxTreeItemId treeitem = TreeCtrl_PlayListsSchedules->GetSelection();

    if (IsPlayList(treeitem)) {
        playlist = (PlayList*)((MyTreeItemData*)TreeCtrl_PlayListsSchedules->GetItemData(treeitem))->GetData();
    }
    else if (IsSchedule(treeitem)) {
        schedule = (Schedule*)((MyTreeItemData*)TreeCtrl_PlayListsSchedules->GetItemData(treeitem))->GetData();
        playlist = (PlayList*)((MyTreeItemData*)TreeCtrl_PlayListsSchedules->GetItemData(TreeCtrl_PlayListsSchedules->GetItemParent(treeitem)))->GetData();
    }

    if (playlist == nullptr && __schedule->GetRunningPlayList() != nullptr) playlist = __schedule->GetPlayList(__schedule->GetRunningPlayList()->GetId());

    PlayListStep* step = nullptr;
    if (playlist != nullptr) {
        int selected = ListView_Running->GetFirstSelected();
        if (selected >= 0) {
            int stepid = (int)ListView_Running->GetItemData(selected);
            if (stepid >= 0) {
                step = playlist->GetStep(stepid);
            }
        }
    }

    auto buttons = ScrolledWindow_Buttons->GetChildren();
    for (auto it = buttons.begin(); it != buttons.end(); ++it) {
        UserButton* b = __schedule->GetOptions()->GetButton(wxControl::GetLabelText((*it)->GetLabel()).ToStdString());

        if (b != nullptr) {
            wxString parameters = __schedule->GetCommandManager()->JoinParameters(b->GetCommand(), b->GetParameters(), "", "");
            Command* c = b->GetCommandObj();
            wxString msg;
            if (c != nullptr && c->IsValid(parameters, playlist, step, schedule, __schedule, msg, __schedule->IsQueuedPlaylistRunning())) {
                (*it)->Enable();
            }
            else {
                (*it)->Enable(false);
            }
        }
        else {
            (*it)->Enable(false);
        }
    }

    logger_frame->debug("            Updated buttons {}ms", sw.Time());

    SetPercentIfChanged(Button_Volume, __schedule->GetVolume());
    UpdateNowPlaying(nextTriggers);

    SetLabelIfChanged(StaticText_Time, wxDateTime::Now().FormatTime());

    SendStatus();

    logger_frame->debug("            Status Sent {}ms", sw.Time());
}

// The strip under the toolbar: what is playing, how far it is, why it plays and what comes next. This runs every second.
void xScheduleFrame::UpdateNowPlaying(NextTriggers* nextTriggers)
{
    wxString title = "Nothing playing";
    wxString time;
    wxString detail;
    int progress = 0;

    PlayList* p = __schedule->GetRunningPlayList();
    PlayListStep* step = p != nullptr && p->IsRunning() ? p->GetRunningStep() : nullptr;
    if (step != nullptr) {
        title = step->GetNameNoTime();
        const size_t length = step->GetLengthMS();
        const size_t position = step->GetPosition();
        time = FormatTime(position);
        if (length > 0) {
            time += " / " + FormatTime(length);
            progress = (int)(std::min(position, length) * 1000 / length);
        }

        detail = p->GetNameNoTime();
        RunningSchedule* rs = __schedule->GetRunningSchedule();
        if (__schedule->IsSlave()) {
            detail += "  -  following a remote";
        } else if (__schedule->IsCurrentPlayListScheduled() && rs != nullptr) {
            detail += "  -  schedule " + rs->GetSchedule()->GetName();
            // a schedule that was deactivated and is still finishing has no end time
            wxDateTime end;
            if (end.ParseFormat(rs->GetSchedule()->GetNextEndTime(), "%Y-%m-%d %H:%M")) {
                detail += " until " + (end.IsSameDate(wxDateTime::Now()) ? end.Format("%H:%M").ToStdString() : FormatWhen(end));
            }
        } else if (__schedule->IsQueuedPlaylistRunning()) {
            detail += "  -  queued";
        } else {
            detail += "  -  started manually";
        }
        PlayListStep* next = p->IsRandom() ? nullptr : p->PeekNextStep();
        if (next != nullptr) {
            detail += "  -  next: " + next->GetNameNoTime();
        }
        if (p->IsPaused()) {
            detail = "Paused  -  " + detail;
        }
    } else {
        PlayList* nextPlayList = nullptr;
        Schedule* nextSchedule = nullptr;
        NextTriggers own;
        NextTriggers& next = nextTriggers != nullptr ? *nextTriggers : own;
        __schedule->GetNextScheduledPlayList(&nextPlayList, &nextSchedule, next);
        if (nextPlayList != nullptr && nextSchedule != nullptr) {
            // not one that is on now but was stopped
            const wxDateTime when = next.Get(nextSchedule);
            if (when.IsValid() && when > wxDateTime::Now()) {
                detail = "Next: " + nextPlayList->GetNameNoTime() + "  -  schedule " + nextSchedule->GetName() + "  -  " + FormatWhen(when);
            }
        }
    }

    // names can hold an &, which must not turn into a shortcut
    auto show = [](wxStaticText* label, const wxString& text) {
        if (label->GetLabelText() != text) {
            label->SetLabelText(text);
            return true;
        }
        return false;
    };
    if (show(StaticText_NowPlayingStep, title)) StaticText_NowPlayingStep->SetToolTip(title);
    if (show(StaticText_NowPlayingDetail, detail)) StaticText_NowPlayingDetail->SetToolTip(detail);
    const size_t timeLength = StaticText_NowPlayingTime->GetLabelText().length();
    if (show(StaticText_NowPlayingTime, time) && time.length() != timeLength) {
        Panel_NowPlaying->Layout();
    }
    if (Gauge_NowPlaying->GetValue() != progress) {
        Gauge_NowPlaying->SetValue(progress);
    }
}

void xScheduleFrame::OnBitmapButton_OutputToLightsClick(wxCommandEvent& event)
{
    __schedule->ManualOutputToLightsClick(this);
    UpdateUI();
}

void xScheduleFrame::OnBitmapButton_RandomClick(wxCommandEvent& event)
{
    wxString msg = "";
    __schedule->ToggleCurrentPlayListRandom(msg);
    UpdateUI();
}

void xScheduleFrame::OnBitmapButton_PlayingClick(wxCommandEvent& event)
{
    wxString msg = "";
    __schedule->ToggleCurrentPlayListPause(msg);
    UpdateUI();
}

void xScheduleFrame::OnBitmapButton_PLLoopClick(wxCommandEvent& event)
{
    wxString msg = "";
    __schedule->ToggleCurrentPlayListLoop(msg);
    UpdateUI();
}

void xScheduleFrame::OnBitmapButton_StepLoopClick(wxCommandEvent& event)
{
    wxString msg = "";
    __schedule->ToggleCurrentPlayListStepLoop(msg);
    UpdateUI();
}

void xScheduleFrame::OnBitmapButton_IsScheduledClick(wxCommandEvent& event)
{
    // do nothing
    UpdateUI();
}

void xScheduleFrame::OnBitmapButton_UnsavedClick(wxCommandEvent& event)
{
    SaveSchedule();
    UpdateUI();
}

// Only copies without the saved passwords go into the report. They are made in the report's own folder, where the log
// file already is.
static void AddFilesWithoutSecrets(wxDebugReport& report, const std::string& showDir)
{
    const std::string log = GetLogFileName();
    std::vector<std::string> showFiles;
    if (!showDir.empty()) showFiles = { OutputManager::GetNetworksFileName(), ScheduleManager::GetScheduleFile() };

    std::vector<std::string> leftOut;
    const auto files = ReportSecrets::PrepareFiles(showDir, showFiles, report.GetDirectory().ToStdString(), log, leftOut);
    for (const auto& it : showFiles) {
        if (std::find(files.begin(), files.end(), it) != files.end()) report.AddFile(it, it);
    }
    wxString name;
    for (size_t i = 0; report.GetFile(i, &name, nullptr); ++i) {
        if (name == log && std::find(files.begin(), files.end(), log) == files.end()) {
            report.RemoveFile(name);
            if (std::find(leftOut.begin(), leftOut.end(), log) == leftOut.end()) leftOut.push_back(log);
            break;
        }
    }

    if (!leftOut.empty()) {
        wxString text = "Not in this report, as the passwords in it could not be hidden:\n";
        for (const auto& it : leftOut) text += it + "\n";
        report.AddText("left-out.txt", text, "Files left out of this report");
    }
}

void xScheduleFrame::CreateDebugReport(xlCrashHandler* crashHandler)
{
    spdlog::critical("Crash handler called.");
    // the report zips up the log file, so get what is still queued into it first
    FlushLog();
    if (xScheduleFrame::GetScheduleManager() != nullptr) {
        crashHandler->GetDebugReport().SetCompressedFileDirectory(xScheduleFrame::GetScheduleManager()->GetShowDir());
    }

    AddFilesWithoutSecrets(crashHandler->GetDebugReport(), xScheduleFrame::GetScheduleManager() != nullptr ? xScheduleFrame::GetScheduleManager()->GetShowDir() : "");

    if (xScheduleFrame::GetScheduleManager() != nullptr) {
        xScheduleFrame::GetScheduleManager()->CheckScheduleIntegrity(false);
    }

    xlCrashHandler::SendReportOptions sendOption = xlCrashHandler::SendReportOptions::ASK_USER_TO_SEND;

    if (__schedule != nullptr && __schedule->GetOptions() != nullptr)
    {
        std::string const crashBehaviour = __schedule->GetOptions()->GetCrashBehaviour();

        if (crashBehaviour == "Silently exit after sending crash log")
        {
            sendOption = xlCrashHandler::SendReportOptions::ALWAYS_SEND;
        }
        else if (crashBehaviour == "Silently exit without sending crash log")
        {
            sendOption = xlCrashHandler::SendReportOptions::NEVER_SEND;
        }
    }

    crashHandler->ProcessCrashReport(sendOption);
}

// whether the keyboard focus is in a text field (such as the tree filter box), where keys are typing
static bool IsTypingInTextField()
{
    for (wxWindow* w = wxWindow::FindFocus(); w != nullptr && !w->IsTopLevel(); w = w->GetParent()) {
        if (dynamic_cast<wxTextEntryBase*>(w) != nullptr) return true;
    }
    return false;
}

void xScheduleFrame::OnKeyDown(wxKeyEvent& event)
{
    // the frame sees every key before the focused control: leave keys typed into a text field to it
    if (IsTypingInTextField()) {
        event.Skip();
        return;
    }

    if (HandleSpecialKeys(event) || HandleHotkeys(event))
    {
        UpdateUI();
        UpdateSchedule();
        ValidateWindow();
    }
    else
    {
        event.Skip();
    }
}

bool xScheduleFrame::HandleSpecialKeys(wxKeyEvent& event)
{
    if (event.GetSkipped()) return false;

    // these work on what is selected in the tree, so not while something else is being used
    if (!TreeCtrl_PlayListsSchedules->HasFocus()) return false;

    wxChar uc = event.GetUnicodeKey();

    if (event.GetKeyCode() == WXK_DELETE)
    {
        DeleteSelectedItem();
        return true;
    }
    else if (uc == (wxChar)WXK_CONTROL_C || uc == 'C' || uc == 'c')
    {
        if (event.CmdDown() || event.ControlDown()) {
            DoCopy();
            return true;
        }
    }
    else if (uc == (wxChar)WXK_CONTROL_V || uc == 'V' || uc == 'v')
    {
        if (event.CmdDown() || event.ControlDown()) {
            DoPaste();
            return true;
        }
    }

    return false;
}

bool xScheduleFrame::HandleHotkeys(wxKeyEvent& event)
{
    auto bs = __schedule->GetOptions()->GetButtons();

    for (auto it = bs.begin(); it != bs.end(); ++it)
    {
        if (HotkeyMatches((*it)->GetHotkey(), event.GetKeyCode(), event.GetModifiers()))
        {
            // the same playlist, step and schedule as clicking the button
            PlayList* playlist = nullptr;
            PlayListStep* step = nullptr;
            Schedule* schedule = nullptr;
            GetActionSelection(playlist, step, schedule);

            size_t rate = _timer.GetInterval();
            wxString msg = "";
            Diagnostics::CommandSource source("hotkey for button " + (*it)->GetLabel());
            __schedule->Action((*it)->GetLabel(), playlist, step, schedule, rate, msg);

            CorrectTimer(rate);

            UpdateSchedule();
            return true;
        }
    }

    return false;
}

void xScheduleFrame::CorrectTimer(int rate)
{
    if (rate == 0) {
        rate = 50;
        _useHalfFrames = true;
    }
    else {
        _useHalfFrames = rate > 1000 / 30; // slower than 30 fps
    }
    if ((rate - __schedule->GetTimerAdjustment()) / (_useHalfFrames ? 2 : 1) != _timer.GetInterval())
    {
        auto logger_frame = spdlog::get("frame");
        logger_frame->debug("Timer corrected {}", (rate - __schedule->GetTimerAdjustment()) / (_useHalfFrames ? 2 : 1));

        _timer.Start((rate - __schedule->GetTimerAdjustment()) / (_useHalfFrames ? 2 : 1));
    }
}

void xScheduleFrame::OnPluginMenu(wxCommandEvent& event)
{
    std::string plugin = _pluginManager.GetPluginFromId(event.GetId());
    wxConfigBase* config = wxConfigBase::Get();

    if (((wxMenu*)event.GetEventObject())->IsChecked(event.GetId()))
    {
        if (!_pluginManager.StartPlugin(plugin, _showDir, __schedule->GetOptions()->GetOurURL()))
        {
            ((wxMenu*)event.GetEventObject())->Check(event.GetId(), false);
            config->Write(_("Plugin") + plugin, false);
        }
        else
        {
            config->Write(_("Plugin") + plugin, true);
        }
    }
    else {
        _pluginManager.StopPlugin(plugin);
        config->Write(_("Plugin") + plugin, false);
    }
}

void xScheduleFrame::OnBitmapButton_VolumeDownClick(wxCommandEvent& event)
{
    __schedule->AdjustVolumeBy(-10);
    UpdateUI();
}

void xScheduleFrame::OnBitmapButton_VolumeUpClick(wxCommandEvent& event)
{
    __schedule->AdjustVolumeBy(10);
    UpdateUI();
}

void xScheduleFrame::OnButton_VolumeClick(wxCommandEvent& event)
{
    __schedule->ToggleMute();
    UpdateUI();
}

void xScheduleFrame::OnBitmapButton_BrightnessDownClick(wxCommandEvent& event)
{
    __schedule->AdjustBrightness(-5);
    UpdateUI();
}

void xScheduleFrame::OnBitmapButton_BrightnessUpClick(wxCommandEvent& event)
{
    __schedule->AdjustBrightness(5);
    UpdateUI();
}

void xScheduleFrame::OnButton_BrightnessClick(wxCommandEvent& event)
{
    __schedule->ToggleBrightness();
    UpdateUI();
}

#pragma region Modes

void xScheduleFrame::OnMenuItem_StandaloneSelected(wxCommandEvent& event)
{
    UIToMode();
}

void xScheduleFrame::OnMenuItem_FPPRemoteSelected(wxCommandEvent& event)
{
    UIToMode();
}

void xScheduleFrame::OnMenuItem_OSCRemoteSelected(wxCommandEvent& event)
{
    UIToMode();
}

void xScheduleFrame::OnMenuItem_FPPUnicastRemoteSelected(wxCommandEvent& event)
{
    UIToMode();
}

void xScheduleFrame::OnMenuItem_MIDITimeCodeSlaveSelected(wxCommandEvent& event)
{
    UIToMode();
}

void xScheduleFrame::OnMenuItem_ARTNetTimeCodeSlaveSelected(wxCommandEvent& event)
{
    UIToMode();
}

void xScheduleFrame::OnMenuItem_MIDITimeCodeMasterSelected(wxCommandEvent& event)
{
    UIToMode();
}

void xScheduleFrame::OnMenuItem_ModeFPPUnicastMasterSelected(wxCommandEvent& event)
{
    UIToMode();
}

void xScheduleFrame::OnMenuItem_ModeFPPMulticastMasterSelected(wxCommandEvent& event)
{
    UIToMode();
}

void xScheduleFrame::OnMenuItem_FPPMasterSelected(wxCommandEvent& event)
{
    UIToMode();
}

void xScheduleFrame::OnMenuItem_OSCMasterSelected(wxCommandEvent& event)
{
    UIToMode();
}

void xScheduleFrame::OnMenuItem_ARTNetTimeCodeMasterSelected(wxCommandEvent& event)
{
    UIToMode();
}

void xScheduleFrame::OnMenuItem_TestSelected(wxCommandEvent& event)
{
    static int mode = (int)SYNCMODE::STANDALONE;
    static REMOTEMODE remoteMode = REMOTEMODE::DISABLED;

    if (event.IsChecked())
    {
        __schedule->GetMode(mode, remoteMode);
    }
    else
    {
        __schedule->SetMode(mode, remoteMode);
        __schedule->SetTestMode(false);
        ModeToUI();
    }

    UIToMode();
}

void xScheduleFrame::OnMenuItem_EditFPPRemotesSelected(wxCommandEvent& event)
{
    FPPRemotesDialog dlg(this, __schedule->GetOptions()->GetFPPRemotes());

    dlg.ShowModal();

    __schedule->GetOptions()->SetFPPRemotes(dlg.GetRemotes());

    UIToMode();

    AddIPs();
}

void xScheduleFrame::OnMenuItem_ConfigureOSCSelected(wxCommandEvent& event)
{
    if (__schedule->GetOptions()->GetOSCOptions() != nullptr)
    {
        ConfigureOSC dlg(this, __schedule->GetOptions()->GetOSCOptions());
        if (dlg.ShowModal() == wxID_OK)
        {
            UIToMode();
        }
    }

    AddIPs();
}

void xScheduleFrame::OnMenuItem5MenuItem_ConfigureMIDITimecodeSelected(wxCommandEvent& event)
{
    ConfigureMIDITimecodeDialog dlg(this, __schedule->GetOptions()->GetMIDITimecodeDevice(), __schedule->GetOptions()->GetMIDITimecodeFormat(), __schedule->GetOptions()->GetMIDITimecodeOffset());
    if (dlg.ShowModal() == wxID_OK)
    {
        if (dlg.GetMIDI() != __schedule->GetOptions()->GetMIDITimecodeDevice() ||
            dlg.GetFormat() != __schedule->GetOptions()->GetMIDITimecodeFormat() ||
            dlg.GetOffset() != (int)__schedule->GetOptions()->GetMIDITimecodeOffset()
            )
        {
            __schedule->GetOptions()->SetMIDITimecodeDevice(dlg.GetMIDI());
            __schedule->GetOptions()->SetMIDITimecodeFormat(dlg.GetFormat());
            __schedule->GetOptions()->SetMIDITimecodeOffset(dlg.GetOffset());

            UIToMode();
        }
    }
}

void xScheduleFrame::OnMenuItem_ConfigureTestSelected(wxCommandEvent& event)
{
    if (__schedule->GetOptions()->GetTestOptions() != nullptr)
    {
        ConfigureTest dlg(this, __schedule->GetOptions()->GetTestOptions());
        dlg.ShowModal();
    }
}

void xScheduleFrame::ModeToUI()
{
    int mode;
    REMOTEMODE remoteMode;
    __schedule->GetMode(mode, remoteMode);

    if (__schedule->IsTest())
    {
        MenuItem_ModeTest->Check();

        MenuItem_ModeArtNetMaster->Check(false);
        MenuItem_ModeOSCMaster->Check(false);
        MenuItem_ModeFPPBroadcastMaster->Check(false);
        MenuItem_ModeFPPUnicastMaster->Check(false);
        MenuItem_ModeFPPUnicastCSVMaster->Check(false);
        MenuItem_ModeFPPMulticastMaster->Check(false);
        MenuItem_ModeMIDIMaster->Check(false);

        MenuItem_ModeRemoteDisabled->Check();
        MenuItem_ModeFPPRemote->Check(false);
        MenuItem_ModeFPPCSVRemote->Check(false);
        MenuItem_ModeOSCRemote->Check(false);
        MenuItem_ModeArtNetSlave->Check(false);
        MenuItem_ModeMIDISlave->Check(false);
        MenuItem_SMPTE->Check(false);
    }
    else
    {
        MenuItem_ModeTest->Check(false);

        if (mode & static_cast<int>(SYNCMODE::ARTNETMASTER))
        {
            MenuItem_ModeArtNetMaster->Check();
        }
        else
        {
            MenuItem_ModeArtNetMaster->Check(false);
        }

        if (mode & static_cast<int>(SYNCMODE::FPPBROADCASTMASTER))
        {
            MenuItem_ModeFPPBroadcastMaster->Check();
        }
        else
        {
            MenuItem_ModeFPPBroadcastMaster->Check(false);
        }

        if (mode & static_cast<int>(SYNCMODE::FPPMULTICASTMASTER))
        {
            MenuItem_ModeFPPMulticastMaster->Check();
        }
        else
        {
            MenuItem_ModeFPPMulticastMaster->Check(false);
        }

        if (mode & static_cast<int>(SYNCMODE::FPPUNICASTMASTER))
        {
            MenuItem_ModeFPPUnicastMaster->Check();
        }
        else
        {
            MenuItem_ModeFPPUnicastMaster->Check(false);
        }

        if (mode & static_cast<int>(SYNCMODE::FPPUNICASTCSVMASTER))
        {
            MenuItem_ModeFPPUnicastCSVMaster->Check();
        }
        else
        {
            MenuItem_ModeFPPUnicastCSVMaster->Check(false);
        }

        if (mode & static_cast<int>(SYNCMODE::OSCMASTER))
        {
            MenuItem_ModeOSCMaster->Check();
        }
        else
        {
            MenuItem_ModeOSCMaster->Check(false);
        }

        if (mode & static_cast<int>(SYNCMODE::MIDIMASTER))
        {
            MenuItem_ModeMIDIMaster->Check();
        }
        else
        {
            MenuItem_ModeMIDIMaster->Check(false);
        }

        switch (remoteMode)
        {
        case REMOTEMODE::ARTNETSLAVE:
            MenuItem_ModeArtNetSlave->Check(true);
            if (BitmapButton_IsScheduled->GetToolTipText() != "ArtNET remote.")
                BitmapButton_IsScheduled->SetToolTip("ArtNET remote.");
            break;
        case REMOTEMODE::OSCSLAVE:
            MenuItem_ModeOSCRemote->Check(true);
            if (BitmapButton_IsScheduled->GetToolTipText() != "OSC remote.")
                BitmapButton_IsScheduled->SetToolTip("OSC remote.");
            break;
        case REMOTEMODE::MIDISLAVE:
            MenuItem_ModeMIDISlave->Check(true);
            if (BitmapButton_IsScheduled->GetToolTipText() != "MIDI remote.")
                BitmapButton_IsScheduled->SetToolTip("MIDI remote.");
            break;
        case REMOTEMODE::FPPSLAVE:
            MenuItem_ModeFPPRemote->Check(true);
            if (BitmapButton_IsScheduled->GetToolTipText() != "FPP remote.")
                BitmapButton_IsScheduled->SetToolTip("FPP remote.");
            break;
        case REMOTEMODE::SMPTESLAVE:
            MenuItem_SMPTE->Check(true);
            if (BitmapButton_IsScheduled->GetToolTipText() != "SMPTE LTC remote.")
                BitmapButton_IsScheduled->SetToolTip("SMPTE LTC remote.");
            break;
        case REMOTEMODE::FPPCSVSLAVE:
            MenuItem_ModeFPPCSVRemote->Check(true);
            if (BitmapButton_IsScheduled->GetToolTipText() != "FPP CSV remote.")
                BitmapButton_IsScheduled->SetToolTip("FPP CSV remote.");
            break;
        default:
            MenuItem_ModeRemoteDisabled->Check(true);
            break;
        }
    }

    RemoteWarning();
}

void xScheduleFrame::UIToMode()
{
    __schedule->SetTestMode(MenuItem_ModeTest->IsChecked());

    int mode = (int)SYNCMODE::STANDALONE;
    mode |= MenuItem_ModeArtNetMaster->IsChecked() ? (int)SYNCMODE::ARTNETMASTER : 0;
    mode |= MenuItem_ModeFPPBroadcastMaster->IsChecked() ? (int)SYNCMODE::FPPBROADCASTMASTER : 0;
    mode |= MenuItem_ModeFPPMulticastMaster->IsChecked() ? (int)SYNCMODE::FPPMULTICASTMASTER : 0;
    mode |= MenuItem_ModeFPPUnicastMaster->IsChecked() ? (int)SYNCMODE::FPPUNICASTMASTER : 0;
    mode |= MenuItem_ModeFPPUnicastCSVMaster->IsChecked() ? (int)SYNCMODE::FPPUNICASTCSVMASTER : 0;
    mode |= MenuItem_ModeOSCMaster->IsChecked() ? (int)SYNCMODE::OSCMASTER : 0;
    mode |= MenuItem_ModeMIDIMaster->IsChecked() ? (int)SYNCMODE::MIDIMASTER : 0;

    if (MenuItem_ModeOSCRemote->IsChecked())
    {
        __schedule->SetMode(mode, REMOTEMODE::OSCSLAVE);
    }
    else if (MenuItem_ModeMIDISlave->IsChecked())
    {
        __schedule->SetMode(mode, REMOTEMODE::MIDISLAVE);
    }
    else if (MenuItem_ModeArtNetSlave->IsChecked())
    {
        __schedule->SetMode(mode, REMOTEMODE::ARTNETSLAVE);
    }
    else if (MenuItem_ModeFPPRemote->IsChecked())
    {
        __schedule->SetMode(mode, REMOTEMODE::FPPSLAVE);
    }
    else if (MenuItem_ModeFPPCSVRemote->IsChecked())
    {
        __schedule->SetMode(mode, REMOTEMODE::FPPCSVSLAVE);
    }
    else if (MenuItem_SMPTE->IsChecked())
    {
        __schedule->SetMode(mode, REMOTEMODE::SMPTESLAVE);
    }
    else
    {
        __schedule->SetMode(mode, REMOTEMODE::DISABLED);
    }

    RemoteWarning();
    UpdateUI();
}

void xScheduleFrame::RemoteWarning()
{
    if (__schedule->IsSlave())
    {
        StaticText_RemoteWarning->SetLabel("Remote");
    }
    else if (__schedule->IsTest())
    {
        StaticText_RemoteWarning->SetLabel("Test");
    }
    else
    {
        StaticText_RemoteWarning->SetLabel("");
    }
    FlexGridSizer6->Layout();
}
#pragma endregion Modes


void xScheduleFrame::OnMenuItem_WebInterfaceSelected(wxCommandEvent& event)
{
    ::wxLaunchDefaultBrowser(wxString::Format("http://localhost:%d", __schedule->GetOptions()->GetWebServerPort()));
}

void xScheduleFrame::OnMenuItem_AddPlayListSelected(wxCommandEvent& event)
{
    AddPlayList();
    UpdateUI(true);
}

void xScheduleFrame::AddPlayList(bool forceadvanced)
{
    PlayList* playlist = new PlayList();
    if (playlist->Configure(this, __schedule->GetOutputManager(), __schedule->GetOptions(), forceadvanced || __schedule->GetOptions()->IsAdvancedMode()) == nullptr)
    {
        delete playlist;
    }
    else
    {
        wxTreeItemId  newitem = TreeCtrl_PlayListsSchedules->AppendItem(TreeCtrl_PlayListsSchedules->GetRootItem(), PlayListLabel(playlist), -1, -1, new MyTreeItemData(playlist));
        TreeCtrl_PlayListsSchedules->Expand(newitem);
        TreeCtrl_PlayListsSchedules->EnsureVisible(newitem);
        __schedule->AddPlayList(playlist);
    }
    AddIPs();
}

void xScheduleFrame::OnButton_AddClick(wxCommandEvent& event)
{
    AddPlayList();
    UpdateUI(true);
}

void xScheduleFrame::OnButton_EditClick(wxCommandEvent& event)
{
    EditSelectedItem();
    UpdateUI(true);
}

void xScheduleFrame::OnButton_DeleteClick(wxCommandEvent& event)
{
    DeleteSelectedItem();
    UpdateUI(true);
}

void xScheduleFrame::EditSelectedItem(bool forceadvanced)
{
    wxTreeItemId treeitem = TreeCtrl_PlayListsSchedules->GetSelection();
    if (IsPlayList(treeitem))
    {
        PlayList* playlist = (PlayList*)((MyTreeItemData*)TreeCtrl_PlayListsSchedules->GetItemData(treeitem))->GetData();
        if (playlist->Configure(this, __schedule->GetOutputManager(), __schedule->GetOptions(), forceadvanced || __schedule->GetOptions()->IsAdvancedMode()) != nullptr)
        {
            __schedule->PlayListEdited(playlist);
            TreeCtrl_PlayListsSchedules->SetItemText(treeitem, PlayListLabel(playlist));
        }
    }
    else if (IsSchedule(treeitem))
    {
        Schedule* schedule = (Schedule*)((MyTreeItemData*)TreeCtrl_PlayListsSchedules->GetItemData(treeitem))->GetData();
        PlayList* playlist = (PlayList*)((MyTreeItemData*)TreeCtrl_PlayListsSchedules->GetItemData(TreeCtrl_PlayListsSchedules->GetItemParent(treeitem)))->GetData();
        if (schedule->Configure(this, playlist->GetRawName()) != nullptr)
        {
            auto rs = __schedule->GetRunningSchedule(schedule);
            if (rs != nullptr) rs->Update(*schedule);
            TreeCtrl_PlayListsSchedules->SetItemText(treeitem, GetScheduleName(schedule, __schedule->GetRunningSchedules()));
            UpdateSchedule();
        }
    }

    AddIPs();
}

void xScheduleFrame::OnMenu_OutputProcessingSelected(wxCommandEvent& event)
{
    OutputProcessingDialog dlg(this, __schedule->GetOutputManager(), __schedule->GetOutputProcessing());

    if (dlg.ShowModal() == wxID_OK)
    {
        __schedule->OutputProcessingChanged();
    }

    UpdateUI();
}

// This is called when anything interesting happens in schedule manager
void xScheduleFrame::ScheduleChange(wxCommandEvent& event)
{
    UpdateUI();
}

void xScheduleFrame::SlowFrameProcessing(wxCommandEvent& event)
{
    PlayList* p = __schedule->GetRunningPlayList();
    // posted on every frame, so labels are only touched when their text changes
    if (p == nullptr) {
        SetLabelIfChanged(StaticText_SequenceTime, "NOT PLAYING");
    } else {
        size_t seqtime = p->GetPosition();
        SetLabelIfChanged(StaticText_SequenceTime, FormatTime(seqtime, true));

        ListenerBase* sync = __schedule->GetListenerManager()->GetSyncListener();
        if (sync != nullptr)
        {
            SetLabelIfChanged(StaticText3, sync->FormatTime(seqtime));
        }
        else
        {
            SetLabelIfChanged(StaticText3, "");
        }
    }
}

void xScheduleFrame::Sync(wxCommandEvent& event)
{
    __schedule->DoSync(event.GetString().ToStdString(), event.GetInt());

    ListenerBase* sync = __schedule->GetListenerManager()->GetSyncListener();
    if (sync != nullptr) {
        StaticText_SyncTime->SetLabel(sync->FormatTime(event.GetInt()));
    } else {
        StaticText_SyncTime->SetLabel("");
    }
}

void xScheduleFrame::DoCheckSchedule(wxCommandEvent& event)
{
    UpdateSchedule();
    UpdateUI();
}

void xScheduleFrame::DoStop(wxCommandEvent& event)
{
    bool end = false;
	bool sustain = false;
    if (event.GetString() == "end")
    {
        end = true;
    }
	else if (event.GetString() == "sustain")
	{
		sustain = true;
	}

    if (event.GetInt() == -1)
    {
        __schedule->StopAll(sustain);
    }
    else
    {
        PlayList* p = __schedule->GetRunningPlayList(event.GetInt());
        if (p != nullptr)
        {
            __schedule->StopPlayList(p, end, sustain, true);
        }
    }
    UpdateSchedule();
    UpdateUI();
}

void xScheduleFrame::DoAction(wxCommandEvent& event)
{
    ActionMessageData* amd = (ActionMessageData*)event.GetClientData();

    spdlog::debug("    Thread switched command = {}", amd->_command);

    PlayList* playlist = nullptr;
    Schedule* schedule = nullptr;
    PlayListStep* step = nullptr;

    GetActionSelection(playlist, step, schedule);

    size_t rate = _timer.GetInterval();
    wxString msg = "";

    Diagnostics::CommandSource source(amd->_source);
    RunCommandTrigger::CommandScope scope(amd->_fromRunCommandItem);
    __schedule->Action(amd->_command, amd->_parameters, amd->_data, playlist, step, schedule, rate, msg);

    delete amd;
}

// Colours a controller by its last ping, in the shades the tree uses. An inactive one gets a paler shade, halfway to
// the colour of the list.
static void SetPingColour(wxListView* list, int item, const wxColour& state, bool inactive)
{
    wxColour fill = StatusFill(state);
    if (inactive) {
        const wxColour back = wxSystemSettings::GetColour(wxSYS_COLOUR_LISTBOX);
        fill.Set((fill.Red() + back.Red()) / 2, (fill.Green() + back.Green()) / 2, (fill.Blue() + back.Blue()) / 2);
    }
    list->SetItemBackgroundColour(item, fill);
    list->SetItemTextColour(item, wxSystemSettings::GetColour(wxSYS_COLOUR_LISTBOXTEXT));
}

void xScheduleFrame::UpdateUI(bool force, NextTriggers* nextTriggers)
{
    wxASSERT(wxThread::IsMain());
    Diagnostics::Activity activity("updating the window");

    wxStopWatch sw;
    auto logger_frame = spdlog::get("frame");
    logger_frame->debug("        Update UI");

    bool minimiseUIUpdates = __schedule->GetOptions()->IsMinimiseUIUpdates();

    UpdateStatus(force, nextTriggers);

    logger_frame->debug("        Status updated {}ms", sw.Time());

    SetPercentIfChanged(Button_Brightness, __schedule->GetBrightness());

    if (_webServer != nullptr && _webServer->IsListening() != _webAddressShown) {
        UpdateWebAddressLabel(false);
    }

    if (!minimiseUIUpdates) {

        SetLabelIfChanged(StaticText_PacketsPerSec, wxString::Format("Packets/Sec: %d", __schedule->GetPPS()));
        if (__schedule->GetWebRequestToggle()) {
            if (!_webIconDisplayed) {
                StaticBitmap_WebIcon->SetBitmap(_webicon);
                _webIconDisplayed = true;
            }
        }
        else {
            if (_webIconDisplayed) {
                StaticBitmap_WebIcon->SetBitmap(_nowebicon);
                _webIconDisplayed = false;
            }
        }

        if (wxGetUTCTimeMillis() - _lastSlow < SLOW_FOR_MS) {
            if (!_slowDisplayed) {
                StaticBitmap_Slow->SetBitmap(_slowicon);
                _slowDisplayed = true;
            }
        }
        else {
            if (_slowDisplayed) {
                StaticBitmap_Slow->SetBitmap(_nowebicon);
                _slowDisplayed = false;
            }
        }
    }

    logger_frame->debug("        Web request status updated {}ms", sw.Time());

    if (!__schedule->GetOptions()->IsSendOffWhenNotRunning() && __schedule->GetManualOutputToLights() == -1) {
        if (!__schedule->NeedsOutputToLights()) {
            if (__schedule->IsOutputToLights())
                __schedule->SetOutputToLights(this, false, false);
        }
        else {
            if (!__schedule->IsOutputToLights())
                __schedule->SetOutputToLights(this, true, false);
        }
    }
    else {
        if (__schedule->GetManualOutputToLights() == 0) {
            if (__schedule->IsOutputToLights())
                __schedule->SetOutputToLights(this, false, false);
        }
        else if (__schedule->GetManualOutputToLights() == 1) {
            if (!__schedule->IsOutputToLights())
                __schedule->SetOutputToLights(this, true, false);
        }
    }

    logger_frame->debug("        Managed output to lights {}ms", sw.Time());

    ModeToUI();

    logger_frame->debug("        Updated mode {}ms", sw.Time());

    // disable any outputs where the ping has failed
    if (_pinger != nullptr && __schedule->GetOptions()->IsDisableOutputOnPingFailure()) {
        for (const auto c : __schedule->GetOutputManager()->GetControllers()) {
            auto eth = dynamic_cast<ControllerEthernet*>(c);
            if (eth != nullptr) {
                auto p = _pinger->GetPinger(eth->GetIP());
                if (p != nullptr) {
                    if (p->IsLocal()) {
                        c->TempDisable(p->GetPingResult() == Output::PINGSTATE::PING_ALLFAILED);
                    }
                }
            }
        }
    }

    if (!minimiseUIUpdates && _pinger != nullptr) {
        ListView_Ping->Freeze();
        auto pingresults = _pinger->GetPingers();
        for (auto it : pingresults) {
            // find it in the list
            int item = -1;
            for (int i = 0; i < ListView_Ping->GetItemCount(); ++i) {
                if (ListView_Ping->GetItemText(i) == it->GetName()) {
                    item = i;
                    break;
                }
            }

            wxASSERT(ListView_Ping->GetColumnCount() == 2);

            // if not there ... add it
            if (item == -1) {
                item = ListView_Ping->GetItemCount();
                item = ListView_Ping->InsertItem(item, it->GetName());
                ListView_Ping->SetItem(item, 1, "");
                ListView_Ping->SetColumnWidth(0, wxLIST_AUTOSIZE);
            }

            // update the colour
            if (item >= 0) {
                if (it->GetFailCount() == 0) {
                    ListView_Ping->SetItem(item, 1, "");
                }
                else {
                    ListView_Ping->SetItem(item, 1, wxString::Format("%d", it->GetFailCount()));
                }

                switch (it->GetPingResult()) {
                case Output::PINGSTATE::PING_OK:
                case Output::PINGSTATE::PING_OPEN:
                case Output::PINGSTATE::PING_OPENED:
                case Output::PINGSTATE::PING_WEBOK:
                    SetPingColour(ListView_Ping, item, ROW_PLAYING, it->IsInactive());
                    break;
                case Output::PINGSTATE::PING_ALLFAILED:
                    SetPingColour(ListView_Ping, item, ROW_STOPPED, it->IsInactive());
                    break;
                case Output::PINGSTATE::PING_UNAVAILABLE:
                    if (it->IsInactive()) {
                        ListView_Ping->SetItemTextColour(item, wxSystemSettings::GetColour(wxSYS_COLOUR_GRAYTEXT));
                    }
                    else {
                        ListView_Ping->SetItemTextColour(item, wxSystemSettings::GetColour(wxSYS_COLOUR_LISTBOXTEXT));
                    }
                    ListView_Ping->SetItemBackgroundColour(item, wxSystemSettings::GetColour(wxSYS_COLOUR_LISTBOX));
                    break;
                case Output::PINGSTATE::PING_UNKNOWN:
                    SetPingColour(ListView_Ping, item, ROW_WAITING, it->IsInactive());
                    break;
                }
            }
        }

        for (const auto& it : __schedule->GetOutputManager()->GetControllers()) {
            auto serial = dynamic_cast<ControllerSerial*>(it);
            // a port on an FPP is pinged by the pinger (once if two controllers use the same port), so it is above
            if (serial != nullptr && !SerialPing::HasPinger(serial)) {
                // find it in the list
                int item = -1;
                for (int i = 0; i < ListView_Ping->GetItemCount(); ++i) {
                    if (ListView_Ping->GetItemText(i) == serial->GetName()) {
                        item = i;
                        break;
                    }
                }

                if (item == -1) {
                    item = ListView_Ping->GetItemCount();
                    item = ListView_Ping->InsertItem(item, serial->GetName());
                    ListView_Ping->SetItem(item, 1, "");
                    ListView_Ping->SetColumnWidth(0, wxLIST_AUTOSIZE);
                }

                // update the colour
                if (item >= 0) {
                    if (serial->GetPort() == "NotConnected" || (SerialPing::IsOverNetwork(serial) && !serial->IsActive())) {
                        ListView_Ping->SetItemTextColour(item, wxSystemSettings::GetColour(wxSYS_COLOUR_LISTBOXTEXT));
                        ListView_Ping->SetItemBackgroundColour(item, wxSystemSettings::GetColour(wxSYS_COLOUR_LISTBOX));
                    }
                    else if (SerialPing::IsOverNetwork(serial)) {
                        // active, but its port doesn't say which FPP it is on: it can't work, and there is nothing to ping
                        SetPingColour(ListView_Ping, item, ROW_STOPPED, false);
                    }
                    else {
                        // While output is on only ask whether the port is open. With it off Ping() opens the port, so
                        // check every second with output on and every 30s with it off (and straight away when output
                        // is toggled). It stays on the main thread: serial ports aren't opened from worker threads.
                        bool outputOn = __schedule->IsOutputToLights();
                        auto& check = _serialPings[serial->GetName()];
                        auto now = std::chrono::steady_clock::now();
                        if (!check.everChecked || check.checkedOutputOn != outputOn || now - check.checked >= (outputOn ? std::chrono::seconds(1) : std::chrono::seconds(30))) {
                            check.state = outputOn ? SerialPing::WhileOutputOn(serial) : serial->Ping();
                            check.checked = now;
                            check.checkedOutputOn = outputOn;
                            check.everChecked = true;
                        }
                        auto pr = check.state;
                        if (outputOn) {
                            if (pr == Output::PINGSTATE::PING_OPEN) {
                                SetPingColour(ListView_Ping, item, ROW_PLAYING, false);
                            }
                            else {
                                SetPingColour(ListView_Ping, item, ROW_STOPPED, false);
                            }
                        }
                        else {
                            if (pr == Output::PINGSTATE::PING_OPENED) {
                                SetPingColour(ListView_Ping, item, ROW_PLAYING, false);
                            }
                            else {
                                SetPingColour(ListView_Ping, item, ROW_STOPPED, false);
                            }
                        }
                    }
                }
            }
        }

        // remove anything in the tree which isnt in the results
        for (int i = 0; i < ListView_Ping->GetItemCount(); ++i) {
            bool found = false;
            for (auto it : pingresults) {
                if (ListView_Ping->GetItemText(i) == it->GetName()) {
                    found = true;
                    break;
                }
            }

            if (!found) {
                for (const auto& it : __schedule->GetOutputManager()->GetControllers()) {
                    if (ListView_Ping->GetItemText(i) == it->GetName()) {
                        found = true;
                        break;
                    }
                }
            }

            if (!found) {
                ListView_Ping->DeleteItem(i);
                --i;
            }
        }
        ListView_Ping->Thaw();
    }

    logger_frame->debug("        Updated ping status {}ms", sw.Time());

    ValidateWindow();

    // this may be the performance issue cause if it triggers an update event which is then slow !!!!!!
    //    Refresh();
}

void xScheduleFrame::OnMenuItem_BackgroundPlaylistSelected(wxCommandEvent& event)
{
    int bid = -1;
    if (__schedule->GetBackgroundPlayList() != nullptr)
    {
        bid = __schedule->GetBackgroundPlayList()->GetId();
    }

    BackgroundPlaylistDialog dlg(this, bid, __schedule->GetPlayLists());

    if (dlg.ShowModal() == wxID_OK)
    {
        __schedule->SetBackgroundPlayList(__schedule->GetPlayList(bid));
    }

    ValidateWindow();
}

void xScheduleFrame::OnMenuItem_CheckScheduleSelected(wxCommandEvent& event)
{
    __schedule->CheckScheduleIntegrity(true);
}

void xScheduleFrame::OnButton_ScheduleClick(wxCommandEvent& event)
{
    AddSchedule();
}

void xScheduleFrame::AddSchedule()
{
    wxTreeItemId treeitem = TreeCtrl_PlayListsSchedules->GetSelection();

    if (IsPlayList(treeitem)) {
        AddScheduleTo((PlayList*)((MyTreeItemData*)TreeCtrl_PlayListsSchedules->GetItemData(treeitem))->GetData(), wxDateTime());
    }
}

// a new schedule for the playlist, edited before it is added; with a night it starts and ends on that night
void xScheduleFrame::AddScheduleTo(PlayList* playlist, const wxDateTime& night)
{
    if (playlist == nullptr) return;

    // the playlist's item in the tree
    wxTreeItemId treeitem;
    wxTreeItemIdValue cookie;
    for (wxTreeItemId it = TreeCtrl_PlayListsSchedules->GetFirstChild(TreeCtrl_PlayListsSchedules->GetRootItem(), cookie); it.IsOk();
         it = TreeCtrl_PlayListsSchedules->GetNextChild(TreeCtrl_PlayListsSchedules->GetRootItem(), cookie)) {
        if (IsPlayList(it) && ((MyTreeItemData*)TreeCtrl_PlayListsSchedules->GetItemData(it))->GetData() == playlist) {
            treeitem = it;
            break;
        }
    }

    Schedule* schedule = new Schedule();
    if (night.IsValid()) {
        schedule->SetStartDate(night.GetDateOnly());
        schedule->SetEndDate(night.GetDateOnly());
    }
    if (schedule->Configure(this, playlist->GetRawName()) == nullptr) {
        delete schedule;
    } else {
        if (treeitem.IsOk()) {
            wxTreeItemId newitem = TreeCtrl_PlayListsSchedules->AppendItem(treeitem, GetScheduleName(schedule, __schedule->GetRunningSchedules()), -1, -1, new MyTreeItemData(schedule));
            TreeCtrl_PlayListsSchedules->Expand(treeitem);
            TreeCtrl_PlayListsSchedules->EnsureVisible(newitem);
        }
        playlist->AddSchedule(schedule);
    }
    UpdateSchedule();
    UpdateUI();
    UpdateCalendar(true);
}

void xScheduleFrame::OnMenuItem_MatricesSelected(wxCommandEvent& event)
{
    auto matrices = __schedule->GetOptions()->GetMatrices();
    MatricesDialog dlg(this, __schedule->GetOutputManager(), matrices);

    if (dlg.ShowModal() == wxID_OK)
    {
        // it is updated directly
        __schedule->SetDirty();
    }

    UpdateUI();
}

void xScheduleFrame::OnMenuItem_ImportxLightsSelected(wxCommandEvent& event)
{
    if (FileDialog1->ShowModal() == wxID_OK)
    {
        __schedule->ImportxLightsSchedule(FileDialog1->GetPath().ToStdString());
        UpdateTree();
        UpdateUI();
    }
}

void xScheduleFrame::OnMenuItem_VirtualMatricesSelected(wxCommandEvent& event)
{
    auto vmatrices = __schedule->GetOptions()->GetVirtualMatrices();
    VirtualMatricesDialog dlg(this, __schedule->GetOutputManager(), vmatrices, __schedule->GetOptions());

    // the lights stay on. OK closes the windows of the old matrices and replaces the list in one go, between two frames.
    if (dlg.ShowModal() == wxID_OK)
    {
        // it is updated directly
        __schedule->SetDirty();
        if (__schedule->IsOutputToLights())
        {
            __schedule->StartVirtualMatrices();
        }
    }

    UpdateUI();
}

void xScheduleFrame::SendStatus()
{
    if (__schedule != nullptr)
    {
        wxString msg;
        wxString result;
        __schedule->Query("GetPlayingStatus", "", result, msg, "", "");

        if (_webServer != nullptr)
        {
            if (_webServer->IsSomeoneListening())
            {
                if (__schedule->IsXyzzy())
                {
                    __schedule->GetXyzzyStatus(result);
                }

                _webServer->SendMessageToAllWebSockets(result);
            }
        }

        _pluginManager.NotifyStatus(result.ToStdString());
    }
}

void xScheduleFrame::DoXyzzy(wxCommandEvent& event)
{
    if (__schedule->IsXyzzy())
    {
        SendStatus();
    }
}

void xScheduleFrame::DoXyzzyEvent(wxCommandEvent& event)
{
    if (_webServer != nullptr && __schedule->IsXyzzy())
    {
        wxString result = "{\"xyzzyevent\":\"" + event.GetString().ToStdString() + "\"}";
        _webServer->SendMessageToAllWebSockets(result);
    }
}

void xScheduleFrame::OnListView_PingItemActivated(wxListEvent& event)
{
    auto p = _pinger->GetPingerByIndex(event.GetIndex());
    if (p != nullptr) {
        auto ip = p->GetIP();
        if (ip_utils::IsIPValidOrHostname(ip)) {
            ::wxLaunchDefaultBrowser("http://" + ip);
        }
    }
}

void xScheduleFrame::OnListView_PingItemRClick(wxListEvent& event)
{
    wxMenu mnu;
    mnu.Append(ID_MNU_EDIT_ADDITIONAL_IPS, "Edit additional IPs");
    mnu.Connect(wxEVT_MENU, (wxObjectEventFunction)&xScheduleFrame::OnPingPopup, nullptr, this);
    PopupMenu(&mnu);
    ValidateWindow();
}

void xScheduleFrame::OnPingPopup(wxCommandEvent &event)
{
    if (event.GetId() == ID_MNU_EDIT_ADDITIONAL_IPS)
    {
        auto monitored = [] {
            std::vector<MonitoredIP> res;
            for (const auto& it : *__schedule->GetOptions()->GetExtraIPs()) res.emplace_back(it->GetIP(), it->GetDescription());
            return res;
        };
        const auto before = monitored();
        ExtraIPsDialog dlg(this, __schedule->GetOptions()->GetExtraIPs());
        dlg.ShowModal();
        const auto after = monitored();
        // a deleted one no longer says that it changed
        if (after != before) __schedule->GetOptions()->SetDirty();
        if (_pinger != nullptr) {
            for (const auto& it : IPsGone(before, after)) _pinger->RemoveIP(it);
        }
        AddIPs();
        UpdateUI();
    }
}

void xScheduleFrame::OnMenuItem_EditEventsSelected(wxCommandEvent& event)
{
    EventsDialog dlg(this, __schedule->GetOutputManager(), __schedule->GetOptions());

    // events received while the dialog is open are dropped rather than fired against half edited events
    __schedule->GetListenerManager()->Pause(true);
    dlg.ShowModal();
    __schedule->GetListenerManager()->Pause(false);

    __schedule->StartListeners();
}

void xScheduleFrame::OnMenuItem_CrashSelected(wxCommandEvent& event)
{
    spdlog::critical("^^^^^ xSchedule crashing on purpose ... bye bye cruel world.");
    int *p = nullptr;
    *p = 0xFFFFFFFF;
}

void xScheduleFrame::OnMenuItem_UsexLightsFolderSelected(wxCommandEvent& event)
{
    // xLights may not be installed or its show folder may have gone (e.g. a removed drive)
    std::string xlightsDir = ScheduleManager::xLightsShowDir();
    if (xlightsDir.empty() || !wxDir::Exists(xlightsDir)) {
        wxMessageBox("xLights' show folder could not be found.", "Use xLights Folder", wxOK | wxICON_WARNING, this);
        return;
    }
    _showDir = xlightsDir;
    SaveShowDir();
    ReloadShow();
    ValidateWindow();
}

void xScheduleFrame::OnMenuItem_RemoteLatencySelected(wxCommandEvent& event)
{
    RemoteModeConfigDialog dlg(this, __schedule->GetOptions()->GetRemoteLatency(), __schedule->GetOptions()->GetRemoteAcceptableJitter());
    if (dlg.ShowModal() == wxID_OK) {
        __schedule->GetOptions()->SetRemoteLatency(dlg.GetLatency());
        __schedule->GetOptions()->SetRemoteAcceptableJitter(dlg.GetJitter());
    }
}

void xScheduleFrame::OnButton_CloneClick(wxCommandEvent& event)
{
    wxTreeItemId treeitem = TreeCtrl_PlayListsSchedules->GetSelection();
    if (treeitem.IsOk()) {
        if (IsPlayList(treeitem)) {
            PlayList* playlist = (PlayList*)((MyTreeItemData*)TreeCtrl_PlayListsSchedules->GetItemData(treeitem))->GetData();
            PlayList* newpl = new PlayList(*playlist, true);
            wxTreeItemId newitem = TreeCtrl_PlayListsSchedules->AppendItem(TreeCtrl_PlayListsSchedules->GetRootItem(), PlayListLabel(newpl), -1, -1, new MyTreeItemData(newpl));
            TreeCtrl_PlayListsSchedules->Expand(newitem);
            TreeCtrl_PlayListsSchedules->EnsureVisible(newitem);
            __schedule->AddPlayList(newpl);
        } else if (IsSchedule(treeitem)) {
            wxTreeItemId plid = TreeCtrl_PlayListsSchedules->GetItemParent(treeitem);
            Schedule* schedule = (Schedule*)((MyTreeItemData*)TreeCtrl_PlayListsSchedules->GetItemData(treeitem))->GetData();
            if (plid.IsOk()) {
                PlayList* playlist = (PlayList*)((MyTreeItemData*)TreeCtrl_PlayListsSchedules->GetItemData(plid))->GetData();
                Schedule* newSchedule = new Schedule(*schedule, true);
                wxTreeItemId newitem = TreeCtrl_PlayListsSchedules->AppendItem(plid, GetScheduleName(newSchedule, __schedule->GetRunningSchedules()), -1, -1, new MyTreeItemData(newSchedule));
                TreeCtrl_PlayListsSchedules->Expand(plid);
                TreeCtrl_PlayListsSchedules->EnsureVisible(newitem);
                playlist->AddSchedule(newSchedule);
            }
        }
        UpdateSchedule();
        UpdateUI();
    }
}

void xScheduleFrame::OnMenuItem_ModeFPPUnicastCSVMasterSelected(wxCommandEvent& event)
{
    UIToMode();
}

void xScheduleFrame::OnMenuItem_ModeFPPCSVRemoteSelected(wxCommandEvent& event)
{
    UIToMode();
}

void xScheduleFrame::OnClose(wxCloseEvent& event)
{
    spdlog::debug("xSchedule frame close.");
    if (!event.CanVeto()) {
        SaveScheduleUnattended("xSchedule closes without asking");
    } else if (!ConfirmClose()) {
        event.Veto();
        return;
    }
    Destroy();
}

void xScheduleFrame::OnMenuItem_SMPTESelected(wxCommandEvent& event)
{
    UIToMode();
}

void xScheduleFrame::OnMenuItem_ResetWindowLocationsSelected(wxCommandEvent& event)
{
    wxConfigBase* config = wxConfigBase::Get();
    DeleteWindowGeometry("xsPlayListWindow", "xsPLWindowPos");
    DeleteWindowGeometry("xsMainWindow", "xsWindowPos");
    DeleteWindowGeometry("xsEventsWindow");
    DeleteWindowGeometry("xsVirtualMatricesWindow");
    config->DeleteEntry("xsSashPositionH");
    config->DeleteEntry("xsControllerPaneHeight");
    config->DeleteEntry("xsControllerPaneHeightDIP");
    config->DeleteEntry("xsSashPositionV");
    config->DeleteEntry("xsSashPositionVDIP");

    // closing saves the main window as it is then, so it has to go back now
    if (IsIconized() || IsMaximized()) Restore();
    LoadWindowLayout();
    SetTempMessage("Window locations reset.");
}

