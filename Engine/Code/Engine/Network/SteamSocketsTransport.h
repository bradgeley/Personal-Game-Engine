// Bradley Christensen - 2022-2026
#pragma once
#include "Game/Framework/EngineBuildPreferences.h"



#if defined(NETWORK_USE_STEAM_SOCKETS)



#include "Engine/Network/NetworkTransport.h"
#include <deque>



struct SteamNetConnectionStatusChangedCallback_t;



//----------------------------------------------------------------------------------------------------------------------
struct SteamSocketsConnection
{
	NetConnectionID m_id = s_invalidNetConnectionID;
	uint32_t m_handle = 0; // The library's HSteamNetConnection
	bool m_isConnected = false;
};



//----------------------------------------------------------------------------------------------------------------------
// Steam Sockets Transport
//
// Connects straight to an address over UDP, using Valve's GameNetworkingSockets. That is the open source version of Steam's
// networking and works without Steam. BuildScripts/InstallNetworking.ps1 builds it.
//
// Listen takes a port, "27015". Connect takes an IP and a port, "192.168.1.5:27015" or "[::1]:27015".
//
// Messages are encrypted, but nothing proves who is on the other side. The game has to check that itself.
//
class SteamSocketsTransport : public NetworkTransport
{
public:

	SteamSocketsTransport();
	virtual ~SteamSocketsTransport() override;

	virtual bool Listen(std::string const& address, std::string& out_error) override;
	virtual NetConnectionID Connect(std::string const& address) override;
	virtual void Send(NetConnectionID connectionID, std::vector<uint8_t> const& bytes, NetDelivery delivery) override;
	virtual void Disconnect(NetConnectionID connectionID, NetDisconnectReason reason, std::string const& details) override;
	virtual void Stop() override;
	virtual void Update(float deltaSeconds) override;
	virtual bool PollEvent(NetTransportEvent& out_event) override;
	virtual NetConnectionStats GetStats(NetConnectionID connectionID) const override;

	// For testing. Applies to everything this program sends, so with the host and a client on one PC the ping goes up by
	// twice the latency.
	static void SetBadConnection(float latencySeconds, float lossChance);

private:

	static void OnConnectionStatusChanged(SteamNetConnectionStatusChangedCallback_t* info);
	void HandleStatusChanged(SteamNetConnectionStatusChangedCallback_t const& info);
	void HandleClosed(SteamNetConnectionStatusChangedCallback_t const& info);

	NetConnectionID AddConnection(uint32_t handle);
	int FindConnectionIndex(NetConnectionID connectionID) const; // -1 if there is none
	int FindConnectionIndexByHandle(uint32_t handle) const; // -1 if there is none
	void ReceiveMessages(SteamSocketsConnection const& connection);
	void AddDisconnectedEvent(NetConnectionID connectionID, NetDisconnectReason reason, std::string const& details);
	void CloseRetiredListenSocket();

private:

	static std::vector<SteamSocketsTransport*> s_transports; // The library is shared, and starts with the first and stops with the last

	uint32_t m_listenSocket = 0; // The library's HSteamListenSocket
	uint32_t m_retiredListenSocket = 0; // Closing it cuts off goodbyes that are still being sent, so it stays open for a moment
	float m_retiredSeconds = 0.f;
	bool m_hasClosedConnections = false;

	NetConnectionID m_nextConnectionID = 1;
	std::vector<SteamSocketsConnection> m_connections;
	std::deque<NetTransportEvent> m_events;
};



#endif // NETWORK_USE_STEAM_SOCKETS
