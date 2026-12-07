#pragma once
#include <map>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "core/Link.h"
#include "core/NetworkDevice.h"

// Helpers the simulator uses inside Network::withLock(). They take the raw vectors
// (not a Network&), so they never lock the mutex a second time.
namespace netsim {

using Adjacency = std::unordered_map<int, std::vector<int>>;   // device id -> neighbour ids

// Neighbour lists from the links. Links with a deleted end are skipped.
Adjacency buildAdjacency(const std::vector<std::shared_ptr<Link>>& links);

// Shortest paths (fewest hops) from `source` by breadth-first search.
// Result: destination IP -> the neighbour of `source` that is the first hop towards it.
// Devices that are Down don't forward, so no path goes through them.
std::map<std::string, int> computeRoutes(int source, const std::vector<std::shared_ptr<NetworkDevice>>& devices,
                                         const Adjacency& adjacency);

} // namespace netsim
