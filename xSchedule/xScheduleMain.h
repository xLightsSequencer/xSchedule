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

class CalendarMonthCtrl;

//(*Headers(xScheduleFrame)
#include <wx/bmpbuttn.h>
#include <wx/button.h>
#include <wx/checkbox.h>
#include <wx/dirdlg.h>
#include <wx/filedlg.h>
#include <wx/frame.h>
#include <wx/gauge.h>
#include <wx/listctrl.h>
#include <wx/menu.h>
#include <wx/notebook.h>
#include <wx/panel.h>
#include <wx/scrolwin.h>
#include <wx/srchctrl.h>
#include <wx/sizer.h>
#include <wx/splitter.h>
#include <wx/statbmp.h>
#include <wx/stattext.h>
#include <wx/statusbr.h>
#include <wx/timer.h>
#include <wx/treectrl.h>
//*)

#include "PluginManager.h"
#include "../xlights/common/xlBaseApp.h"
#include "../xlights/src-ui-wx/shared/utils/xLightsTimer.h"
#include "../xlights/src-core/outputs/Output.h"
#include <chrono>
#include <list>
#include <map>

class wxDebugReportCompress;
class ScheduleManager;
class PlayList;
class PlayListStep;
class WebServer;
class NextTriggers;
class Schedule;
class RunningSchedule;
class Pinger;

wxDECLARE_EVENT(EVT_FRAMEMS, wxCommandEvent);
wxDECLARE_EVENT(EVT_STATUSMSG, wxCommandEvent);
wxDECLARE_EVENT(EVT_SCHEDULECHANGED, wxCommandEvent);
wxDECLARE_EVENT(EVT_SYNC, wxCommandEvent);
wxDECLARE_EVENT(EVT_DOCHECKSCHEDULE, wxCommandEvent);
wxDECLARE_EVENT(EVT_DOACTION, wxCommandEvent);
wxDECLARE_EVENT(EVT_STOP, wxCommandEvent);
wxDECLARE_EVENT(EVT_QUIT, wxCommandEvent);
wxDECLARE_EVENT(EVT_XYZZY, wxCommandEvent);
wxDECLARE_EVENT(EVT_XYZZYEVENT, wxCommandEvent);
wxDECLARE_EVENT(EVT_RUNACTION, wxCommandEvent);
wxDECLARE_EVENT(EVT_CHANGESHOWFOLDER, wxCommandEvent);
wxDECLARE_EVENT(EVT_SLOWFRAMEPROCESSING, wxCommandEvent);   

class xScheduleFrame : public xlFrame {
    FILE* _f = nullptr;
    WebServer* _webServer = nullptr;
    static ScheduleManager* __schedule;
    std::string _showDir;
    wxDateTime _statusSetAt;
    bool _timerOutputFrame = false;
    Pinger* _pinger = nullptr;
    // Local serial ports aren't covered by the pinger, so the status list checks them itself. With output off a
    // check opens and closes the port, so the checks are throttled and the list shows the last result.
    struct SerialPingCheck {
        Output::PINGSTATE state = Output::PINGSTATE::PING_UNKNOWN;
        std::chrono::steady_clock::time_point checked;
        bool checkedOutputOn = false;
        bool everChecked = false;
    };
    std::map<std::string, SerialPingCheck> _serialPings;
    wxBitmap _nowebicon;
    wxBitmap _webicon;
    wxBitmap _slowicon;
    bool _webIconDisplayed = false;
    bool _webAddressShown = true;
    std::string _ourIP;
    bool _slowDisplayed = false;
    wxLongLong _lastSlow = 0;
    PluginManager _pluginManager;
    bool _useHalfFrames = true;

