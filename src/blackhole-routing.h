#pragma once

#include "topology.h"

#include "ns3/core-module.h"
#include "ns3/internet-module.h"
#include "ns3/network-module.h"

#include <map>

class BlackholeRoutingProtocol : public ns3::Ipv4RoutingProtocol
{
  public:
    static ns3::TypeId GetTypeId();

    BlackholeRoutingProtocol() = default;
    ~BlackholeRoutingProtocol() override = default;

    void SetDroppingActive(bool active);
    bool IsDroppingActive() const;

    void SetControlPort(uint16_t port);
    uint64_t GetDroppedPackets() const;

    ns3::Ptr<ns3::Ipv4Route> RouteOutput(ns3::Ptr<ns3::Packet> p,
                                         const ns3::Ipv4Header& header,
                                         ns3::Ptr<ns3::NetDevice> oif,
                                         ns3::Socket::SocketErrno& sockerr) override;

    bool RouteInput(ns3::Ptr<const ns3::Packet> p,
                    const ns3::Ipv4Header& header,
                    ns3::Ptr<const ns3::NetDevice> idev,
                    const UnicastForwardCallback& ucb,
                    const MulticastForwardCallback& mcb,
                    const LocalDeliverCallback& lcb,
                    const ErrorCallback& ecb) override;

    void NotifyInterfaceUp(uint32_t interface) override;
    void NotifyInterfaceDown(uint32_t interface) override;
    void NotifyAddAddress(uint32_t interface, ns3::Ipv4InterfaceAddress address) override;
    void NotifyRemoveAddress(uint32_t interface, ns3::Ipv4InterfaceAddress address) override;
    void SetIpv4(ns3::Ptr<ns3::Ipv4> ipv4) override;
    void PrintRoutingTable(ns3::Ptr<ns3::OutputStreamWrapper> stream,
                           ns3::Time::Unit unit = ns3::Time::S) const override;

  private:
    ns3::Ptr<ns3::Ipv4> m_ipv4;
    bool m_active{true};
    uint16_t m_controlPort{0};
    uint64_t m_droppedPackets{0};
};

std::map<uint32_t, ns3::Ptr<BlackholeRoutingProtocol>> InstallBlackholeBehavior(
    const Topology& topo,
    bool activeInitially = true,
    uint16_t lureMetric = 1);
