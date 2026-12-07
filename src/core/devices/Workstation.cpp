#include "core/devices/Workstation.h"

#include <utility>

namespace netsim {

Workstation::Workstation(int id, std::string name, std::string ip, std::string mac, double x, double y)
    : NetworkDevice(id, std::move(name), std::move(ip), std::move(mac), x, y)
{
}

std::unique_ptr<NetworkDevice> Workstation::clone() const
{
    return std::make_unique<Workstation>(*this);   // copy constructor does the work
}

PacketDecision Workstation::handlePacket(const Packet& packet, int fromDeviceId, const std::vector<int>& neighbourIds)
{
    return hostDecision(packet, fromDeviceId, neighbourIds);
}

} // namespace netsim
