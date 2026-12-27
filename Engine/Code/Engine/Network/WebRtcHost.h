// Bradley Christensen - 2022-2026
#pragma once
#include "Game/Framework/EngineBuildPreferences.h"



#if defined(NETWORK_USE_STEAM_SOCKETS)



#include "Engine/Network/JoinServerClient.h"
#include "Engine/Network/NetworkTransport.h"
#include <deque>
#include <memory>
#include <mutex>



namespace rtc
{
	class DataChannel;
	class PeerConnection;
}



//----------------------------------------------------------------------------------------------------------------------
enum class WebRtcEventType : uint8_t
{
	ChannelOpened,
	Closed,
	Reliable,
	Unreliable
};



//----------------------------------------------------------------------------------------------------------------------
struct WebRtcEvent
{
	NetConnectionID m_connectionID = s_invalidNetConnectionID;
	WebRtcEventType m_type = WebRtcEventType::Closed;
	std::vector<uint8_t> m_bytes;
};



//----------------------------------------------------------------------------------------------------------------------
// The library's threads put things in here, and can still do that for a moment after the host is gone
//
struct WebRtcInbox
{
	std::mutex m_mutex;
	std::deque<WebRtcEvent> m_events;
};



//----------------------------------------------------------------------------------------------------------------------
struct WebRtcConnection
{
	NetConnectionID m_id = s_invalidNetConnectionID;
	uint32_t m_friendNumber = 0; // As the join server counts them
	std::shared_ptr<rtc::PeerConnection> m_peer;
	std::shared_ptr<rtc::DataChannel> m_reliableChannel;
	std::shared_ptr<rtc::DataChannel> m_unreliableChannel;
	std::vector<uint8_t> m_unfinishedMessage;
	std::vector<WebRtcEvent> m_earlyEvents; // Messages from before both channels were open
	int m_numOpenChannels = 0;
	bool m_isAnswered = false;
	bool m_isConnected = false;
	float m_seconds = 0.f; // Since it started connecting, and later since it was disconnected
};



//----------------------------------------------------------------------------------------------------------------------
// WebRTC Host
//
// Lets friends who play in a browser join, since browsers can't speak to SteamSocketsTransport. That one owns this, and passes on their
// offers from the join server. BrowserTransport is the other side, and WebRtcMessages.h has what the two agree on.
//
// Uses libdatachannel, which BuildScripts/InstallNetworking.ps1 builds. It works on threads of its own, and nothing here waits for it.
//
class WebRtcHost
{
public:

	WebRtcHost();
	WebRtcHost(WebRtcHost const&) = delete;
	~WebRtcHost();

	static bool IsOffer(std::vector<uint8_t> const& signal);
	void HandleOffer(uint32_t friendNumber, std::vector<uint8_t> const& signal, NetConnectionID connectionID); // The ID is for the new connection
	bool PollAnswer(JoinServerMessage& out_answer); // For the join server. False when there are none left

	// Like the ones of NetworkTransport
	bool HasConnection(NetConnectionID connectionID) const;
	void Send(NetConnectionID connectionID, std::vector<uint8_t> const& bytes, NetDelivery delivery);
	void Disconnect(NetConnectionID connectionID, NetDisconnectReason reason, std::string const& details);
	void Stop();
	void Update(float deltaSeconds);
	bool PollEvent(NetTransportEvent& out_event);
	NetConnectionStats GetStats(NetConnectionID connectionID) const;

private:

	void UpdateConnecting(float deltaSeconds);
	void UpdateRetired(float deltaSeconds);
	void HandleEvent(WebRtcEvent const& event);
	void HandleReliablePart(WebRtcConnection& connection, std::vector<uint8_t> const& part);
	void SendReliable(WebRtcConnection const& connection, std::vector<uint8_t> const& bytes) const;
	void Retire(int connectionIndex);
	int FindConnectionIndex(NetConnectionID connectionID) const; // -1 if there is none
	void AddMessageEvent(NetConnectionID connectionID, std::vector<uint8_t> const& bytes);
	void AddDisconnectedEvent(NetConnectionID connectionID, NetDisconnectReason reason, std::string const& details);

private:

	std::shared_ptr<WebRtcInbox> m_inbox;
	std::vector<WebRtcConnection> m_connections;
	std::vector<WebRtcConnection> m_retiredConnections; // Closing drops what is still being sent, so they stay for a moment
	std::deque<JoinServerMessage> m_answers;
	std::deque<NetTransportEvent> m_events;
};



#endif // NETWORK_USE_STEAM_SOCKETS
