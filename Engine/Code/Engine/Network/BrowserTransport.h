// Bradley Christensen - 2022-2026
#pragma once
#include "Game/Framework/EngineBuildPreferences.h"



#if defined(NETWORK_USE_BROWSER)



#include "Engine/Network/NetworkTransport.h"
#include <deque>



//----------------------------------------------------------------------------------------------------------------------
struct BrowserConnection
{
	NetConnectionID m_id = s_invalidNetConnectionID;
	bool m_isConnected = false;
	std::vector<uint8_t> m_unfinishedMessage; // The parts of a big reliable message that are here so far
};



//----------------------------------------------------------------------------------------------------------------------
// Browser Transport
//
// For games that run in a browser. They can't host, and join with a short code from a join server (see JoinServerClient) instead of an
// address. The two sides then talk directly over WebRTC, and the browser does all of that work. WebRtcHost is the other side, and
// WebRtcMessages.h has what the two agree on.
//
class BrowserTransport : public NetworkTransport
{
public:

	explicit BrowserTransport(std::string const& joinServerUrl);
	virtual ~BrowserTransport() override;

	virtual bool Listen(std::string const& address, std::string& out_error) override; // Never works
	virtual NetConnectionID Connect(std::string const& address) override;
	virtual void Send(NetConnectionID connectionID, std::vector<uint8_t> const& bytes, NetDelivery delivery) override;
	virtual void Disconnect(NetConnectionID connectionID, NetDisconnectReason reason, std::string const& details) override;
	virtual void Stop() override;
	virtual void Update(float deltaSeconds) override;
	virtual bool PollEvent(NetTransportEvent& out_event) override;
	virtual NetConnectionStats GetStats(NetConnectionID connectionID) const override;

private:

	void SendReliable(NetConnectionID connectionID, std::vector<uint8_t> const& bytes) const;
	void HandleReliablePart(BrowserConnection& connection, std::vector<uint8_t> const& bytes);
	void HandleGoodbye(NetConnectionID connectionID, std::vector<uint8_t> const& bytes);
	int FindConnectionIndex(NetConnectionID connectionID) const; // -1 if there is none
	void AddMessageEvent(NetConnectionID connectionID, std::vector<uint8_t> const& bytes);
	void AddDisconnectedEvent(NetConnectionID connectionID, NetDisconnectReason reason, std::string const& details);

private:

	std::string const m_joinServerUrl;
	NetConnectionID m_nextConnectionID = 1;
	std::vector<BrowserConnection> m_connections;
	std::deque<NetTransportEvent> m_events;
};



#endif // NETWORK_USE_BROWSER
