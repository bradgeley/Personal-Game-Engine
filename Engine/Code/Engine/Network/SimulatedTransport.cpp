// Bradley Christensen - 2022-2026
#include "SimulatedTransport.h"
#include "Engine/Core/ErrorUtils.h"
#include <algorithm>



//----------------------------------------------------------------------------------------------------------------------
static constexpr float s_maxLossChance = 0.95f; // At 1 a reliable message would be sent again forever



//----------------------------------------------------------------------------------------------------------------------
SimulatedNetwork::SimulatedNetwork(SimulatedNetworkSettings const& settings) : m_rng(settings.m_seed)
{
	SetSettings(settings);
}



//----------------------------------------------------------------------------------------------------------------------
void SimulatedNetwork::SetSettings(SimulatedNetworkSettings const& settings)
{
	m_settings = settings;
	m_settings.m_lossChance = std::clamp(settings.m_lossChance, 0.f, s_maxLossChance);
}



//----------------------------------------------------------------------------------------------------------------------
void SimulatedNetwork::Update(float deltaSeconds)
{
	m_currentSeconds += deltaSeconds;

	std::vector<SimulatedPacket> arrived;
	std::vector<SimulatedPacket> stillOnTheWay;
	for (SimulatedPacket& packet : m_packets)
	{
		std::vector<SimulatedPacket>& destination = (packet.m_arrivalSeconds <= m_currentSeconds) ? arrived : stillOnTheWay;
		destination.push_back(std::move(packet));
	}
	m_packets = std::move(stillOnTheWay);

	// Stable, so that messages arriving at the same moment stay in the order they were sent
	std::stable_sort(arrived.begin(), arrived.end(), [](SimulatedPacket const& a, SimulatedPacket const& b)
	{
		return a.m_arrivalSeconds < b.m_arrivalSeconds;
	});

	for (SimulatedPacket const& packet : arrived)
	{
		packet.m_receiver->Receive(packet.m_event);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SimulatedNetwork::BreakAllConnections()
{
	m_packets.clear();
	for (SimulatedTransport* transport : m_transports)
	{
		std::vector<SimulatedConnection> const connections = transport->m_connections; // Receive removes them
		for (SimulatedConnection const& connection : connections)
		{
			NetTransportEvent event;
			event.m_type = NetTransportEventType::Disconnected;
			event.m_connectionID = connection.m_localID;
			event.m_reason = NetDisconnectReason::ConnectionLost;
			transport->Receive(event);
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
SimulatedTransport* SimulatedNetwork::FindListener(std::string const& address) const
{
	for (SimulatedTransport* transport : m_transports)
	{
		if (!address.empty() && transport->m_listenAddress == address)
		{
			return transport;
		}
	}
	return nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
// Noticing that a reliable message was lost and sending it again takes about a round trip each time
//
double SimulatedNetwork::RollArrivalSeconds(double sentSeconds, bool isReliable)
{
	double arrivalSeconds = sentSeconds + m_settings.m_latencySeconds + m_rng.GetRandomFloatZeroToOne() * m_settings.m_jitterSeconds;
	while (isReliable && m_rng.GetRandomFloatZeroToOne() < m_settings.m_lossChance)
	{
		arrivalSeconds += 2.0 * m_settings.m_latencySeconds;
	}
	return arrivalSeconds;
}



//----------------------------------------------------------------------------------------------------------------------
void SimulatedNetwork::RemoveTransport(SimulatedTransport* transport)
{
	for (size_t i = m_packets.size(); i-- > 0;)
	{
		SimulatedPacket const& packet = m_packets[i];
		if (packet.m_receiver == transport)
		{
			m_packets.erase(m_packets.begin() + i);
		}
	}
	m_transports.erase(std::remove(m_transports.begin(), m_transports.end(), transport), m_transports.end());
}



//----------------------------------------------------------------------------------------------------------------------
SimulatedTransport::SimulatedTransport(SimulatedNetwork& network) : m_network(network)
{
	m_network.m_transports.push_back(this);
}



//----------------------------------------------------------------------------------------------------------------------
SimulatedTransport::~SimulatedTransport()
{
	SimulatedTransport::Stop();
	m_network.RemoveTransport(this);
}



//----------------------------------------------------------------------------------------------------------------------
bool SimulatedTransport::Listen(std::string const& address, std::string& out_error)
{
	if (address.empty())
	{
		out_error = "The address is empty";
		return false;
	}
	if (m_network.FindListener(address) != nullptr)
	{
		out_error = "Something else is already using that address";
		return false;
	}
	m_listenAddress = address;
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
// The host hears about it after one trip, and the answer takes another
//
NetConnectionID SimulatedTransport::Connect(std::string const& address)
{
	SimulatedConnection local;
	local.m_localID = m_network.m_nextConnectionID++;
	local.m_remoteID = m_network.m_nextConnectionID++;
	local.m_remote = m_network.FindListener(address);

	NetTransportEvent answer;
	answer.m_type = NetTransportEventType::Connected;
	answer.m_connectionID = local.m_localID;

	if (local.m_remote == nullptr)
	{
		answer.m_type = NetTransportEventType::Disconnected;
		answer.m_reason = NetDisconnectReason::CouldNotConnect;

		SimulatedPacket packet;
		packet.m_arrivalSeconds = m_network.m_currentSeconds + 2.0 * m_network.m_settings.m_latencySeconds;
		packet.m_receiver = this;
		packet.m_event = answer;
		m_network.m_packets.push_back(packet);
		m_connections.push_back(local);
		return local.m_localID;
	}

	SimulatedConnection remote;
	remote.m_localID = local.m_remoteID;
	remote.m_remoteID = local.m_localID;
	remote.m_remote = this;

	NetTransportEvent request;
	request.m_type = NetTransportEventType::Connected;
	request.m_connectionID = remote.m_localID;

	SendEvent(local, request, true, m_network.m_currentSeconds);
	remote.m_remote->SendEvent(remote, answer, true, local.m_lastReliableArrivalSeconds);

	local.m_remote->m_connections.push_back(remote);
	m_connections.push_back(local);
	return local.m_localID;
}



//----------------------------------------------------------------------------------------------------------------------
void SimulatedTransport::Send(NetConnectionID connectionID, std::vector<uint8_t> const& bytes, NetDelivery delivery)
{
	int const connectionIndex = FindConnectionIndex(connectionID);
	if (connectionIndex < 0)
	{
		return;
	}

	SimulatedConnection& connection = m_connections[connectionIndex];
	NetTransportEvent event;
	event.m_type = NetTransportEventType::Message;
	event.m_connectionID = connection.m_remoteID;
	event.m_bytes = bytes;
	SendEvent(connection, event, delivery == NetDelivery::Reliable, m_network.m_currentSeconds);
}



//----------------------------------------------------------------------------------------------------------------------
void SimulatedTransport::Disconnect(NetConnectionID connectionID, NetDisconnectReason reason, std::string const& details)
{
	int const connectionIndex = FindConnectionIndex(connectionID);
	if (connectionIndex < 0)
	{
		return;
	}

	SimulatedConnection& connection = m_connections[connectionIndex];
	NetTransportEvent event;
	event.m_type = NetTransportEventType::Disconnected;
	event.m_connectionID = connection.m_remoteID;
	event.m_reason = reason;
	event.m_details = details;
	SendEvent(connection, event, true, m_network.m_currentSeconds);
	RemoveConnection(connectionID);
}



//----------------------------------------------------------------------------------------------------------------------
void SimulatedTransport::Stop()
{
	m_listenAddress.clear();
	while (!m_connections.empty())
	{
		SimulatedConnection const& connection = m_connections.back();
		Disconnect(connection.m_localID, NetDisconnectReason::Unknown, "");
	}
	m_events.clear();
}



//----------------------------------------------------------------------------------------------------------------------
void SimulatedTransport::Update(float)
{
	// Empty
}



//----------------------------------------------------------------------------------------------------------------------
bool SimulatedTransport::PollEvent(NetTransportEvent& out_event)
{
	if (m_events.empty())
	{
		return false;
	}
	out_event = std::move(m_events.front());
	m_events.pop_front();
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
NetConnectionStats SimulatedTransport::GetStats(NetConnectionID) const
{
	SimulatedNetworkSettings const& settings = m_network.m_settings;
	NetConnectionStats stats;
	stats.m_pingSeconds = 2.f * settings.m_latencySeconds + settings.m_jitterSeconds; // The jitter averages half, both ways
	stats.m_packetLoss = settings.m_lossChance;
	return stats;
}



//----------------------------------------------------------------------------------------------------------------------
int SimulatedTransport::FindConnectionIndex(NetConnectionID connectionID) const
{
	for (size_t i = 0; i < m_connections.size(); ++i)
	{
		SimulatedConnection const& connection = m_connections[i];
		if (connection.m_localID == connectionID)
		{
			return static_cast<int>(i);
		}
	}
	return -1;
}



//----------------------------------------------------------------------------------------------------------------------
void SimulatedTransport::RemoveConnection(NetConnectionID connectionID)
{
	int const connectionIndex = FindConnectionIndex(connectionID);
	if (connectionIndex >= 0)
	{
		m_connections.erase(m_connections.begin() + connectionIndex);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SimulatedTransport::SendEvent(SimulatedConnection& connection, NetTransportEvent const& event, bool isReliable, double sentSeconds)
{
	if (connection.m_remote == nullptr)
	{
		return;
	}

	SimulatedPacket packet;
	packet.m_arrivalSeconds = m_network.RollArrivalSeconds(sentSeconds, isReliable);
	packet.m_receiver = connection.m_remote;
	packet.m_event = event;

	if (isReliable)
	{
		packet.m_arrivalSeconds = std::max(packet.m_arrivalSeconds, connection.m_lastReliableArrivalSeconds);
		connection.m_lastReliableArrivalSeconds = packet.m_arrivalSeconds;
	}
	else if (m_network.m_rng.GetRandomFloatZeroToOne() < m_network.m_settings.m_lossChance)
	{
		return;
	}
	m_network.m_packets.push_back(packet);
}



//----------------------------------------------------------------------------------------------------------------------
void SimulatedTransport::Receive(NetTransportEvent const& event)
{
	if (FindConnectionIndex(event.m_connectionID) < 0)
	{
		return; // This side already disconnected
	}
	if (event.m_type == NetTransportEventType::Disconnected)
	{
		RemoveConnection(event.m_connectionID);
	}
	m_events.push_back(event);
}
