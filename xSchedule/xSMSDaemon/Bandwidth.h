#pragma once
#include <string>

#include "utils/CurlManager.h"

#include <log.h>

#include "../../xlights/src-core/utils/string_utils.h"

#include "HideSecret.h"
#include "SMSMessage.h"
#include "SMSService.h"

#include <nlohmann/json.hpp>

class Bandwidth : public SMSService
{
	const std::string BANDWIDTH_API_URL = "https://api.catapult.inetwork.com/v1/users/{user}";
    const std::string body = "{\"from\":\"{phone}\",\"to\":\"{tophone}\",\"text\":\"{message}\"}"; // why does someone like to hand gerenate JSON, instead of using a JSON library??

    public:

        Bandwidth(SMSDaemonOptions* options) : SMSService(options) {}
        virtual ~Bandwidth() { StopThread(); }

        virtual bool SendSMS(const std::string& number, const std::string& message) override
		{
            if (number == "TEST") return false;

            std::string url = BANDWIDTH_API_URL;
            auto sid = GetSID();
            auto token = GetToken();
            Replace(url, "{sid}", sid);
            Replace(url, "{user}", GetUser());
            Replace(url, "{token}", token);
            url += "/messages";

            std::string b = body;
            Replace(b, "{phone}", GetPhone());
            Replace(b, "{tophone}", number);
            Replace(b, "{message}", message);

            spdlog::debug("Sending SMS tophone:'{}' phone:'{}' message:'{}'.",
                          number,
                          GetPhone(),
                          message);
            int code = 0;
            std::string res = CurlManager::HTTPSPost(url, b, sid, token, "JSON", 10, {}, &code);

            //logger_base.debug("%s", (const char*)url.c_str());
            spdlog::debug("{}", HideSecret(res, { BasicLogin(sid, token), token }));
            return code >= 200 && code < 300;
		}

        virtual std::string GetServiceName() const override { return "Bandwidth"; }
        virtual bool RetrieveMessages() override
        {
            bool added = false;

            std::string url = BANDWIDTH_API_URL;
            auto sid = GetSID();
            auto token = GetToken();
            Replace(url, "{sid}", sid);
            Replace(url, "{user}", GetUser());
            Replace(url, "{token}", token);
            url += "/messages?page=0&size=100";
            spdlog::debug("Retrieving messages.");
            std::string res = CurlManager::HTTPSGet(url, sid, token);
            const std::string logRes = HideSecret(res, { BasicLogin(sid, token), token });
            spdlog::debug("{}", logRes);

            // keep \uXXXX escapes as text (see ProtectUnicodeEscapes)
            ProtectUnicodeEscapes(res);

            try
            {
                nlohmann::json const root = nlohmann::json::parse(res);
                Retrieved();

                if (root.is_array()) {
                    for (const auto& m : root) {
                        // only add inbound messages
                        if (m.contains("direction") && m["direction"].get<std::string>() == "in") {
                            SMSMessage msg;
                            
                            if (m.contains("time")) {
                                auto timestamp = wxString(m["time"].get<std::string>());
                                msg._timestamp.ParseISOCombined(timestamp);
                                msg.AdjustTime(_options->GetTimezoneAdjust());
                            }
                            
                            if (m.contains("from")) {
                                msg._from = m["from"].get<std::string>();
                            }
                            
                            if (m.contains("text")) {
                                msg._rawMessage = m["text"].get<std::string>();
                            }

                            if (AddMessage(msg)) {
                                added = true;
                            }
                        }
                    }
                }
            }
            catch (const nlohmann::json::parse_error& e)
            {
                spdlog::error("The JSON document is not well-formed: {}. Parse error {} at byte {}.", logRes, e.id, e.byte); // what() quotes the answer
                return false;
            }
            catch (const std::exception& e)
            {
                spdlog::error("Parse error: {}", e.what());
                return false;
            }
            return added;
        }
};