    void AddIPs();
    void LoadShowDir();
    void SaveShowDir() const;
    void UpdateTree() const;
    void UpdateUpcoming(NextTriggers& nextTriggers);
    // the Calendar tab: works the shown month out again when the tab is showing (or force), redrawing it only if
    // something changed
    void UpdateCalendar(bool force = false);
    void ShowCalendarMonth(const wxDateTime& date);
    void OpenCalendarNight(const wxDateTime& night);
    void EditScheduleById(wxUint32 id);
    void ShowCalendarNightMenu(const wxDateTime& night);
    void RefreshTreeStates(NextTriggers& nextTriggers);
    bool SaveSchedule();
    // shows the show folder on the main window, or what is wrong with it
    void UpdateShowDirLabel();
    void UpdateWebAddressLabel(bool findAddress);
    // offers to save unsaved changes before the schedule is unloaded; false if the user chose to keep it (canCancel only).
    // before is what else to tell, above the question
    bool PromptToSaveSchedule(bool canCancel, const std::string& before = "");
    // saves unsaved changes without asking anything: nobody may be at the computer to answer
    void SaveScheduleUnattended(const std::string& reason);
    // asks the person who closes the window what gets lost by it; false if xSchedule is to stay open
    bool ConfirmClose();
    void GetActionSelection(PlayList*& playlist, PlayListStep*& step, Schedule*& schedule);
    void DeleteSelectedItem();
    PlayList* CopyPlayList(PlayList* playlist);
    void ValidateWindow();
    void CreateButtons();
    void LayoutButtons();
    // sizes and places the window and its panes as saved, or as on a first start when nothing is saved
    void LoadWindowLayout();
    void UpdateStatus(bool force = false, NextTriggers* nextTriggers = nullptr);
    void UpdateNowPlaying(NextTriggers* nextTriggers = nullptr);
    void UpdateSchedule();
    std::string GetScheduleName(Schedule* schedule, const std::list<RunningSchedule*>& active, NextTriggers* nextTriggers = nullptr) const;
    void LoadSchedule();
    void RebuildPluginsMenu();
    // unattended: unsaved changes are saved without asking
    void ReloadShow(bool unattended = false);
    bool HandleHotkeys(wxKeyEvent& event);
    bool HandleSpecialKeys(wxKeyEvent& event);
    void AddPlayList(bool forceadvanced = false);
    void EditSelectedItem(bool forceadvanced = false);
    void UpdateUI(bool force = false, NextTriggers* nextTriggers = nullptr);
    void DoPaste();
    void DoCopy();
    void AddSchedule();
    void AddScheduleTo(PlayList* playlist, const wxDateTime& night);
    void RemoteWarning();
    void ModeToUI();
    void UIToMode();

    wxBitmap _otlon;
    wxBitmap _otloff;
    wxBitmap _otlautoon;
    wxBitmap _otlautooff;
    wxBitmap _save;
    wxBitmap _scheduled;
    wxBitmap _queued;
    wxBitmap _notscheduled;
    wxBitmap _inactive;
    wxBitmap _pllooped;
    wxBitmap _plnotlooped;
    wxBitmap _plsteplooped;
    wxBitmap _plstepnotlooped;
    wxBitmap _playing;
    wxBitmap _idle;
    wxBitmap _paused;
    wxBitmap _random;
    wxBitmap _notrandom;
    wxBitmap _volumeup;
    wxBitmapBundle _transportPlay;
    wxBitmapBundle _transportPause;
    int _transportState = -1;
    wxBitmap _volumedown;
    wxBitmap _brightnessup;
    wxBitmap _brightnessdown;
    wxBitmap _falconremote;

