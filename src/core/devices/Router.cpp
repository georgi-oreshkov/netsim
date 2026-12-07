#include "core/devices/Router.h"

#include <algorithm>
#include <iterator>
#include <utility>

namespace netsim {

Router::Router(int id, std::string name, std::string ip, std::string mac, double x, double y)
    : NetworkDevice(id, std::move(name), std::move(ip), std::move(mac), x, y)
{
}

std::unique_ptr<NetworkDevice> Router::clone() const
{
    return std::make_unique<Router>(*this);   // copy constructor does the work
}

PacketDecision Router::handlePacket(const Packet& packet, int fromDeviceId, const std::vector<int>& neighbourIds)
{
    (void)fromDeviceId;
    if (packet.dstIp == ip())
        return PacketDecision::deliver();

    // Layer 3: look the destination IP up in the routing table; exactly one next hop.
    // Routers never flood: no route means the packet is dropped.
    const auto route = routes_.find(packet.dstIp);
    if (route == routes_.end()
        || std::find(neighbourIds.begin(), neighbourIds.end(), route->second) == neighbourIds.end())
        return PacketDecision::drop();
    return PacketDecision::forward({route->second});
}

void Router::setRoutingTable(std::map<std::string, int> table)
{
    routes_ = std::move(table);
}

} // namespace netsim
