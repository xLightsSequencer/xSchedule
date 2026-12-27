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

#include <chrono>
#include <map>
#include <string>

// Maps the part of a request URI below a served directory onto a file inside that directory.
//
// rootDir     the absolute directory being served
// requestPath the raw (still percent-encoded) URI path relative to rootDir, e.g. "/js/core.js?x=1"
//
// Returns the absolute path (UTF-8) of the file, or "" when the request is malformed or names
// anything outside rootDir ("..", encoded "%2e%2e", backslashes, drive letters, the root itself).
// Whether the file exists is left to the caller.
std::string HttpResolvePath(const std::string& rootDir, const std::string& requestPath);

// Parses the query string of a request URI ("/xScheduleQuery?Query=GetPlayListSteps&Parameters=a%26b") into
// its parameters. The query is split at "&" and at the first "=" of each pair before the keys and values are
// percent-decoded, so an encoded "&" or "=" stays part of the value. A "+" is kept as is, a "%" not followed by
// two hex digits is kept literally, and pairs without "=" are ignored. Keys and values are UTF-8.
std::map<std::string, std::string> HttpParseQuery(const std::string& uri);

// True when a browser sent the request on behalf of a page from another site, which must not be able to drive
// xSchedule with the login of the machine it runs on (cross-site request forgery, cross-site websockets).
//
// host      the Host header ("192.168.1.5:8080")
// origin    the Origin header, "" when there is none
// referer   the Referer header, "" when there is none
// fetchSite the Sec-Fetch-Site header, "" when there is none
//
// Only the host names are compared, not the ports, so a page served from another port of the same machine still
// works. Requests without any of these headers (scripts, apps, curl) are never cross-site.
bool HttpIsCrossSite(const std::string& host, const std::string& origin, const std::string& referer, const std::string& fetchSite);

// Compares two strings in a time that does not depend on where they first differ.
bool HttpSecureEquals(const std::string& a, const std::string& b);

// Counts failed logins per client so a password cannot be guessed at full speed. After maxFailures failures in a
// row a client is locked out for lockout; each further failure once that has passed locks it out again. A
// successful login clears the count.
class HttpLoginThrottle
{
public:
    using Clock = std::chrono::steady_clock;

    HttpLoginThrottle(int maxFailures = 5, Clock::duration lockout = std::chrono::seconds(30)) :
        _maxFailures(maxFailures), _lockout(lockout) {}

    bool IsLockedOut(const std::string& client, Clock::time_point now) const;
    void Failed(const std::string& client, Clock::time_point now);
    void Succeeded(const std::string& client);

private:
    struct Entry
    {
        int failures = 0;
        Clock::time_point lockedUntil;
        Clock::time_point last;
    };
    std::map<std::string, Entry> _clients;
    int _maxFailures;
    Clock::duration _lockout;
};

// The clients that are logged in, by address, until they have not used the API for the timeout. Without a password
// everybody is. A new password logs everybody out.
class HttpLogins
{
public:
    using Clock = std::chrono::steady_clock;

    // false when it is the password there was already
    bool SetPassword(const std::string& password);
    const std::string& GetPassword() const { return _password; }
    void SetTimeout(Clock::duration timeout) { _timeout = timeout; }

    void Add(const std::string& client, Clock::time_point now) { _lastUse[client] = now; }
    // false when the client wasn't there
    bool Remove(const std::string& client) { return _lastUse.erase(client) > 0; }
    // without counting this as use of the login
    bool IsLoggedIn(const std::string& client, Clock::time_point now);
    // counts as use when logged in
    bool Use(const std::string& client, Clock::time_point now);

private:
    std::string _password;
    Clock::duration _timeout = std::chrono::minutes(30);
    std::map<std::string, Clock::time_point> _lastUse;
};
