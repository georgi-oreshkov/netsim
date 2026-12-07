// Tests for the core layer (no Qt). Run: ctest --test-dir build --output-on-failure
#include <cassert>
#include <iostream>
#include <stdexcept>
#include <string>

#include "core/DeviceFactory.h"
#include "core/Network.h"
#include "core/Routing.h"
#include "core/devices/Server.h"
#include "core/Validation.h"
#include "core/commands/CommandHistory.h"
#include "core/commands/DeviceCommands.h"
#include "core/commands/LinkCommands.h"

using namespace netsim;

// true if f() throws std::invalid_argument
template <typename F>
static bool throwsInvalid(F f)
{
    try {
        f();
    } catch (const std::invalid_argument&) {
        return true;
    }
    return false;
}

static void validation()
{
    assert(isValidIp("10.0.0.1"));
    assert(isValidIp("255.255.255.255"));
    assert(!isValidIp("256.1.1.1"));
    assert(!isValidIp("1.2.3"));

    assert(isValidMac("02:00:00:00:00:01"));
    assert(!isValidMac("02-00-00-00-00-01"));

    // a bad device can't be created
    assert(throwsInvalid([] { makeDevice(DeviceType::Hub, 1, "H", "1.2.3", "02:00:00:00:00:01"); }));
}

static void devicesAndLinks()
{
    Network net;
    std::shared_ptr<NetworkDevice> a = makeDevice(DeviceType::Workstation, 1, "PC", "10.0.0.1", "02:00:00:00:00:01");
    std::shared_ptr<NetworkDevice> b = makeDevice(DeviceType::Switch, 2, "SW", "10.0.0.2", "02:00:00:00:00:02");
    std::shared_ptr<NetworkDevice> c = makeDevice(DeviceType::Server, 3, "SRV", "10.0.0.3", "02:00:00:00:00:03");
    net.addDevice(a);
    net.addDevice(b);
    net.addDevice(c);
    assert(net.findById(2)->name() == "SW");
    assert(net.findByIp("10.0.0.3")->id() == 3);
    assert(net.sortedByName()[0]->name() == "PC");

    net.addLink(std::make_shared<Link>(1, a, b));
    net.addLink(std::make_shared<Link>(2, b, c));
    assert(net.linksOf(2).size() == 2);
    assert(throwsInvalid([&] { Link bad(9, a, a); }));

    // the link only has a weak_ptr, so once the device is gone it sees null
    auto l = net.links()[0];
    net.removeDevice(1);
    a.reset();
    assert(l->deviceA() == nullptr);
}

static void history()
{
    Network net;
    CommandHistory history;
    history.execute(std::make_unique<AddDeviceCommand>(
        net, makeDevice(DeviceType::Workstation, 1, "PC", "10.0.0.1", "02:00:00:00:00:01")));
    history.execute(std::make_unique<AddDeviceCommand>(
        net, makeDevice(DeviceType::Switch, 2, "SW", "10.0.0.2", "02:00:00:00:00:02", 10, 20)));
    assert(net.devices().size() == 2);
    history.undo();
    assert(net.devices().size() == 1);
    history.redo();
    assert(net.devices().size() == 2);

    history.execute(std::make_unique<MoveDeviceCommand>(net, 2, 10, 20, 100, 200));
    assert(net.findById(2)->x() == 100);
    history.undo();
    assert(net.findById(2)->x() == 10);

    // deleting the switch removes its link; undo brings both back
    history.execute(std::make_unique<AddLinkCommand>(net, std::make_shared<Link>(1, net.findById(1), net.findById(2))));
    history.execute(std::make_unique<RemoveDeviceCommand>(net, 2));
    assert(net.devices().size() == 1 && net.links().empty());
    history.undo();
    assert(net.devices().size() == 2 && net.links().size() == 1);
    assert(net.links()[0]->deviceB() != nullptr);
}

static void networkRules()
{
    Network net;
    CommandHistory history;
    std::shared_ptr<NetworkDevice> pc = makeDevice(DeviceType::Workstation, 1, "PC", "10.0.0.1", "02:00:00:00:00:01");
    std::shared_ptr<NetworkDevice> sw = makeDevice(DeviceType::Switch, 2, "SW", "10.0.0.2", "02:00:00:00:00:02");
    std::shared_ptr<NetworkDevice> hub = makeDevice(DeviceType::Hub, 3, "HUB", "10.0.0.3", "02:00:00:00:00:0a");
    for (const auto& d : {pc, sw, hub})
        history.execute(std::make_unique<AddDeviceCommand>(net, d));
    const auto addServer = [&](const std::string& ip, const std::string& mac) {
        history.execute(std::make_unique<AddDeviceCommand>(net, makeDevice(DeviceType::Server, 4, "SRV", ip, mac)));
    };

    // Unique IP, unique MAC (operator==, so letter case doesn't matter). Refused = not recorded.
    assert(throwsInvalid([&] { addServer("10.0.0.1", "02:00:00:00:00:04"); }));
    assert(throwsInvalid([&] { addServer("10.0.0.4", "02:00:00:00:00:0A"); }));
    assert(net.devices().size() == 3 && history.undoText() == "Add HUB");

    // Edit: keeping its own addresses is fine; taking another device's is refused, nothing changes.
    const DeviceProperties own{"PC", "10.0.0.1", "02:00:00:00:00:01", DeviceStatus::Up};
    history.execute(std::make_unique<EditDeviceCommand>(net, 1, own, DeviceProperties{"PC2", own.ip, own.mac, DeviceStatus::Up}));
    assert(pc->name() == "PC2");
    assert(throwsInvalid([&] {
        history.execute(std::make_unique<EditDeviceCommand>(net, 1, own, DeviceProperties{"X", "10.0.0.2", own.mac, DeviceStatus::Up}));
    }));
    assert(pc->name() == "PC2" && pc->ip() == "10.0.0.1");

    // A host has one link; switches and hubs take any number.
    history.execute(std::make_unique<AddLinkCommand>(net, std::make_shared<Link>(1, pc, sw)));
    assert(throwsInvalid([&] { history.execute(std::make_unique<AddLinkCommand>(net, std::make_shared<Link>(2, hub, pc))); }));
    history.execute(std::make_unique<AddLinkCommand>(net, std::make_shared<Link>(3, sw, hub)));
    assert(net.links().size() == 2);

    // the same link again (other direction) is refused
    assert(throwsInvalid([&] { history.execute(std::make_unique<AddLinkCommand>(net, std::make_shared<Link>(4, hub, sw))); }));
}

