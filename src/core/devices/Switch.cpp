#include "core/devices/Switch.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace netsim {

Switch::Switch(int id, std::string name, std::string ip, std::string mac, double x, double y)
    : NetworkDevice(id, std::move(name), std::move(ip), std::move(mac), x, y)
{
}

std::unique_ptr<NetworkDevice> Switch::clone() const
{
    return std::make_unique<Switch>(*this);   // copy constructor does the work
}

PacketDecision Switch::handlePacket(const Packet& packet, int fromDeviceId, const std::vector<int>& neighbourIds)
{
    // Layer 2, learning: the sender's MAC is reachable through the port the packet came in on.
    if (fromDeviceId != kNoDevice)
        macTable_[packet.srcMac] = fromDeviceId;

    // Known destination, still linked, and not back where it came from: send it only there.
    const auto known = macTable_.find(packet.dstMac);
    if (known != macTable_.end() && known->second != fromDeviceId
        && std::find(neighbourIds.begin(), neighbourIds.end(), known->second) != neighbourIds.end())
        return PacketDecision::forward({known->second});

    // Unknown destination: flood, like a hub, but it will learn from the answers.
    std::vector<int> out;
    std::copy_if(neighbourIds.begin(), neighbourIds.end(), std::back_inserter(out),
                 [fromDeviceId](int n) { return n != fromDeviceId; });
    return PacketDecision::forward(std::move(out));
}

} // namespace netsim
