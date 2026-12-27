// Bradley Christensen - 2022-2026
#include "NetworkSystem.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Network/NetworkTransport.h"



//----------------------------------------------------------------------------------------------------------------------
// THE Network System
//
NetworkSystem* g_networkSystem = nullptr;



//----------------------------------------------------------------------------------------------------------------------
static constexpr uint32_t s_protocolMagic = 0x4E454742; // Tells our own games apart from anything else that connects
static constexpr uint32_t s_protocolVersion = 1; // Raise it when NetPacketHeader, NetHello or NetWelcome changes
static constexpr size_t s_maxHelloBytes = 4 * 1024; // Whoever sends it hasn't been let in yet
static constexpr uint8_t s_helloMessageType = NetworkSystem::s_firstReservedMessageType;
static constexpr uint8_t s_welcomeMessageType = NetworkSystem::s_firstReservedMessageType + 1;



//----------------------------------------------------------------------------------------------------------------------
// In front of every message. The number is only sent for Newest.
//
struct NetPacketHeader
{
	uint8_t m_messageType = 0;
	NetDelivery m_delivery = NetDelivery::Reliable;
	uint32_t m_newestNumber = 0;
};



//----------------------------------------------------------------------------------------------------------------------
// The first message from a client. The first two values have to stay where they are, so different versions can still tell.
//
struct NetHello
{
	void Serialize(BinaryArchive& archive)
	{
		archive.Serialize(m_magic, m_protocolVersion);
		if (archive.HasError() || m_magic != s_protocolMagic || m_protocolVersion != s_protocolVersion)
		{
			return;
		}
		archive.Serialize(m_gameName, m_gameVersion, m_joinData);
	}

	uint32_t m_magic = s_protocolMagic;
	uint32_t m_protocolVersion = s_protocolVersion;
	std::string m_gameName;
	std::string m_gameVersion;
	std::vector<uint8_t> m_joinData;
};



//----------------------------------------------------------------------------------------------------------------------
// The host's answer when it says yes. A no is a disconnect with a reason.
//
struct NetWelcome
{
	void Serialize(BinaryArchive& archive)
	{
		archive.Serialize(m_playerID);
	}

	NetPlayerID m_playerID = s_invalidNetPlayerID;
};



//----------------------------------------------------------------------------------------------------------------------
static void WritePacket(NetPacketHeader const& header, std::vector<uint8_t> const& payload, std::vector<uint8_t>& out_packet)
{
	out_packet.clear();
	out_packet.reserve(sizeof(NetPacketHeader) + payload.size());
	out_packet.push_back(header.m_messageType);
	out_packet.push_back(static_cast<uint8_t>(header.m_delivery));
	if (header.m_delivery == NetDelivery::Newest)
	{
		uint8_t const* numberBytes = reinterpret_cast<uint8_t const*>(&header.m_newestNumber);
		out_packet.insert(out_packet.end(), numberBytes, numberBytes + sizeof(header.m_newestNumber));
	}
	out_packet.insert(out_packet.end(), payload.begin(), payload.end());
}



