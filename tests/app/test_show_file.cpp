// Everything a show file can hold is still there, with the same values, after loading and saving the show.
#include "support/Show.h"
#include "CommandManager.h"
#include "ScheduleOptions.h"
#include "PlayList/PlayListDialog.h"

#include <wx/notebook.h>
#include <wx/treectrl.h>
#include <wx/xml/xml.h>

#include <map>
#include <set>

namespace {
const char* NULLOUTPUT = R"(<Controller Id="1" Name="C" Type="Null" ActiveState="Active"><network NetworkType="NULL" MaxChannels="3000"/></Controller>)";
// Every playlist item type but Branch, nearly every attribute with a value other than the default. The Plugin item is
// not here either: PlayListStep::Load doesn't know it.
const char* ITEMS[] = {
    R"(<PLIVideo VideoFile="/no/v.mp4" X="1" Y="2" W="3" H="4" FadeInMS="5" FadeOutMS="6" Topmost="FALSE" CacheVideo="TRUE" LoopVideo="TRUE" SuppressVM="TRUE" UseMediaPlayer="TRUE"/>)",
    R"(<PLIFSEQ FSEQFile="/no/a.fseq" AudioFile="/no/a.mp3" AudioDevice="Dev" StartChannel="7" ApplyMethod="2" Channels="8" FastStartAudio="TRUE"/>)",
    R"(<PLIFSEQVideo FSEQFile="/no/a.fseq" AudioFile="/no/a.mp3" AudioDevice="Dev" StartChannel="7" ApplyMethod="2" Channels="8" FastStartAudio="TRUE" FadeInMS="5" FadeOutMS="6" CacheVideo="TRUE" LoopVideo="TRUE" UseMediaPlayer="TRUE" VideoFile="/no/v.mp4" X="1" Y="2" W="3" H="4" Topmost="FALSE" SuppressVM="TRUE"/>)",
    R"(<PLIFile Content="c, &quot;d&quot;" FileName="/no/f.txt" Append="TRUE"/>)",
    R"(<PLIText ApplyMethod="2" Duration="1234" Format="%H" Text="Happy Días" Parameter1="p" Matrix="M" Colour="red" Font="Sans Bold Italic 17" Movement="Left to Right" RenderWhenBlank="False" Orientation="Vertical Down" Type="File Read" Speed="11" X="3" Y="4"/>)",
    R"(<PLIScreenMap ApplyMethod="2" Duration="1234" Matrix="M" X="1" Y="2" Width="3" Height="4" Rescale="True" Quality="Box Average"/>)",
    R"(<PLIAudio AudioFile="/no/a.mp3" AudioDevice="Dev" FastStartAudio="TRUE"/>)",
    R"(<PLIARTNetTrigger OEM="1" Key="2" SubKey="3" Data="d" IP="127.0.0.1"/>)",
    R"(<PLITest Mode="Alternate" StartChannel="2" Channels="3" Value1="4" Value2="5" Duration="1234" FrameDuration="6"/>)",
    R"(<PLIMicrophone Colour="red" Mode="Maximum" StartChannel="2" Pixels="3" Duration="1234" ApplyMethod="2" Device="Dev"/>)",
    R"(<PLIColourOrgan Colour="red" Mode="Maximum" StartChannel="2" Pixels="3" Duration="1234" ApplyMethod="2" StartNote="4" EndNote="5" FadeFrames="6" Threshold="7" Device="Dev"/>)",
    R"(<PLIRDS StationName="S" CommPort="COM9" Text="T"/>)",
    R"(<PLIProjector Command="ON" CommandData="set_power_state 1" Parity="NONE" Protocol="NETWORK_4352" IPProtocol="TCP" IPAddress="127.0.0.1" Parameter="2" Password="made-up" CommPort="COM9" Port="4352" BaudRate="9600" CharBits="8" StopBits="1"/>)",
    R"(<PLIESEQ ESEQFile="/no/a.eseq" ApplyMethod="2"/>)",
    R"(<PLIFade Duration="1234" FadeMode="0" StartChannel="2" Channels="3"/>)",
    R"(<PLIImage ImageFile="/no/i.png" X="1" Y="2" W="3" H="4" Duration="1234" Topmost="FALSE" SuppressVM="TRUE"/>)",
    R"(<PLIJukebox Button="2" Port="B"/>)",
    R"(<PLIAllSet Duration="1234" Value="5" FadeToZero="TRUE" ApplyMethod="2" StartChannel="2" Channels="3"/>)",
    R"(<PLISetColour Value="red" Duration="1234" ApplyMethod="2" StartChannel="2" Nodes="3" FadeToBlack="TRUE"/>)",
    R"(<PLIDelay Duration="1234"/>)",
    R"(<PLIDim StartChannel="2" Channels="3" Dim="4" Duration="1234"/>)",
    R"(<PLIProcess Command="c" Wait="TRUE"/>)",
    R"(<PLICURL URL="http://127.0.0.1/" CurlType="POST" Body="b" ContentType="JSON"/>)",
    R"(<PLISERIAL CommPort="COM9" Configuration="8N2" Speed="9600" Data="d\r\n"/>)",
    R"(<PLIMIDI Device="Dev" Status="0x8n - Note Off" Channel="0x02" Data1="0x03" Data2="0x04"/>)",
    R"(<PLIFPPEVENT Major="2" Minor="3" IP="127.0.0.1" Method="1"/>)",
    R"(<PLICommand Command="Stop" Parm1="1" Parm2="2" Parm3="3"/>)",
    R"(<PLIMQTT IP="127.0.0.1" Topic="t" Port="1" Data="d" Username="u" Password="p" ClientId="c"/>)",
    R"(<PLIOSC IP="127.0.0.1" Path="/p" Port="1" Type0="String" Value0="1" Type1="Integer" Value1="2" Type2="Float" Value2="3" Type3="String" Value3="4" Type4="Integer" Value4="5"/>)",
};
// attributes every item has
const std::string COMMON = " Name=\"n\" Delay=\"70\" Volume=\"55\" Priority=\"4\" RestOfStep=\"TRUE\"/>";

std::string WithCommon(std::string item) {
    item.replace(item.rfind("/>"), 2, COMMON);
    return item;
}

std::map<std::string, std::string> Attributes(const wxXmlNode* n) {
    std::map<std::string, std::string> res;
    for (auto a = n->GetAttributes(); a != nullptr; a = a->GetNext()) {
        res[a->GetName().ToStdString()] = std::string(a->GetValue().utf8_str());
    }
    return res;
}

// everything in `before` that is missing or different in `after`
void Compare(const wxXmlNode* before, const wxXmlNode* after, const std::string& path, std::vector<std::string>& lost) {
    auto b = Attributes(before), a = Attributes(after);
    for (const auto& [k, v] : b) {
        if (a.count(k) == 0) lost.push_back(path + " " + k + "=" + v + " is gone");
        else if (a[k] != v) lost.push_back(path + " " + k + "=" + v + " became " + a[k]);
    }
    std::set<const wxXmlNode*> used;
    for (auto n = before->GetChildren(); n != nullptr; n = n->GetNext()) {
        if (n->GetType() != wxXML_ELEMENT_NODE) continue;
        const wxXmlNode* match = nullptr;
        for (auto m = after->GetChildren(); m != nullptr && match == nullptr; m = m->GetNext()) {
            if (m->GetName() == n->GetName() && used.count(m) == 0) match = m;
        }
        const std::string p = path + "/" + n->GetName().ToStdString();
        if (match == nullptr) lost.push_back(p + " is gone");
        else {
            used.insert(match);
            Compare(n, match, p, lost);
        }
    }
}

void SaveAgain(Show& s, wxXmlDocument& before, wxXmlDocument& after) {
    REQUIRE(before.Load(s.dir.File("xlights.xschedule")));
    REQUIRE(s.SM()->Save());
    REQUIRE(after.Load(s.dir.File("xlights.xschedule")));
}
std::vector<std::string> LostBySaving(const std::string& inner, const std::string& options = Show::Options()) {
    Show s(inner, options);
    wxXmlDocument before, after;
    SaveAgain(s, before, after);
    std::vector<std::string> lost;
    Compare(before.GetRoot(), after.GetRoot(), "", lost);
    return lost;
}
// An item of an unknown type is kept in the file, but it isn't in the step
void RequireAnItemInEveryStep(PlayList* p) {
    for (auto st : p->GetSteps()) REQUIRE(st->GetItems().size() == 1);
}
// a step for each playlist item
std::string EveryItem() {
    std::string steps;
    for (const char* item : ITEMS) {
        steps += Show::Step("s", WithCommon(item));
    }
    return steps;
}
}  // namespace

