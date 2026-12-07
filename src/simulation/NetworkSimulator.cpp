#include "simulation/NetworkSimulator.h"

#include <chrono>
#include <unordered_map>

#include "core/Routing.h"

namespace netsim {

NetworkSimulator::NetworkSimulator(Network& network, QObject* parent)
    : QObject(parent), network_(network)
{
}

NetworkSimulator::~NetworkSimulator()
{
    stop();
}

void NetworkSimulator::start()
{
    if (running_.exchange(true))
        return;   // already running
    thread_ = std::thread(&NetworkSimulator::run, this);
}

void NetworkSimulator::stop()
{
    running_ = false;
    if (thread_.joinable())
        thread_.join();
    // The worker has finished (join() waits for it), so the GUI thread may touch these now.
    inFlight_.clear();
    deliveredOrigins_.clear();
    std::scoped_lock lock(requestsMutex_);
    requests_.clear();   // not sent yet: a stopped simulation forgets them
}

void NetworkSimulator::sendPacket(int fromDeviceId, int toDeviceId, PacketKind kind)
{
    std::scoped_lock lock(requestsMutex_);
    requests_.push_back({fromDeviceId, toDeviceId, kind});
}

bool NetworkSimulator::canSend(DeviceType type)
{
    return type == DeviceType::Workstation || type == DeviceType::Server;
}

bool NetworkSimulator::canReceive(DeviceType type)
{
    return canSend(type) || type == DeviceType::Router;
}

void NetworkSimulator::run()
{
    while (running_) {
        tick();
        std::this_thread::sleep_for(std::chrono::milliseconds(tickMs_.load()));
    }
}

void NetworkSimulator::tick()
{
    std::vector<Event> events;

    // 1. Everything that reads or changes the model happens under Network's mutex, so the
    //    GUI can't add, remove or edit a device in the middle of a tick.
    network_.withLock([&](const std::vector<Network::DevicePtr>& devices, const std::vector<Network::LinkPtr>& links) {
        std::unordered_map<int, Network::DevicePtr> byId;
        for (const auto& d : devices)
            byId[d->id()] = d;
        const Adjacency adjacency = buildAdjacency(links);

        // Every device gets its routing table; only Router keeps it (virtual with a default).
        for (const auto& d : devices)
            d->setRoutingTable(computeRoutes(d->id(), devices, adjacency));

        std::vector<Packet> stillInFlight;
        std::vector<Packet> answered;   // echo requests that arrived; replied to after the loop
        const auto dropHere = [&](const Packet& p) {
            ++dropped_;
            events.push_back({Event::Kind::Dropped, p.id, p.currentDeviceId, p.currentDeviceId});
        };

        for (const Packet& packet : inFlight_) {
            const auto found = byId.find(packet.currentDeviceId);
            if (found == byId.end() || found->second->status() == DeviceStatus::Down) {
                dropHere(packet);   // the device was deleted, or it is switched off
                continue;
            }
            NetworkDevice& device = *found->second;
            const auto neighbours = adjacency.find(device.id());
            const std::vector<int> noNeighbours;

            // Polymorphism: the same call does different things for each device type.
            const PacketDecision decision = device.handlePacket(
                packet, packet.previousDeviceId, neighbours != adjacency.end() ? neighbours->second : noNeighbours);

            switch (decision.action) {
            case PacketDecision::Action::Deliver:
                // Flooding around a loop can bring several copies of one request to the server.
                // Only the first counts, so "delivered" never exceeds "sent".
                if (deliveredOrigins_.insert(packet.originId).second) {
                    ++delivered_;
                    // Ping: answer once per request (not once per flooded copy). Not here, because
                    // launch() adds to inFlight_, which this loop is walking through.
                    if (packet.kind == PacketKind::EchoRequest)
                        answered.push_back(packet);
                    else if (packet.kind == PacketKind::EchoReply)
                        events.push_back({Event::Kind::PingReplied, packet.id, device.id(), packet.srcDeviceId,
                                          packet.hops});
                }
                events.push_back({Event::Kind::Delivered, packet.id, device.id(), device.id()});
                break;
            case PacketDecision::Action::Ignore:   // removed from the canvas, but not counted as lost
                events.push_back({Event::Kind::Dropped, packet.id, device.id(), device.id()});
                break;
            case PacketDecision::Action::Drop:
                dropHere(packet);
                break;
            case PacketDecision::Action::Forward:
                if (decision.nextHops.empty() || packet.ttl <= 1) {
                    dropHere(packet);   // dead end, or TTL used up (stops endless loops)
                    break;
                }
                for (std::size_t i = 0; i < decision.nextHops.size(); ++i) {
                    Packet copy = packet;
                    if (i > 0)
                        copy.id = nextPacketId_++;   // flooding: every extra copy is its own packet
                    copy.previousDeviceId = device.id();
                    copy.currentDeviceId = decision.nextHops[i];
                    --copy.ttl;
                    ++copy.hops;
                    if (stillInFlight.size() >= kMaxInFlight) {
                        ++dropped_;   // storm limit
                        if (i == 0)   // only the original has a dot on the canvas to remove
                            events.push_back({Event::Kind::Dropped, packet.id, device.id(), device.id()});
                        continue;
                    }
                    events.push_back({Event::Kind::Moved, copy.id, device.id(), copy.currentDeviceId,
                                      static_cast<int>(copy.kind)});
                    stillInFlight.push_back(std::move(copy));
                }
                break;
            }
        }
        inFlight_ = std::move(stillInFlight);
        for (const Packet& request : answered) {
            const auto requester = byId.find(request.srcDeviceId);
            if (requester != byId.end())   // the pinging device may have been deleted meanwhile
                launch(*byId.at(request.currentDeviceId), *requester->second, PacketKind::EchoReply, request.hops);
        }
        createPackets(byId);
    });

    // 2. The lock is released before signalling: emitting while holding it would make the
    //    GUI wait for the worker for no reason. These run in the worker thread; Qt sees the
    //    receivers live in the GUI thread and queues each call into its event loop.
    for (const Event& e : events) {
        switch (e.kind) {
        case Event::Kind::Moved:     emit packetMoved(e.packetId, e.fromDeviceId, e.toDeviceId, e.extra); break;
        case Event::Kind::PingReplied: emit pingReplied(e.fromDeviceId, e.toDeviceId, e.extra); break;
        case Event::Kind::Delivered: emit packetDelivered(e.packetId, e.toDeviceId); break;
        case Event::Kind::Dropped:   emit packetDropped(e.packetId, e.toDeviceId); break;
        }
    }
    emit statsChanged(sent_.load(), delivered_.load(), dropped_.load());
}

void NetworkSimulator::createPackets(const std::unordered_map<int, std::shared_ptr<NetworkDevice>>& byId)
{
    // Take the whole queue in one short lock, then work on the local copy.
    std::vector<Request> requests;
    {
        std::scoped_lock lock(requestsMutex_);
        requests.swap(requests_);
    }
    for (const Request& r : requests) {
        const auto from = byId.find(r.fromDeviceId);
        const auto to = byId.find(r.toDeviceId);
        // Deleted since it was queued, or a type that can't send/receive: nothing to send.
        if (from == byId.end() || to == byId.end() || r.fromDeviceId == r.toDeviceId
            || !canSend(from->second->type()) || !canReceive(to->second->type()))
            continue;
        // A source that is Down still gets the packet; next tick it drops it, like any down device.
        launch(*from->second, *to->second, r.kind);
    }
}

void NetworkSimulator::launch(const NetworkDevice& from, const NetworkDevice& to, PacketKind kind, int hopsSoFar)
{
    Packet packet;
    packet.kind = kind;
    packet.hops = hopsSoFar;
    packet.id = nextPacketId_++;
    packet.originId = packet.id;
    packet.srcDeviceId = from.id();
    packet.dstDeviceId = to.id();
    packet.srcIp = from.ip();
    packet.dstIp = to.ip();
    packet.srcMac = from.mac();
    packet.dstMac = to.mac();
    packet.currentDeviceId = from.id();
    packet.previousDeviceId = kNoDevice;   // next tick its own handlePacket() puts it on the wire
    inFlight_.push_back(std::move(packet));
    ++sent_;
}

} // namespace netsim
