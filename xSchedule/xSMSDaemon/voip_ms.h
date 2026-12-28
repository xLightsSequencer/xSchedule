#pragma once

#include <string>
#include <vector>

#include "utils/CurlManager.h"

#include <log.h>

#include <nlohmann/json.hpp>
#include "HideSecret.h"
#include "SMSMessage.h"
#include "SMSService.h"

class Voip_ms : public SMSService
{
    const std::string VOIP_MS_API_URL = "https://voip.ms/api/v1/rest.php?api_username={user}&api_password={sid}&method=";

public:
    Voip_ms(SMSDaemonOptions* options) :
        SMSService(options)
    {}
    virtual ~Voip_ms()
    {
        StopThread();
    }

private:
    // voip.ms takes the API password in the URL: build it here and log only a copy without it
    std::string BuildURL(const std::string& password, const std::string& method, const std::vector<std::pair<std::string, std::string>>& vars, std::string& logURL)
    {
        std::string url = VOIP_MS_API_URL;
        Replace(url, "{user}", SMSUrlEncode(GetUser()));
        logURL = url;
        Replace(url, "{sid}", SMSUrlEncode(password));
        Replace(logURL, "{sid}", "********");
        std::string params = method;
        for (const auto& it : vars) {
            params += "&" + SMSUrlEncode(it.first) + "=" + SMSUrlEncode(it.second);
        }
        url += params;
        logURL += params;
        return url;
    }

public:

    virtual bool SendSMS(const std::string& number, const std::string& message) override
    {
        if (number == "TEST")
            return false;

        // the parameters go in the query string (passing them as customHeaders sent them as HTTP headers)
        std::vector<std::pair<std::string, std::string>> vars;
        vars.push_back({ "did", GetPhone() });
        vars.push_back({ "dst", number });
        vars.push_back({ "message", message });

        const std::string password = GetSID();
        std::string logURL;
        std::string url = BuildURL(password, "sendSMS", vars, logURL);
        spdlog::debug("HTTPS Get {}", logURL);
        spdlog::debug("Sending SMS response did:'{}' dst:'{}' message:'{}'", GetPhone(), number, message);
        // quiet: CurlManager would otherwise log the URL, password included, at info level
        std::string res = CurlManager::HTTPSGet(url, "", "", 10, {}, nullptr, true);
        spdlog::debug("{}", HideSecret(res, { SMSUrlEncode(password), password }));
        return Contains(res, "status\":\"success");
    }

    virtual std::string GetServiceName() const override
    {
        return "Voip.ms";
    }
    virtual bool RetrieveMessages() override
    {
        bool added = false;

        std::vector<std::pair<std::string, std::string>> vars;
        vars.push_back({ "type", "1" });
        vars.push_back({ "limit", "100" });
        vars.push_back({ "timezone", "0" });

        const std::string password = GetSID();
        std::string logURL;
        std::string url = BuildURL(password, "getSMS", vars, logURL);
        spdlog::debug("Retrieving messages: {}", logURL);
        std::string res = CurlManager::HTTPSGet(url, "", "", 10, {}, nullptr, true);
        const std::string logRes = HideSecret(res, { SMSUrlEncode(password), password });
        spdlog::debug("Result '{}'", logRes);

        // keep \uXXXX escapes as text (see ProtectUnicodeEscapes)
        ProtectUnicodeEscapes(res);

         try {
            // now read the JSON text and store it in the 'root' structure
            // check for errors before retreiving values...
            // construct the JSON root object
            nlohmann::json const root = nlohmann::json::parse(res);

            if (root.value("status", "") == "success") {
                Retrieved();

                nlohmann::json const msgs = root.value("sms", nlohmann::json::array());

                if (msgs.is_array()) {
                    for (int i = 0; i < msgs.size(); i++) {
                        nlohmann::json const& m = msgs[i];

                        if (m.value("type", std::string()) == "1") // received
                        {
                            SMSMessage msg;
                            wxString timestamp = m.value("date", std::string());
                            wxString::const_iterator end;
                            msg._timestamp.ParseFormat(timestamp, "%Y-%m-%d %H:%M:%S", &end);
                            msg._timestamp += wxTimeSpan(0, _options->GetTimezoneAdjust());
                            wxASSERT(end == timestamp.end());
                            msg._from = m.value("contact", std::string());
                            msg._rawMessage = m.value("message", std::string());
                            if (AddMessage(msg)) {
                                added = true;
                            }
                        }
                    }
                } else {
                    spdlog::error("No SMS messages found: {}", logRes);
                }
            } else {
                spdlog::error("Get SMS call failed: {}", logRes);
            }
            
        } catch (nlohmann::json::parse_error& e) {
            spdlog::error("The JSON document is not well-formed: {}", logRes);
            spdlog::error("Parse error {} at byte {}.", e.id, e.byte); // what() quotes the answer
            return false;
        } catch (std::exception& e) {
            spdlog::error("Parse error: {}", e.what());
            return false;
        }
        return added;
    }
};
