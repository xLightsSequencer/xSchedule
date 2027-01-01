#pragma once
// A real xScheduleFrame, never shown, on a temporary show folder.
#include <catch2/catch_test_macros.hpp>
#include <wx/wx.h>
#include <wx/config.h>
#include <wx/evtloop.h>
#include <wx/modalhook.h>

#include <chrono>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "PlayList/PlayList.h"
#include "PlayList/PlayListItem.h"
#include "PlayList/PlayListStep.h"
#include "ScheduleManager.h"
#include "support/Network.h"
#include "support/TempDir.h"
#include "xScheduleMain.h"
#include <log.h>

// answers every dialog with No instead of showing it, and keeps their texts
struct Dialogs : public wxModalDialogHook {
    std::vector<std::string> seen;
    Dialogs() { Register(); }
    ~Dialogs() { Unregister(); }
    int Enter(wxDialog* d) override {
        std::string t = d->GetTitle().ToStdString();
        if (auto m = dynamic_cast<wxMessageDialog*>(d)) t += ": " + m->GetMessage().ToStdString();
        seen.push_back(t);
        return wxID_NO;
    }
    void Exit(wxDialog*) override {}
};

struct Show {
    TempDir dir;
    int port = FreePort(); // of the web server
    Dialogs dialogs;
    std::unique_ptr<wxEventLoop> loop;
    std::unique_ptr<wxEventLoopActivator> act;
    xScheduleFrame* frame = nullptr;

    static std::string Hm(int minutes) {
        minutes = (minutes % 1440 + 1440) % 1440;
        char b[16];
        snprintf(b, sizeof b, "%02d:%02d", minutes / 60, minutes % 60);
        return b;
    }
    // a schedule that is on from `ago` minutes ago to `left` minutes from now
    static std::string Sched(const std::string& name, int ago = 60, int left = 60) {
        auto n = wxDateTime::Now();
        int m = n.GetHour() * 60 + n.GetMinute();
        return "<Schedule Name=\"" + name + "\" DOW=\"MonTueWedThuFriSatSun\" StartDate=\"2020-01-01\" EndDate=\"2099-12-31\" StartTime=\"" + Hm(m - ago) +
               "\" EndTime=\"" + Hm(m + left) + "\" Priority=\"5\" FireFrequency=\"Fire once\" Enabled=\"TRUE\"/>";
    }
    static std::string Delay(double s) { return "<PLIDelay Duration=\"" + std::to_string((int)(s * 1000)) + "\" Delay=\"0\"/>"; }
    static std::string Step(const std::string& name, const std::string& items) { return "<PlayListStep Name=\"" + name + "\">" + items + "</PlayListStep>"; }
    static std::string List(const std::string& name, const std::string& inner, const std::string& attr = "") {
        return "<PlayList Name=\"" + name + "\" " + attr + ">" + inner + "</PlayList>";
    }
    static std::string Osc(int masterPort, int remotePort) {
        return "<OSC ServerPort=\"" + std::to_string(masterPort) + "\" ClientPort=\"" + std::to_string(remotePort) +
               "\" IP=\"127.0.0.1\" Time=\"Milliseconds (int)\" TimeBased=\"True\"/>";
    }
    // @PORT@ is replaced by the port of the web server
    static std::string Options(const std::string& attr = "", const std::string& inner = "") {
        return "<Options LogLevel=\"Off\" WebServerPort=\"@PORT@\" " + attr + "><Button Label=\"Stop\" Command=\"Stop\"/>" + inner + "</Options>";
    }

    explicit Show(const std::string& inner, std::string options = Options(), const std::string& networks = "") {
        options.replace(options.find("@PORT@"), 6, std::to_string(port));
        dir.Write("xlights.xschedule", "<?xml version=\"1.0\" encoding=\"UTF-8\"?><xSchedule>" + options + inner + "</xSchedule>");
        dir.Write("xlights_networks.xml", "<?xml version=\"1.0\" encoding=\"UTF-8\"?><Networks computer=\"x\">" + networks + "</Networks>");
        wxConfigBase::Get()->Write("xsCheckForUpdates", false);
        loop = std::make_unique<wxEventLoop>();
        act = std::make_unique<wxEventLoopActivator>(loop.get());
        frame = new xScheduleFrame(nullptr, dir.path.string(), "");
        wxTheApp->SetTopWindow(frame);
        if (std::getenv("XS_TEST_LOG") == nullptr) { // the show sets the level of its options
            spdlog::apply_all([](std::shared_ptr<spdlog::logger> l) { l->set_level(spdlog::level::off); });
        }
    }
    ~Show() {
        frame->Destroy();
        wxTheApp->ProcessPendingEvents();
        wxTheApp->ProcessIdle();
        wxTheApp->SetTopWindow(nullptr);
    }
    ScheduleManager* SM() { return xScheduleFrame::GetScheduleManager(); }

    // the step that plays, "" if there is none
    std::string Running() {
        PlayListStep* st = SM()->GetRunningPlayList() == nullptr ? nullptr : SM()->GetRunningPlayList()->GetRunningStep();
        return st == nullptr ? "" : st->GetNameNoTime();
    }
    size_t Position() { return SM()->GetRunningPlayList()->GetRunningStep()->GetPosition(); }

    // Runs the program until done(), which is asked after every event, so no step is missed however slow the computer is.
    // The limit is only reached when a test fails.
    bool Until(const std::function<bool()>& done, double seconds = 20) {
        const auto end = std::chrono::steady_clock::now() + std::chrono::milliseconds((int)(seconds * 1000));
        while (std::chrono::steady_clock::now() < end) {
            if (done()) return true;
            const bool busy = loop->Pending();
            if (busy) loop->Dispatch();
            wxTheApp->ProcessPendingEvents();
            if (!busy) {
                loop->ProcessIdle();
                wxMilliSleep(2);
            }
        }
        return done();
    }
    void Run(double seconds) {
        Until([] { return false; }, seconds);
    }
    // the steps that play from now on, until nothing does
    std::vector<std::string> Played() {
        std::vector<std::string> steps;
        CHECK(Until([&] {
            const std::string now = Running();
            if (now != "" && (steps.empty() || steps.back() != now)) steps.push_back(now);
            return now == "" && !steps.empty();
        }));
        return steps;
    }

    std::string message; // what the last command answered
    bool Do(const std::string& command, const std::string& parameters = "", const std::string& data = "") {
        size_t rate = 0;
        wxString msg;
        bool r = SM()->Action(wxString::FromUTF8(command), wxString::FromUTF8(parameters), data, nullptr, nullptr, nullptr, rate, msg);
        message = msg.ToStdString();
        UNSCOPED_INFO(command << " " << parameters << " -> " << r << " " << message);
        return r;
    }
    std::string Query(const std::string& q, const std::string& p = "") {
        wxString d, m;
        SM()->Query(q, p, d, m, "", "");
        return std::string(d.utf8_str());
    }
    void LightsOn() {
        if (!SM()->IsOutputToLights()) Do("Toggle output to lights");
        REQUIRE(SM()->IsOutputToLights());
    }
};
