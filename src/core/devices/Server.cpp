#include "core/devices/Server.h"

#include <utility>

namespace netsim {

Server::Server(int id, std::string name, std::string ip, std::string mac, double x, double y)
    : NetworkDevice(id, std::move(name), std::move(ip), std::move(mac), x, y)
{
}

std::unique_ptr<NetworkDevice> Server::clone() const
{
    return std::make_unique<Server>(*this);   // copy constructor does the work
}

PacketDecision Server::handlePacket(const Packet& packet, int fromDeviceId, const std::vector<int>& neighbourIds)
{
    // Same as a Workstation, plus: count the requests that reached us.
    PacketDecision decision = hostDecision(packet, fromDeviceId, neighbourIds);
    if (decision.action == PacketDecision::Action::Deliver)
        ++requestsServed_;
    return decision;
}

} // namespace netsim
