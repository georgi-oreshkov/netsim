#pragma once
#include <memory>
#include <vector>

#include "core/Network.h"
#include "core/commands/Command.h"

namespace netsim {

// Add a device. Also used for paste: device = original->clone() with a new id/IP/MAC.
class AddDeviceCommand final : public Command {
public:
    AddDeviceCommand(Network& network, std::shared_ptr<NetworkDevice> device);
    void execute() override;   // network.addDevice(device_)
    void undo() override;      // network.removeDevice(device_->id())
    std::string name() const override;

private:
    Network& network_;
    std::shared_ptr<NetworkDevice> device_;
};

// Remove a device and every link touching it; undo puts both back.
// While the device is "deleted" this command keeps the shared_ptr, so the weak_ptrs
// inside removedLinks_ stay valid and the links can be restored.
class RemoveDeviceCommand final : public Command {
public:
    RemoveDeviceCommand(Network& network, int deviceId);
    void execute() override;
    void undo() override;
    std::string name() const override;

private:
    Network& network_;
    int deviceId_;
    std::shared_ptr<NetworkDevice> removedDevice_;
    std::vector<std::shared_ptr<Link>> removedLinks_;
};

// Properties dialog: name, IP, MAC, status. Keeps the values from before and after,
// so execute and undo are both just updateDevice() with one or the other.
class EditDeviceCommand final : public Command {
public:
    EditDeviceCommand(Network& network, int deviceId, DeviceProperties before, DeviceProperties after);
    void execute() override;
    void undo() override;
    std::string name() const override;

private:
    Network& network_;
    int deviceId_;
    DeviceProperties before_;
    DeviceProperties after_;
};

// Drag on the canvas. Created once, on mouse release, with the start and end position.
class MoveDeviceCommand final : public Command {
public:
    MoveDeviceCommand(Network& network, int deviceId, double oldX, double oldY, double newX, double newY);
    void execute() override;
    void undo() override;
    std::string name() const override;

private:
    Network& network_;
    int deviceId_;
    double oldX_, oldY_, newX_, newY_;
};

} // namespace netsim