TEST_CASE("saving keeps every setting of every playlist item", "[showfile]") {
    for (const auto& l : LostBySaving(Show::List("P", EveryItem()))) {
        CHECK(l == "");
    }
}

TEST_CASE("the tests of the playlist items know every setting", "[showfile]") {
    Show s(Show::List("P", EveryItem()));
    RequireAnItemInEveryStep(s.SM()->GetPlayList("P"));
    wxXmlDocument before, after;
    SaveAgain(s, before, after);
    std::vector<std::string> missing;
    Compare(after.GetRoot(), before.GetRoot(), "", missing);
    for (const auto& m : missing) {
        CAPTURE(m); // a new setting of an item belongs in ITEMS, or no test notices when it gets lost
        CHECK(m.find("/PLI") == std::string::npos);
    }
}

TEST_CASE("a copy of a playlist item has the same settings", "[showfile]") {
    Show s(Show::List("P", EveryItem()));
    // a schedule, the queue and a manual play all play a copy
    for (auto st : s.SM()->GetPlayList("P")->GetSteps()) {
        for (auto i : st->GetItems()) {
            std::unique_ptr<PlayListItem> copy(i->Clone());
            std::unique_ptr<wxXmlNode> a(i->Save()), b(copy->Save());
            std::vector<std::string> lost;
            Compare(a.get(), b.get(), a->GetName().ToStdString(), lost);
            for (const auto& l : lost) {
                CHECK(l == "");
            }
        }
    }
}

