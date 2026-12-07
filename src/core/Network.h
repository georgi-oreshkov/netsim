#pragma once
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "core/Link.h"
#include "core/NetworkDevice.h"

namespace netsim {

// The editable fields of a device, as one value. Used by Network::updateDevice and by
// EditDeviceCommand, which keeps one of these for "before" and one for "after".
struct DeviceProperties {
    std::string name;
    std::string ip;
    std::string mac;
    DeviceStatus status = DeviceStatus::Up;
};

// Owns every device and link (the only shared_ptr owner).
//
// Thread safety: every public method locks mutex_. The simulator thread runs a whole
// tick inside withLock(); the GUI thread changes the model only through these methods
// (via commands). Never call a Network method from inside withLock() - that deadlocks.
class Network {
public:
    using DevicePtr = std::shared_ptr<NetworkDevice>;
    using LinkPtr = std::shared_ptr<Link>;

    // ---- topology edits (called by commands) ----
    void addDevice(DevicePtr device);
    DevicePtr removeDevice(int deviceId);   // only the device; RemoveDeviceCommand removes its links first
    void addLink(LinkPtr link);
    LinkPtr removeLink(int linkId);
    void moveDevice(int deviceId, double x, double y);
    // Validates IP and MAC first and changes nothing if either is bad (throws std::invalid_argument).
    void updateDevice(int deviceId, const DeviceProperties& properties);
    void clear();

    // ---- queries: return copies of the shared_ptrs, safe to keep after the lock is released ----
    std::vector<DevicePtr> devices() const;
    std::vector<LinkPtr> links() const;
    std::vector<LinkPtr> linksOf(int deviceId) const;
    bool hasLinkBetween(int deviceA, int deviceB) const;   // in either direction
    // Network rule: IP and MAC are unique. True if a device other than `candidate` (by id)
    // has its IP or its MAC (compared with operator==). Checked by the commands.
    bool clashesWith(const NetworkDevice& candidate) const;

    // ---- search: STL algorithms + lambdas (find_if, copy_if, sort) ----
    DevicePtr findById(int id) const;
    // clone() under the lock: the simulator thread may be writing the device's own state
    // (a switch's MAC table, a router's routes) while the GUI copies it for paste.
    std::unique_ptr<NetworkDevice> cloneOf(int id) const;
    DevicePtr findByIp(const std::string& ip) const;
    DevicePtr findByMac(const std::string& mac) const;
    std::vector<DevicePtr> filterByType(DeviceType type) const;
    std::vector<DevicePtr> sortedByName() const;

    int nextDeviceId();
    int nextLinkId();

    // Run f(devices, links) with the lock held (used by the simulator for one tick).
    template <typename F>
    decltype(auto) withLock(F&& f) const
    {
        std::scoped_lock lock(mutex_);
        return std::forward<F>(f)(devices_, links_);
    }

private:
    std::vector<DevicePtr> devices_;
    std::vector<LinkPtr> links_;
    int nextDeviceId_ = 1;
    int nextLinkId_ = 1;
    mutable std::mutex mutex_;
};

} // namespace netsim
