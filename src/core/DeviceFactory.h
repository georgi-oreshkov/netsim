#pragma once
#include <memory>
#include <string>

#include "core/NetworkDevice.h"

namespace netsim {

// Builds the right derived class from a DeviceType. Used by the GUI palette and by
// ProjectRepository when loading rows from the database.
std::unique_ptr<NetworkDevice> makeDevice(DeviceType type, int id, std::string name, std::string ip,
                                          std::string mac, double x = 0, double y = 0);

} // namespace netsim
