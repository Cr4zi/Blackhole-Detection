#pragma once

#include "ns3/node.h"

#include <cstdint>
#include <iosfwd>
#include <map>
#include <memory>

class NeighborPacketCounter {
public:
    // Keys are local IPv4 interface indices. Values are adjacent node IDs.
    using InterfaceNeighbors = std::map<uint32_t, uint32_t>;

    struct Counts {
        uint32_t neighborNodeId;
        uint64_t received = 0;
        uint64_t forwarded = 0;
    };

    using InterfaceCounts = std::map<uint32_t, Counts>;

    // Register once per router, after installing IPv4 and assigning interfaces.
    void WatchRouter(ns3::Ptr<ns3::Node> router, const InterfaceNeighbors& neighbors);
    const InterfaceCounts& GetCounts(uint32_t routerId) const;
    void Print(std::ostream& output) const;

private:
    std::map<uint32_t, std::shared_ptr<InterfaceCounts>> m_routers;
};
