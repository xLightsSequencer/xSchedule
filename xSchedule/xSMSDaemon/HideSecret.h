#pragma once

#include <spdlog/fmt/fmt.h>
#include <string>
#include <vector>

#include "utils/Base64.h"
#include "utils/string_utils.h"

// How user and password are sent in the header of a request
inline std::string BasicLogin(const std::string& user, const std::string& password) {
    const std::string login = user + ":" + password;
    return Base64::Encode(reinterpret_cast<const uint8_t*>(login.data()), login.size());
}

// What an SMS service answered, for the log. Something else can answer in its place, such as a WiFi sign-in page, and
// repeat our request with the password in it. secrets are the ways the password can be written, encoded ones first.
inline std::string HideSecret(std::string answer, const std::vector<std::string>& secrets) {
    // Voip.ms has the password in the address. A page can write it in many ways, but the name before it stays the same.
    if (Contains(Lower(answer), "api_password")) {
        const size_t first = answer.find_first_not_of(" \t\r\n");
        return fmt::format("({} of {} bytes, not logged as it repeats our request with the password)", answer[first] == '<' ? "a web page" : "an answer", answer.size());
    }
    for (const auto& secret : secrets) {
        if (!secret.empty()) Replace(answer, secret, "********");
    }
    return answer;
}
