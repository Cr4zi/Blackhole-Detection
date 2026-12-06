#include "topology.h"
#include "ns3/point-to-point-module.h"

#include <algorithm>
#include <fstream>
#include <queue>

using namespace ns3;

Topology BuildTopology(const TopologyConfig& cfg, InternetStackHelper& stack) {
    NS_ABORT_MSG_IF(cfg.topologySize < 6, "topologySize must be at least 6");
    NS_ABORT_MSG_IF(cfg.numBlackholes >= cfg.topologySize,
                    "numBlackholes must leave at least one clean router");

    Topology topo;

    // 1. Create nodes
    NodeContainer endpoints;
    endpoints.Create(2);
    topo.source = endpoints.Get(0);
    topo.destination = endpoints.Get(1);

    topo.interiorRouters.Create(cfg.topologySize);

    NodeContainer crossNodes;
    crossNodes.Create(cfg.numCrossFlows * 2);

    topo.allNodes.Add(endpoints);
    topo.allNodes.Add(topo.interiorRouters);
    topo.allNodes.Add(crossNodes);

    // Install IP stack + configured routing helper on every node
    stack.Install(topo.allNodes);

    // 2. Link & addressing helpers (one /30 subnet per P2P link)
    PointToPointHelper p2p;
    p2p.SetDeviceAttribute("DataRate", StringValue(cfg.linkRate));
    p2p.SetChannelAttribute("Delay", StringValue(cfg.linkDelay));

    Ipv4AddressHelper ipHelper;
    ipHelper.SetBase("10.1.0.0", "255.255.255.252");

    auto connect = [&](Ptr<Node> u, Ptr<Node> v, double cost = 10.0)
        -> std::pair<Ipv4Address, Ipv4Address> {
        NetDeviceContainer devs = p2p.Install(u, v);
        Ipv4InterfaceContainer ifs = ipHelper.Assign(devs);
        ipHelper.NewNetwork();

        auto [ipv4U, ifIdxU] = ifs.Get(0);
        auto [ipv4V, ifIdxV] = ifs.Get(1);
        auto metric = static_cast<uint16_t>(cost);
        ipv4U->SetMetric(ifIdxU, metric);
        ipv4V->SetMetric(ifIdxV, metric);
        Ipv4Address ipU = ifs.GetAddress(0);
        Ipv4Address ipV = ifs.GetAddress(1);

        topo.adjacency[u->GetId()].push_back({v->GetId(), ifIdxU, ipU, ipV, cost});
        topo.adjacency[v->GetId()].push_back({u->GetId(), ifIdxV, ipV, ipU, cost});
        return {ipU, ipV};
    };

    // 3. Partition interior routers into P node-disjoint lanes
    uint32_t numLanes = std::min(cfg.topologySize, std::max<uint32_t>(3, cfg.numBlackholes + 1));
    std::vector<std::vector<Ptr<Node>>> lanes(numLanes);
    for (uint32_t i = 0; i < cfg.topologySize; ++i) {
        lanes[i % numLanes].push_back(topo.interiorRouters.Get(i));
    }

    // Wire S -> lane entry, intra-lane hops, and lane exit -> D
    for (uint32_t p = 0; p < numLanes; ++p) {
        auto [sIp, entryIp] = connect(topo.source, lanes[p].front(), 10.0);
        if (p == 0) {
            topo.sourceIp = sIp;
        }

        for (size_t h = 0; h + 1 < lanes[p].size(); ++h) {
            connect(lanes[p][h], lanes[p][h + 1], 10.0);
        }

        auto [exitIp, dIp] = connect(lanes[p].back(), topo.destination, 10.0);
        if (p == 0) {
            topo.destinationIp = dIp;
        }
    }

    // 4. Optional inter-lane cross-links (keeps lane 0 clean, enriches rerouting paths)
    if (cfg.enableCrossLinks) {
        for (uint32_t p = 0; p + 1 < numLanes; ++p) {
            size_t sharedHops = std::min(lanes[p].size(), lanes[p + 1].size());
            for (size_t h = 0; h < sharedHops; ++h) {
                // Slightly higher cost so primary paths stay along lanes unless rerouting
                connect(lanes[p][h], lanes[p + 1][h], 15.0);
            }
        }
    }

    // 5. Select blackholes on lanes 1..numLanes-1 (lane 0 stays strictly clean)
    Ptr<UniformRandomVariable> rng = CreateObject<UniformRandomVariable>();
    for (uint32_t b = 0; b < cfg.numBlackholes; ++b) {
        uint32_t laneIdx = 1 + (b % (numLanes - 1));
        const auto& lane = lanes[laneIdx];
        uint32_t hopIdx = rng->GetInteger(0, static_cast<uint32_t>(lane.size() - 1));

        // Guard against picking the same router twice if numBlackholes > numLanes - 1
        Ptr<Node> candidate = lane[hopIdx];
        for (size_t offset = 0; offset < lane.size(); ++offset) {
            Ptr<Node> node = lane[(hopIdx + offset) % lane.size()];
            if (!topo.IsBlackhole(node->GetId())) {
                candidate = node;
                break;
            }
        }
        topo.blackholeNodeIds.insert(candidate->GetId());
    }

    // 6. Attach cross-traffic sender/receiver pairs to interior routers
    for (uint32_t c = 0; c < cfg.numCrossFlows; ++c) {
        Ptr<Node> txHost = crossNodes.Get(2 * c);
        Ptr<Node> rxHost = crossNodes.Get(2 * c + 1);

        // Anchor sender near ingress of one lane and receiver near egress of another
        uint32_t srcLane = c % numLanes;
        uint32_t dstLane = (c + 1) % numLanes;

        connect(txHost, lanes[srcLane].front(), 10.0);
        auto [rxIp, routerIp] = connect(rxHost, lanes[dstLane].back(), 10.0);

        topo.crossTraffic.push_back({txHost, rxHost, rxIp});
    }

    NS_ABORT_MSG_IF(!ValidateCleanPath(topo),
                    "Topology invariant violated: no blackhole-free path from S to D");
    return topo;
}

