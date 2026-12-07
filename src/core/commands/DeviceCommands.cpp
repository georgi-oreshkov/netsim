#include "core/commands/DeviceCommands.h"

#include <stdexcept>
#include <utility>

namespace netsim {

namespace {

// Network rule, checked when a command runs: throwing means CommandHistory doesn't record it.
// Undo/redo don't need the check: the history is linear, so they only return to states
// that already passed it.
void requireFreeAddresses(const Network& network, const NetworkDevice& device)
{
    if (network.clashesWith(device))
        throw std::invalid_argument("another device already uses this IP or MAC address");
}

} // namespace

// ---- AddDeviceCommand ----
AddDeviceCommand::AddDeviceCommand(Network& network, std::shared_ptr<NetworkDevice> device)
    : network_(network), device_(std::move(device))
{
}
// The command keeps its own shared_ptr to the device. After undo the Network no longer
// owns it, but the command does, so redo can add back the very same object.
void AddDeviceCommand::execute()
{
    requireFreeAddresses(network_, *device_);
    network_.addDevice(device_);   // copies the shared_ptr (count +1)
}
void AddDeviceCommand::undo() { network_.removeDevice(device_->id()); }
std::string AddDeviceCommand::name() const { return "Add " + device_->name(); }

// ---- RemoveDeviceCommand ----
RemoveDeviceCommand::RemoveDeviceCommand(Network& network, int deviceId)
    : network_(network), deviceId_(deviceId)
{
}
void RemoveDeviceCommand::execute()
{
    // Links first: a link left behind would point at a device that is no longer in the model.
    // linksOf() is asked again on every execute (redo too), because links may differ by then.
    removedLinks_ = network_.linksOf(deviceId_);
    for (const auto& link : removedLinks_)
        network_.removeLink(link->id());
    // Keeping this shared_ptr keeps the device alive, so the weak_ptrs inside
    // removedLinks_ still lock() to it and the links can come back on undo.
    removedDevice_ = network_.removeDevice(deviceId_);
}
void RemoveDeviceCommand::undo()
{
    if (!removedDevice_)   // the id wasn't in the network: execute() removed nothing
        return;
    // Device first, then links: a link in the model must always have both ends in the model.
    network_.addDevice(removedDevice_);
    for (const auto& link : removedLinks_)
        network_.addLink(link);
    removedLinks_.clear();
    removedDevice_.reset();   // the Network owns it again; the command doesn't need to
}
std::string RemoveDeviceCommand::name() const { return "Delete device"; }

// ---- EditDeviceCommand ----
EditDeviceCommand::EditDeviceCommand(Network& network, int deviceId, DeviceProperties before, DeviceProperties after)
    : network_(network), deviceId_(deviceId), before_(std::move(before)), after_(std::move(after))
{
}
void EditDeviceCommand::execute()
{
    // Check the rule on a copy that carries the new addresses (Prototype: cloneOf copies
    // under the lock). setIp/setMac also reject a bad format before anything changes.
    if (const auto edited = network_.cloneOf(deviceId_)) {
        edited->setIp(after_.ip);
        edited->setMac(after_.mac);
        requireFreeAddresses(network_, *edited);
    }
    network_.updateDevice(deviceId_, after_);
}
void EditDeviceCommand::undo() { network_.updateDevice(deviceId_, before_); }
std::string EditDeviceCommand::name() const { return "Edit " + after_.name; }

// ---- MoveDeviceCommand ----
MoveDeviceCommand::MoveDeviceCommand(Network& network, int deviceId, double oldX, double oldY, double newX, double newY)
    : network_(network), deviceId_(deviceId), oldX_(oldX), oldY_(oldY), newX_(newX), newY_(newY)
{
}
// Stores both positions, so undo doesn't have to remember anything at execute time.
void MoveDeviceCommand::execute() { network_.moveDevice(deviceId_, newX_, newY_); }
void MoveDeviceCommand::undo() { network_.moveDevice(deviceId_, oldX_, oldY_); }
std::string MoveDeviceCommand::name() const { return "Move device"; }

} // namespace netsim
