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

#ifdef _MSC_VER

#include <stdlib.h>

//#define VISUALSTUDIO_MEMORYLEAKDETECTION
#ifdef VISUALSTUDIO_MEMORYLEAKDETECTION
#define _CRTDBG_MAP_ALLOC
#include <crtdbg.h>
#endif

#endif

//(*Headers(RemoteFalconFrame)
#include <wx/button.h>
#include <wx/frame.h>
#include <wx/hyperlink.h>
#include <wx/menu.h>
#include <wx/sizer.h>
#include <wx/textctrl.h>
#include <wx/timer.h>
//*)

#include "../../xlights/src-ui-wx/shared/utils/xLightsTimer.h"
#include "RemoteFalconOptions.h"
#include "RemoteFalconApp.h"
#include "RemoteFalconState.h"
#include "RemoteFalconWorker.h"

#include <atomic>
#include <functional>
#include <memory>

class wxDebugReportCompress;
class RemoteFalcon;

wxDECLARE_EVENT(EVT_ADDMESSAGE, wxCommandEvent);

// Everything in this class runs on the main thread. The calls to Remote Falcon run on a worker thread, which works with
// copies and leaves its answers in the mailbox, so stopping the plugin or closing its window never waits for a call.
class RemoteFalconFrame : public wxFrame
{
    protected:
    // what Remote Falcon answered; code is the HTTP code, 0 if there was none
    struct Answer {
        std::string text;
        int code = 0;
        bool failed = false; // the call could not be made; text says why
    };

    RemoteFalcon* _remoteFalcon = nullptr;
    RemoteFalconOptions _options;
    std::string _showDir;
    bool _running;
    bool _stoppedByUser = false; // nothing but the user starts it again
    std::string _oldSteps;
    std::string _playlist;
    RemoteFalconPlaylistNames _playlistNames;
    std::string _mode;
    std::string _subdomain;
    std::shared_ptr<RemoteFalconMailbox> _mailbox = std::make_shared<RemoteFalconMailbox>();
    std::shared_ptr<std::atomic<bool>> _takeRequests; // cleared when the plugin stops, also for a request being fetched
    RemoteFalconQuestion _modeQuestion;
    RemoteFalconViewerControl _viewerControl;
    RemoteFalconErrors _errors;
    bool _sendingPlaylist = false;
    bool _sendingPlaying = false;
    bool _gettingRequest = false;
    std::atomic<int> _toProcess;

    void ValidateWindow();
    void AddMessage(MESSAGE_LEVEL lvl, const std::string& msg);
    void DoAddMessage(const std::string& msg);
    void Ask(std::function<std::string(RemoteFalcon&, int*)> call, std::function<void(const Answer&)> onAnswer, CALL_KIND kind = CALL_KIND::CK_NORMAL);
    void LogError(const std::string& what, const std::string& error, const std::string& details = "");
    void WentWell(const std::string& what);
    bool CheckAnswer(const std::string& what, const Answer& answer);
    bool LogSuccess(const std::string& what, const Answer& answer);
    void AskViewerControl(bool enable);
    void PurgeQueue();
    void DoNotifyStatus(const std::string& status);
    void SendPlayingSong(const std::string& playing);

    void GetMode();
    bool SetMode(const Answer& answer);
    void LoadOptions();
    void SaveOptions();
    void Start(bool keepViewerControlStopped = false);
    void Stop(bool suppressMessage = false);
    void StartOrStopByUser(bool start);
    bool IsOptionsValid() const;
    void SendPlaylists();
    void FollowPlaylists();
    bool CheckPlaylists();
    void GetAndPlayRequest(const std::string& playing);

public:

        RemoteFalconFrame(wxWindow* parent, const std::string& showdir, const std::string& xScheduleURL, p_xSchedule_Action action, wxWindowID id = -1);
        virtual ~RemoteFalconFrame();
        static void FinishCalls();
        void NotifyStatus(const std::string& status);
        bool FireEvent(const std::string& eventType, const std::string& eventParameter) { return false; }
        bool SendCommand(const std::string& command, const std::string& parameters, std::string& msg);

    private:

        //(*Handlers(RemoteFalconFrame)
        void OnQuit(wxCommandEvent& event);
        void OnAbout(wxCommandEvent& event);
        void OnMenuItem_OptionsSelected(wxCommandEvent& event);
        void OnMenuItem_ViewLogSelected(wxCommandEvent& event);
        void OnButton_PauseClick(wxCommandEvent& event);
        void OnButton_CloseClick(wxCommandEvent& event);
        void OnClose(wxCloseEvent& event);
        void OnTimer_UpdatePlaylistTrigger(wxTimerEvent& event);
        void OnMenuItem_RFWebSelected(wxCommandEvent& event);
        void OnMenuItem_VisitorWebPageSelected(wxCommandEvent& event);
        void OnHyperlinkCtrl1Click(wxCommandEvent& event);
        //*)
        void HandleAddMessage(wxCommandEvent& event);

        //(*Identifiers(RemoteFalconFrame)
        static const long ID_TEXTCTRL1;
        static const long ID_HYPERLINKCTRL1;
        static const long ID_BUTTON2;
        static const long ID_MNU_OPTIONS;
        static const long ID_MNU_VIEWLOG;
        static const long ID_MNU_RFWEBSITE;
        static const long ID_MNU_VISITORPAGE;
        static const long idMenuAbout;
        static const long ID_TIMER1;
        //*)

        //(*Declarations(RemoteFalconFrame)
        wxButton* Button_Pause;
        wxFlexGridSizer* FlexGridSizer1;
        wxHyperlinkCtrl* HyperlinkCtrl1;
        wxMenu* Menu1;
        wxMenu* Menu5;
        wxMenuItem* MenuItem_Options;
        wxMenuItem* MenuItem_RFWeb;
        wxMenuItem* MenuItem_ViewLog;
        wxMenuItem* MenuItem_VisitorWebPage;
        wxTextCtrl* TextCtrl_Log;
        wxTimer Timer_UpdatePlaylist;
        //*)

        DECLARE_EVENT_TABLE()
};
