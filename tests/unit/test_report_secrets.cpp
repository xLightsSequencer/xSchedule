// A crash report goes out without the passwords saved in the show (issue #226).

#include <catch2/catch_test_macros.hpp>
#include <catch2/generators/catch_generators.hpp>

#include <wx/sstream.h>
#include <wx/xml/xml.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <set>
#include <string>
#include <vector>

#include "ReportSecrets.h"
#include "support/TempDir.h"

namespace {

const std::vector<std::string> SHOW_FILES = { "xlights_networks.xml", "xlights.xschedule" };
const std::string LOG_FILE = "xschedule_spdlog.log";

// Every place of the show file where a secret can be, each marked with @@
const std::string SCHEDULE = R"(<?xml version="1.0" encoding="UTF-8"?>
<xSchedule>
  <Options WWWRoot="xScheduleWeb" Password="@@" PasswordTimeout="30" AllowUnauth="FALSE" WebAPIOnly="TRUE">
    <Button Label="Lamp" Command="Run process" Parameters="curl -u me:@@ http://10.0.0.5/on" Hotkey="K" Color="default"/>
    <Button Label="Next" Command="Play specified playlist step" Parameters="Main,Song 1" Hotkey="~" Color="default"/>
    <ExtraIP IP="10.0.0.7" Description="login admin:@@@10.0.0.7"/>
    <Events>
      <EventMQTT Topic="show/start" IP="10.0.0.5" Port="1883" Username="me" Password="@@" ClientId="xs" Command="PressButton" Name="mqtt" CommandParm1="Lamp"/>
      <EventARTNetTrigger OEM="65535" Key="12" SubKey="200" Command="PressButton" Name="trigger" CommandParm1="Lamp"/>
      <EventState State="Idle" Command="Run process" CommandParm1="notify --token @@ --title &quot;Show idle&quot;" CommandParm2="http://10.0.0.5/?api_key=@@&amp;on=1" CommandParm3="password=@@"/>
    </Events>
    <FPPRemote IP="admin:@@@10.0.0.8"/>
    <OSC MasterPath="/time" RemotePath="/time" IP="10.0.0.9" ServerPort="9000"/>
  </Options>
  <PlayList Name="Main" Priority="1">
    <PlayListStep Name="Song 1">
      <PLIProjector Command="ON" CommandData="\x02\x01" Protocol="PJLINK" IPAddress="10.0.0.20" Password="@@" Parameter="" Name="Beamer"/>
      <PLIMQTT Topic="lamp" IP="10.0.0.5" Data="{&amp;quot;state&amp;quot;:&amp;quot;on&amp;quot;,&amp;quot;password&amp;quot;:&amp;quot;@@&amp;quot;}" Username="me" Password="@@" ClientId="xs"/>
      <PLICURL URL="https://me:@@@example.com/on?room=1&amp;token=@@&amp;level=5" CurlType="POST" Body="{&quot;user&quot;: &quot;me&quot;, &quot;apiKey&quot;: &quot;@@&quot;}" ContentType="JSON"/>
      <PLICURL URL="https://example.com/trigger/show/with/key/@@?value1=on" CurlType="POST" Body="user=me&amp;password=@@&amp;on=1"/>
      <PLIProcess Command="curl -H &quot;Authorization: Bearer @@&quot; -d &quot;{\&quot;secret\&quot;:\&quot;@@\&quot;}&quot; http://10.0.0.5/on" Wait="TRUE"/>
      <PLICommand Command="Run process" Parm1="sshpass -p @@ ssh me@10.0.0.6 -p 22" Parm2="" Parm3="plink -pw @@ me@10.0.0.6"/>
      <PLIProcess Command="cmd /c &quot;run.bat --password=&quot;@@&quot; --pin @@&quot;" Wait="TRUE"/>
      <PLIProcess Command="sshpass -p@@ ssh me@10.0.0.6 -p22" Wait="TRUE"/>
      <PLIText Text="Tune in: token=@@ a &lt;b&gt; &amp;amp; c" Format="%n"/>
      <PLIFile Content="secret=@@" FileName="C:\Shows\me@home\out.txt"/>
      <PLIText Text="Tune to 87.9: merry christmas @home" Format="%n" Movement="Left"/>
      <PLIText Text="https://example.com/score?auth=@@" Type="URL"/>
      <PLIRDS StationName="Lights" Text="password: @@"/>
      <PLISERIAL CommPort="COM3" Configuration="8N1" Data="login token=@@&amp;#13;"/>
      <PLIOSC Path="/login?key=@@" IP="10.0.0.9" Value1="token=@@"/>
      <PLIPlugin Plugin="RemoteFalcon" EventParm="remotetoken=@@" Action="Fire"/>
      <PLIARTNetTrigger OEM="1" Key="5" SubKey="6" IP="10.0.0.9" Data="token=@@"/>
      <PLIHologram AccessKey="@@"><Password>@@</Password><Setting name="ClientSecret" value="@@"/><Setting name="Password">@@</Setting><Password value="@@"/></PLIHologram>
    </PlayListStep>
    <Schedule Name="Every night" DOW="All" OnTime="17:30" OffTime="22:00"/>
  </PlayList>
  <!-- old password=@@ -->
</xSchedule>
)";