    void SendStatus();

public:
    // Options > "Check for updates at startup", kept per computer rather than in the show
    static bool IsCheckForUpdatesAtStartup();
    static void SetCheckForUpdatesAtStartup(bool check);
    static ScheduleManager* GetScheduleManager() {
        return __schedule;
    }
    xScheduleFrame(wxWindow* parent, const std::string& showdir = "", const std::string& playlist = "", wxWindowID id = -1);
    virtual ~xScheduleFrame();
    virtual void CreateDebugReport(xlCrashHandler* crashHandler) override;
    void CreateButton(const std::string& label, const wxColor& c);
    void SetTempMessage(const std::string& msg);
    PluginManager& GetPluginManager() {
        return _pluginManager;
    }
    void RunCommand(const std::string& command);
    void LogHealth();
    std::chrono::steady_clock::time_point _healthStart;
    std::chrono::steady_clock::time_point _healthNext;
    std::string GetWebPluginRequest(const std::string& request);
    wxString ProcessPluginRequest(const wxString& plugin, const wxString& command, const wxString& parameters, const wxString& data, const wxString& reference);
    void ManipulateBuffer(uint8_t* buffer, size_t bufferSize);
    void PluginStateChanged();
    // turns a plugin off and remembers it as off, as unticking it in the Plugins menu does
    void TurnOffPlugin(const std::string& label);
    std::string GetShowDir() const {
        return _showDir;
    }
    // Whether somebody has a window or question of xSchedule open, which may point into the loaded show. The show must
    // not be unloaded then.
    static bool IsWindowOpen();
    // the answer to a command that is refused because of it
    static std::string WindowOpenMessage();

private:
    //(*Handlers(xScheduleFrame)
    void OnQuit(wxCommandEvent& event);
    void OnAbout(wxCommandEvent& event);
    void OnTreeCtrl_PlayListsSchedulesItemMenu(wxTreeEvent& event);
    void OnTreeCtrl_PlayListsSchedulesSelectionChanged(wxTreeEvent& event);
    void OnTreeCtrl_PlayListsSchedulesKeyDown(wxTreeEvent& event);
    void OnMenuItem_SaveSelected(wxCommandEvent& event);
    void OnMenuItem_RestoreBackupSelected(wxCommandEvent& event);
    bool SelectShowFolder();
    void OnMenuItem_ShowFolderSelected(wxCommandEvent& event);
    void OnTreeCtrl_PlayListsSchedulesItemActivated(wxTreeEvent& event);
    void On_timerTrigger(wxTimerEvent& event);
    void On_timerScheduleTrigger(wxTimerEvent& event);
    void OnMenuItem_OptionsSelected(wxCommandEvent& event);
    void OnMenuItem_ViewLogSelected(wxCommandEvent& event);
    void OnResize(wxSizeEvent& event);
    void OnListView_RunningItemActivated(wxListEvent& event);
    void OnBitmapButton_OutputToLightsClick(wxCommandEvent& event);
    void OnBitmapButton_PriorClick(wxCommandEvent& event);
    void OnBitmapButton_PlayPauseClick(wxCommandEvent& event);
    void OnBitmapButton_StopClick(wxCommandEvent& event);
    void OnBitmapButton_NextClick(wxCommandEvent& event);
    void OnBitmapButton_RandomClick(wxCommandEvent& event);
    void OnBitmapButton_PlayingClick(wxCommandEvent& event);
    void OnBitmapButton_PLLoopClick(wxCommandEvent& event);
    void OnBitmapButton_StepLoopClick(wxCommandEvent& event);
    void OnBitmapButton_IsScheduledClick(wxCommandEvent& event);
    void OnBitmapButton_UnsavedClick(wxCommandEvent& event);
    void OnKeyDown(wxKeyEvent& event);
    void OnBitmapButton_VolumeDownClick(wxCommandEvent& event);
    void OnBitmapButton_VolumeUpClick(wxCommandEvent& event);
    void OnButton_BrightnessClick(wxCommandEvent& event);
    void OnButton_VolumeClick(wxCommandEvent& event);
    void OnMenuItem_StandaloneSelected(wxCommandEvent& event);
    void OnMenuItem_FPPMasterSelected(wxCommandEvent& event);
    void OnMenuItem_FPPRemoteSelected(wxCommandEvent& event);
    void OnMenuItem_WebInterfaceSelected(wxCommandEvent& event);
    void OnMenuItem_AddPlayListSelected(wxCommandEvent& event);
    void OnButton_AddClick(wxCommandEvent& event);
    void OnButton_EditClick(wxCommandEvent& event);
    void OnButton_DeleteClick(wxCommandEvent& event);
    void OnMenu_OutputProcessingSelected(wxCommandEvent& event);
    void OnMenuItem_BackgroundPlaylistSelected(wxCommandEvent& event);
    void OnMenuItem_CheckScheduleSelected(wxCommandEvent& event);
    void OnButton_ScheduleClick(wxCommandEvent& event);
    void OnMenuItem_ImportxLightsSelected(wxCommandEvent& event);
    void OnMenuItem_MatricesSelected(wxCommandEvent& event);
    void OnMenuItem_VirtualMatricesSelected(wxCommandEvent& event);
    void OnMenuItem_EditFPPRemotesSelected(wxCommandEvent& event);
    void OnMenuItem_FPPUnicastRemoteSelected(wxCommandEvent& event);
    void OnMenuItem_ConfigureOSCSelected(wxCommandEvent& event);
    void OnMenuItem_OSCMasterSelected(wxCommandEvent& event);
    void OnMenuItem_OSCRemoteSelected(wxCommandEvent& event);
    void OnListView_PingItemActivated(wxListEvent& event);
    void OnListView_PingItemRClick(wxListEvent& event);
    void OnMenuItem_EditEventsSelected(wxCommandEvent& event);
    void OnMenuItem_ARTNetTimeCodeSlaveSelected(wxCommandEvent& event);
    void OnMenuItem_ARTNetTimeCodeMasterSelected(wxCommandEvent& event);
    void OnMenuItem_CrashSelected(wxCommandEvent& event);
    void OnMenuItem_MIDITimeCodeMasterSelected(wxCommandEvent& event);
    void OnMenuItem_MIDITimeCodeSlaveSelected(wxCommandEvent& event);
    void OnMenuItem5MenuItem_ConfigureMIDITimecodeSelected(wxCommandEvent& event);
    void OnMenuItem_UsexLightsFolderSelected(wxCommandEvent& event);
    void OnMenuItem_TestSelected(wxCommandEvent& event);
    void OnMenuItem_ConfigureTestSelected(wxCommandEvent& event);
    void OnMenuItem_ModeFPPUnicastMasterSelected(wxCommandEvent& event);
    void OnMenuItem_RemoteLatencySelected(wxCommandEvent& event);
    void OnButton_CloneClick(wxCommandEvent& event);
    void OnMenuItem_ModeFPPMulticastMasterSelected(wxCommandEvent& event);
    void OnMenuItem_ModeFPPUnicastCSVMasterSelected(wxCommandEvent& event);
    void OnMenuItem_ModeFPPCSVRemoteSelected(wxCommandEvent& event);
    void OnClose(wxCloseEvent& event);
    void OnMenuItem_SMPTESelected(wxCommandEvent& event);
    void OnMenuItem_ResetWindowLocationsSelected(wxCommandEvent& event);
    void OnBitmapButton_BrightnessDownClick(wxCommandEvent& event);
    void OnBitmapButton_BrightnessUpClick(wxCommandEvent& event);
    void OnMenuItem_UpdateSelected(wxCommandEvent& event);
    void OnMenuItem_DonateSelected(wxCommandEvent& event);
    void OnMenuItem_DownloadSelected(wxCommandEvent& event);
    void OnSearchCtrl_TreeFilterText(wxCommandEvent& event);
    void OnSearchCtrl_TreeFilterCancel(wxCommandEvent& event);
    void OnButton_CalendarPreviousClick(wxCommandEvent& event);
    void OnButton_CalendarNextClick(wxCommandEvent& event);
    void OnButton_CalendarTodayClick(wxCommandEvent& event);
    void OnButton_CalendarCheckClick(wxCommandEvent& event);
    void OnCheckBox_CalendarInactiveClick(wxCommandEvent& event);
    void OnNotebook_RunningPageChanged(wxNotebookEvent& event);
    //*)

