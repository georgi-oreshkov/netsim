#include "core/DeviceFactory.h"

#include <utility>

#include "core/devices/Hub.h"
#include "core/devices/Router.h"
#include "core/devices/Server.h"
#include "core/devices/Switch.h"
#include "core/devices/Workstation.h"

namespace netsim {

std::unique_ptr<NetworkDevice> makeDevice(DeviceType type, int id, std::string name, std::string ip,
                                          std::string mac, double x, double y)
{
    switch (type) {
    case DeviceType::Router:      return std::make_unique<Router>(id, std::move(name), std::move(ip), std::move(mac), x, y);
    case DeviceType::Switch:      return std::make_unique<Switch>(id, std::move(name), std::move(ip), std::move(mac), x, y);
    case DeviceType::Hub:         return std::make_unique<Hub>(id, std::move(name), std::move(ip), std::move(mac), x, y);
    case DeviceType::Server:      return std::make_unique<Server>(id, std::move(name), std::move(ip), std::move(mac), x, y);
    case DeviceType::Workstation: return std::make_unique<Workstation>(id, std::move(name), std::move(ip), std::move(mac), x, y);
    }
    return nullptr;
}

} // namespace netsim
