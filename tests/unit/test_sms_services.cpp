// The SMS plugin: what each service is asked, and what becomes of its answer. The test answers in place of the service:
// nothing is ever sent.

#include <catch2/catch_test_macros.hpp>

#include <nlohmann/json.hpp>

#include <log.h>
#include <spdlog/sinks/ostream_sink.h>

#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "xSMSDaemon/Bandwidth.h"
#include "xSMSDaemon/HideSecret.h"
#include "xSMSDaemon/SMSService.h"
#include "xSMSDaemon/Twilio.h"
#include "xSMSDaemon/voip_ms.h"

namespace {

// the other side of the web calls
struct Web {
    struct Call {
        std::string kind, url, user, password, body;
        bool quiet = false;
    };
    std::vector<Call> calls;
    std::string answer;
    int code = 200;
};

// one of the services, without its thread
template <typename Service>
class Answered : public Service {
    Web& _web;

public:
    Answered(SMSDaemonOptions* options, Web& web) : Service(options), _web(web) {}
    ~Answered() override { this->StopThread(); }

protected:
    std::string WebGet(const std::string& url, const std::string& user, const std::string& password, bool quiet) override {
        _web.calls.push_back({ "get", url, user, password, "", quiet });
        return _web.answer;
    }
    std::string WebPostForm(const std::string& url, const std::vector<CurlManager::Var>& vars, const std::string& user, const std::string& password) override {
        std::string body;
        for (const auto& v : vars) body += v.key + "=" + v.value + "\n";
        _web.calls.push_back({ "form", url, user, password, body });
        return _web.answer;
    }
    std::string WebPostJSON(const std::string& url, const std::string& body, const std::string& user, const std::string& password, int& responseCode) override {
        _web.calls.push_back({ "json", url, user, password, body });
        responseCode = _web.code;
        return _web.answer;
    }
};

const std::vector<std::string> SERVICES = { "Twilio", "Bandwidth", "Voip.ms" };

std::unique_ptr<SMSService> Make(const std::string& name, SMSDaemonOptions& options, Web& web) {
    if (name == "Twilio") return std::make_unique<Answered<Twilio>>(&options, web);
    if (name == "Bandwidth") return std::make_unique<Answered<Bandwidth>>(&options, web);
    return std::make_unique<Answered<Voip_ms>>(&options, web);
}

// The account has a secret in the field where that service has its password
void SetAccount(SMSDaemonOptions& options, const std::string& name, const std::string& secret) {
    options.SetUser("me");
    options.SetSID(name == "Voip.ms" ? secret : "the-sid");
    options.SetToken(name == "Voip.ms" ? "" : secret);
    options.SetPhone("+1000");
    options.SetMaxMessageAge(0); // the answers below are from 2017
}

// A reply of ours, and two messages from visitors, as the service gives them
std::string TwoMessages(const std::string& name) {
    if (name == "Twilio") {
        return R"({"page":0,"messages":[
            {"direction":"outbound-api","date_created":"Sat, 10 Jun 2017 14:05:00 +0000","from":"+1000","to":"+1002","body":"Thanks","status":"delivered"},
            {"direction":"inbound","date_created":"Sat, 10 Jun 2017 14:04:59 +0000","from":"+1002","to":"+1000","body":"No\u00ebl","status":"received"},
            {"direction":"inbound","date_created":"Sat, 10 Jun 2017 14:03:59 +0000","from":"+1001","to":"+1000","body":"say \"hello\"","status":"received"}]})";
    }
    if (name == "Bandwidth") {
        return R"([
            {"direction":"out","time":"2017-06-10T14:05:00Z","from":"+1000","to":"+1002","text":"Thanks","state":"sent"},
            {"direction":"in","time":"2017-06-10T14:04:59Z","from":"+1002","to":"+1000","text":"No\u00ebl","state":"received"},
            {"direction":"in","time":"2017-06-10T14:03:59Z","from":"+1001","to":"+1000","text":"say \"hello\"","state":"received"}])";
    }
    return R"({"status":"success","sms":[
        {"id":"3","date":"2017-06-10 14:05:00","type":"0","did":"+1000","contact":"+1002","message":"Thanks"},
        {"id":"2","date":"2017-06-10 14:04:59","type":"1","did":"+1000","contact":"+1002","message":"No\u00ebl"},
        {"id":"1","date":"2017-06-10 14:03:59","type":"1","did":"+1000","contact":"+1001","message":"say \"hello\""}]})";
}

