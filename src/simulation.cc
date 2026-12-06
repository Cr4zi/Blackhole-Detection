#include "ns3/applications-module.h"
#include "ns3/core-module.h"
#include "ns3/internet-module.h"
#include "ns3/network-module.h"
#include "ns3/point-to-point-module.h"

#include "topology.h"

#include <iostream>

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("BlackholeDetectionSimulation");

namespace {

struct NeighborPacketCount {
    uint32_t neighborNodeId;
    uint64_t received = 0;
    uint64_t forwarded = 0;
};

using InterfaceCounts = std::map<uint32_t, NeighborPacketCount>;
using RouterCounts = std::map<uint32_t, InterfaceCounts>;

void
CountReceived(InterfaceCounts* counts, Ptr<const Packet>, Ptr<Ipv4>, uint32_t interface)
{
    auto entry = counts->find(interface);
    if (entry != counts->end()) {
        ++entry->second.received;
    }
}

void
CountForwarded(InterfaceCounts* counts, const Ipv4Header&, Ptr<const Packet>, uint32_t interface)
{
    auto entry = counts->find(interface);
    if (entry != counts->end()) {
        ++entry->second.forwarded;
    }
}

void
ConnectNeighborCounters(const Topology& topology, RouterCounts& counts)
{
    for (auto router = topology.interiorRouters.Begin(); router != topology.interiorRouters.End();
         ++router) {
        const uint32_t nodeId = (*router)->GetId();
        auto& interfaces = counts[nodeId];
        for (const auto& edge : topology.adjacency.at(nodeId)) {
            interfaces.emplace(edge.localIfIndex, NeighborPacketCount{edge.neighborNodeId});
        }

        auto ipv4 = (*router)->GetObject<Ipv4L3Protocol>();
        const bool rxConnected = ipv4->TraceConnectWithoutContext(
            "Rx", MakeBoundCallback(&CountReceived, &interfaces));
        const bool forwardConnected = ipv4->TraceConnectWithoutContext(
            "UnicastForward", MakeBoundCallback(&CountForwarded, &interfaces));
        NS_ABORT_MSG_UNLESS(rxConnected && forwardConnected, "Could not connect IPv4 packet traces");
    }
}

} // namespace

int
main(int argc, char* argv[])
{
    TopologyConfig cfg;
    uint32_t maxPackets = 5;
    double intervalSeconds = 1.0;

    CommandLine cmd(__FILE__);
    cmd.AddValue("topologySize", "Number of interior routers", cfg.topologySize);
    cmd.AddValue("numBlackholes", "Number of blackhole routers", cfg.numBlackholes);
    cmd.AddValue("crossLinks", "Enable inter-lane cross-links", cfg.enableCrossLinks);
    cmd.AddValue("maxPackets", "Number of baseline packets to send", maxPackets);
    cmd.AddValue("interval", "Interval between packets in seconds", intervalSeconds);
    cmd.Parse(argc, argv);

    Time::SetResolution(Time::NS);
    LogComponentEnable("UdpEchoClientApplication", LOG_LEVEL_INFO);
    LogComponentEnable("UdpEchoServerApplication", LOG_LEVEL_INFO);

    InternetStackHelper stack; // Swap in custom routing helper in Issue #3
    Topology topo = BuildTopology(cfg, stack);
    ExportTopologyDot(topo, "results/topology.dot");

    RouterCounts packetCounts;
    ConnectNeighborCounters(topo, packetCounts);
    Ipv4GlobalRoutingHelper::PopulateRoutingTables();

    constexpr uint16_t port = 9;
    UdpEchoServerHelper echoServer(port);
    ApplicationContainer serverApps = echoServer.Install(topo.destination);
    serverApps.Start(Seconds(1.0));
    serverApps.Stop(Seconds(10.0));

    UdpEchoClientHelper echoClient(topo.destinationIp, port);
    echoClient.SetAttribute("MaxPackets", UintegerValue(maxPackets));
    echoClient.SetAttribute("Interval", TimeValue(Seconds(intervalSeconds)));
    echoClient.SetAttribute("PacketSize", UintegerValue(1024));

    ApplicationContainer clientApps = echoClient.Install(topo.source);
    clientApps.Start(Seconds(2.0));
    clientApps.Stop(Seconds(10.0));

    Simulator::Stop(Seconds(11.0));
    Simulator::Run();
    for (const auto& [routerId, interfaces] : packetCounts) {
        for (const auto& [interface, count] : interfaces) {
            std::cout << "Router " << routerId << " interface " << interface << " neighbor "
                      << count.neighborNodeId << ": received=" << count.received
                      << " forwarded=" << count.forwarded << '\n';
        }
    }
    Simulator::Destroy();

    return 0;
}
