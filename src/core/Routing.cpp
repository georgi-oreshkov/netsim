#include "core/Routing.h"

#include <queue>

namespace netsim {

Adjacency buildAdjacency(const std::vector<std::shared_ptr<Link>>& links)
{
    Adjacency adjacency;
    for (const auto& link : links) {
        const auto a = link->deviceA();
        const auto b = link->deviceB();
        if (!a || !b)
            continue;
        adjacency[a->id()].push_back(b->id());
        adjacency[b->id()].push_back(a->id());
    }
    return adjacency;
}

std::map<std::string, int> computeRoutes(int source, const std::vector<std::shared_ptr<NetworkDevice>>& devices,
                                         const Adjacency& adjacency)
{
    std::unordered_map<int, const NetworkDevice*> byId;
    for (const auto& d : devices)
        byId[d->id()] = d.get();

    // BFS visits devices in order of distance, so the first time we reach a device is
    // along a shortest path. For each one we remember which neighbour of `source` that
    // path started with (firstHop), which is all a routing table needs.
    std::unordered_map<int, int> firstHop;   // device id -> first hop from source
    std::queue<int> queue;
    queue.push(source);
    firstHop[source] = kNoDevice;

    std::map<std::string, int> routes;
    while (!queue.empty()) {
        const int current = queue.front();
        queue.pop();

        const auto it = adjacency.find(current);
        if (it == adjacency.end())
            continue;
        for (int next : it->second) {
            if (firstHop.contains(next))
                continue;   // already reached by a path at least as short
            const auto device = byId.find(next);
            if (device == byId.end())
                continue;
            const int hop = current == source ? next : firstHop[current];
            firstHop[next] = hop;
            routes[device->second->ip()] = hop;
            // A Down device can be a destination (the packet gets dropped there) but
            // never a step on the way: don't search past it.
            if (device->second->status() == DeviceStatus::Up)
                queue.push(next);
        }
    }
    return routes;
}

} // namespace netsim