// What is logged while this is alive, at every level
class Log {
    std::ostringstream _text;
    std::shared_ptr<spdlog::logger> _logger = spdlog::default_logger();
    std::vector<spdlog::sink_ptr> _sinks = _logger->sinks();
    spdlog::level::level_enum _level = _logger->level();

public:
    Log() {
        _logger->sinks() = { std::make_shared<spdlog::sinks::ostream_sink_mt>(_text) };
        _logger->set_level(spdlog::level::trace);
    }
    ~Log() {
        _logger->sinks() = _sinks;
        _logger->set_level(_level);
    }
    Log(const Log&) = delete;
    Log& operator=(const Log&) = delete;
    std::string Text() const { return _text.str(); }
};

bool Has(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

} // namespace

TEST_CASE("Each SMS service is asked for its messages with the account's login", "[sms][services]") {
    for (const auto& name : SERVICES) {
        CAPTURE(name);
        SMSDaemonOptions options;
        SetAccount(options, name, "s&cret #1");
        Web web;
        Make(name, options, web)->RetrieveMessages();
        REQUIRE(web.calls.size() == 1);
        const auto& call = web.calls[0];
        CHECK(call.kind == "get");
        if (name == "Twilio") {
            CHECK(call.url == "https://api.twilio.com/2010-04-01/Accounts/me/Messages.json");
            CHECK(call.user == "me");
            CHECK(call.password == "s&cret #1");
        } else if (name == "Bandwidth") {
            CHECK(call.url == "https://api.catapult.inetwork.com/v1/users/me/messages?page=0&size=100");
            CHECK(call.user == "the-sid");
            CHECK(call.password == "s&cret #1");
        } else {
            // the password is in the address, so that must be kept out of the log
            CHECK(call.url == "https://voip.ms/api/v1/rest.php?api_username=me&api_password=s%26cret%20%231&method=getSMS&type=1&limit=100&timezone=0");
            CHECK(call.quiet);
            CHECK(call.user.empty());
            CHECK(call.password.empty());
        }
    }
}

TEST_CASE("The messages in an SMS service's answer are read", "[sms][services]") {
    for (const auto& name : SERVICES) {
        for (const int adjust : { 0, 90, -60 }) {
            CAPTURE(name, adjust);
            SMSDaemonOptions options;
            SetAccount(options, name, "secret");
            options.SetTimezoneAdjust(adjust);
            Web web;
            web.answer = TwoMessages(name);
            const auto service = Make(name, options, web);
            CHECK(service->GetLastRetrieved() == "Never");
            CHECK(service->RetrieveMessages());
            CHECK(service->GetLastRetrieved() != "Never");

            const auto messages = service->GetMessages();
            REQUIRE(messages.size() == 2); // not our own reply
            CHECK(messages[0]._from == "+1002");
            CHECK(messages[0]._wmessage == std::wstring{ L'N', L'o', (wchar_t)0xEB, L'l' });
            CHECK(messages[0].GetSentTime().FormatISOCombined().ToStdString() == "2017-06-10T14:04:59");
            CHECK(messages[1]._from == "+1001");
            CHECK(messages[1]._message == "say \"hello\"");
            CHECK(messages[1].GetSentTime().FormatISOCombined().ToStdString() == "2017-06-10T14:03:59");
            CHECK((messages[1]._timestamp - messages[1].GetSentTime()).GetMinutes() == adjust);

            // the next time they aren't new
            CHECK_FALSE(service->RetrieveMessages());
            CHECK(service->GetMessages().size() == 2);
        }
    }
}

TEST_CASE("An SMS service's answer without messages does no harm", "[sms][services]") {
    for (const auto& name : SERVICES) {
        SMSDaemonOptions options;
        SetAccount(options, name, "secret");
        Web web;
        const auto service = Make(name, options, web);
        for (const std::string answer : { "", "<html>Bad gateway</html>", "null", "5", "{}", "[]", "[null]", "{\"messages\":null}", "{\"messages\":[]}",
                                          "{\"code\":20003,\"message\":\"Authenticate\",\"status\":401}", "{\"code\":\"invalid-login\"}",
                                          "{\"status\":\"invalid_credentials\"}", "{\"status\":\"no_sms\"}", "{\"status\":\"success\",\"sms\":null}",
                                          "{\"status\":\"success\"}" }) {
            CAPTURE(name, answer);
            web.answer = answer;
            CHECK_FALSE(service->RetrieveMessages());
            CHECK(service->GetMessages().empty());
        }
        // cut off halfway
        CAPTURE(name);
        web.answer = TwoMessages(name);
        web.answer.resize(web.answer.size() - 20);
        CHECK_FALSE(service->RetrieveMessages());
        CHECK(service->GetMessages().empty());

        web.answer = TwoMessages(name);
        CHECK(service->RetrieveMessages());
        CHECK(service->GetMessages().size() == 2);
    }
}

