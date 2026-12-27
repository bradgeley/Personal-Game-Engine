// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/Network/NetworkTypes.h"



//----------------------------------------------------------------------------------------------------------------------
enum class NetTransportEventType : uint8_t
{
	Connected,
	Disconnected,
	Message
};



//----------------------------------------------------------------------------------------------------------------------
struct NetTransportEvent
{
	NetTransportEventType m_type = NetTransportEventType::Message;
	NetConnectionID m_connectionID = s_invalidNetConnectionID;
	std::vector<uint8_t> m_bytes; // Message only
	NetDisconnectReason m_reason = NetDisconnectReason::Unknown; // Disconnected only
	std::string m_details; // Disconnected only, can be empty
};



//----------------------------------------------------------------------------------------------------------------------
// Network Transport
//
// Moves bytes between computers, and knows nothing about players or the game. Each way of connecting (by address, through
// Steam, or simulated for tests) is one of these, so swapping it changes nothing above it.
//
// What an address looks like is up to the transport, e.g. "192.168.1.5:27015" or a Steam ID.
//
class NetworkTransport
{
public:

	NetworkTransport() = default;
	NetworkTransport(NetworkTransport const&) = delete;
	virtual ~NetworkTransport() = default;

	virtual bool Listen(std::string const& address, std::string& out_error) = 0; // Everyone who connects gets a Connected event
	virtual NetConnectionID Connect(std::string const& address) = 0; // Then a Connected or a Disconnected event follows

	// Newest is sent the same way as Unreliable, dropping the old ones happens above this
	virtual void Send(NetConnectionID connectionID, std::vector<uint8_t> const& bytes, NetDelivery delivery) = 0;

	// Reliable messages sent before this still arrive. Gives no Disconnected event on this side, and events that were
	// already waiting can still come out of PollEvent afterward.
	virtual void Disconnect(NetConnectionID connectionID, NetDisconnectReason reason, std::string const& details) = 0;

	virtual void Stop() = 0; // Stops listening, drops every connection and forgets events that weren't polled
	virtual void Update(float deltaSeconds) = 0;
	virtual bool PollEvent(NetTransportEvent& out_event) = 0; // False when there are none left

	virtual NetConnectionStats GetStats(NetConnectionID connectionID) const = 0;

	// While listening. A short code that Connect takes in place of an address, if this transport has those. Empty until there is one.
	virtual std::string GetJoinCode() const { return ""; }
};
