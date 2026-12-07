#pragma once

#include "core/NetworkDevice.h"

namespace netsim {

// End host. The simulator picks workstations as traffic sources.
class Workstation final : public NetworkDevice {
public:
    Workstation(int id, std::string name, std::string ip, std::string mac, double x = 0, double y = 0);

    DeviceType type() const override { return DeviceType::Workstation; }
    std::unique_ptr<NetworkDevice> clone() const override;
    PacketDecision handlePacket(const Packet& packet, int fromDeviceId,
                                const std::vector<int>& neighbourIds) override;
};

} // namespace netsim
