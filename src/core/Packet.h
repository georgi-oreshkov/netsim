#pragma once
#include <string>
#include <utility>
#include <vector>

namespace netsim {

constexpr int kNoDevice = -1;   // "from" of a packet that was just created at its source

// What the packet carries. Devices forward every kind the same way; only the simulator
// cares: when an EchoRequest is delivered, the destination answers with an EchoReply (ping).
enum class PacketKind { Data, EchoRequest, EchoReply };

// One packet in flight. Plain value type: safe to copy between threads.
// Simplification: srcMac/dstMac are the end hosts' MACs for the whole trip (a real router
// would rewrite them on every hop).
struct Packet {
    int id = 0;
    int originId = 0;   // id of the packet it was copied from when flooded (= id for an original)
    int srcDeviceId = 0;
    int dstDeviceId = 0;
    std::string srcIp, dstIp;
    std::string srcMac, dstMac;
    int currentDeviceId = 0;
    int previousDeviceId = kNoDevice;   // the neighbour it came from
    int ttl = 16;   // the simulator decrements it each hop and drops the packet at 0 (stops loops)
    PacketKind kind = PacketKind::Data;
    int hops = 0;   // links crossed so far; an EchoReply starts with the request's count (round trip)
};

// What a device decided to do with a packet (the return value of handlePacket).
// The device decides; the simulator only carries out the decision and counts it.
struct PacketDecision {
    enum class Action {
        Forward,   // send a copy to each of nextHops (empty = nowhere to go = dropped)
        Deliver,   // it was for this device
        Drop,      // lost: no route, dead end
        Ignore,    // a copy meant for someone else (a hub sends to everyone); discarded, not an error
    };

    Action action = Action::Drop;
    std::vector<int> nextHops;

    static PacketDecision forward(std::vector<int> hops) { return {Action::Forward, std::move(hops)}; }
    static PacketDecision deliver() { return {Action::Deliver, {}}; }
    static PacketDecision drop() { return {Action::Drop, {}}; }
    static PacketDecision ignore() { return {Action::Ignore, {}}; }
};

} // namespace netsim