    void SlowFrameProcessing(wxCommandEvent& event);
    bool CheckForUpdate(bool showMessageBoxes);
    void OnListView_PingMouseMove(wxMouseEvent& event);
    void OnListView_RunningItemSelected(wxListEvent& event);
    bool IsPlayList(wxTreeItemId id) const;
    bool IsSchedule(wxTreeItemId id) const;
    void OnTreeCtrlMenu(wxCommandEvent& event);
    void OnPingPopup(wxCommandEvent& event);
    void OnButton_UserClick(wxCommandEvent& event);
    void RateNotification(wxCommandEvent& event);
    void StatusMsgNotification(wxCommandEvent& event);
    void RunAction(wxCommandEvent& event);
    void ChangeShowFolder(wxCommandEvent& event);
    void CloseByCommand(wxCommandEvent& event);
    void OnQueryEndSession(wxCloseEvent& event);
    void ScheduleChange(wxCommandEvent& event);
    void DoCheckSchedule(wxCommandEvent& event);
    void Sync(wxCommandEvent& event);
    void DoAction(wxCommandEvent& event);
    void DoStop(wxCommandEvent& event);
    void DoXyzzy(wxCommandEvent& event);
    void DoXyzzyEvent(wxCommandEvent& event);
    void CorrectTimer(int rate);