TEST_CASE("An SMS reply goes to the visitor as it was written", "[sms][services]") {
    const std::string text = "Thanks & \"ho ho\" No\xC3\xABl?";
    for (const auto& name : SERVICES) {
        CAPTURE(name);
        SMSDaemonOptions options;
        SetAccount(options, name, "s&cret");
        Web web;
        Make(name, options, web)->SendSMS("+1001", text);
        REQUIRE(web.calls.size() == 1);
        const auto& call = web.calls[0];
        if (name == "Twilio") {
            CHECK(call.kind == "form");
            CHECK(call.url == "https://api.twilio.com/2010-04-01/Accounts/me/Messages.json");
            CHECK(call.user == "me");
            CHECK(call.password == "s&cret");
            CHECK(call.body == "To=+1001\nFrom=+1000\nBody=" + text + "\n");
        } else if (name == "Bandwidth") {
            CHECK(call.kind == "json");
            CHECK(call.url == "https://api.catapult.inetwork.com/v1/users/me/messages");
            CHECK(call.user == "the-sid");
            CHECK(call.password == "s&cret");
            CHECK(nlohmann::json::parse(call.body, nullptr, false) == nlohmann::json{ { "from", "+1000" }, { "to", "+1001" }, { "text", text } });
        } else {
            CHECK(call.kind == "get");
            CHECK(call.url == "https://voip.ms/api/v1/rest.php?api_username=me&api_password=s%26cret&method=sendSMS&did=%2B1000&dst=%2B1001"
                              "&message=Thanks%20%26%20%22ho%20ho%22%20No%C3%ABl%3F");
            CHECK(call.quiet);
        }
    }
}

TEST_CASE("An SMS service's answer tells whether it took the reply", "[sms][services]") {
    struct {
        std::string name, answer;
        int code;
        bool taken;
    } const rows[] = {
        { "Twilio", R"({"sid":"SM1","status":"queued","error_code":null})", 201, true },
        { "Twilio", R"({"code":20003,"message":"Authenticate","status":401})", 401, false },
        { "Twilio", "", 0, false },
        { "Bandwidth", "", 201, true }, // it only says so in the code
        { "Bandwidth", "", 0, false },
        { "Bandwidth", R"({"code":"invalid-login"})", 401, false },
        { "Bandwidth", "", 302, false },
        { "Voip.ms", R"({"status":"success","sms":23434})", 200, true },
        { "Voip.ms", R"({"status":"invalid_credentials"})", 200, false },
        { "Voip.ms", "", 0, false },
    };
    for (const auto& row : rows) {
        CAPTURE(row.name, row.answer, row.code);
        SMSDaemonOptions options;
        SetAccount(options, row.name, "secret");
        Web web;
        web.answer = row.answer;
        web.code = row.code;
        CHECK(Make(row.name, options, web)->SendSMS("+1001", "Thanks") == row.taken);
    }
}

TEST_CASE("No SMS reply is sent for a test message", "[sms][services]") {
    for (const auto& name : SERVICES) {
        CAPTURE(name);
        SMSDaemonOptions options;
        SetAccount(options, name, "secret");
        Web web;
        CHECK_FALSE(Make(name, options, web)->SendSMS("TEST", "Thanks"));
        CHECK(web.calls.empty());
    }
}

TEST_CASE("The password of an SMS service stays out of the plugin's log", "[sms][services][hide_secret]") {
    const std::string secret = "s&cret#1";
    for (const auto& name : SERVICES) {
        SMSDaemonOptions options;
        SetAccount(options, name, secret);
        Web web;
        const auto service = Make(name, options, web);

        // what a sign-in page or a proxy could repeat of the request
        service->RetrieveMessages();
        REQUIRE(web.calls.size() == 1);
        const auto call = web.calls[0];
        const std::string login = BasicLogin(call.user, call.password);
        for (const std::string& answer : { std::string(), "<html>Sign in to open " + call.url + "</html>", "Authorization: Basic " + login,
                                           "{\"status\":\"error\",\"password\":\"" + secret + "\"}" }) {
            CAPTURE(name, answer);
            web.answer = answer;
            Log log;
            service->RetrieveMessages();
            service->SendSMS("+1001", "Thanks");
            CAPTURE(log.Text());
            CHECK(Has(log.Text(), "Thanks")); // it does see the log
            CHECK_FALSE(Has(log.Text(), secret));
            CHECK_FALSE(Has(log.Text(), SMSUrlEncode(secret)));
            if (!call.password.empty()) CHECK_FALSE(Has(log.Text(), login));
        }
    }
}
