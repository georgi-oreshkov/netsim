#include "core/Link.h"

#include <stdexcept>

namespace netsim {

Link::Link(int id, const std::shared_ptr<NetworkDevice>& a, const std::shared_ptr<NetworkDevice>& b)
    : id_(id), a_(a), b_(b)
{
    // Checked here so an invalid Link can never exist (the same idea as IP/MAC validation).
    if (!a || !b)
        throw std::invalid_argument("link: both devices must exist");
    if (a == b || a->id() == b->id())
        throw std::invalid_argument("link: a device cannot be linked to itself");
}

std::shared_ptr<NetworkDevice> Link::deviceA() const { return a_.lock(); }
std::shared_ptr<NetworkDevice> Link::deviceB() const { return b_.lock(); }

bool Link::connects(int deviceId) const
{
    // lock() gives a temporary shared_ptr, or nullptr if the device was already deleted.
    // An end that is gone connects nothing.
    auto a = a_.lock();
    auto b = b_.lock();
    return (a && a->id() == deviceId) || (b && b->id() == deviceId);
}


} // namespace netsim
