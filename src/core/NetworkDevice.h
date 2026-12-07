#pragma once
#include <iosfwd>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "core/Packet.h"

namespace netsim {

enum class DeviceType { Router, Switch, Hub, Server, Workstation };
enum class DeviceStatus { Up, Down };

std::string toString(DeviceType type);
DeviceType deviceTypeFromString(const std::string& text);   // throws std::invalid_argument

// Abstract base for every device on the canvas.
// Copy/move are protected: only derived classes (through clone()) can copy, so a
// NetworkDevice& can never be sliced by an accidental copy or assignment.
class NetworkDevice {
public:
    virtual ~NetworkDevice();

    // ---- what each device type overrides ----
    virtual DeviceType type() const = 0;
    virtual std::unique_ptr<NetworkDevice> clone() const = 0;   // Prototype pattern, used by copy/paste

    // Decide what happens to a packet that has reached this device: deliver, forward to
    // some neighbours, drop or ignore. fromDeviceId is kNoDevice for a packet that was just
    // created here. Pure virtual: every device type must decide this for itself.
    virtual PacketDecision handlePacket(const Packet& packet, int fromDeviceId,
                                        const std::vector<int>& neighbourIds) = 0;

    // Routing table pushed in by the simulator every tick: destination IP -> next-hop
    // neighbour id. Virtual but NOT pure: the default ignores it, and only Router overrides it.
    virtual void setRoutingTable(std::map<std::string, int> table) { (void)table; }

    // ---- common data ----
    int id() const { return id_; }
    const std::string& name() const { return name_; }
    const std::string& ip() const { return ip_; }
    const std::string& mac() const { return mac_; }
    DeviceStatus status() const { return status_; }
    double x() const { return x_; }
    double y() const { return y_; }

    // Change devices through Network (it holds the lock), not by calling these directly
    // from the GUI while the simulator runs.
    void setId(int id);                 // paste: the clone gets a fresh id
    void setName(std::string name);
    void setIp(std::string ip);         // validates, throws std::invalid_argument
    void setMac(std::string mac);       // validates, throws std::invalid_argument
    void setStatus(DeviceStatus status);
    void setPosition(double x, double y);

protected:
    NetworkDevice(int id, std::string name, std::string ip, std::string mac, double x, double y);

    // Shared by Workstation and Server: deliver what is addressed to us, put our own new
    // packet on the wire, ignore the rest. Not virtual: a helper for derived classes.
    PacketDecision hostDecision(const Packet& packet, int fromDeviceId, const std::vector<int>& neighbourIds) const;

    // Rule of Five: all five special members are declared on purpose.
    NetworkDevice(const NetworkDevice& other);
    NetworkDevice(NetworkDevice&& other) noexcept;
    NetworkDevice& operator=(const NetworkDevice& other);
    NetworkDevice& operator=(NetworkDevice&& other) noexcept;

private:
    int id_;
    std::string name_;
    std::string ip_;
    std::string mac_;
    DeviceStatus status_ = DeviceStatus::Up;
    double x_;
    double y_;
};

bool operator==(const NetworkDevice& a, const NetworkDevice& b);          // same MAC address
std::ostream& operator<<(std::ostream& os, const NetworkDevice& device);  // "Router 'R1' 10.0.0.1 AA:..."

} // namespace netsim