TEST_CASE("saving keeps playlist, step, schedule, output process and background settings", "[showfile]") {
    const std::string sched =
        R"(<Schedule Name="S" DOW="MonWed" StartDate="2024-01-02" EndDate="2030-03-04" StartTime="17:01:02" EndTime="23:03:04" Priority="7" NthDay="2" NthDayOffset="1" OnOffsetMins="3" OffOffsetMins="-4" HardStop="TRUE" StopAtEndOfLoop="TRUE" FireFrequency="Fire every hour" Loop="TRUE" Loops="5" Random="TRUE" Enabled="TRUE" EveryYear="TRUE" GracefullyInterrupt="TRUE" SkipDates="2025-12-24"/>)"
        R"(<Schedule Name="S2" DOW="Tue" StartTime="sunset" StartTwilight="TRUE" EndTime="sunrise" Priority="1" Enabled="TRUE" StartHoliday="Christmas Day" StartHolidayOffset="-3" EndHoliday="New Year's Day" EndHolidayOffset="2"/>)";
    const std::string inner =
        Show::List("P",
                   R"(<PlayListStep Name="a" ExcludeRandom="TRUE" BaseTimeCodeTime="1234"><PLIDelay Duration="60" Delay="0"/></PlayListStep>)"
                   R"(<PlayListStep Name="b" EveryStep="TRUE" EveryStepExcludeFirst="TRUE" EveryStepExcludeLast="TRUE"><PLIDelay Duration="60" Delay="0"/></PlayListStep>)" + sched,
                   "FirstOnce=\"TRUE\" LastOnce=\"TRUE\" AlwaysShuffle=\"TRUE\"") +
        R"(<OutputProcesses>
            <OPDim StartChannel="2" Description="d" Enabled="FALSE" Channels="3" Dim="4"/>
            <OPGamma StartChannel="2" Description="d" Nodes="3" Gamma="1.50" GammaR="1.60" GammaG="1.70" GammaB="1.80"/>
        </OutputProcesses><Background PlayList="P"/>)";
    for (const auto& l : LostBySaving(inner)) {
        CHECK(l == "");
    }
}

