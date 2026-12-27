// Bradley Christensen - 2022-2026
#include "WebRtcHost.h"



#if defined(NETWORK_USE_STEAM_SOCKETS)



#include "Engine/Network/WebRtcMessages.h"
#pragma warning(push, 0)
#include <rtc/rtc.hpp>
#pragma warning(pop)
#include <chrono>
#include <cstring>
#include <optional>



//----------------------------------------------------------------------------------------------------------------------
static constexpr size_t s_maxConnections = 16; // Counting the ones still connecting. Whoever knows the code can make these
static constexpr size_t s_maxReliableWaiting = 32 * 1024 * 1024; // More than this, and they're too slow to keep up
static constexpr float s_gatherSeconds = 3.f; // A server that doesn't answer shouldn't hold up the rest
static constexpr float s_connectTimeoutSeconds = 25.f; // The browser gives up first
static constexpr float s_minRetiredSeconds = 1.f;
static constexpr float s_maxRetiredSeconds = 10.f;
static constexpr int s_numChannels = 2;



//----------------------------------------------------------------------------------------------------------------------
// The library calls this from its own threads
//
static void AddToInbox(WebRtcInbox& inbox, NetConnectionID connectionID, WebRtcEventType type, rtc::binary const& bytes = {})
{
	WebRtcEvent event;
	event.m_connectionID = connectionID;
	event.m_type = type;
	event.m_bytes.resize(bytes.size());
	if (!bytes.empty())
	{
		memcpy(event.m_bytes.data(), bytes.data(), bytes.size());
	}
	std::lock_guard<std::mutex> lock(inbox.m_mutex);
	inbox.m_events.push_back(std::move(event));
}



//----------------------------------------------------------------------------------------------------------------------
static bool IsOver(rtc::PeerConnection::State state)
{
	return state == rtc::PeerConnection::State::Failed || state == rtc::PeerConnection::State::Closed;
}



//----------------------------------------------------------------------------------------------------------------------
static std::shared_ptr<rtc::DataChannel> OpenChannel(rtc::PeerConnection& peer, bool isReliable, std::shared_ptr<WebRtcInbox> const& inbox, NetConnectionID connectionID)
{
	rtc::DataChannelInit options;
	options.negotiated = true;
	options.id = isReliable ? WebRtcMessages::s_reliableChannel : WebRtcMessages::s_unreliableChannel;
	if (!isReliable)
	{
		options.reliability.unordered = true;
		options.reliability.maxRetransmits = 0;
	}

	std::shared_ptr<rtc::DataChannel> channel = peer.createDataChannel(isReliable ? "reliable" : "unreliable", options);
	WebRtcEventType const messageType = isReliable ? WebRtcEventType::Reliable : WebRtcEventType::Unreliable;
	channel->onOpen([inbox, connectionID]() { AddToInbox(*inbox, connectionID, WebRtcEventType::ChannelOpened); });
	channel->onClosed([inbox, connectionID]() { AddToInbox(*inbox, connectionID, WebRtcEventType::Closed); });
	channel->onMessage([inbox, connectionID, messageType](rtc::binary bytes) { AddToInbox(*inbox, connectionID, messageType, bytes); }, nullptr);
	return channel;
}



//----------------------------------------------------------------------------------------------------------------------
// False if the channel is closing. The event for that is on its way
//
static bool SendOnChannel(rtc::DataChannel& channel, std::vector<uint8_t> const& bytes)
{
	try
	{
		channel.send(reinterpret_cast<rtc::byte const*>(bytes.data()), bytes.size());
		return true;
	}
	catch (std::exception const&)
	{
		return false;
	}
}



//----------------------------------------------------------------------------------------------------------------------
WebRtcHost::WebRtcHost()
	: m_inbox(std::make_shared<WebRtcInbox>())
{
}



//----------------------------------------------------------------------------------------------------------------------
WebRtcHost::~WebRtcHost() = default;



//----------------------------------------------------------------------------------------------------------------------
bool WebRtcHost::IsOffer(std::vector<uint8_t> const& signal)
{
	size_t const startSize = strlen(WebRtcMessages::s_signalStart);
	return signal.size() > startSize && memcmp(signal.data(), WebRtcMessages::s_signalStart, startSize) == 0;
}



