// Bradley Christensen - 2022-2026
#include "BrowserTransport.h"



#if defined(NETWORK_USE_BROWSER)



#include "Engine/Network/WebRtcMessages.h"
#include <emscripten.h>
#include <cctype>
#include <cmath>



//----------------------------------------------------------------------------------------------------------------------
static constexpr size_t s_codeLength = 6;




//----------------------------------------------------------------------------------------------------------------------
// Same as the numbers in the JavaScript below
//
enum class BrowserEventType : int
{
	Connected,
	Closed,			// The bytes are text that says why, and can be empty
	Reliable,
	Unreliable
};



//----------------------------------------------------------------------------------------------------------------------
// Connects, and puts everything that happens in a list for Update to take out. Returns before any of it happened.
//
EM_JS_DEPS(BrowserTransportDeps, "$UTF8ToString");
EM_JS(void, BrowserNetConnect, (int id, char const* urlText, char const* codeText), {
	const CONNECT_TIMEOUT_MS = 20000;
	const GATHER_TIMEOUT_MS = 3000; // A server that doesn't answer shouldn't hold up the rest
	const SIGNAL_START = [87, 82, 84, 67]; // "WRTC"

	Module.browserNet = Module.browserNet || { events: [], connections: new Map() };
	const net = Module.browserNet;
	const url = UTF8ToString(urlText).replace(/^http/, "ws") + "/join/" + UTF8ToString(codeText);
	const peer = new RTCPeerConnection({ iceServers: [{ urls: ["stun:stun.cloudflare.com:3478", "stun:stun.l.google.com:19302"] }] });
	const connection = { peer: peer, isOpen: false, isOver: false, ping: 0 };
	net.connections.set(id, connection);

	const addEvent = (type, bytes) => net.events.push({ id: id, type: type, bytes: bytes });
	connection.end = (text) => {
		if (connection.isOver) {
			return;
		}
		connection.isOver = true;
		clearTimeout(connection.timeout);
		clearInterval(connection.pingInterval);
		if (connection.socket) {
			connection.socket.close();
		}
		peer.close();
		net.connections.delete(id);
		if (text !== null) {
			addEvent(1, new TextEncoder().encode(text));
		}
	};
	connection.timeout = setTimeout(() => connection.end("Couldn't find a way to the host's computer"), CONNECT_TIMEOUT_MS);

	const channels = [
		peer.createDataChannel("reliable", { negotiated: true, id: 0 }),
		peer.createDataChannel("unreliable", { negotiated: true, id: 1, ordered: false, maxRetransmits: 0 })
	];
	connection.channels = channels;
	channels.forEach((channel, index) => {
		channel.binaryType = "arraybuffer";
		channel.onmessage = (event) => addEvent(2 + index, new Uint8Array(event.data));
		channel.onclose = () => connection.end("");
		channel.onopen = () => {
			if (connection.isOpen || channels.some((other) => other.readyState !== "open")) {
				return;
			}
			connection.isOpen = true;
			clearTimeout(connection.timeout);
			if (connection.socket) {
				connection.socket.close();
			}
			addEvent(0, new Uint8Array(0));
			connection.pingInterval = setInterval(async () => {
				const stats = await peer.getStats();
				stats.forEach((report) => {
					if (report.type === "candidate-pair" && report.nominated && report.currentRoundTripTime !== undefined) {
						connection.ping = report.currentRoundTripTime;
					}
				});
			}, 1000);
		};
	});
	peer.onconnectionstatechange = () => {
		if (peer.connectionState === "failed") {
			connection.end(connection.isOpen ? "" : "Couldn't find a way to the host's computer");
		}
	};

	const sendOffer = async (socket) => {
		await peer.setLocalDescription(await peer.createOffer());
		// Everything goes in one message, so this waits until it knows its own addresses
		await new Promise((resolve) => {
			setTimeout(resolve, GATHER_TIMEOUT_MS);
			peer.onicegatheringstatechange = () => peer.iceGatheringState === "complete" && resolve();
			if (peer.iceGatheringState === "complete") {
				resolve();
			}
		});
		if (!connection.isOver && socket.readyState === WebSocket.OPEN) {
			const sdp = new TextEncoder().encode(peer.localDescription.sdp);
			const message = new Uint8Array(SIGNAL_START.length + sdp.length);
			message.set(SIGNAL_START);
			message.set(sdp, SIGNAL_START.length);
			socket.send(message);
		}
	};

	let wasSocketOpen = false;
	const socket = new WebSocket(url);
	connection.socket = socket;
	socket.binaryType = "arraybuffer";
	socket.onopen = () => {
		wasSocketOpen = true;
		sendOffer(socket).catch((error) => connection.end(String(error)));
	};
	socket.onmessage = (event) => {
		if (typeof event.data === "string" || peer.signalingState !== "have-local-offer") {
			return;
		}
		const bytes = new Uint8Array(event.data);
		if (SIGNAL_START.every((value, index) => bytes[index] === value)) {
			const sdp = new TextDecoder().decode(bytes.subarray(SIGNAL_START.length));
			peer.setRemoteDescription({ type: "answer", sdp: sdp }).catch((error) => connection.end(String(error)));
		}
	};
	socket.onclose = () => {
		if (!wasSocketOpen) {
			// The browser doesn't say which of the two it was
			connection.end("Nobody is hosting with that code, or the join server can't be reached");
		}
	};
});



