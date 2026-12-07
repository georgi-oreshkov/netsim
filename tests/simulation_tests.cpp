// Tests for the simulator thread. Also run under ThreadSanitizer (see the docs).
#include <QCoreApplication>

#include <cassert>
#include <chrono>
#include <format>
#include <iostream>
#include <string>
#include <thread>

#include "core/DeviceFactory.h"
#include "core/Network.h"
#include "core/commands/CommandHistory.h"
#include "core/commands/DeviceCommands.h"
#include "simulation/NetworkSimulator.h"

using namespace netsim;
using namespace std::chrono_literals;

static std::shared_ptr<NetworkDevice> add(Network& net, DeviceType type, int id)
{
    std::shared_ptr<NetworkDevice> d = makeDevice(type, id, "D" + std::to_string(id), "10.0.1." + std::to_string(id),
                                                  "02:00:00:00:01:" + std::string(id < 16 ? "0" : "")
                                                      + std::format("{:X}", id));
    net.addDevice(d);
    return d;
}

// PC1, PC2 - SWITCH - ROUTER - HUB - SERVER
static void buildLan(Network& net)
{
    auto pc1 = add(net, DeviceType::Workstation, 1);
    auto pc2 = add(net, DeviceType::Workstation, 2);
    auto sw = add(net, DeviceType::Switch, 3);
    auto r = add(net, DeviceType::Router, 4);
    auto hub = add(net, DeviceType::Hub, 5);
    auto srv = add(net, DeviceType::Server, 6);
    net.addLink(std::make_shared<Link>(1, pc1, sw));
    net.addLink(std::make_shared<Link>(2, pc2, sw));
    net.addLink(std::make_shared<Link>(3, sw, r));
    net.addLink(std::make_shared<Link>(4, r, hub));
    net.addLink(std::make_shared<Link>(5, hub, srv));
}

static bool waitFor(const NetworkSimulator& sim, std::uint64_t delivered)
{
    const auto end = std::chrono::steady_clock::now() + 2s;
    while (sim.packetsDelivered() < delivered && std::chrono::steady_clock::now() < end)
        std::this_thread::sleep_for(1ms);
    return sim.packetsDelivered() >= delivered;
}

static void packetsGetDelivered()
{
    Network net;
    buildLan(net);
    NetworkSimulator sim(net);
    sim.setTickMs(1);
    sim.start();
    for (int i = 0; i < 10; ++i)
        sim.sendPacket(1 + i % 2, 6);   // both PCs -> server
    assert(waitFor(sim, 10));

    sim.sendPacket(1, 6, PacketKind::EchoRequest);   // ping: request + reply
    assert(waitFor(sim, 12));
    sim.stop();
    assert(sim.packetsDropped() == 0);
}

static void editingWhileRunning()
{
    // change the network from main() while the simulator thread is running
    Network net;
    buildLan(net);
    CommandHistory history;
    NetworkSimulator sim(net);
    sim.setTickMs(1);
    sim.start();

    for (int i = 0; i < 50; ++i) {
        sim.sendPacket(1, 6);
        const int id = net.nextDeviceId();
        history.execute(std::make_unique<AddDeviceCommand>(
            net, makeDevice(DeviceType::Workstation, id, "tmp", "10.0.2.1", "02:00:00:00:02:01")));
        history.execute(std::make_unique<MoveDeviceCommand>(net, id, 0, 0, i, i));
        auto copy = net.cloneOf(3);   // copy the switch while it's in use
        assert(copy);
        history.execute(std::make_unique<RemoveDeviceCommand>(net, id));
        std::this_thread::sleep_for(1ms);
    }
    sim.stop();
    assert(sim.packetsSent() > 0);
}

int main(int argc, char** argv)
{
    QCoreApplication app(argc, argv);
    packetsGetDelivered();
    editingWhileRunning();
    std::cout << "simulation tests passed\n";
    return 0;
}
