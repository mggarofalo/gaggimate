#ifndef ORIGINPOLICY_H
#define ORIGINPOLICY_H

#include <cctype>
#include <string>
#include <vector>

// Decides whether a browser page may talk to the web server, from the request's Origin header.
// Browsers attach Origin to WebSocket upgrades and to cross-site writes, so a page on another site
// cannot drive the machine; clients that send no Origin (curl, scripts, native apps) are not browsers
// acting for a third party and pass. STL only, so it is unit-tested on the host (test/test_origin_policy).
namespace origin_policy {

inline std::string lower(std::string value) {
    for (auto &c : value)
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return value;
}

// Host of "host", "host:port" or "scheme://host[:port][/...]", lowercased. Empty when there is none.
inline std::string hostOf(const std::string &value) {
    const size_t scheme = value.find("://");
    std::string host = scheme == std::string::npos ? value : value.substr(scheme + 3);
    host = host.substr(0, host.find('/'));
    if (!host.empty() && host[0] == '[') { // IPv6 literal: keep the brackets, drop a port after them
        const size_t close = host.find(']');
        host = close == std::string::npos ? "" : host.substr(0, close + 1);
    } else {
        host = host.substr(0, host.find(':'));
    }
    return lower(host);
}

// origin: the Origin header, empty when the request has none. allowedHosts: names and addresses the
// device answers to (empty entries are ignored). Scheme and port are not compared: the device serves
// plain HTTP on one port, and a reverse proxy in front of it may add TLS.
inline bool isAllowed(const std::string &origin, const std::vector<std::string> &allowedHosts) {
    if (origin.empty())
        return true;
    if (origin.find("://") == std::string::npos)
        return false; // "null" (sandboxed page, file:) or malformed
    const std::string host = hostOf(origin);
    if (host.empty())
        return false;
    for (const auto &allowed : allowedHosts) {
        if (!allowed.empty() && hostOf(allowed) == host)
            return true;
    }
    return false;
}

} // namespace origin_policy

#endif // ORIGINPOLICY_H