//----------------------------------------------------------------------------------------------------------------------
// Does nothing if more than maxWaiting bytes are still to be sent. If sending fails, the channel is closing, and the event for that is
// on its way
//
EM_JS(void, BrowserNetSend, (int id, int channelIndex, uint8_t const* bytes, int numBytes, double maxWaiting), {
	const connection = Module.browserNet && Module.browserNet.connections.get(id);
	if (!connection || !connection.isOpen || connection.channels[channelIndex].bufferedAmount > maxWaiting) {
		return;
	}
	try {
		connection.channels[channelIndex].send(HEAPU8.slice(bytes, bytes + numBytes)); // A copy, since the game's threads share its memory
	} catch (error) {
		console.warn("Couldn't send", error);
	}
});



//----------------------------------------------------------------------------------------------------------------------
// Closing drops what is still being sent, so that gets a moment first. No event follows
//
EM_JS(void, BrowserNetClose, (int id), {
	const connection = Module.browserNet && Module.browserNet.connections.get(id);
	if (connection) {
		Module.browserNet.connections.delete(id);
		Module.browserNet.events = Module.browserNet.events.filter((event) => event.id !== id);
		connection.channels.forEach((channel) => { channel.onmessage = null; });
		if (connection.isOpen) {
			setTimeout(() => connection.end(null), 1000);
		} else {
			connection.end(null);
		}
	}
});



//----------------------------------------------------------------------------------------------------------------------
// How many bytes the next event has, or -1 if there is none
//
EM_JS(int, BrowserNetGetNextEventSize, (), {
	const net = Module.browserNet;
	return net && net.events.length > 0 ? net.events[0].bytes.length : -1;
});



//----------------------------------------------------------------------------------------------------------------------
// Copies the next event's bytes and takes it out of the list. Gives its connection and type
//
EM_JS(int, BrowserNetTakeEvent, (uint8_t* out_bytes, int* out_type), {
	const event = Module.browserNet.events.shift();
	HEAPU8.set(event.bytes, out_bytes);
	HEAP32[out_type >> 2] = event.type;
	return event.id;
});



//----------------------------------------------------------------------------------------------------------------------
EM_JS(double, BrowserNetGetPing, (int id), {
	const connection = Module.browserNet && Module.browserNet.connections.get(id);
	return connection ? connection.ping : 0;
});



