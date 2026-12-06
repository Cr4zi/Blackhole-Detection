#include "neighbor-packet-counter.h"

#include "ns3/abort.h"
#include "ns3/ipv4-l3-protocol.h"

#include <ostream>

using namespace ns3;

namespace {

using CountsPtr = std::shared_ptr<NeighborPacketCounter::InterfaceCounts>;

void
CountReceived(CountsPtr counts, Ptr<const Packet>, Ptr<Ipv4>, uint32_t interface)
{
    auto entry = counts->find(interface);
    if (entry != counts->end()) {
        ++entry->second.received;
    }
}

void
CountForwarded(CountsPtr counts, const Ipv4Header&, Ptr<const Packet>, uint32_t interface)
{
    auto entry = counts->find(interface);
    if (entry != counts->end()) {
        ++entry->second.forwarded;
    }
}

} // namespace

void
NeighborPacketCounter::WatchRouter(Ptr<Node> router, const InterfaceNeighbors& neighbors)
{
    const uint32_t routerId = router->GetId();
    NS_ABORT_MSG_IF(m_routers.count(routerId), "Router already has packet counters");
    auto ipv4 = router->GetObject<Ipv4L3Protocol>();
    NS_ABORT_MSG_UNLESS(ipv4, "Install IPv4 before attaching packet counters");

    // Trace callbacks share ownership so their state stays valid while attached.
    auto counts = std::make_shared<InterfaceCounts>();
    for (const auto& [interface, neighborId] : neighbors) {
        counts->emplace(interface, Counts{neighborId});
    }

    const bool rxConnected =
        ipv4->TraceConnectWithoutContext("Rx", MakeBoundCallback(&CountReceived, counts));
    const bool forwardConnected = ipv4->TraceConnectWithoutContext(
        "UnicastForward", MakeBoundCallback(&CountForwarded, counts));
    NS_ABORT_MSG_UNLESS(rxConnected && forwardConnected, "Could not connect IPv4 packet traces");
    m_routers.emplace(routerId, counts);
}

const NeighborPacketCounter::InterfaceCounts&
NeighborPacketCounter::GetCounts(uint32_t routerId) const
{
    return *m_routers.at(routerId);
}

void
NeighborPacketCounter::Print(std::ostream& output) const
{
    for (const auto& [routerId, interfaces] : m_routers) {
        for (const auto& [interface, count] : *interfaces) {
            output << "Router " << routerId << " interface " << interface << " neighbor "
                   << count.neighborNodeId << ": received=" << count.received
                   << " forwarded=" << count.forwarded << '\n';
        }
    }
}
