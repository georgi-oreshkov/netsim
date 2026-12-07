#pragma once
#include <string>

// IP/MAC format checks. The require* versions throw std::invalid_argument and are
// called by NetworkDevice's constructor and setters.
namespace netsim {

bool isValidIp(const std::string& ip);    // dotted IPv4, each part 0-255
bool isValidMac(const std::string& mac);  // AA:BB:CC:DD:EE:FF, ':' only, any letter case

void requireValidIp(const std::string& ip);
void requireValidMac(const std::string& mac);

// Case-insensitive MAC comparison ("aa:bb:.." == "AA:BB:.."). Used by operator== and Network::findByMac.
bool macEquals(const std::string& a, const std::string& b);

} // namespace netsim