//----------------------------------------------------------------------------------------------------------------------
// The library throws when there's something wrong with the offer, which can come from anyone. Then nothing happens, and the browser
// gives up by itself.
//
void WebRtcHost::HandleOffer(uint32_t friendNumber, std::vector<uint8_t> const& signal, NetConnectionID connectionID)
{
	if (!IsOffer(signal) || m_connections.size() >= s_maxConnections)
	{
		return;
	}
	for (WebRtcConnection const& connection : m_connections)
	{
		if (connection.m_friendNumber == friendNumber)
		{
			return; // One each
		}
	}

	WebRtcConnection connection;
	connection.m_id = connectionID;
	connection.m_friendNumber = friendNumber;
	try
	{
		rtc::Configuration config;
		config.disableAutoNegotiation = true;
		for (char const* server : WebRtcMessages::s_stunServers)
		{
			config.iceServers.emplace_back(server);
		}
		std::shared_ptr<WebRtcInbox> const inbox = m_inbox;
		connection.m_peer = std::make_shared<rtc::PeerConnection>(config);
		connection.m_peer->onStateChange([inbox, connectionID](rtc::PeerConnection::State state)
		{
			if (IsOver(state))
			{
				AddToInbox(*inbox, connectionID, WebRtcEventType::Closed);
			}
		});

		std::string const offer(signal.begin() + strlen(WebRtcMessages::s_signalStart), signal.end());
		connection.m_peer->setRemoteDescription(rtc::Description(offer, rtc::Description::Type::Offer));
		connection.m_reliableChannel = OpenChannel(*connection.m_peer, true, inbox, connectionID);
		connection.m_unreliableChannel = OpenChannel(*connection.m_peer, false, inbox, connectionID);
		connection.m_peer->setLocalDescription(rtc::Description::Type::Answer);
	}
	catch (std::exception const&)
	{
		return;
	}
	m_connections.push_back(std::move(connection));
}