//----------------------------------------------------------------------------------------------------------------------
static bool IsJoinCode(std::string const& text)
{
	if (text.size() != s_codeLength)
	{
		return false;
	}
	for (char const character : text)
	{
		if (!isalnum(static_cast<unsigned char>(character)))
		{
			return false;
		}
	}
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
BrowserTransport::BrowserTransport(std::string const& joinServerUrl)
	: m_joinServerUrl(joinServerUrl)
{
}



//----------------------------------------------------------------------------------------------------------------------
BrowserTransport::~BrowserTransport()
{
	BrowserTransport::Stop();
}



//----------------------------------------------------------------------------------------------------------------------
bool BrowserTransport::Listen(std::string const&, std::string& out_error)
{
	out_error = "A game in a browser can't host";
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
NetConnectionID BrowserTransport::Connect(std::string const& address)
{
	NetConnectionID const connectionID = m_nextConnectionID++;
	if (m_joinServerUrl.empty() || !IsJoinCode(address))
	{
		AddDisconnectedEvent(connectionID, NetDisconnectReason::CouldNotConnect, "In a browser, joining only works with a code of 6 letters and numbers");
		return connectionID;
	}

	std::string capitals;
	for (char const character : address)
	{
		capitals += static_cast<char>(toupper(static_cast<unsigned char>(character)));
	}
	BrowserConnection connection;
	connection.m_id = connectionID;
	m_connections.push_back(connection);
	BrowserNetConnect(static_cast<int>(connectionID), m_joinServerUrl.c_str(), capitals.c_str());
	return connectionID;
}



//----------------------------------------------------------------------------------------------------------------------
void BrowserTransport::Send(NetConnectionID connectionID, std::vector<uint8_t> const& bytes, NetDelivery delivery)
{
	int const connectionIndex = FindConnectionIndex(connectionID);
	if (connectionIndex < 0 || !m_connections[connectionIndex].m_isConnected)
	{
		return;
	}
	if (delivery == NetDelivery::Reliable || bytes.size() > WebRtcMessages::s_maxPartBytes)
	{
		SendReliable(connectionID, bytes);
		return;
	}
	BrowserNetSend(static_cast<int>(connectionID), WebRtcMessages::s_unreliableChannel, bytes.data(), static_cast<int>(bytes.size()), static_cast<double>(WebRtcMessages::s_maxUnreliableWaiting));
}



//----------------------------------------------------------------------------------------------------------------------
void BrowserTransport::SendReliable(NetConnectionID connectionID, std::vector<uint8_t> const& bytes) const
{
	for (std::vector<uint8_t> const& part : WebRtcMessages::Split(bytes))
	{
		BrowserNetSend(static_cast<int>(connectionID), WebRtcMessages::s_reliableChannel, part.data(), static_cast<int>(part.size()), INFINITY);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void BrowserTransport::Disconnect(NetConnectionID connectionID, NetDisconnectReason reason, std::string const& details)
{
	int const connectionIndex = FindConnectionIndex(connectionID);
	if (connectionIndex < 0)
	{
		return;
	}
	if (m_connections[connectionIndex].m_isConnected)
	{
		SendReliable(connectionID, WebRtcMessages::MakeGoodbye(reason, details));
	}
	m_connections.erase(m_connections.begin() + connectionIndex);
	BrowserNetClose(static_cast<int>(connectionID));
}



//----------------------------------------------------------------------------------------------------------------------
void BrowserTransport::Stop()
{
	while (!m_connections.empty())
	{
		Disconnect(m_connections.back().m_id, NetDisconnectReason::Unknown, "");
	}
	m_events.clear();
}



//----------------------------------------------------------------------------------------------------------------------
void BrowserTransport::Update(float)
{
	int numBytes = BrowserNetGetNextEventSize();
	while (numBytes >= 0)
	{
		std::vector<uint8_t> bytes(static_cast<size_t>(numBytes));
		int type = 0;
		NetConnectionID const connectionID = static_cast<NetConnectionID>(BrowserNetTakeEvent(bytes.data(), &type));
		numBytes = BrowserNetGetNextEventSize();
		int const connectionIndex = FindConnectionIndex(connectionID);
		if (connectionIndex < 0)
		{
			continue;
		}

		BrowserConnection& connection = m_connections[connectionIndex];
		switch (static_cast<BrowserEventType>(type))
		{
			case BrowserEventType::Connected:
			{
				connection.m_isConnected = true;
				NetTransportEvent event;
				event.m_type = NetTransportEventType::Connected;
				event.m_connectionID = connectionID;
				m_events.push_back(event);
				break;
			}
			case BrowserEventType::Closed:
			{
				NetDisconnectReason const reason = connection.m_isConnected ? NetDisconnectReason::ConnectionLost : NetDisconnectReason::CouldNotConnect;
				m_connections.erase(m_connections.begin() + connectionIndex);
				AddDisconnectedEvent(connectionID, reason, std::string(bytes.begin(), bytes.end()));
				break;
			}
			case BrowserEventType::Reliable:
			{
				HandleReliablePart(connection, bytes);
				break;
			}
			case BrowserEventType::Unreliable:
			{
				AddMessageEvent(connectionID, bytes);
				break;
			}
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void BrowserTransport::HandleReliablePart(BrowserConnection& connection, std::vector<uint8_t> const& bytes)
{
	NetConnectionID const connectionID = connection.m_id;
	bool isFinished = false;
	if (!WebRtcMessages::AddPart(connection.m_unfinishedMessage, bytes, isFinished))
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
		HandleGoodbye(connectionID, message);
		return;
	}
	AddMessageEvent(connectionID, message);
}



//----------------------------------------------------------------------------------------------------------------------
void BrowserTransport::HandleGoodbye(NetConnectionID connectionID, std::vector<uint8_t> const& bytes)
{
	NetDisconnectReason reason = NetDisconnectReason::Unknown;
	std::string details;
	WebRtcMessages::ReadGoodbye(bytes, reason, details);
	m_connections.erase(m_connections.begin() + FindConnectionIndex(connectionID));
	BrowserNetClose(static_cast<int>(connectionID));
	AddDisconnectedEvent(connectionID, reason, details);
}



//----------------------------------------------------------------------------------------------------------------------
bool BrowserTransport::PollEvent(NetTransportEvent& out_event)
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
// Browsers don't say how much gets lost
//
NetConnectionStats BrowserTransport::GetStats(NetConnectionID connectionID) const
{
	NetConnectionStats stats;
	stats.m_pingSeconds = static_cast<float>(BrowserNetGetPing(static_cast<int>(connectionID)));
	return stats;
}



//----------------------------------------------------------------------------------------------------------------------
int BrowserTransport::FindConnectionIndex(NetConnectionID connectionID) const
{
	for (size_t i = 0; i < m_connections.size(); ++i)
	{
		BrowserConnection const& connection = m_connections[i];
		if (connection.m_id == connectionID)
		{
			return static_cast<int>(i);
		}
	}
	return -1;
}



//----------------------------------------------------------------------------------------------------------------------
void BrowserTransport::AddMessageEvent(NetConnectionID connectionID, std::vector<uint8_t> const& bytes)
{
	NetTransportEvent event;
	event.m_type = NetTransportEventType::Message;
	event.m_connectionID = connectionID;
	event.m_bytes = bytes;
	m_events.push_back(std::move(event));
}



//----------------------------------------------------------------------------------------------------------------------
void BrowserTransport::AddDisconnectedEvent(NetConnectionID connectionID, NetDisconnectReason reason, std::string const& details)
{
	NetTransportEvent event;
	event.m_type = NetTransportEventType::Disconnected;
	event.m_connectionID = connectionID;
	event.m_reason = reason;
	event.m_details = details;
	m_events.push_back(std::move(event));
}



#endif // NETWORK_USE_BROWSER
