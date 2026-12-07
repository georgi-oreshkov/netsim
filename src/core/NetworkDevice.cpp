#include "core/NetworkDevice.h"

#include <ostream>
#include <stdexcept>
#include <utility>

#include "core/Validation.h"

namespace netsim {

PacketDecision NetworkDevice::hostDecision(const Packet& packet, int fromDeviceId,
                                           const std::vector<int>& neighbourIds) const
{
    if (packet.dstIp == ip_)
        return PacketDecision::deliver();
    // Our own new packet: put it on the wire (a host normally has just one link).
    if (fromDeviceId == kNoDevice && packet.srcDeviceId == id_)
        return PacketDecision::forward(neighbourIds);
    // Someone else's packet (a hub sends every packet to everyone): a host just ignores it.
    return PacketDecision::ignore();
}

std::string toString(DeviceType type)
{
    switch (type) {
    case DeviceType::Router:      return "Router";
    case DeviceType::Switch:      return "Switch";
    case DeviceType::Hub:         return "Hub";
    case DeviceType::Server:      return "Server";
    case DeviceType::Workstation: return "Workstation";
    }
    return "Unknown";
}

DeviceType deviceTypeFromString(const std::string& text)
{
    for (DeviceType t : {DeviceType::Router, DeviceType::Switch, DeviceType::Hub,
                         DeviceType::Server, DeviceType::Workstation})
        if (toString(t) == text)
            return t;
    throw std::invalid_argument("unknown device type: '" + text + "'");
}

NetworkDevice::NetworkDevice(int id, std::string name, std::string ip, std::string mac, double x, double y)
    : id_(id), name_(std::move(name)), ip_(std::move(ip)), mac_(std::move(mac)), x_(x), y_(y)
{
    requireValidIp(ip_);
    requireValidMac(mac_);
}

NetworkDevice::~NetworkDevice() = default;

// ---- Rule of Five ----
// The class owns no raw resource (only strings, ints, doubles), so "= default" would do
// exactly the same thing. They are written out so each step can be explained, and they
// are protected so only a derived class (through clone()) can copy: that stops slicing.

// Copy constructor: every member is copied from `other`.
NetworkDevice::NetworkDevice(const NetworkDevice& other)
    : id_(other.id_),
      name_(other.name_),
      ip_(other.ip_),
      mac_(other.mac_),
      status_(other.status_),
      x_(other.x_),
      y_(other.y_)
{
}

// Move constructor: the strings hand over their buffers (no allocation); ints and doubles
// are just copied, since moving them is the same as copying. noexcept so that
// std::vector can move elements instead of copying when it grows.
NetworkDevice::NetworkDevice(NetworkDevice&& other) noexcept
    : id_(other.id_),
      name_(std::move(other.name_)),
      ip_(std::move(other.ip_)),
      mac_(std::move(other.mac_)),
      status_(other.status_),
      x_(other.x_),
      y_(other.y_)
{
}

// Copy assignment: like the copy constructor, but the object already exists.
// The self-assignment check skips the work for `d = d`; returning *this allows `a = b = c`.
NetworkDevice& NetworkDevice::operator=(const NetworkDevice& other)
{
    if (this != &other) {
        id_ = other.id_;
        name_ = other.name_;
        ip_ = other.ip_;
        mac_ = other.mac_;
        status_ = other.status_;
        x_ = other.x_;
        y_ = other.y_;
    }
    return *this;
}

// Move assignment: same as copy assignment, but the strings are moved.
NetworkDevice& NetworkDevice::operator=(NetworkDevice&& other) noexcept
{
    if (this != &other) {
        id_ = other.id_;
        name_ = std::move(other.name_);
        ip_ = std::move(other.ip_);
        mac_ = std::move(other.mac_);
        status_ = other.status_;
        x_ = other.x_;
        y_ = other.y_;
    }
    return *this;
}

void NetworkDevice::setId(int id) { id_ = id; }

void NetworkDevice::setName(std::string name) { name_ = std::move(name); }

void NetworkDevice::setIp(std::string ip)
{
    requireValidIp(ip);
    ip_ = std::move(ip);
}

void NetworkDevice::setMac(std::string mac)
{
    requireValidMac(mac);
    mac_ = std::move(mac);
}

void NetworkDevice::setStatus(DeviceStatus status) { status_ = status; }

void NetworkDevice::setPosition(double x, double y)
{
    x_ = x;
    y_ = y;
}

// Two devices are "the same" if their MACs match, ignoring letter case.
// A free function, not a member, so both sides are treated the same way.
bool operator==(const NetworkDevice& a, const NetworkDevice& b)
{
    return macEquals(a.mac(), b.mac());
}

// Example: Router 'R1' 10.0.0.1 02:00:00:00:00:01 Up (120, 80)
// Returns the stream so calls can be chained: std::cout << r1 << '\n' << r2;
std::ostream& operator<<(std::ostream& os, const NetworkDevice& device)
{
    return os << toString(device.type()) << " '" << device.name() << "' "
              << device.ip() << ' ' << device.mac() << ' '
              << (device.status() == DeviceStatus::Up ? "Up" : "Down")
              << " (" << device.x() << ", " << device.y() << ')';
}

} // namespace netsim
