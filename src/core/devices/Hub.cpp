#include "core/devices/Hub.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace netsim {

Hub::Hub(int id, std::string name, std::string ip, std::string mac, double x, double y)
    : NetworkDevice(id, std::move(name), std::move(ip), std::move(mac), x, y)
{
}

std::unique_ptr<NetworkDevice> Hub::clone() const
{
    return std::make_unique<Hub>(*this);   // copy constructor does the work
}

PacketDecision Hub::handlePacket(const Packet& packet, int fromDeviceId, const std::vector<int>& neighbourIds)
{
    (void)packet;   // a hub doesn't look at addresses at all
    // Layer 1: repeat the signal on every port except the one it came in on.
    std::vector<int> out;
    std::copy_if(neighbourIds.begin(), neighbourIds.end(), std::back_inserter(out),
                 [fromDeviceId](int n) { return n != fromDeviceId; });
    return PacketDecision::forward(std::move(out));
}

} // namespace netsim
