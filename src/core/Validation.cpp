#include "core/Validation.h"

#include <algorithm>
#include <cctype>
#include <regex>
#include <stdexcept>

namespace netsim {

bool isValidIp(const std::string& ip)
{
    // static: the regex is compiled once, on the first call, not on every call.
    // Each (\d{1,3}) is a capture group, so the four numbers come back in match[1..4].
    static const std::regex shape(R"(^(\d{1,3})\.(\d{1,3})\.(\d{1,3})\.(\d{1,3})$)");

    std::smatch match;
    if (!std::regex_match(ip, match, shape))
        return false;

    // The regex only checks the shape ("999.1.1.1" passes it); the range check is done here.
    for (std::size_t i = 1; i <= 4; ++i)
        if (std::stoi(match[i].str()) > 255)
            return false;
    return true;
}

bool isValidMac(const std::string& mac)
{
    // Six pairs of hex digits separated by ':'. '-' is not accepted, so every MAC in the
    // model and the database has the same form.
    static const std::regex shape(R"(^([0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2}$)");
    return std::regex_match(mac, shape);
}

void requireValidIp(const std::string& ip)
{
    if (!isValidIp(ip))
        throw std::invalid_argument("invalid IP address: '" + ip + "'");
}

void requireValidMac(const std::string& mac)
{
    if (!isValidMac(mac))
        throw std::invalid_argument("invalid MAC address: '" + mac + "'");
}

bool macEquals(const std::string& a, const std::string& b)
{
    // std::equal with a 4th iterator also checks the lengths. The cast to unsigned char
    // is needed because std::tolower on a negative char is undefined behaviour.
    return std::equal(a.begin(), a.end(), b.begin(), b.end(), [](char x, char y) {
        return std::tolower(static_cast<unsigned char>(x)) == std::tolower(static_cast<unsigned char>(y));
    });
}

} // namespace netsim