static Packet packetTo(const NetworkDevice& src, const NetworkDevice& dst)
{
    Packet p;
    p.id = 1;
    p.srcDeviceId = src.id();
    p.dstDeviceId = dst.id();
    p.srcIp = src.ip();
    p.dstIp = dst.ip();
    p.srcMac = src.mac();
    p.dstMac = dst.mac();
    return p;
}

using Action = PacketDecision::Action;

static void packetHandling()
{
    auto pc = makeDevice(DeviceType::Workstation, 1, "A", "10.0.0.1", "02:00:00:00:00:01");
    auto server = makeDevice(DeviceType::Server, 2, "B", "10.0.0.2", "02:00:00:00:00:02");
    auto hub = makeDevice(DeviceType::Hub, 10, "HUB", "10.0.0.10", "02:00:00:00:00:10");
    auto sw = makeDevice(DeviceType::Switch, 11, "SW", "10.0.0.11", "02:00:00:00:00:11");
    const Packet p = packetTo(*pc, *server);

    // end hosts: the destination accepts it
    assert(server->handlePacket(p, 7, {7}).action == Action::Deliver);

    // a hub sends it out of every port except the one it came in on
    assert(hub->handlePacket(p, 1, {1, 2, 3}).nextHops == (std::vector<int>{2, 3}));

    // a switch floods while B is unknown, then learns where B is
    assert(sw->handlePacket(p, 1, {1, 2, 3}).nextHops == (std::vector<int>{2, 3}));
    sw->handlePacket(packetTo(*server, *pc), 2, {1, 2, 3});
    assert(sw->handlePacket(p, 1, {1, 2, 3}).nextHops == std::vector<int>{2});
}

static void routing()
{
    // PC(1) - R1(2) - R2(3) - SRV(4),  and a longer way R1 - HUB(5) - HUB(6) - R2
    Network net;
    auto add = [&](DeviceType t, int id) {
        std::shared_ptr<NetworkDevice> d = makeDevice(t, id, "D" + std::to_string(id),
                                                      "10.0.0." + std::to_string(id),
                                                      "02:00:00:00:00:0" + std::to_string(id));
        net.addDevice(d);
        return d;
    };
    auto pc = add(DeviceType::Workstation, 1);
    auto r1 = add(DeviceType::Router, 2);
    auto r2 = add(DeviceType::Router, 3);
    auto srv = add(DeviceType::Server, 4);
    auto h1 = add(DeviceType::Hub, 5);
    auto h2 = add(DeviceType::Hub, 6);
    int linkId = 1;
    auto link = [&](auto& x, auto& y) { net.addLink(std::make_shared<Link>(linkId++, x, y)); };
    link(pc, r1);
    link(r1, r2);
    link(r2, srv);
    link(r1, h1);
    link(h1, h2);
    link(h2, r2);

    const auto devices = net.devices();
    const Adjacency adj = buildAdjacency(net.links());
    auto routes = computeRoutes(2, devices, adj);
    assert(routes.at("10.0.0.4") == 3);   // to the server: via R2, the short way
    assert(routes.at("10.0.0.1") == 1);
    // the far hub is 2 hops either way (R1-R2-H2 or R1-H1-H2); BFS keeps the path it found
    // first, and R2 comes before H1 in R1's neighbour list
    assert(routes.at("10.0.0.6") == 3);
    assert(!routes.contains("10.0.0.2")); // no route to itself

    r1->setRoutingTable(routes);
    auto d = r1->handlePacket(packetTo(*pc, *srv), 1, adj.at(2));
    assert(d.action == Action::Forward && d.nextHops == std::vector<int>{3});
    assert(r1->handlePacket(packetTo(*pc, *r1), 1, adj.at(2)).action == Action::Deliver);

    // R2 switched off: the route goes around it through the hubs... but R2 is also the only
    // way to the server, so the server has no route and the router drops.
    r2->setStatus(DeviceStatus::Down);
    routes = computeRoutes(2, devices, adj);
    assert(routes.at("10.0.0.3") == 3);   // R2 itself is still a destination
    assert(!routes.contains("10.0.0.4"));
    r1->setRoutingTable(routes);
    assert(r1->handlePacket(packetTo(*pc, *srv), 1, adj.at(2)).action == Action::Drop);
}

int main()
{
    validation();
    devicesAndLinks();
    history();
    networkRules();
    packetHandling();
    routing();
    std::cout << "core tests passed\n";
    return 0;
}