namespace {
const char* OPTIONS =
    R"X(<Options MIDITimecodeDevice="Dev" MIDITimecodeFormat="2" MIDITimecodeOffset="3" RemoteLatency="4" SMPTEMode="1" SMPTEDevice="Dev" RemoteAcceptableJitter="21" Sync="TRUE" AdvancedMode="TRUE" APIOnly="TRUE" ParallelTransmission="TRUE" RemoteSustain="TRUE" KeepScreenOn="TRUE" MinimiseUIUpdates="TRUE" RetryOutputOpen="TRUE" SuppressAudioOnRemotes="FALSE" HardwareAcceleratedVideo="FALSE" LateStartingScheduleUsesTime="TRUE" DisableOutputOnPingFailure="TRUE" StepMMSSTimecodeFormat="TRUE" RemoteTimecodeStepAdvance="TRUE" PasswordTimeout="31" WWWRoot="w" CrashBehaviour="Silently exit without sending crash log" LogLevel="Off" ARTNetTimeCodeFormat="2" AudioDevice="A" InputAudioDevice="I" Password="made-up" DefaultPage="d.html" AllowUnauth="TRUE" City="London" Latitude="51.5" Longitude="-0.125" HolidayCountry="Canada" DefaultVideoPos="1|2" DefaultVideoSize="3|4" WebServerPort="@PORT@">
    <Button Label="B" Command="Play specified playlist" Parameters="P" Hotkey="q" Color="red"/>
    <Matrix Name="M" Strings="2" StrandsPerString="3" StringLength="60" Orientation="1" StartLocation="2" StartChannel="5" FromModel="" Version="2"/>
    <VMatrix Name="V" Width="33" Height="17" TopMost="FALSE" UseMatrixSize="TRUE" Rotation="90 CCW" PixelChannels="RGBW" Quality="Fast Bilinear" WW="301" WH="302" X="3" Y="4" MatrixMultiplier="2" StartChannel="2" FromModel=""/>
    <ExtraIP IP="127.0.0.1" Description="d"/>
    <Events>
      <EventE131 Universe="2" Channel="3" Command="Stop" Name="n" CommandParm1="1" CommandParm2="2" CommandParm3="3" Condition="Not Equals" Threshold="4"/>
      <EventData Channel="3" Command="Stop" Name="n" CommandParm1="1" CommandParm2="2" CommandParm3="3" Condition="Not Equals" Threshold="4"/>
      <EventOSC Path="/a" Parm1Type="Integer" Parm2Type="Float" Parm3Type="String" Command="Stop" Name="n" CommandParm1="1" CommandParm2="2" CommandParm3="3" Condition="Not Equals" Threshold="4"/>
      <EventMQTT Topic="/t" IP="127.0.0.1" Username="u" Password="p" ClientId="c" Port="1" Command="Stop" Name="n"/>
      <EventState State="Lights Off" Command="Stop" Name="n"/>
      <EventPing Failures="2" IP="127.0.0.1" OnceOnly="True" Command="Stop" Name="n"/>
      <EventARTNet Universe="2" Channel="3" Command="Stop" Name="n"/>
      <EventARTNetTrigger OEM="1" Key="2" SubKey="3" Command="Stop" Name="n"/>
    </Events>
    <FPPRemote IP="127.0.0.9"/>
    <OSC MasterPath="/m" RemotePath="/r" IP="127.0.0.1" Time="Milliseconds (int)" Frame="25 fps (int)" ServerPort="9001" ClientPort="9002" TimeBased="False"/>
    <Test Mode="A-B-C" Level1="1" Level2="2" Interval="3"/>
  </Options>)X";
}

