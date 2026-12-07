#include "ns3/applications-module.h"
#include "ns3/core-module.h"
#include "ns3/internet-module.h"
#include "ns3/network-module.h"
#include "ns3/point-to-point-module.h"

#include "neighbor-packet-counter.h"
#include "blackhole-routing.h"
#include "topology.h"

#include <iostream>

using namespace ns3;

NS_LOG_COMPONENT_DEFINE("BlackholeDetectionSimulation");

int
main(int argc, char* argv[])
{
    TopologyConfig cfg;
    uint32_t maxPackets = 5;
    double intervalSeconds = 1.0;
    bool enableBlackhole = true;
    double attackStartSeconds = 2.0;

    CommandLine cmd(__FILE__);
    cmd.AddValue("topologySize", "Number of interior routers", cfg.topologySize);
    cmd.AddValue("numBlackholes", "Number of blackhole routers", cfg.numBlackholes);
    cmd.AddValue("crossLinks", "Enable inter-lane cross-links", cfg.enableCrossLinks);
    cmd.AddValue("maxPackets", "Number of baseline packets to send", maxPackets);
    cmd.AddValue("interval", "Interval between packets in seconds", intervalSeconds);
    cmd.AddValue("enableBlackhole", "Enable blackhole lure and dropping", enableBlackhole);
    cmd.AddValue("attackStart", "Simulation time (s) when blackhole starts dropping", attackStartSeconds);
    cmd.Parse(argc, argv);

    Time::SetResolution(Time::NS);
    LogComponentEnable("UdpEchoClientApplication", LOG_LEVEL_INFO);
    LogComponentEnable("UdpEchoServerApplication", LOG_LEVEL_INFO);
    LogComponentEnable("BlackholeRoutingProtocol", LOG_LEVEL_INFO);

    InternetStackHelper stack;
    Topology topo = BuildTopology(cfg, stack);
    ExportTopologyDot(topo, "results/topology.dot");

    NeighborPacketCounter packetCounts;
    for (auto router = topo.interiorRouters.Begin(); router != topo.interiorRouters.End();
         ++router) {
        NeighborPacketCounter::InterfaceNeighbors neighbors;
        for (const auto& edge : topo.adjacency.at((*router)->GetId())) {
            neighbors.emplace(edge.localIfIndex, edge.neighborNodeId);
        }
        packetCounts.WatchRouter(*router, neighbors);
    }
    std::map<uint32_t, Ptr<BlackholeRoutingProtocol>> blackholes;
    if (enableBlackhole && cfg.numBlackholes > 0)
    {
        bool activeAtStart = (attackStartSeconds <= 0.0);
        blackholes = InstallBlackholeBehavior(topo, activeAtStart);
        if (!activeAtStart)
        {
            for (auto& [bhId, bhProto] : blackholes)
            {
                Simulator::Schedule(Seconds(attackStartSeconds),
                                    &BlackholeRoutingProtocol::SetDroppingActive,
                                    bhProto,
                                    true);
            }
        }
    }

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
    packetCounts.Print(std::cout);
    Simulator::Destroy();

    return 0;
}
