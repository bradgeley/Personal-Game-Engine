// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/Core/EngineSubsystem.h"
#include "Engine/Network/NetworkTypes.h"
#include <array>
#include <deque>
#include <memory>



class BinaryArchive;
class NetworkTransport;
struct NetTransportEvent;



//----------------------------------------------------------------------------------------------------------------------
// THE Network System
//
extern class NetworkSystem* g_networkSystem;



//----------------------------------------------------------------------------------------------------------------------
struct NetworkSystemConfig
{
	std::string m_gameName; // Games with another name or version can't join
	std::string m_gameVersion;
	int m_maxPlayers = 4; // Including the host
	int m_maxJoining = 8; // How many can be connected at once without being a player yet
	float m_joinTimeoutSeconds = 15.f;
};



//----------------------------------------------------------------------------------------------------------------------
enum class NetRole : uint8_t
{
	Offline,
	Host,
	Joining,	// Connecting to a host, or waiting for it to say yes
	Client
};



//----------------------------------------------------------------------------------------------------------------------
enum class NetEventType : uint8_t
{
	JoinRequested,	// Host only. Answer with AcceptJoin or RefuseJoin.
	PlayerLeft,		// Host only. Also comes after KickPlayer.
	Joined,			// Client only. The host said yes.
	Disconnected,	// Client only. Couldn't join, or the session is over.
	Message
};



//----------------------------------------------------------------------------------------------------------------------
struct NetEvent
{
	NetEventType m_type = NetEventType::Message;
	NetPlayerID m_playerID = s_invalidNetPlayerID; // Who sent it, who left, or for Joined, who you are
	NetConnectionID m_connectionID = s_invalidNetConnectionID; // JoinRequested only
	uint8_t m_messageType = 0; // Message only
	std::vector<uint8_t> m_bytes; // Message: what was sent. JoinRequested: the join data. Read either with a BinaryArchive.
	NetDisconnectReason m_reason = NetDisconnectReason::Unknown; // PlayerLeft and Disconnected
	std::string m_details; // PlayerLeft and Disconnected. Can be empty.
};



//----------------------------------------------------------------------------------------------------------------------
enum class NetConnectionState : uint8_t
{
	Connecting,		// Client only
	WaitingForHello,	// Host only
	WaitingForAnswer,	// Host: the game hasn't accepted or refused yet. Client: the host hasn't answered yet.
	Playing
};



//----------------------------------------------------------------------------------------------------------------------
struct NetConnection
{
	NetConnectionID m_id = s_invalidNetConnectionID;
	NetConnectionState m_state = NetConnectionState::Connecting;
	NetPlayerID m_playerID = s_invalidNetPlayerID; // Who is on the other side
	float m_joiningSeconds = 0.f;

	// Newest messages are numbered separately for each message type, starting at 1
	std::array<uint32_t, 256> m_newestSent = {};
	std::array<uint32_t, 256> m_newestReceived = {};
};



//----------------------------------------------------------------------------------------------------------------------
// Network System
//
// Hosts a session or joins one, and passes messages between the host and each client. Clients only talk to the host.
// How the bytes travel is up to the NetworkTransport.
//
// What a client goes through: Join, then the host checks the game's name and version, then the host's game gets
// JoinRequested with the client's join data (an invite code, for example) and accepts or refuses.
//
// Update takes in what arrived, and the game then empties PollEvent each frame. The host doesn't get its own messages.
// Use it from the main thread only.
//
// Everything in an event came from another computer, so check HasError after reading it, and check the values too.
//
class NetworkSystem : public EngineSubsystem
{
public:

	NetworkSystem(NetworkSystemConfig const& config, std::unique_ptr<NetworkTransport> transport);
	virtual ~NetworkSystem() override;

	virtual void Update(float deltaSeconds) override;
	virtual void Shutdown() override;

	// Session. Each of these leaves the session it was in, and forgets events that weren't polled.
	bool StartHost(std::string const& address, std::string& out_error);
	void Join(std::string const& address, BinaryArchive const& joinData); // No Names in the join data, use strings
	void Leave(); // Gives no event

	// Host
	NetPlayerID AcceptJoin(NetConnectionID connectionID); // Invalid if they're gone already, or if the session is full
	void RefuseJoin(NetConnectionID connectionID, std::string const& details = "");
	void KickPlayer(NetPlayerID playerID, std::string const& details = "");

	bool PollEvent(NetEvent& out_event); // False when there are none left

	// Messages. False if it couldn't be sent, because that player isn't here or it's too big. A game picks its own message
	// types, below s_firstReservedMessageType.
	bool SendToHost(uint8_t messageType, BinaryArchive const& message, NetDelivery delivery);
	bool SendToPlayer(NetPlayerID playerID, uint8_t messageType, BinaryArchive const& message, NetDelivery delivery);
	void SendToAllPlayers(uint8_t messageType, BinaryArchive const& message, NetDelivery delivery); // Host only. Not to the host itself.

	NetRole GetRole() const { return m_role; }
	NetPlayerID GetLocalPlayerID() const { return m_localPlayerID; } // Invalid while offline or joining
	bool IsPlayerConnected(NetPlayerID playerID) const; // The local player counts. A client only knows about itself and the host.
	int GetNumPlayers() const; // Host only. Including the host.
	std::string GetJoinCode() const; // Host only. For Join, in place of an address. Empty if there is none, or not yet.
	bool GetConnectionStats(NetPlayerID playerID, NetConnectionStats& out_stats) const;

	static constexpr uint8_t s_firstReservedMessageType = 250;

private:

	void GoOffline();

	void HandleTransportEvent(NetTransportEvent const& transportEvent);
	void HandleConnected(NetConnectionID connectionID);
	void HandleDisconnected(NetTransportEvent const& transportEvent);
	void HandlePacket(NetTransportEvent const& transportEvent);
	void HandleHello(NetConnection& connection, std::vector<uint8_t> const& payload);
	void HandleWelcome(NetConnection& connection, std::vector<uint8_t> const& payload);
	void UpdateJoinTimeouts(float deltaSeconds);

	bool SendPacket(NetConnection& connection, uint8_t messageType, std::vector<uint8_t> const& payload, NetDelivery delivery);
	void CloseConnection(NetConnectionID connectionID, NetDisconnectReason reason, std::string const& details);
	void RemoveConnection(NetConnectionID connectionID, NetDisconnectReason reason, std::string const& details);

	NetConnection* FindConnection(NetConnectionID connectionID);
	NetConnection const* FindPlayerConnection(NetPlayerID playerID) const;
	NetConnection* FindPlayerConnection(NetPlayerID playerID);
	NetPlayerID FindFreePlayerID() const;
	int GetNumJoining() const;

private:

	NetworkSystemConfig const m_config;
	std::unique_ptr<NetworkTransport> m_transport;

	NetRole m_role = NetRole::Offline;
	NetPlayerID m_localPlayerID = s_invalidNetPlayerID;
	std::vector<uint8_t> m_joinData;

	std::vector<NetConnection> m_connections; // A client only has the one to the host
	std::deque<NetEvent> m_events;
};