TEST_CASE("saving keeps every option, button, matrix and event", "[showfile][port]") {
    for (const auto& l : LostBySaving("", OPTIONS)) {
        CHECK(l == "");
    }
}

// Without the running program: its FPP listener answers every FPP device on the network that asks who is there.
TEST_CASE("saving keeps the FPP events", "[showfile]") {
    TempDir dir;
    wxXmlDocument before;
    REQUIRE(before.Load(dir.Write("options.xml", R"(<Options><Events><EventFPP Id="7" Command="Stop" Name="n"/><EventFPPCommandPreset PresetName="p" Command="Stop" Name="m"/></Events></Options>)")));
    CommandManager commands;
    ScheduleOptions options(nullptr, before.GetRoot(), &commands);
    CHECK(options.GetEvents()->size() == 2);
    std::unique_ptr<wxXmlNode> after(options.Save());
    std::vector<std::string> lost;
    Compare(before.GetRoot(), after.get(), "", lost);
    for (const auto& l : lost) {
        CHECK(l == "");
    }
}

TEST_CASE("a show that was only opened has nothing to save", "[showfile][port]") {
    for (const char* item : ITEMS) {
        DYNAMIC_SECTION(std::string(item).substr(0, 14)) {
            Show s(Show::List("P", Show::Step("s", WithCommon(item)) + Show::Sched("Later", -120, 180)));
            CHECK_FALSE(s.SM()->IsDirty());
        }
    }
    SECTION("options") {
        Show s("", OPTIONS);
        CHECK_FALSE(s.SM()->IsDirty());
        REQUIRE(s.SM()->Save());
        CHECK_FALSE(s.SM()->IsDirty());
    }
}

TEST_CASE("looking at everything in the playlist editor and pressing OK changes nothing", "[editor]") {
    for (const char* item : ITEMS) {
        Show s(Show::List("P", Show::Step("s", WithCommon(item)) + Show::Step("t", Show::Delay(1))), Show::Options(), NULLOUTPUT);
        PlayList* p = s.SM()->GetPlayList("P");
        RequireAnItemInEveryStep(p);
        std::unique_ptr<wxXmlNode> before(p->Save());
        {
            PlayListDialog dialog(s.frame, s.SM()->GetOutputManager(), p, s.SM()->GetOptions());
            auto tree = dialog.TreeCtrl_PlayList;
            wxTreeItemIdValue c1, c2;
            for (auto step = tree->GetFirstChild(tree->GetRootItem(), c1); step.IsOk(); step = tree->GetNextChild(tree->GetRootItem(), c1)) {
                tree->SelectItem(step);
                for (auto i = tree->GetFirstChild(step, c2); i.IsOk(); i = tree->GetNextChild(step, c2)) {
                    tree->SelectItem(i);
                    wxTheApp->ProcessPendingEvents();
                    CHECK(dialog.Notebook1->GetPageCount() == 1);
                }
            }
            tree->SelectItem(tree->GetRootItem());
            wxCommandEvent ok(wxEVT_BUTTON, dialog.Button_Ok->GetId());
            dialog.Button_Ok->GetEventHandler()->ProcessEvent(ok);
        }
        std::unique_ptr<wxXmlNode> after(p->Save());
        std::vector<std::string> lost;
        Compare(before.get(), after.get(), "", lost);
        for (const auto& l : lost) {
            CHECK(l == "");
        }
    }
}
