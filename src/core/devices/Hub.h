#pragma once

#include "core/NetworkDevice.h"

namespace netsim {

// Layer 1: repeats every packet to every other port, no learning.
class Hub final : public NetworkDevice {
public:
    Hub(int id, std::string name, std::string ip, std::string mac, double x = 0, double y = 0);

    DeviceType type() const override { return DeviceType::Hub; }
    std::unique_ptr<NetworkDevice> clone() const override;
    PacketDecision handlePacket(const Packet& packet, int fromDeviceId,
                                const std::vector<int>& neighbourIds) override;
};

} // namespace netsim