    //(*Identifiers(xScheduleFrame)
    static const wxWindowID ID_BITMAPBUTTON12;
    static const wxWindowID ID_BITMAPBUTTON13;
    static const wxWindowID ID_BITMAPBUTTON14;
    static const wxWindowID ID_BITMAPBUTTON15;
    static const wxWindowID ID_BITMAPBUTTON1;
    static const wxWindowID ID_BITMAPBUTTON3;
    static const wxWindowID ID_BITMAPBUTTON6;
    static const wxWindowID ID_BITMAPBUTTON2;
    static const wxWindowID ID_BITMAPBUTTON4;
    static const wxWindowID ID_BITMAPBUTTON5;
    static const wxWindowID ID_BITMAPBUTTON7;
    static const wxWindowID ID_BITMAPBUTTON10;
    static const wxWindowID ID_BUTTON10;
    static const wxWindowID ID_BITMAPBUTTON11;
    static const wxWindowID ID_BITMAPBUTTON8;
    static const wxWindowID ID_BUTTON11;
    static const wxWindowID ID_BITMAPBUTTON9;
    static const wxWindowID ID_PANEL2;
    static const wxWindowID ID_STATICTEXT11;
    static const wxWindowID ID_STATICTEXT12;
    static const wxWindowID ID_GAUGE1;
    static const wxWindowID ID_STATICTEXT13;
    static const wxWindowID ID_PANEL9;
    static const wxWindowID ID_SEARCHCTRL1;
    static const wxWindowID ID_TREECTRL1;
    static const wxWindowID ID_BUTTON1;
    static const wxWindowID ID_BUTTON2;
    static const wxWindowID ID_BUTTON5;
    static const wxWindowID ID_BUTTON3;
    static const wxWindowID ID_BUTTON4;
    static const wxWindowID ID_PANEL6;
    static const wxWindowID ID_LISTVIEW2;
    static const wxWindowID ID_PANEL7;
    static const wxWindowID ID_SPLITTERWINDOW2;
    static const wxWindowID ID_PANEL3;
    static const wxWindowID ID_LISTVIEW1;
    static const wxWindowID ID_LISTVIEW3;
    static const wxWindowID ID_BUTTON6;
    static const wxWindowID ID_BUTTON7;
    static const wxWindowID ID_BUTTON8;
    static const wxWindowID ID_BUTTON9;
    static const wxWindowID ID_STATICTEXT9;
    static const wxWindowID ID_CHECKBOX1;
    static const wxWindowID ID_CUSTOM3;
    static const wxWindowID ID_STATICTEXT10;
    static const wxWindowID ID_PANEL8;
    static const wxWindowID ID_NOTEBOOK1;
    static const wxWindowID ID_PANEL5;
    static const wxWindowID ID_SPLITTERWINDOW1;
    static const wxWindowID ID_SCROLLEDWINDOW1;
    static const wxWindowID ID_STATICTEXT1;
    static const wxWindowID ID_STATICTEXT3;
    static const wxWindowID ID_STATICTEXT6;
    static const wxWindowID ID_STATICTEXT4;
    static const wxWindowID ID_STATICTEXT8;
    static const wxWindowID ID_STATICTEXT5;
    static const wxWindowID ID_STATICTEXT7;
    static const wxWindowID ID_STATICTEXT2;
    static const wxWindowID ID_STATICBITMAP2;
    static const wxWindowID ID_STATICBITMAP1;
    static const wxWindowID ID_PANEL4;
    static const wxWindowID ID_MNU_SHOWFOLDER;
    static const wxWindowID ID_MNU_USEXLIGHTSFOLDER;
    static const wxWindowID ID_MNU_SAVE;
    static const wxWindowID ID_MNU_RESTOREBACKUP;
    static const wxWindowID idMenuQuit;
    static const wxWindowID ID_MNU_MNUADDPLAYLIST;
    static const wxWindowID ID_MENUITEM1;
    static const wxWindowID ID_MNU_BACKGROUND;
    static const wxWindowID ID_MNU_MATRICES;
    static const wxWindowID ID_MNU_VIRTUALMATRICES;
    static const wxWindowID ID_MNU_EDITEVENTS;
    static const wxWindowID ID_MNU_OPTIONS;
    static const wxWindowID ID_MNU_VIEW_LOG;
    static const wxWindowID ID_MNU_CHECK_SCHEDULE;
    static const wxWindowID ID_MNU_WEBINTERFACE;
    static const wxWindowID ID_MNU_IMPORT;
    static const wxWindowID ID_MNU_RESETWINDOWS;
    static const wxWindowID ID_MNU_CRASH;
    static const wxWindowID ID_MNU_TEST;
    static const wxWindowID ID_MNU_FPP_BROADCASTMASTER;
    static const wxWindowID ID_MNU_FPP_MULTICAST;
    static const wxWindowID ID_MNU_FPP_UNICASTMASTER;
    static const wxWindowID ID_MNU_FPP_UNICASTCSVMASTER;
    static const wxWindowID IDM_MNU_ARTNETMASTER;
    static const wxWindowID ID_MNU_OSCMASTER;
    static const wxWindowID MNU_MIDITIMECODE_MASTER;
    static const wxWindowID ID_MNU_MASTER;
    static const wxWindowID ID_MNU_MODENORMAL;
    static const wxWindowID ID_MNU_FPPREMOTE;
    static const wxWindowID ID_MNU_FPPCSVREMOTE;
    static const wxWindowID ID_MNU_ARTNETTIMECODESLAVE;
    static const wxWindowID ID_MNU_OSCREMOTE;
    static const wxWindowID MNU_MIDITIMECODEREMOTE;
    static const wxWindowID ID_MNU_SMPTE;
    static const wxWindowID ID_MNU_REMOTECONFIGURE;
    static const wxWindowID ID_MNU_REMOTE;
    static const wxWindowID ID_MNU_EDITFPPREMOTE;
    static const wxWindowID ID_MNU_OSCOPTION;
    static const wxWindowID MNU_CONFIGUREMIDITIMECODE;
    static const wxWindowID ID_MNU_CONFIGURE_TEST;
    static const wxWindowID idMenuAbout;
    static const wxWindowID ID_MNU_UPDATE;
    static const wxWindowID ID_MNU_DONATE;
    static const wxWindowID ID_MNU_DOWNLOAD;
    static const wxWindowID ID_STATUSBAR1;
    static const wxWindowID ID_TIMER1;
    static const wxWindowID ID_TIMER2;
    //*)