bool ValidateCleanPath(const Topology& topo) {
    uint32_t srcId = topo.source->GetId();
    uint32_t dstId = topo.destination->GetId();

    std::queue<uint32_t> q;
    std::set<uint32_t> visited;
    q.push(srcId);
    visited.insert(srcId);

    while (!q.empty()) {
        uint32_t u = q.front();
        q.pop();
        if (u == dstId) {
            return true;
        }
        auto it = topo.adjacency.find(u);
        if (it == topo.adjacency.end()) {
            continue;
        }
        for (const auto& edge : it->second) {
            if (topo.IsBlackhole(edge.neighborNodeId)) {
                continue;
            }
            if (visited.insert(edge.neighborNodeId).second) {
                q.push(edge.neighborNodeId);
            }
        }
    }
    return false;
}

void ExportTopologyDot(const Topology& topo, const std::string& filename) {
    std::ofstream out(filename);
    out << "graph Topology {\n  rankdir=LR;\n";

    auto labelNode = [&](uint32_t id) {
        if (id == topo.source->GetId()) return std::string("S (") + std::to_string(id) + ")";
        if (id == topo.destination->GetId()) return std::string("D (") + std::to_string(id) + ")";
        if (topo.IsBlackhole(id)) return std::string("BH_") + std::to_string(id);
        return std::string("R_") + std::to_string(id);
    };

    for (const auto& [u, edges] : topo.adjacency) {
        std::string color = topo.IsBlackhole(u) ? "red"
                          : (u == topo.source->GetId() || u == topo.destination->GetId())
                                ? "lightblue"
                                : "white";
        out << "  " << u << " [label=\"" << labelNode(u)
            << "\", style=filled, fillcolor=" << color << "];\n";

        for (const auto& e : edges) {
            if (u < e.neighborNodeId) { // Undirected deduplication
                out << "  " << u << " -- " << e.neighborNodeId
                    << " [label=\"" << e.baseCost << "\"];\n";
            }
        }
    }
    out << "}\n";
}
