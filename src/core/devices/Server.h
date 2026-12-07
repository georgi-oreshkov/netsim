#pragma once

#include "core/NetworkDevice.h"

namespace netsim {

// End host that answers requests.
class Server final : public NetworkDevice {
public:
    Server(int id, std::string name, std::string ip, std::string mac, double x = 0, double y = 0);

    DeviceType type() const override { return DeviceType::Server; }
    std::unique_ptr<NetworkDevice> clone() const override;
    PacketDecision handlePacket(const Packet& packet, int fromDeviceId,
                                const std::vector<int>& neighbourIds) override;
    int requestsServed() const { return requestsServed_; }

private:
    int requestsServed_ = 0;
};

} // namespace netsim
