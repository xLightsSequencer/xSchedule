/***************************************************************
 * This source files comes from the xLights project
 * https://www.xlights.org
 * https://github.com/xLightsSequencer/xLights
 * See the github commit history for a record of contributing
 * developers.
 * Copyright claimed based on commit dates recorded in Github
 * License: https://github.com/xLightsSequencer/xLights/blob/master/License.txt
 **************************************************************/

#include <wx/xml/xml.h>
#include <wx/notebook.h>
#include <wx/process.h>

#include "PlayListItemRunProcess.h"
#include "PlayListItemRunProcessPanel.h"
#include "../xScheduleMain.h"
#include "../ScheduleManager.h"

#include <log.h>

// Watches a launched process so "wait for completion" can keep the step running without blocking: the frame
// loop runs on the main thread, and a blocking wxExecute held up the lights and the UI for as long as the
// program ran. wxWidgets calls OnTerminate on the main thread when the process exits.
class RunProcessWatcher : public wxProcess
{
    PlayListItemRunProcess* _owner;

public:
    explicit RunProcessWatcher(PlayListItemRunProcess* owner) : wxProcess(), _owner(owner) {}

    // the item no longer cares about the process (it is stopping or being deleted): the watcher deletes itself
    // when the process ends
    void Abandon() {
        _owner = nullptr;
        Detach();
    }

    virtual void OnTerminate(int pid, int status) override {
        if (_owner != nullptr) {
            _owner->ProcessEnded(pid, status);
        }
        delete this;
    }
};

PlayListItemRunProcess::PlayListItemRunProcess(wxXmlNode* node) : PlayListItem(node)
{
    _started = false;
    _command = "";
    _waitForCompletion = false;
    PlayListItemRunProcess::Load(node);
}

void PlayListItemRunProcess::Load(wxXmlNode* node)
{
    PlayListItem::Load(node);
    _command = node->GetAttribute("Command", "");
    _waitForCompletion = (node->GetAttribute("Wait", "FALSE") == "TRUE");
}

PlayListItemRunProcess::PlayListItemRunProcess() : PlayListItem()
{
    _type = "PLIProcess";
    _started = false;
    _command = "";
    _waitForCompletion = false;
}

PlayListItem* PlayListItemRunProcess::Copy(const bool isClone) const
{
    PlayListItemRunProcess* res = new PlayListItemRunProcess();
    res->_command = _command;
    res->_started = false;
    res->_waitForCompletion = _waitForCompletion;
    PlayListItem::Copy(res, isClone);

    return res;
}

wxXmlNode* PlayListItemRunProcess::Save()
{
    wxXmlNode * node = new wxXmlNode(nullptr, wxXML_ELEMENT_NODE, GetType());

    node->AddAttribute("Command", _command);
    if (_waitForCompletion)
    {
        node->AddAttribute("Wait", "TRUE");
    }

    PlayListItem::Save(node);

    return node;
}

std::string PlayListItemRunProcess::GetTitle() const
{
    return "Run Process";
}

void PlayListItemRunProcess::Configure(wxNotebook* notebook)
{
    notebook->AddPage(new PlayListItemRunProcessPanel(notebook, this), GetTitle(), true);
}

std::string PlayListItemRunProcess::GetNameNoTime() const
{
    if (_name != "") return _name;

    return "Run Process";
}

std::string PlayListItemRunProcess::GetTooltip()
{
    return GetTagHint() + "\n    %SHOWDIR% - the current show directory";
}

void PlayListItemRunProcess::Frame(uint8_t* buffer, size_t size, size_t ms, size_t framems, bool outputframe)
{
    if (ms >= _delay && !_started)
    {
        _started = true;

        // the command is a command line: don't turn \n or \t in Windows paths into control characters, and
        // keep names and mp3 tags from injecting shell syntax. %SHOWDIR% goes in last so it is left as is.
        wxString cmd = ReplaceTags(_command, false, true);
        if (cmd.Contains("%SHOWDIR%"))
        {
            cmd.Replace("%SHOWDIR%", xScheduleFrame::GetScheduleManager()->GetShowDir(), true);
        }

        spdlog::info("Launching command {} wait {}.", (const char*)cmd.c_str(), (int)_waitForCompletion);

        // ensure we start in the show directory
        wxExecuteEnv execEnv;
        execEnv.cwd = xScheduleFrame::GetScheduleManager()->GetShowDir();

        if (cmd != "")
        {
            // never wxEXEC_BLOCK: waiting is done by reporting the item busy until the process ends. Set _process
            // first: if the process ends right away, wxExecute on Linux and macOS calls ProcessEnded before it returns
            _process = _waitForCompletion ? new RunProcessWatcher(this) : nullptr;
            long pid = wxExecute(cmd, wxEXEC_ASYNC, _process, &execEnv);
            if (pid == 0)
            {
                delete _process;
                _process = nullptr;
                spdlog::error("Command launch failed.");
            }
            else
            {
                spdlog::info("Command launched. PID {}.", pid);
            }
        }
        else
        {
            spdlog::error("Command launched failed as it was blank.");
        }
    }
}

PlayListItemRunProcess::~PlayListItemRunProcess()
{
    ReleaseProcess();
}

void PlayListItemRunProcess::ReleaseProcess()
{
    if (_process != nullptr)
    {
        _process->Abandon();
        _process = nullptr;
    }
}

void PlayListItemRunProcess::Start(long stepLengthMS)
{
    PlayListItem::Start(stepLengthMS);
    ReleaseProcess();
    _started = false;
}

void PlayListItemRunProcess::Restart()
{
    ReleaseProcess();
    _started = false;
}

void PlayListItemRunProcess::Stop()
{
    // stop waiting; the process itself is left running as it always was
    ReleaseProcess();
}

void PlayListItemRunProcess::ProcessEnded(int pid, int status)
{
    spdlog::info("Command {} (PID {}) finished with exit code {}.", GetNameNoTime(), pid, status);
    _process = nullptr; // the watcher deletes itself
}