//----------------------------------------------------------------------------------------------------------------------
bool WebRtcHost::PollAnswer(JoinServerMessage& out_answer)
{
	if (m_answers.empty())
	{
		return false;
	}
	out_answer = std::move(m_answers.front());
	m_answers.pop_front();
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
bool WebRtcHost::HasConnection(NetConnectionID connectionID) const
{
	return FindConnectionIndex(connectionID) >= 0;
}



//----------------------------------------------------------------------------------------------------------------------
void WebRtcHost::Send(NetConnectionID connectionID, std::vector<uint8_t> const& bytes, NetDelivery delivery)
{
	int const connectionIndex = FindConnectionIndex(connectionID);
	if (connectionIndex < 0 || !m_connections[connectionIndex].m_isConnected)
	{
		return;
	}

	WebRtcConnection const& connection = m_connections[connectionIndex];
	if (delivery != NetDelivery::Reliable && bytes.size() <= WebRtcMessages::s_maxPartBytes)
	{
		if (connection.m_unreliableChannel->bufferedAmount() < WebRtcMessages::s_maxUnreliableWaiting)
		{
			SendOnChannel(*connection.m_unreliableChannel, bytes);
		}
		return;
	}
	if (connection.m_reliableChannel->bufferedAmount() > s_maxReliableWaiting)
	{
		std::string const details = "Too much was waiting to be sent";
		Disconnect(connectionID, NetDisconnectReason::ConnectionLost, details);
		AddDisconnectedEvent(connectionID, NetDisconnectReason::ConnectionLost, details);
		return;
	}
	SendReliable(connection, bytes);
}



//----------------------------------------------------------------------------------------------------------------------
void WebRtcHost::SendReliable(WebRtcConnection const& connection, std::vector<uint8_t> const& bytes) const
{
	for (std::vector<uint8_t> const& part : WebRtcMessages::Split(bytes))
	{
		if (!SendOnChannel(*connection.m_reliableChannel, part))
		{
			return;
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void WebRtcHost::Disconnect(NetConnectionID connectionID, NetDisconnectReason reason, std::string const& details)
{
	int const connectionIndex = FindConnectionIndex(connectionID);
	if (connectionIndex < 0)
	{
		return;
	}
	WebRtcConnection const& connection = m_connections[connectionIndex];
	if (connection.m_isConnected)
	{
		SendReliable(connection, WebRtcMessages::MakeGoodbye(reason, details));
	}
	Retire(connectionIndex);
}



//----------------------------------------------------------------------------------------------------------------------
void WebRtcHost::Retire(int connectionIndex)
{
	WebRtcConnection connection = std::move(m_connections[connectionIndex]);
	m_connections.erase(m_connections.begin() + connectionIndex);
	connection.m_seconds = 0.f;
	m_retiredConnections.push_back(std::move(connection));
}



//----------------------------------------------------------------------------------------------------------------------
void WebRtcHost::Stop()
{
	while (!m_connections.empty())
	{
		Disconnect(m_connections.back().m_id, NetDisconnectReason::Unknown, "");
	}
	m_events.clear();
	m_answers.clear();
}



//----------------------------------------------------------------------------------------------------------------------
void WebRtcHost::Update(float deltaSeconds)
{
	std::deque<WebRtcEvent> events;
	{
		std::lock_guard<std::mutex> lock(m_inbox->m_mutex);
		events.swap(m_inbox->m_events);
	}
	for (WebRtcEvent const& event : events)
	{
		HandleEvent(event);
	}
	UpdateConnecting(deltaSeconds);
	UpdateRetired(deltaSeconds);
}



//----------------------------------------------------------------------------------------------------------------------
// The answer goes in one message, so it waits until this side knows its own addresses. Nobody above this knows about a connection
// before it's there, so the ones that take too long go quietly.
//
void WebRtcHost::UpdateConnecting(float deltaSeconds)
{
	for (int i = static_cast<int>(m_connections.size()) - 1; i >= 0; --i)
	{
		WebRtcConnection& connection = m_connections[i];
		if (connection.m_isConnected)
		{
			continue;
		}
		connection.m_seconds += deltaSeconds;
		if (connection.m_seconds > s_connectTimeoutSeconds)
		{
			Retire(i);
			continue;
		}

		bool const isGathered = connection.m_peer->gatheringState() == rtc::PeerConnection::GatheringState::Complete;
		if (connection.m_isAnswered || (!isGathered && connection.m_seconds < s_gatherSeconds))
		{
			continue;
		}
		std::optional<rtc::Description> const description = connection.m_peer->localDescription();
		if (description.has_value())
		{
			std::string const text = WebRtcMessages::s_signalStart + std::string(*description);
			JoinServerMessage answer;
			answer.m_friendNumber = connection.m_friendNumber;
			answer.m_bytes.assign(text.begin(), text.end());
			m_answers.push_back(std::move(answer));
			connection.m_isAnswered = true;
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void WebRtcHost::UpdateRetired(float deltaSeconds)
{
	for (int i = static_cast<int>(m_retiredConnections.size()) - 1; i >= 0; --i)
	{
		WebRtcConnection& connection = m_retiredConnections[i];
		connection.m_seconds += deltaSeconds;
		bool const isSending = connection.m_isConnected && connection.m_reliableChannel->isOpen() && connection.m_reliableChannel->bufferedAmount() > 0;
		float const secondsToStay = isSending ? s_maxRetiredSeconds : s_minRetiredSeconds;
		if (connection.m_seconds > secondsToStay)
		{
			connection.m_peer->close();
			m_retiredConnections.erase(m_retiredConnections.begin() + i);
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void WebRtcHost::HandleEvent(WebRtcEvent const& event)
{
	int const connectionIndex = FindConnectionIndex(event.m_connectionID);
	if (connectionIndex < 0)
	{
		return; // Disconnected already
	}

	WebRtcConnection& connection = m_connections[connectionIndex];
	switch (event.m_type)
	{
		case WebRtcEventType::ChannelOpened:
		{
			++connection.m_numOpenChannels;
			if (connection.m_numOpenChannels == s_numChannels)
			{
				connection.m_isConnected = true;
				NetTransportEvent connectedEvent;
				connectedEvent.m_type = NetTransportEventType::Connected;
				connectedEvent.m_connectionID = connection.m_id;
				m_events.push_back(std::move(connectedEvent));

				// A message can get here before the other channel is open
				std::vector<WebRtcEvent> const earlyEvents = std::move(connection.m_earlyEvents);
				for (WebRtcEvent const& earlyEvent : earlyEvents)
				{
					HandleEvent(earlyEvent);
				}
			}
			break;
		}
		case WebRtcEventType::Closed:
		{
			bool const wasConnected = connection.m_isConnected;
			Retire(connectionIndex);
			if (wasConnected)
			{
				AddDisconnectedEvent(event.m_connectionID, NetDisconnectReason::ConnectionLost, "");
			}
			break;
		}
		case WebRtcEventType::Reliable:
		case WebRtcEventType::Unreliable:
		{
			if (!connection.m_isConnected)
			{
				connection.m_earlyEvents.push_back(event);
			}
			else if (event.m_type == WebRtcEventType::Reliable)
			{
				HandleReliablePart(connection, event.m_bytes);
			}
			else
			{
				AddMessageEvent(connection.m_id, event.m_bytes);
			}
			break;
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void WebRtcHost::HandleReliablePart(WebRtcConnection& connection, std::vector<uint8_t> const& part)
{
	NetConnectionID const connectionID = connection.m_id;
	bool isFinished = false;
	if (!WebRtcMessages::AddPart(connection.m_unfinishedMessage, part, isFinished))
	{
		Disconnect(connectionID, NetDisconnectReason::BadMessage, "");
		AddDisconnectedEvent(connectionID, NetDisconnectReason::BadMessage, "");
		return;
	}
	if (!isFinished)
	{
		return;
	}

	std::vector<uint8_t> const message = std::move(connection.m_unfinishedMessage);
	connection.m_unfinishedMessage.clear();
	if (WebRtcMessages::IsGoodbye(message))
	{
		NetDisconnectReason reason = NetDisconnectReason::Unknown;
		std::string details;
		WebRtcMessages::ReadGoodbye(message, reason, details);
		Retire(FindConnectionIndex(connectionID));
		AddDisconnectedEvent(connectionID, reason, details);
		return;
	}
	AddMessageEvent(connectionID, message);
}



//----------------------------------------------------------------------------------------------------------------------
bool WebRtcHost::PollEvent(NetTransportEvent& out_event)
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
// The library doesn't say how much gets lost
//
NetConnectionStats WebRtcHost::GetStats(NetConnectionID connectionID) const
{
	NetConnectionStats stats;
	int const connectionIndex = FindConnectionIndex(connectionID);
	if (connectionIndex >= 0)
	{
		std::optional<std::chrono::milliseconds> const ping = m_connections[connectionIndex].m_peer->rtt();
		stats.m_pingSeconds = ping.has_value() ? static_cast<float>(ping->count()) * 0.001f : stats.m_pingSeconds;
	}
	return stats;
}



//----------------------------------------------------------------------------------------------------------------------
int WebRtcHost::FindConnectionIndex(NetConnectionID connectionID) const
{
	for (size_t i = 0; i < m_connections.size(); ++i)
	{
		WebRtcConnection const& connection = m_connections[i];
		if (connection.m_id == connectionID)
		{
			return static_cast<int>(i);
		}
	}
	return -1;
}



//----------------------------------------------------------------------------------------------------------------------
void WebRtcHost::AddMessageEvent(NetConnectionID connectionID, std::vector<uint8_t> const& bytes)
{
	NetTransportEvent event;
	event.m_type = NetTransportEventType::Message;
	event.m_connectionID = connectionID;
	event.m_bytes = bytes;
	m_events.push_back(std::move(event));
}



//----------------------------------------------------------------------------------------------------------------------
void WebRtcHost::AddDisconnectedEvent(NetConnectionID connectionID, NetDisconnectReason reason, std::string const& details)
{
	NetTransportEvent event;
	event.m_type = NetTransportEventType::Disconnected;
	event.m_connectionID = connectionID;
	event.m_reason = reason;
	event.m_details = details;
	m_events.push_back(std::move(event));
}



#endif // NETWORK_USE_STEAM_SOCKETS
