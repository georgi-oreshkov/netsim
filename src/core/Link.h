#pragma once
#include <memory>

#include "core/NetworkDevice.h"

namespace netsim {

// A cable between two devices. Holds weak_ptr, not shared_ptr: Network owns the devices,
// a link only refers to them. So a link never keeps a deleted device alive, and there is
// no shared_ptr cycle.
class Link {
public:
    Link(int id, const std::shared_ptr<NetworkDevice>& a, const std::shared_ptr<NetworkDevice>& b);

    int id() const { return id_; }
    std::shared_ptr<NetworkDevice> deviceA() const;   // lock(): nullptr if the device is gone
    std::shared_ptr<NetworkDevice> deviceB() const;
    bool connects(int deviceId) const;

private:
    int id_;
    std::weak_ptr<NetworkDevice> a_;
    std::weak_ptr<NetworkDevice> b_;
};

} // namespace netsim