const std::string NETWORKS = R"(<?xml version="1.0" encoding="UTF-8"?>
<Networks computer="show-pc" GlobalFPPProxy="me:@@@10.0.0.8">
  <Controller Id="1" Name="Roof" Description="web page http://admin:@@@10.0.0.4/" Type="Ethernet" Vendor="Falcon" Model="F16V5" IP="10.0.0.4" Protocol="DDP" FPPProxy="admin:@@@10.0.0.8">
    <network ComPort="10.0.0.4" BaudRate="1" NetworkType="DDP" MaxChannels="512"/>
    <ExtraProperty name="password" value="@@"/>
    <ExtraProperty name="colour" value="red"/>
  </Controller>
</Networks>
)";

// What xSchedule and its web requests write to the log about the items above
const std::string LOG = R"([info] Calling URL https://me:@@@example.com/on?token=@@&level=5.
[info] Adding Synchronous CURL - URL: https://example.com/trigger/show/with/key/@@?value1=on    Method: POST
[info] Launching command curl -H "Authorization: Bearer @@" http://10.0.0.5/on wait 1.
[info] Command 'Run process' 'sshpass -p @@ ssh me@10.0.0.6 -p 22' from hotkey for button Lamp.
[info] Writing file C:\Shows\me@home\out.txt. Content: 'secret=@@'
[info] CURL GET: {"status":"ok","access_token":"@@","expires":3600}
[info] Projector session hash '0123456789abcdef0123456789abcdef'.
[info] Playlist Main step Song 1 at 17:30:00.
)";

// each text gets passwords of its own
std::string Fill(std::string text, bool hidden) {
    size_t n = 1000 * text.size();
    for (size_t at = text.find("@@"); at != std::string::npos; at = text.find("@@", at)) {
        text.replace(at, 2, hidden ? std::string("***") : "Hush" + std::to_string(++n));
    }
    return text;
}