    static const long ID_MNU_EDIT_ADDITIONAL_IPS;
    static const long ID_MNU_ADDPLAYLIST;
    static const long ID_MNU_ADDADVPLAYLIST;
    static const long ID_MNU_DUPLICATEPLAYLIST;
    static const long ID_MNU_SCHEDULEPLAYLIST;
    static const long ID_MNU_EDIT;
    static const long ID_MNU_EDITADV;
    static const long ID_MNU_DELETE;
    static const long ID_BUTTON_USER;

    //(*Declarations(xScheduleFrame)
    CalendarMonthCtrl* Calendar_Month;
    wxBitmapButton* BitmapButton_BrightnessDown;
    wxBitmapButton* BitmapButton_BrightnessUp;
    wxBitmapButton* BitmapButton_IsScheduled;
    wxBitmapButton* BitmapButton_OutputToLights;
    wxBitmapButton* BitmapButton_Prior;
    wxBitmapButton* BitmapButton_PlayPause;
    wxBitmapButton* BitmapButton_Stop;
    wxBitmapButton* BitmapButton_Next;
    wxBitmapButton* BitmapButton_PLLoop;
    wxBitmapButton* BitmapButton_Playing;
    wxBitmapButton* BitmapButton_Random;
    wxBitmapButton* BitmapButton_StepLoop;
    wxBitmapButton* BitmapButton_Unsaved;
    wxBitmapButton* BitmapButton_VolumeDown;
    wxBitmapButton* BitmapButton_VolumeUp;
    wxButton* Button_Add;
    wxButton* Button_Brightness;
    wxButton* Button_CalendarNext;
    wxButton* Button_CalendarPrevious;
    wxButton* Button_CalendarCheck;
    wxButton* Button_CalendarToday;
    wxButton* Button_Clone;
    wxButton* Button_Delete;
    wxButton* Button_Edit;
    wxButton* Button_Schedule;
    wxButton* Button_Volume;
    wxCheckBox* CheckBox_CalendarInactive;
    wxDirDialog* DirDialog1;
    wxFileDialog* FileDialog1;
    wxFlexGridSizer* FlexGridSizer1;
    wxFlexGridSizer* FlexGridSizer4;
    wxFlexGridSizer* FlexGridSizer6;
    wxGauge* Gauge_NowPlaying;
    wxListView* ListView_Ping;
    wxListView* ListView_Running;
    wxListView* ListView_Upcoming;
    wxMenu* Menu4;
    wxMenu* Menu5;
    wxMenu* Menu6;
    wxMenu* MenuItem3;
    wxMenu* Menu_Plugins;
    wxMenu* ToolsMenu;
    wxMenuItem* MenuItem5MenuItem_ConfigureMIDITimecode;
    wxMenuItem* MenuItem_AddPlayList;
    wxMenuItem* MenuItem_BackgroundPlaylist;
    wxMenuItem* MenuItem_CheckSchedule;
    wxMenuItem* MenuItem_ConfigureOSC;
    wxMenuItem* MenuItem_ConfigureTest;
    wxMenuItem* MenuItem_Crash;
    wxMenuItem* MenuItem_EditEvents;
    wxMenuItem* MenuItem_EditFPPRemotes;
    wxMenuItem* MenuItem_ImportxLights;
    wxMenuItem* MenuItem_Matrices;
    wxMenuItem* MenuItem_ModeArtNetMaster;
    wxMenuItem* MenuItem_ModeArtNetSlave;
    wxMenuItem* MenuItem_ModeFPPBroadcastMaster;
    wxMenuItem* MenuItem_ModeFPPCSVRemote;
    wxMenuItem* MenuItem_ModeFPPMulticastMaster;
    wxMenuItem* MenuItem_ModeFPPRemote;
    wxMenuItem* MenuItem_ModeFPPUnicastCSVMaster;
    wxMenuItem* MenuItem_ModeFPPUnicastMaster;
    wxMenuItem* MenuItem_ModeMIDIMaster;
    wxMenuItem* MenuItem_ModeMIDISlave;
    wxMenuItem* MenuItem_ModeOSCMaster;
    wxMenuItem* MenuItem_ModeOSCRemote;
    wxMenuItem* MenuItem_ModeRemoteDisabled;
    wxMenuItem* MenuItem_ModeTest;
    wxMenuItem* MenuItem_Options;
    wxMenuItem* MenuItem_RemoteLatency;
    wxMenuItem* MenuItem_ResetWindowLocations;
    wxMenuItem* MenuItem_RestoreBackup;
    wxMenuItem* MenuItem_SMPTE;
    wxMenuItem* MenuItem_Save;
    wxMenuItem* MenuItem_ShowFolder;
    wxMenuItem* MenuItem_UsexLightsFolder;
    wxMenuItem* MenuItem_Update;
    wxMenuItem* MenuItem_Donate;
    wxMenuItem* MenuItem_Download;
    wxMenuItem* MenuItem_ViewLog;
    wxMenuItem* MenuItem_VirtualMatrices;
    wxMenuItem* MenuItem_WebInterface;
    wxMenuItem* Menu_OutputProcessing;
    wxNotebook* Notebook_Running;
    wxPanel* Panel2;
    wxPanel* Panel3;
    wxPanel* Panel4;
    wxPanel* Panel5;
    wxPanel* Panel6;
    wxPanel* Panel7;
    wxPanel* Panel_Calendar;
    wxPanel* Panel_NowPlaying;
    wxScrolledWindow* ScrolledWindow_Buttons;
    wxSearchCtrl* SearchCtrl_TreeFilter;
    wxSplitterWindow* SplitterWindow1;
    wxSplitterWindow* SplitterWindow2;
    wxStaticBitmap* StaticBitmap_Slow;
    wxStaticBitmap* StaticBitmap_WebIcon;
    wxStaticText* StaticText3;
    wxStaticText* StaticText_CalendarMonth;
    wxStaticText* StaticText_CalendarNight;
    wxStaticText* StaticText_IP;
    wxStaticText* StaticText_NowPlayingDetail;
    wxStaticText* StaticText_NowPlayingStep;
    wxStaticText* StaticText_NowPlayingTime;
    wxStaticText* StaticText_PacketsPerSec;
    wxStaticText* StaticText_RemoteWarning;
    wxStaticText* StaticText_SequenceTime;
    wxStaticText* StaticText_ShowDir;
    wxStaticText* StaticText_SyncTime;
    wxStaticText* StaticText_Time;
    wxStatusBar* StatusBar1;
    wxTreeCtrl* TreeCtrl_PlayListsSchedules;
    xLightsTimer _timer;
    xLightsTimer _timerSchedule;
    //*)

    wxTimer _treeFilterTimer;
    std::string _upcomingSignature;
    std::string _calendarSignature;
    wxDateTime _calendarMonth; // the first of the month the Calendar tab shows

    DECLARE_EVENT_TABLE()

    void OnPluginMenu(wxCommandEvent& event);
};