//----------------------------------------------------------------------------------------------------------------------
static bool ReadPacket(std::vector<uint8_t> const& packet, NetPacketHeader& out_header, std::vector<uint8_t>& out_payload)
{
	size_t headerSize = 2;
	if (packet.size() < headerSize || packet.size() > s_maxNetMessageBytes)
	{
		return false;
	}

	out_header.m_messageType = packet[0];
	uint8_t const delivery = packet[1];
	if (delivery >= static_cast<uint8_t>(NetDelivery::Count))
	{
		return false;
	}

	out_header.m_delivery = static_cast<NetDelivery>(delivery);
	if (out_header.m_delivery == NetDelivery::Newest)
	{
		if (packet.size() < headerSize + sizeof(out_header.m_newestNumber))
		{
			return false;
		}
		memcpy(&out_header.m_newestNumber, packet.data() + headerSize, sizeof(out_header.m_newestNumber));
		headerSize += sizeof(out_header.m_newestNumber);
	}
	out_payload.assign(packet.begin() + headerSize, packet.end());
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
// Reading an archive adds its Names to the name table for good, so strangers don't get to send any. The archive starts with
// how many there are.
//
static bool HasNoNames(std::vector<uint8_t> const& archiveBytes)
{
	uint32_t numNames = 0;
	if (archiveBytes.size() < sizeof(numNames))
	{
		return false;
	}
	memcpy(&numNames, archiveBytes.data(), sizeof(numNames));
	return numNames == 0;
}



//----------------------------------------------------------------------------------------------------------------------
NetworkSystem::NetworkSystem(NetworkSystemConfig const& config, std::unique_ptr<NetworkTransport> transport)
	: EngineSubsystem("NetworkSystem"), m_config(config), m_transport(std::move(transport))
{
	ASSERT_OR_DIE(m_transport != nullptr, "NetworkSystem - Needs a transport");
	ASSERT_OR_DIE(m_config.m_maxPlayers > 0 && m_config.m_maxPlayers < s_invalidNetPlayerID, "NetworkSystem - Invalid max players");
}



//----------------------------------------------------------------------------------------------------------------------
NetworkSystem::~NetworkSystem()
{
	if (g_networkSystem == this) // Tests run a host and clients in one program
	{
		g_networkSystem = nullptr;
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Everything that arrived is handled before the timeouts, so a long frame can't time out someone whose answer is here
//
void NetworkSystem::Update(float deltaSeconds)
{
	m_transport->Update(deltaSeconds); // Even while offline, since it may still be saying goodbye

	NetTransportEvent transportEvent;
	while (m_role != NetRole::Offline && m_transport->PollEvent(transportEvent))
	{
		HandleTransportEvent(transportEvent);
	}

	UpdateJoinTimeouts(deltaSeconds);
}



//----------------------------------------------------------------------------------------------------------------------
void NetworkSystem::Shutdown()
{
	Leave();
	EngineSubsystem::Shutdown();
}



//----------------------------------------------------------------------------------------------------------------------
bool NetworkSystem::StartHost(std::string const& address, std::string& out_error)
{
	Leave();
	if (!m_transport->Listen(address, out_error))
	{
		m_transport->Stop();
		return false;
	}
	m_role = NetRole::Host;
	m_localPlayerID = s_hostNetPlayerID;
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
void NetworkSystem::Join(std::string const& address, BinaryArchive const& joinData)
{
	Leave();
	m_joinData = joinData.GetBytes();
	ASSERT_OR_DIE(HasNoNames(m_joinData), "NetworkSystem::Join - The join data can't have Names in it");

	NetConnection connection;
	connection.m_id = m_transport->Connect(address);
	connection.m_state = NetConnectionState::Connecting;
	connection.m_playerID = s_hostNetPlayerID;
	m_connections.push_back(connection);
	m_role = NetRole::Joining;
}



//----------------------------------------------------------------------------------------------------------------------
void NetworkSystem::Leave()
{
	NetDisconnectReason const reason = (m_role == NetRole::Host) ? NetDisconnectReason::HostLeft : NetDisconnectReason::Left;
	for (NetConnection const& connection : m_connections)
	{
		m_transport->Disconnect(connection.m_id, reason, "");
	}
	GoOffline();
	m_events.clear();
}



//----------------------------------------------------------------------------------------------------------------------
void NetworkSystem::GoOffline()
{
	m_connections.clear();
	m_joinData.clear();
	m_role = NetRole::Offline;
	m_localPlayerID = s_invalidNetPlayerID;
	m_transport->Stop();
}



//----------------------------------------------------------------------------------------------------------------------
NetPlayerID NetworkSystem::AcceptJoin(NetConnectionID connectionID)
{
	NetConnection* connection = FindConnection(connectionID);
	if (m_role != NetRole::Host || connection == nullptr || connection->m_state != NetConnectionState::WaitingForAnswer)
	{
		return s_invalidNetPlayerID;
	}

	NetPlayerID const playerID = FindFreePlayerID();
	if (playerID == s_invalidNetPlayerID)
	{
		CloseConnection(connectionID, NetDisconnectReason::SessionFull, "");
		return s_invalidNetPlayerID;
	}

	connection->m_playerID = playerID;
	connection->m_state = NetConnectionState::Playing;

	NetWelcome welcome;
	welcome.m_playerID = playerID;
	BinaryArchive archive;
	archive.Serialize(welcome);
	SendPacket(*connection, s_welcomeMessageType, archive.GetBytes(), NetDelivery::Reliable);
	return playerID;
}



//----------------------------------------------------------------------------------------------------------------------
void NetworkSystem::RefuseJoin(NetConnectionID connectionID, std::string const& details)
{
	NetConnection const* connection = FindConnection(connectionID);
	if (m_role == NetRole::Host && connection != nullptr && connection->m_state == NetConnectionState::WaitingForAnswer)
	{
		CloseConnection(connectionID, NetDisconnectReason::Refused, details);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void NetworkSystem::KickPlayer(NetPlayerID playerID, std::string const& details)
{
	NetConnection const* connection = FindPlayerConnection(playerID);
	if (m_role == NetRole::Host && connection != nullptr)
	{
		CloseConnection(connection->m_id, NetDisconnectReason::Kicked, details);
	}
}



//----------------------------------------------------------------------------------------------------------------------
bool NetworkSystem::PollEvent(NetEvent& out_event)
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
bool NetworkSystem::SendToHost(uint8_t messageType, BinaryArchive const& message, NetDelivery delivery)
{
	return (m_role == NetRole::Client) && SendToPlayer(s_hostNetPlayerID, messageType, message, delivery);
}



//----------------------------------------------------------------------------------------------------------------------
bool NetworkSystem::SendToPlayer(NetPlayerID playerID, uint8_t messageType, BinaryArchive const& message, NetDelivery delivery)
{
	ASSERT_OR_DIE(messageType < s_firstReservedMessageType, "NetworkSystem - That message type is reserved for the engine");

	NetConnection* connection = FindPlayerConnection(playerID);
	return (connection != nullptr) && SendPacket(*connection, messageType, message.GetBytes(), delivery);
}



//----------------------------------------------------------------------------------------------------------------------
void NetworkSystem::SendToAllPlayers(uint8_t messageType, BinaryArchive const& message, NetDelivery delivery)
{
	ASSERT_OR_DIE(messageType < s_firstReservedMessageType, "NetworkSystem - That message type is reserved for the engine");
	if (m_role != NetRole::Host)
	{
		return;
	}

	std::vector<uint8_t> const payload = message.GetBytes();
	for (NetConnection& connection : m_connections)
	{
		if (connection.m_state == NetConnectionState::Playing)
		{
			SendPacket(connection, messageType, payload, delivery);
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
bool NetworkSystem::IsPlayerConnected(NetPlayerID playerID) const
{
	if (playerID == s_invalidNetPlayerID)
	{
		return false;
	}
	return playerID == m_localPlayerID || FindPlayerConnection(playerID) != nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
int NetworkSystem::GetNumPlayers() const
{
	if (m_role != NetRole::Host)
	{
		return 0;
	}
	return 1 + static_cast<int>(m_connections.size()) - GetNumJoining();
}



//----------------------------------------------------------------------------------------------------------------------
std::string NetworkSystem::GetJoinCode() const
{
	return m_role == NetRole::Host ? m_transport->GetJoinCode() : "";
}



//----------------------------------------------------------------------------------------------------------------------
bool NetworkSystem::GetConnectionStats(NetPlayerID playerID, NetConnectionStats& out_stats) const
{
	NetConnection const* connection = FindPlayerConnection(playerID);
	if (connection == nullptr)
	{
		return false;
	}
	out_stats = m_transport->GetStats(connection->m_id);
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
void NetworkSystem::HandleTransportEvent(NetTransportEvent const& transportEvent)
{
	switch (transportEvent.m_type)
	{
		case NetTransportEventType::Connected:
		{
			HandleConnected(transportEvent.m_connectionID);
			break;
		}
		case NetTransportEventType::Disconnected:
		{
			HandleDisconnected(transportEvent);
			break;
		}
		case NetTransportEventType::Message:
		{
			HandlePacket(transportEvent);
			break;
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void NetworkSystem::HandleConnected(NetConnectionID connectionID)
{
	if (m_role == NetRole::Host)
	{
		if (GetNumJoining() >= m_config.m_maxJoining)
		{
			m_transport->Disconnect(connectionID, NetDisconnectReason::TooManyJoining, "");
			return;
		}

		NetConnection connection;
		connection.m_id = connectionID;
		connection.m_state = NetConnectionState::WaitingForHello;
		m_connections.push_back(connection);
		return;
	}

	NetConnection* connection = FindConnection(connectionID);
	if (connection == nullptr || connection->m_state != NetConnectionState::Connecting)
	{
		return;
	}

	NetHello hello;
	hello.m_gameName = m_config.m_gameName;
	hello.m_gameVersion = m_config.m_gameVersion;
	hello.m_joinData = m_joinData;
	BinaryArchive archive;
	archive.Serialize(hello);
	connection->m_state = NetConnectionState::WaitingForAnswer;
	SendPacket(*connection, s_helloMessageType, archive.GetBytes(), NetDelivery::Reliable);
}



//----------------------------------------------------------------------------------------------------------------------
void NetworkSystem::HandleDisconnected(NetTransportEvent const& transportEvent)
{
	RemoveConnection(transportEvent.m_connectionID, transportEvent.m_reason, transportEvent.m_details);
}



//----------------------------------------------------------------------------------------------------------------------
void NetworkSystem::HandlePacket(NetTransportEvent const& transportEvent)
{
	NetConnection* connection = FindConnection(transportEvent.m_connectionID);
	if (connection == nullptr)
	{
		return; // Already closed from this side
	}

	NetPacketHeader header;
	NetEvent event;
	if (!ReadPacket(transportEvent.m_bytes, header, event.m_bytes))
	{
		CloseConnection(connection->m_id, NetDisconnectReason::BadMessage, "");
		return;
	}

	if (header.m_messageType == s_helloMessageType && connection->m_state == NetConnectionState::WaitingForHello)
	{
		HandleHello(*connection, event.m_bytes);
		return;
	}
	if (header.m_messageType == s_welcomeMessageType && m_role == NetRole::Joining && connection->m_state == NetConnectionState::WaitingForAnswer)
	{
		HandleWelcome(*connection, event.m_bytes);
		return;
	}
	if (m_role == NetRole::Joining && header.m_delivery != NetDelivery::Reliable)
	{
		return; // The host already said yes, but this overtook the welcome
	}
	if (connection->m_state != NetConnectionState::Playing || header.m_messageType >= s_firstReservedMessageType)
	{
		CloseConnection(connection->m_id, NetDisconnectReason::BadMessage, "");
		return;
	}

	if (header.m_delivery == NetDelivery::Newest)
	{
		uint32_t& newestReceived = connection->m_newestReceived[header.m_messageType];
		if (header.m_newestNumber <= newestReceived)
		{
			return;
		}
		newestReceived = header.m_newestNumber;
	}

	event.m_type = NetEventType::Message;
	event.m_playerID = connection->m_playerID;
	event.m_messageType = header.m_messageType;
	m_events.push_back(std::move(event));
}



//----------------------------------------------------------------------------------------------------------------------
void NetworkSystem::HandleHello(NetConnection& connection, std::vector<uint8_t> const& payload)
{
	if (payload.size() > s_maxHelloBytes || !HasNoNames(payload))
	{
		CloseConnection(connection.m_id, NetDisconnectReason::BadMessage, "");
		return;
	}

	NetHello hello;
	BinaryArchive archive(payload);
	archive.Serialize(hello);
	if (archive.HasError() || hello.m_magic != s_protocolMagic)
	{
		CloseConnection(connection.m_id, NetDisconnectReason::BadMessage, "");
		return;
	}
	if (hello.m_protocolVersion != s_protocolVersion || hello.m_gameName != m_config.m_gameName || hello.m_gameVersion != m_config.m_gameVersion)
	{
		std::string const details = StringUtils::StringF("The host has %s %s", m_config.m_gameName.c_str(), m_config.m_gameVersion.c_str());
		CloseConnection(connection.m_id, NetDisconnectReason::VersionMismatch, details);
		return;
	}
	if (!hello.m_joinData.empty() && !HasNoNames(hello.m_joinData))
	{
		CloseConnection(connection.m_id, NetDisconnectReason::BadMessage, "");
		return;
	}

	connection.m_state = NetConnectionState::WaitingForAnswer;

	NetEvent event;
	event.m_type = NetEventType::JoinRequested;
	event.m_connectionID = connection.m_id;
	event.m_bytes = std::move(hello.m_joinData);
	m_events.push_back(std::move(event));
}



//----------------------------------------------------------------------------------------------------------------------
void NetworkSystem::HandleWelcome(NetConnection& connection, std::vector<uint8_t> const& payload)
{
	NetWelcome welcome;
	BinaryArchive archive(payload);
	archive.Serialize(welcome);
	if (archive.HasError() || welcome.m_playerID == s_hostNetPlayerID || welcome.m_playerID == s_invalidNetPlayerID)
	{
		CloseConnection(connection.m_id, NetDisconnectReason::BadMessage, "");
		return;
	}

	connection.m_state = NetConnectionState::Playing;
	m_role = NetRole::Client;
	m_localPlayerID = welcome.m_playerID;

	NetEvent event;
	event.m_type = NetEventType::Joined;
	event.m_playerID = welcome.m_playerID;
	m_events.push_back(event);
}



//----------------------------------------------------------------------------------------------------------------------
void NetworkSystem::UpdateJoinTimeouts(float deltaSeconds)
{
	std::vector<NetConnectionID> timedOut; // Closing one removes it from m_connections
	for (NetConnection& connection : m_connections)
	{
		if (connection.m_state == NetConnectionState::Playing)
		{
			continue;
		}
		connection.m_joiningSeconds += deltaSeconds;
		if (connection.m_joiningSeconds > m_config.m_joinTimeoutSeconds)
		{
			timedOut.push_back(connection.m_id);
		}
	}

	for (NetConnectionID connectionID : timedOut)
	{
		CloseConnection(connectionID, NetDisconnectReason::JoinTimedOut, "");
	}
}



//----------------------------------------------------------------------------------------------------------------------
bool NetworkSystem::SendPacket(NetConnection& connection, uint8_t messageType, std::vector<uint8_t> const& payload, NetDelivery delivery)
{
	if (connection.m_state == NetConnectionState::Connecting || sizeof(NetPacketHeader) + payload.size() > s_maxNetMessageBytes)
	{
		return false;
	}

	NetPacketHeader header;
	header.m_messageType = messageType;
	header.m_delivery = delivery;
	if (delivery == NetDelivery::Newest)
	{
		uint32_t& newestSent = connection.m_newestSent[messageType];
		header.m_newestNumber = ++newestSent;
	}

	std::vector<uint8_t> packet;
	WritePacket(header, payload, packet);
	m_transport->Send(connection.m_id, packet, delivery);
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
void NetworkSystem::CloseConnection(NetConnectionID connectionID, NetDisconnectReason reason, std::string const& details)
{
	m_transport->Disconnect(connectionID, reason, details);
	RemoveConnection(connectionID, reason, details);
}



//----------------------------------------------------------------------------------------------------------------------
// Someone who was only joining never became a player, so the host's game hears nothing. AcceptJoin fails if it was asked.
//
void NetworkSystem::RemoveConnection(NetConnectionID connectionID, NetDisconnectReason reason, std::string const& details)
{
	NetConnection const* connection = FindConnection(connectionID);
	if (connection == nullptr)
	{
		return;
	}

	NetEvent event;
	event.m_type = (m_role == NetRole::Host) ? NetEventType::PlayerLeft : NetEventType::Disconnected;
	event.m_playerID = connection->m_playerID;
	event.m_reason = reason;
	event.m_details = details;

	bool const wasPlaying = (connection->m_state == NetConnectionState::Playing);
	if (m_role != NetRole::Host)
	{
		GoOffline();
		m_events.push_back(event);
		return;
	}

	m_connections.erase(m_connections.begin() + (connection - m_connections.data()));
	if (wasPlaying)
	{
		m_events.push_back(event);
	}
}



//----------------------------------------------------------------------------------------------------------------------
NetConnection* NetworkSystem::FindConnection(NetConnectionID connectionID)
{
	for (NetConnection& connection : m_connections)
	{
		if (connection.m_id == connectionID)
		{
			return &connection;
		}
	}
	return nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
NetConnection const* NetworkSystem::FindPlayerConnection(NetPlayerID playerID) const
{
	for (NetConnection const& connection : m_connections)
	{
		if (connection.m_state == NetConnectionState::Playing && connection.m_playerID == playerID)
		{
			return &connection;
		}
	}
	return nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
NetConnection* NetworkSystem::FindPlayerConnection(NetPlayerID playerID)
{
	NetworkSystem const* constThis = this;
	return const_cast<NetConnection*>(constThis->FindPlayerConnection(playerID));
}



//----------------------------------------------------------------------------------------------------------------------
NetPlayerID NetworkSystem::FindFreePlayerID() const
{
	for (int i = s_hostNetPlayerID + 1; i < m_config.m_maxPlayers; ++i)
	{
		NetPlayerID const playerID = static_cast<NetPlayerID>(i);
		if (FindPlayerConnection(playerID) == nullptr)
		{
			return playerID;
		}
	}
	return s_invalidNetPlayerID;
}



//----------------------------------------------------------------------------------------------------------------------
int NetworkSystem::GetNumJoining() const
{
	int numJoining = 0;
	for (NetConnection const& connection : m_connections)
	{
		if (connection.m_state != NetConnectionState::Playing)
		{
			++numJoining;
		}
	}
	return numJoining;
}
