#pragma once
#include <map>
#include "core/NetworkDevice.h"

namespace netsim {

// Layer 3: forwards by IP address using a routing table.
class Router final : public NetworkDevice {
public:
    Router(int id, std::string name, std::string ip, std::string mac, double x = 0, double y = 0);

    DeviceType type() const override { return DeviceType::Router; }
    std::unique_ptr<NetworkDevice> clone() const override;
    PacketDecision handlePacket(const Packet& packet, int fromDeviceId,
                                const std::vector<int>& neighbourIds) override;
    void setRoutingTable(std::map<std::string, int> table) override;

private:
    std::map<std::string, int> routes_;   // destination IP -> next-hop neighbour id
};

} // namespace netsim
