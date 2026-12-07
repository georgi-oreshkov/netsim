#include "core/Network.h"

#include <algorithm>
#include <iterator>

#include "core/Validation.h"

namespace netsim {

void Network::addDevice(DevicePtr device)
{
    std::scoped_lock lock(mutex_);
    nextDeviceId_ = std::max(nextDeviceId_, device->id() + 1);   // keeps ids unique after loading from the DB
    devices_.push_back(std::move(device));
}

Network::DevicePtr Network::removeDevice(int deviceId)
{
    std::scoped_lock lock(mutex_);
    auto it = std::find_if(devices_.begin(), devices_.end(),
                           [deviceId](const DevicePtr& d) { return d->id() == deviceId; });
    if (it == devices_.end())   // find_if returns end() when nothing matches
        return nullptr;
    DevicePtr removed = std::move(*it);   // hand the ownership to the caller (the command keeps it for undo)
    devices_.erase(it);
    return removed;
}

void Network::addLink(LinkPtr link)
{
    std::scoped_lock lock(mutex_);
    nextLinkId_ = std::max(nextLinkId_, link->id() + 1);
    links_.push_back(std::move(link));
}

Network::LinkPtr Network::removeLink(int linkId)
{
    std::scoped_lock lock(mutex_);
    auto it = std::find_if(links_.begin(), links_.end(),
                           [linkId](const LinkPtr& l) { return l->id() == linkId; });
    if (it == links_.end())
        return nullptr;
    LinkPtr removed = std::move(*it);
    links_.erase(it);
    return removed;
}

void Network::moveDevice(int deviceId, double x, double y)
{
    std::scoped_lock lock(mutex_);
    auto it = std::find_if(devices_.begin(), devices_.end(),
                           [deviceId](const DevicePtr& d) { return d->id() == deviceId; });
    if (it != devices_.end())
        (*it)->setPosition(x, y);
}

void Network::updateDevice(int deviceId, const DeviceProperties& properties)
{
    // Check both values before touching anything: if the MAC is bad, the IP must not have
    // been changed already (all or nothing, the strong exception guarantee).
    requireValidIp(properties.ip);
    requireValidMac(properties.mac);

    std::scoped_lock lock(mutex_);
    auto it = std::find_if(devices_.begin(), devices_.end(),
                           [deviceId](const DevicePtr& d) { return d->id() == deviceId; });
    if (it == devices_.end())
        return;
    NetworkDevice& device = **it;
    device.setName(properties.name);
    device.setIp(properties.ip);     // can't throw any more: already validated above
    device.setMac(properties.mac);
    device.setStatus(properties.status);
}

void Network::clear()
{
    std::scoped_lock lock(mutex_);
    links_.clear();
    devices_.clear();
    nextDeviceId_ = 1;
    nextLinkId_ = 1;
}

std::vector<Network::DevicePtr> Network::devices() const
{
    std::scoped_lock lock(mutex_);
    return devices_;
}

std::vector<Network::LinkPtr> Network::links() const
{
    std::scoped_lock lock(mutex_);
    return links_;
}

std::vector<Network::LinkPtr> Network::linksOf(int deviceId) const
{
    std::scoped_lock lock(mutex_);
    std::vector<LinkPtr> result;
    std::copy_if(links_.begin(), links_.end(), std::back_inserter(result),
                 [deviceId](const LinkPtr& l) { return l->connects(deviceId); });
    return result;
}

bool Network::hasLinkBetween(int deviceA, int deviceB) const
{
    std::scoped_lock lock(mutex_);
    return std::any_of(links_.begin(), links_.end(), [deviceA, deviceB](const LinkPtr& l) {
        return l->connects(deviceA) && l->connects(deviceB);
    });
}

bool Network::clashesWith(const NetworkDevice& candidate) const
{
    std::scoped_lock lock(mutex_);
    // operator== is "same MAC": two devices with one MAC would be the same network card.
    return std::any_of(devices_.begin(), devices_.end(), [&candidate](const DevicePtr& d) {
        return d->id() != candidate.id() && (*d == candidate || d->ip() == candidate.ip());
    });
}

Network::DevicePtr Network::findById(int id) const
{
    std::scoped_lock lock(mutex_);
    auto it = std::find_if(devices_.begin(), devices_.end(),
                           [id](const DevicePtr& d) { return d->id() == id; });
    return it != devices_.end() ? *it : nullptr;
}

std::unique_ptr<NetworkDevice> Network::cloneOf(int id) const
{
    std::scoped_lock lock(mutex_);
    auto it = std::find_if(devices_.begin(), devices_.end(),
                           [id](const DevicePtr& d) { return d->id() == id; });
    return it != devices_.end() ? (*it)->clone() : nullptr;
}

Network::DevicePtr Network::findByIp(const std::string& ip) const
{
    std::scoped_lock lock(mutex_);
    // [&ip] captures by reference: no string copy, and safe because the lambda
    // doesn't outlive this function.
    auto it = std::find_if(devices_.begin(), devices_.end(),
                           [&ip](const DevicePtr& d) { return d->ip() == ip; });
    return it != devices_.end() ? *it : nullptr;
}

Network::DevicePtr Network::findByMac(const std::string& mac) const
{
    std::scoped_lock lock(mutex_);
    auto it = std::find_if(devices_.begin(), devices_.end(),
                           [&mac](const DevicePtr& d) { return macEquals(d->mac(), mac); });
    return it != devices_.end() ? *it : nullptr;
}

std::vector<Network::DevicePtr> Network::filterByType(DeviceType type) const
{
    std::scoped_lock lock(mutex_);
    std::vector<DevicePtr> result;
    std::copy_if(devices_.begin(), devices_.end(), std::back_inserter(result),
                 [type](const DevicePtr& d) { return d->type() == type; });
    return result;
}

std::vector<Network::DevicePtr> Network::sortedByName() const
{
    std::scoped_lock lock(mutex_);
    std::vector<DevicePtr> result = devices_;   // sort a copy, so the model's own order is unchanged
    std::sort(result.begin(), result.end(),
              [](const DevicePtr& a, const DevicePtr& b) { return a->name() < b->name(); });
    return result;
}

int Network::nextDeviceId()
{
    std::scoped_lock lock(mutex_);
    return nextDeviceId_++;
}

int Network::nextLinkId()
{
    std::scoped_lock lock(mutex_);
    return nextLinkId_++;
}

} // namespace netsim
