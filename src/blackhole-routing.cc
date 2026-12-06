#include "blackhole-routing.h"

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("BlackholeRoutingProtocol");
NS_OBJECT_ENSURE_REGISTERED(BlackholeRoutingProtocol);

TypeId
BlackholeRoutingProtocol::GetTypeId()
{
    static TypeId tid = TypeId("BlackholeRoutingProtocol")
                            .SetParent<Ipv4RoutingProtocol>()
                            .SetGroupName("Internet")
                            .AddConstructor<BlackholeRoutingProtocol>();
    return tid;
}

void
BlackholeRoutingProtocol::SetDroppingActive(bool active)
{
    m_active = active;
}

bool
BlackholeRoutingProtocol::IsDroppingActive() const
{
    return m_active;
}

void
BlackholeRoutingProtocol::SetControlPort(uint16_t port)
{
    m_controlPort = port;
}

uint64_t
BlackholeRoutingProtocol::GetDroppedPackets() const
{
    return m_droppedPackets;
}

Ptr<Ipv4Route>
BlackholeRoutingProtocol::RouteOutput(Ptr<Packet> p,
                                      const Ipv4Header& header,
                                      Ptr<NetDevice> oif,
                                      Socket::SocketErrno& sockerr)
{
    NS_LOG_FUNCTION(this << p << header << oif);
    // Fall through to lower-priority Ipv4GlobalRouting for locally originated traffic.
    sockerr = Socket::ERROR_NOROUTETOHOST;
    return nullptr;
}

bool
BlackholeRoutingProtocol::RouteInput(Ptr<const Packet> p,
                                     const Ipv4Header& header,
                                     Ptr<const NetDevice> idev,
                                     const UnicastForwardCallback& ucb,
                                     const MulticastForwardCallback& mcb,
                                     const LocalDeliverCallback& lcb,
                                     const ErrorCallback& ecb)
{
    NS_LOG_FUNCTION(this << p << header << idev);
    if (!m_active)
    {
        return false;
    }

    // Do not intercept multicast/broadcast packets.
    if (header.GetDestination().IsMulticast() || header.GetDestination().IsBroadcast())
    {
        return false;
    }

    // Allow control-plane UDP packets (e.g., watchdog propagation) to pass if configured.
    if (m_controlPort != 0 && header.GetProtocol() == 17 && p->GetSize() >= 8)
    {
        UdpHeader udp;
        p->PeekHeader(udp);
        if (udp.GetDestinationPort() == m_controlPort)
        {
            return false;
        }
    }

    ++m_droppedPackets;
    NS_LOG_INFO("[t=" << Simulator::Now().As(Time::S) << "] [BH_"
                      << m_ipv4->GetObject<Node>()->GetId()
                      << "] Dropped transit packet (" << p->GetSize() << " bytes) to "
                      << header.GetDestination() << " (total dropped: " << m_droppedPackets << ")");
    // Return true without calling ucb or ecb to silently drop the transit packet.
    return true;
}

void
BlackholeRoutingProtocol::NotifyInterfaceUp(uint32_t interface)
{
}

void
BlackholeRoutingProtocol::NotifyInterfaceDown(uint32_t interface)
{
}

void
BlackholeRoutingProtocol::NotifyAddAddress(uint32_t interface, Ipv4InterfaceAddress address)
{
}

void
BlackholeRoutingProtocol::NotifyRemoveAddress(uint32_t interface, Ipv4InterfaceAddress address)
{
}

void
BlackholeRoutingProtocol::SetIpv4(Ptr<Ipv4> ipv4)
{
    m_ipv4 = ipv4;
}

void
BlackholeRoutingProtocol::PrintRoutingTable(Ptr<OutputStreamWrapper> stream, Time::Unit unit) const
{
    *stream->GetStream() << "BlackholeRoutingProtocol (active=" << (m_active ? "true" : "false")
                         << ", dropped=" << m_droppedPackets << ")\n";
}

std::map<uint32_t, Ptr<BlackholeRoutingProtocol>>
InstallBlackholeBehavior(const Topology& topo, bool activeInitially, uint16_t lureMetric)
{
    std::map<uint32_t, Ptr<BlackholeRoutingProtocol>> installed;

    for (uint32_t bhId : topo.blackholeNodeIds)
    {
        Ptr<Node> bhNode = NodeList::GetNode(bhId);
        NS_ABORT_MSG_UNLESS(bhNode, "Blackhole node ID not found in NodeList");

        Ptr<Ipv4> bhIpv4 = bhNode->GetObject<Ipv4>();
        NS_ABORT_MSG_UNLESS(bhIpv4, "Blackhole node missing Ipv4");

        Ptr<Ipv4ListRouting> listRouting = DynamicCast<Ipv4ListRouting>(bhIpv4->GetRoutingProtocol());
        NS_ABORT_MSG_UNLESS(listRouting, "Expected Ipv4ListRouting on blackhole node");

        Ptr<BlackholeRoutingProtocol> bhProto = CreateObject<BlackholeRoutingProtocol>();
        bhProto->SetDroppingActive(activeInitially);
        listRouting->AddRoutingProtocol(bhProto, 10);
        installed[bhId] = bhProto;

        // Advertise artificially low metric on all outgoing links of the blackhole
        for (uint32_t ifIdx = 1; ifIdx < bhIpv4->GetNInterfaces(); ++ifIdx)
        {
            bhIpv4->SetMetric(ifIdx, lureMetric);
        }
    }

    // Also lower incoming neighbor metrics (u -> blackhole) so SPF lures transit traffic
    for (const auto& [nodeId, edges] : topo.adjacency)
    {
        Ptr<Node> node = NodeList::GetNode(nodeId);
        Ptr<Ipv4> ipv4 = node->GetObject<Ipv4>();
        for (const auto& edge : edges)
        {
            if (topo.IsBlackhole(edge.neighborNodeId))
            {
                ipv4->SetMetric(edge.localIfIndex, lureMetric);
            }
        }
    }

    return installed;
}
