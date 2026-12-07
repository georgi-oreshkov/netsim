#pragma once
#include <map>
#include "core/NetworkDevice.h"

namespace netsim {

// Layer 2: learns which neighbour each MAC lives behind.
class Switch final : public NetworkDevice {
public:
    Switch(int id, std::string name, std::string ip, std::string mac, double x = 0, double y = 0);

    DeviceType type() const override { return DeviceType::Switch; }
    std::unique_ptr<NetworkDevice> clone() const override;
    PacketDecision handlePacket(const Packet& packet, int fromDeviceId,
                                const std::vector<int>& neighbourIds) override;

private:
    std::map<std::string, int> macTable_;   // MAC -> neighbour id it was last seen from
};

} // namespace netsim
