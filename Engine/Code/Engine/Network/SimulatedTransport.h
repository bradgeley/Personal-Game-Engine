// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/Math/RandomNumberGenerator.h"
#include "Engine/Network/NetworkTransport.h"
#include <deque>



class SimulatedTransport;



//----------------------------------------------------------------------------------------------------------------------
struct SimulatedNetworkSettings
{
	float m_latencySeconds = 0.f; // One way, so the ping is twice this
	float m_jitterSeconds = 0.f; // Up to this much is added to the latency at random, which can put messages out of order
	float m_lossChance = 0.f; // 0 to 1. A lost reliable message is sent again, so it only arrives later.
	size_t m_seed = 1;
};



//----------------------------------------------------------------------------------------------------------------------
struct SimulatedPacket
{
	double m_arrivalSeconds = 0.0;
	SimulatedTransport* m_receiver = nullptr;
	NetTransportEvent m_event;
};



//----------------------------------------------------------------------------------------------------------------------
// Simulated Network
//
// Connects SimulatedTransports inside one program, with as bad a connection as you like. The same seed and the same calls
// always lose and delay the same messages. It has to outlive its transports.
//
class SimulatedNetwork
{
	friend class SimulatedTransport;

public:

	explicit SimulatedNetwork(SimulatedNetworkSettings const& settings = SimulatedNetworkSettings());

	void SetSettings(SimulatedNetworkSettings const& settings); // Keeps the random numbers it already had
	void Update(float deltaSeconds); // Delivers what has arrived by then
	void BreakAllConnections(); // Like pulling the plug: nobody gets to say goodbye, and what was on its way is gone

private:

	SimulatedTransport* FindListener(std::string const& address) const;
	double RollArrivalSeconds(double sentSeconds, bool isReliable);
	void RemoveTransport(SimulatedTransport* transport);

private:

	SimulatedNetworkSettings m_settings;
	RandomNumberGenerator m_rng;
	double m_currentSeconds = 0.0;
	NetConnectionID m_nextConnectionID = 1;
	std::vector<SimulatedTransport*> m_transports;
	std::vector<SimulatedPacket> m_packets; // In the order they were sent
};



//----------------------------------------------------------------------------------------------------------------------
struct SimulatedConnection
{
	NetConnectionID m_localID = s_invalidNetConnectionID;
	NetConnectionID m_remoteID = s_invalidNetConnectionID;
	SimulatedTransport* m_remote = nullptr;
	double m_lastReliableArrivalSeconds = 0.0; // The next reliable one can't arrive before this
};



//----------------------------------------------------------------------------------------------------------------------
class SimulatedTransport : public NetworkTransport
{
	friend class SimulatedNetwork;

public:

	explicit SimulatedTransport(SimulatedNetwork& network);
	virtual ~SimulatedTransport() override;

	virtual bool Listen(std::string const& address, std::string& out_error) override;
	virtual NetConnectionID Connect(std::string const& address) override;
	virtual void Send(NetConnectionID connectionID, std::vector<uint8_t> const& bytes, NetDelivery delivery) override;
	virtual void Disconnect(NetConnectionID connectionID, NetDisconnectReason reason, std::string const& details) override;
	virtual void Stop() override;
	virtual void Update(float deltaSeconds) override; // Does nothing, the network has its own Update
	virtual bool PollEvent(NetTransportEvent& out_event) override;
	virtual NetConnectionStats GetStats(NetConnectionID connectionID) const override;

private:

	int FindConnectionIndex(NetConnectionID connectionID) const; // -1 if there is none
	void RemoveConnection(NetConnectionID connectionID);
	void SendEvent(SimulatedConnection& connection, NetTransportEvent const& event, bool isReliable, double sentSeconds);
	void Receive(NetTransportEvent const& event);

private:

	SimulatedNetwork& m_network;
	std::string m_listenAddress; // Empty if it isn't listening
	std::vector<SimulatedConnection> m_connections;
	std::deque<NetTransportEvent> m_events;
};