std::string ReadAll(const std::filesystem::path& file) {
    std::ifstream in(file, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

// the show as xSchedule loads it, one element, attribute or text to a line
void Flatten(const wxXmlNode* node, std::string& res) {
    for (; node != nullptr; node = node->GetNext()) {
        res += "<" + node->GetName().ToStdString() + "> " + node->GetContent().ToStdString() + "\n";
        for (const wxXmlAttribute* a = node->GetAttributes(); a != nullptr; a = a->GetNext()) {
            res += "  " + a->GetName().ToStdString() + "=" + a->GetValue().ToStdString() + "\n";
        }
        Flatten(node->GetChildren(), res);
    }
}

std::string Loaded(const std::string& xml) {
    wxStringInputStream in(wxString::FromUTF8(xml));
    wxXmlDocument doc;
    if (!doc.Load(in)) return "not loadable";
    std::string res;
    Flatten(doc.GetDocumentNode()->GetChildren(), res);
    return res;
}

// a show folder and the folder the report is put together in
struct Report {
    TempDir show;
    TempDir report;
    std::vector<std::string> leftOut;

    std::vector<std::string> Prepare() {
        return ReportSecrets::PrepareFiles(show.path.string(), SHOW_FILES, report.path.string(), LOG_FILE, leftOut);
    }
    bool Holds(const std::string& text) const {
        for (const auto& it : std::filesystem::directory_iterator(report.path)) {
            if (ReadAll(it.path()).find(text) != std::string::npos) return true;
        }
        return false;
    }
};

} // namespace

TEST_CASE("A crash report has no password of the show in it", "[crash][report_secrets]") {
    Report r;
    r.show.Write("xlights.xschedule", Fill(SCHEDULE, false));
    r.show.Write("xlights_networks.xml", Fill(NETWORKS, false));
    r.report.Write(LOG_FILE, Fill(LOG, false));

    CHECK(r.Prepare() == std::vector<std::string>{ "xlights_networks.xml", "xlights.xschedule", LOG_FILE });
    CHECK(r.leftOut.empty());
    CHECK_FALSE(r.Holds("Hush"));

    // everything else is still there, and loads
    CHECK(Loaded(ReadAll(r.report.path / "xlights.xschedule")) == Loaded(Fill(SCHEDULE, true)));
    CHECK(Loaded(ReadAll(r.report.path / "xlights_networks.xml")) == Loaded(Fill(NETWORKS, true)));
    std::string log = Fill(LOG, true);
    log.replace(log.find("0123456789abcdef"), 32, "***"); // made from the password of the projector
    CHECK(ReadAll(r.report.path / LOG_FILE) == log);

    // the user's own files are not touched
    CHECK(ReadAll(r.show.path / "xlights.xschedule") == Fill(SCHEDULE, false));
    CHECK(ReadAll(r.show.path / "xlights_networks.xml") == Fill(NETWORKS, false));
    CHECK(std::distance(std::filesystem::directory_iterator(r.show.path), {}) == 2);
    CHECK(std::distance(std::filesystem::directory_iterator(r.report.path), {}) == 3);
}

TEST_CASE("A password of the show is hidden in the log wherever it is", "[crash][report_secrets]") {
    Report r;
    r.show.Write("xlights.xschedule", "<xSchedule><Options Password=\"Winter &amp; snow\"/><PLIMQTT Password=\"ab\"/></xSchedule>");
    r.report.Write(LOG_FILE, "sent Winter & snow to me\r\ntab about\n");
    r.Prepare();
    // two letters are in too many words to look for
    CHECK(ReadAll(r.report.path / LOG_FILE) == "sent *** to me\r\ntab about\n");
}

TEST_CASE("A password that is an ordinary word doesn't keep others from being found", "[crash][report_secrets]") {
    Report r;
    r.show.Write("xlights.xschedule", "<xSchedule><Options Password=\"password\"/><PLIMQTT Password=\"user\"/><PLIMQTT Password=\"long Hush\"/><PLICURL Body=\"token=first&#10;second\"/></xSchedule>");
    r.report.Write(LOG_FILE, "{\"password\":\"Hush1\",\"x\":1}\nhttp://10.0.0.5/on?user=me&password=Hush3.\nrun --password Hush4 --user me:Hush5\ntoken=long Hush\nfirst\n");
    r.Prepare();
    CHECK(ReadAll(r.report.path / LOG_FILE) == "{\"***\":\"***\",\"x\":1}\nhttp://10.0.0.5/on?***=me&***=***\nrun --*** *** --*** me:***\ntoken=***\n***\n");
}

TEST_CASE("A show file that can't be read is left out of the crash report", "[crash][report_secrets]") {
    const std::string show = GENERATE(as<std::string>{}, "", "not xml, password=Hush1", "<xSchedule><Options Password=\"Hush1\"/>", "<xSchedule><Options Password=\"Hush1", std::string("\0\0Hush1\0", 8));
    Report r;
    r.show.Write("xlights.xschedule", show);
    r.show.Write("xlights_networks.xml", "<Networks/>");
    r.report.Write(LOG_FILE, "password=Hush1");
    CHECK(r.Prepare() == std::vector<std::string>{ "xlights_networks.xml", LOG_FILE });
    CHECK(r.leftOut == std::vector<std::string>{ "xlights.xschedule" });
    CHECK_FALSE(std::filesystem::exists(r.report.path / "xlights.xschedule"));
    CHECK_FALSE(r.Holds("Hush"));
}

#ifndef _WIN32
TEST_CASE("A show file that can't be opened is named as left out", "[crash][report_secrets]") {
    Report r;
    std::filesystem::create_symlink("xlights.xschedule", r.show.path / "xlights.xschedule"); // to itself
    CHECK(r.Prepare().empty());
    CHECK(r.leftOut == std::vector<std::string>{ "xlights.xschedule" });
}
#endif

TEST_CASE("Nothing is written if the report has no folder", "[crash][report_secrets]") {
    // on a full disk. The root of the drive must not get the copies.
    Report r;
    r.show.Write("xlights.xschedule", "<xSchedule/>");
    CHECK(ReportSecrets::PrepareFiles(r.show.path.string(), SHOW_FILES, "", LOG_FILE, r.leftOut).empty());
    CHECK(r.leftOut.empty());
}

TEST_CASE("Show files that aren't there are no reason to fail", "[crash][report_secrets]") {
    Report r;
    CHECK(r.Prepare().empty());
    CHECK(r.leftOut.empty());
    CHECK(ReportSecrets::PrepareFiles("", SHOW_FILES, "", "", r.leftOut).empty());
}

TEST_CASE("The name tells whether a setting is a secret", "[crash][report_secrets]") {
    const std::string secret = GENERATE(as<std::string>{}, "Password", "password2", "WebPassword", "PASSWD", "Token", "X-Auth-Token", "remotetoken", "ClientSecret", "api_key",
                                        "ApiKey", "apikey", "AccessKey", "Key", "Passphrase", "db_pwd", "wifi_pw", "MQTTKey", "APIKey", "Credential", "Authorization",
                                        "-pass", "--pw", "--key", "auth", "pin", "X-Auth-PSK", "psk", "psw", "passw", "userpwd", "mqttpass", "loginpas", "appid");
    CHECK(ReportSecrets::IsSecretName(secret));
    const std::string other = GENERATE(as<std::string>{}, "", "Hotkey", "HotKey", "PasswordTimeout", "passwordset", "AllowUnauth", "Username", "Keyboard", "Monkey", "Passes", "Compass", "bypass", "-hotkey", "Pinned", "--", "KeepScreenOn", "Author");
    CHECK_FALSE(ReportSecrets::IsSecretName(other));
}

TEST_CASE("Passwords with special characters are hidden whole", "[crash][report_secrets]") {
    using ReportSecrets::HideInText;
    CHECK(HideInText("http://me:p@ss@host/on") == "http://me:***@host/on");
    CHECK(HideInText("http://me:p/s?s#s@host/on") == "http://me:***@host/on");
    CHECK(HideInText("http://me:it's@host/on") == "http://me:***@host/on");
    CHECK(HideInText("http://host/on?password=a b,c;d'e\"f&x=1") == "http://host/on?password=***&x=1");
    CHECK(HideInText("curl 'http://host/on?password=a,b;c' -v") == "curl 'http://host/on?password=***' -v");
    CHECK(HideInText(R"({"password": "a\"b\\", "x": 1})") == R"({"password": "***", "x": 1})");
    CHECK(HideInText(R"("{\"password\":\"a\\\"b\",\"x\":1}")") == R"("{\"password\":\"***\",\"x\":1}")");
    CHECK(HideInText("{'token': 12345, 'x': 1}") == "{'token': ***, 'x': 1}");
    CHECK(HideInText("run --password \"a b\" --x 1") == "run --password \"***\" --x 1");
    CHECK(HideInText("run /password:ab -u \"me:a b\" x") == "run /password:*** -u \"me:***\" x");
    CHECK(HideInText("<login><password>a b</password><x>1</x></login>") == "<login><password>***</password><x>1</x></login>");
    CHECK(HideInText("<login><user>me</user><pass>a b</pass><pw>c</pw></login>") == "<login><user>me</user><pass>***</pass><pw>***</pw></login>");
    CHECK(HideInText("{\"auth\":[\"me\",\"a b\"],\"x\":1}") == "{\"auth\":***,\"x\":1}");
    CHECK(HideInText("{\"auth\":{\"user\":\"me\",\"password\":\"a b\"}}") == "{\"auth\":{\"user\":\"me\",\"password\":\"***\"}}");
    CHECK(HideInText("https://api.example.com/bot123:AbC/send?text=hi") == "https://api.example.com/bot123:***/send?text=hi");
    CHECK(HideInText("https://hooks.example.com/services/A/B?x=1") == "https://hooks.example.com/***?x=1");
    CHECK(HideInText("Cookie: a=b; c=d") == "Cookie: ***");
    CHECK(HideInText("curl -u https://host/ --user me:a:b -H \"X-Api-Key: ab\" -H 'Authorization: abc def' x") == "curl -u https://host/ --user me:*** -H \"X-Api-Key: ***\" -H 'Authorization: ***' x");
    CHECK(HideInText("run -u=\"me\" --token ab") == "run -u=\"me\" --token ***");
    CHECK(HideInText("password=\"never closed") == "password=\"***");
    CHECK(HideInText("user=me&password=a b \"c&on=1") == "user=me&password=***&on=1");
    CHECK(HideInText("use token: --password ab x") == "use token: *** *** x");
    CHECK(HideInText("password=it's a b") == "password=***");
    CHECK(HideInText("run -d 'password=a b&x=1' y") == "run -d 'password=***&x=1' y");
    CHECK(HideInText("say it --password=it's --x 1") == "say it --password=*** --x 1");
    CHECK(HideInText(R"({"password": {"value": "a}b"}, "x": 1})") == R"({"password": ***, "x": 1})");
    CHECK(HideInText(R"({\"tokens\":[\"a]\",\"b\"],\"auth\":{\"k\":1,\"pin\":\"2\"}})") == R"({\"tokens\":***,\"auth\":{\"k\":1,\"pin\":\"***\"}})");
    CHECK(HideInText("<password type=\"text\">a b</password><Password><![CDATA[ab]]></Password><password/>x") == "<password type=\"text\">***</password><Password>***</Password><password/>x");
    CHECK(HideInText(R"(curl -H "Authorization: Digest username=\"me\", response=\"ab\"" http://host/)") == R"(curl -H "Authorization: ***" http://host/)");
    CHECK(HideInText("user%5Bpassword%5D=ab&x=1") == "user%5Bpassword%5D=***&x=1");
    CHECK(HideInText("http://10.0.0.5/api/abcdef0123/lights/1/state") == "http://10.0.0.5/api/***/lights/1/state");
    CHECK(HideInText("https://example.com/webhookb2/ab/cd") == "https://example.com/webhookb2/***");
}

TEST_CASE("Options of commands with a password are hidden", "[crash][report_secrets]") {
    using ReportSecrets::HideInText;
    const std::string option = GENERATE(as<std::string>{}, "--pass", "--pw", "--key", "--auth", "--sig", "-pass", "-pw", "--password", "/pass");
    CAPTURE(option);
    CHECK(HideInText("run " + option + " ab -x 1") == "run " + option + " *** -x 1");
    CHECK(HideInText("run " + option + "=ab -x 1") == "run " + option + "=*** -x 1");
    CHECK(HideInText("run " + option + " \"-a b\" -x 1") == "run " + option + " \"***\" -x 1");
    // in quotes of the command itself, or of the log
    CHECK(HideInText("cmd /c \"run " + option + "=\"a b\"\"") == "cmd /c \"run " + option + "=\"***\"\"");
    CHECK(HideInText("cmd /c \"run " + option + " \"a b\" x\" y") == "cmd /c \"run " + option + " \"***\" x\" y");
    CHECK(HideInText("cmd /c \"run " + option + "=\"\"a b\"\" x\"") == "cmd /c \"run " + option + "=\"\"***\"\" x\"");
    CHECK(HideInText("Command 'Run' 'run " + option + "='a b' x'") == "Command 'Run' 'run " + option + "='***' x'");
    CHECK(HideInText("size 24 \" " + option + "=\"a b\"") == "size 24 \" " + option + "=\"***\"");
    CHECK(HideInText("say \"" + option + "=\" or \"x\"") == "say \"" + option + "=\" or \"x\"");
}

TEST_CASE("A password written directly after its option is hidden", "[crash][report_secrets]") {
    using ReportSecrets::HideInText;
    CHECK(HideInText("sshpass -pab ssh -p22 me@host") == "sshpass -p*** ssh -p22 me@host");
    CHECK(HideInText("sshpass -p'a b' ssh me@host") == "sshpass -p'***' ssh me@host");
    CHECK(HideInText("sshpass -p '1234' ssh me@host") == "sshpass -p '***' ssh me@host");
    CHECK(HideInText("curl -ume:ab http://host/") == "curl -ume:*** http://host/");
    CHECK(HideInText("curl -u\"me:a b\" http://host/") == "curl -u\"me:***\" http://host/");
    CHECK(HideInText("curl -u me:\"a b\" http://host/") == "curl -u me:*** http://host/");
    CHECK(HideInText("curl -u 'me':ab http://host/") == "curl -u 'me':*** http://host/");
    CHECK(HideInText("curl -sku me:ab http://host/") == "curl -sku me:*** http://host/");
    CHECK(HideInText("cmd /c \"curl -u \"me:a b\" http://host/\"") == "cmd /c \"curl -u \"me:***\" http://host/\"");
    CHECK(HideInText("curl -b \"sid=ab\" http://host/") == "curl -b \"***\" http://host/");
}

TEST_CASE("Text without a secret stays as it is", "[crash][report_secrets]") {
    const std::string text = GENERATE(as<std::string>{}, "", "Merry Christmas", "http://10.0.0.5:8080/@lights/on?room=1&key2=", "http://[::1]:80/a@b", "mailto:me@example.com",
                                      "me@example.com", "C:\\Shows\\me@home\\a.mp3", "D:/Shows/me@home/a.mp3", "ssh me@10.0.0.6 -p 22", "12:30:01 a@b", "password", "password=", "Password: ",
                                      "keyboard: on", "%SHOWDIR%/run.sh -x 1", "Fr\xC3\xB6hliche: \xF0\x9F\x8E\x84", "a:b:c", "\\x02:\\x01", "it's 5:30 @ home", "\"", "-p", "-u", "-p22", "--token", "run -path /x -port 80 -print", "curl -b jar.txt -url http://host:80/", "mkdir -p 7 -unit", "python -u C:\\show\\run.py", "Pin: 4", "http://host/api/v1/lights", "\"say password=\", ok", "password=\"\", x", "{\"key\":{\"a\":1}}", "://", "@", ":@", "x=\"", "token");
    CAPTURE(text);
    std::set<std::string> hidden;
    CHECK(ReportSecrets::HideInText(text, &hidden) == text);
    CHECK(hidden.empty());
}

// issue #281
TEST_CASE("An address in the log keeps its host and path only", "[secrets]") {
    CHECK(ReportSecrets::HideAddresses("http://user:secret@127.0.0.1:81/on.php?api_key=123&b=2") == "http://user:***@127.0.0.1:81/on.php?***");
    // whatever the parameter is called, and with a space in it
    CHECK(ReportSecrets::HideAddresses("https://host/say?code=12 34") == "https://host/say?***");
    CHECK(ReportSecrets::HideAddresses("https://host/say?") == "https://host/say?");
    CHECK(ReportSecrets::HideAddresses("http://host/on") == "http://host/on");
}
