#pragma once

#include "ns3/core-module.h"
#include "ns3/internet-module.h"
#include "ns3/network-module.h"

#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

struct TopologyConfig {
    uint32_t topologySize = 6;       // Number of interior routers (>= 6)
    uint32_t numBlackholes = 1;      // Must be < topologySize
    uint32_t numCrossFlows = 2;      // Background cross-traffic pairs
    bool enableCrossLinks = true;    // Add inter-lane mesh links
    std::string linkRate = "10Mbps";
    std::string linkDelay = "5ms";
};

struct NeighborEdge {
    uint32_t neighborNodeId;
    uint32_t localIfIndex;     // Interface index on local node
    ns3::Ipv4Address localIp;
    ns3::Ipv4Address neighborIp;
    double baseCost;           // Initial link weight for shortest-path routing
};

struct CrossTrafficPair {
    ns3::Ptr<ns3::Node> sender;
    ns3::Ptr<ns3::Node> receiver;
    ns3::Ipv4Address receiverIp;
};

struct Topology {
    ns3::Ptr<ns3::Node> source;
    ns3::Ptr<ns3::Node> destination;
    ns3::Ipv4Address sourceIp;
    ns3::Ipv4Address destinationIp;

    ns3::NodeContainer interiorRouters;
    ns3::NodeContainer allNodes;

    std::vector<CrossTrafficPair> crossTraffic;
    std::set<uint32_t> blackholeNodeIds;

    // Adjacency list keyed by ns-3 Node::GetId()
    std::map<uint32_t, std::vector<NeighborEdge>> adjacency;

    bool IsBlackhole(uint32_t nodeId) const {
        return blackholeNodeIds.count(nodeId) > 0;
    }
};

// Pass an InternetStackHelper configured with your routing protocol (Issue #3)
Topology BuildTopology(const TopologyConfig& cfg, ns3::InternetStackHelper& stack);
bool ValidateCleanPath(const Topology& topo);
void ExportTopologyDot(const Topology& topo, const std::string& filename);
