// Bradley Christensen - 2022-2026
#include "SteamSocketsTransport.h"



#if defined(NETWORK_USE_STEAM_SOCKETS)



#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Network/JoinServerClient.h"
#include "Engine/Network/WebRtcHost.h"
#include <steam/isteamnetworkingutils.h>
#include <steam/steamnetworkingcustomsignaling.h>
#include <steam/steamnetworkingsockets.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <random>
#include <thread>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <WinSock2.h>
#include <WS2tcpip.h>



//----------------------------------------------------------------------------------------------------------------------
static constexpr int s_firstDisconnectCode = k_ESteamNetConnectionEnd_App_Min; // NetDisconnectReason is added to this
static constexpr int s_sendBufferBytes = 4 * 1024 * 1024; // The library's own default only fits one message of the biggest size
static constexpr int s_noAuthentication = 2; // Without Steam there is nobody to vouch for players
static constexpr float s_goodbyeSeconds = 10.f; // Long enough for the biggest message to finish, at the 256 KB a second the library sends
static constexpr int s_goodbyeAtExitMilliseconds = 200;
static constexpr int s_triesForPort = 25; // The library closes the last host's port on its own thread, a moment later
static constexpr int s_millisecondsBetweenTries = 20;
static constexpr uint8_t s_goodbyeFirstByte = 255; // NetworkSystem starts its packets with the message type, and never uses this one
static constexpr int s_codeTimeoutMilliseconds = 20000; // Finding a way through two routers takes longer than connecting to an address
static constexpr int s_virtualPort = 0; // Connections with a code have no real port
static char const* s_stunServers = "stun.cloudflare.com:3478,stun.l.google.com:19302"; // They tell a computer its address on the internet
static char const* s_defaultCloseText = "Application closed connection"; // What the library says when no details were given

std::vector<SteamSocketsTransport*> SteamSocketsTransport::s_transports;



//----------------------------------------------------------------------------------------------------------------------
static std::vector<SteamNetworkingConfigValue_t> GetConnectionOptions(void* statusChangedCallback)
{
	std::vector<SteamNetworkingConfigValue_t> options(3);
	options[0].SetPtr(k_ESteamNetworkingConfig_Callback_ConnectionStatusChanged, statusChangedCallback);
	options[1].SetInt32(k_ESteamNetworkingConfig_IP_AllowWithoutAuth, s_noAuthentication);
	options[2].SetInt32(k_ESteamNetworkingConfig_SendBufferSize, s_sendBufferBytes);
	return options;
}



//----------------------------------------------------------------------------------------------------------------------
static std::vector<SteamNetworkingConfigValue_t> GetCodeConnectionOptions(void* statusChangedCallback)
{
	std::vector<SteamNetworkingConfigValue_t> options = GetConnectionOptions(statusChangedCallback);
	SteamNetworkingConfigValue_t option;
	option.SetInt32(k_ESteamNetworkingConfig_P2P_Transport_ICE_Enable, k_nSteamNetworkingConfig_P2P_Transport_ICE_Enable_All);
	options.push_back(option);
	option.SetString(k_ESteamNetworkingConfig_P2P_STUN_ServerList, s_stunServers);
	options.push_back(option);
	option.SetInt32(k_ESteamNetworkingConfig_TimeoutInitial, s_codeTimeoutMilliseconds);
	options.push_back(option);
	return options;
}



//----------------------------------------------------------------------------------------------------------------------
// The two sides of a connection with a code need different names, so each time the program runs it gets a random one
//
static SteamNetworkingIdentity MakeIdentity()
{
	std::random_device randomDevice;
	std::string const name = StringUtils::StringF("%08x%08x", static_cast<unsigned int>(randomDevice()), static_cast<unsigned int>(randomDevice()));
	SteamNetworkingIdentity identity;
	identity.Clear();
	identity.SetGenericString(name.c_str());
	return identity;
}



//----------------------------------------------------------------------------------------------------------------------
// Sends what one connection has to say to the other side before they found each other. The library uses it from any thread.
//
class JoinServerSignaling : public ISteamNetworkingConnectionSignaling
{
public:

	JoinServerSignaling(std::shared_ptr<JoinServerClient> const& joinServer, uint32_t friendNumber)
		: m_joinServer(joinServer)
		, m_friendNumber(friendNumber)
	{
	}
	virtual ~JoinServerSignaling() = default;

	virtual bool SendSignal(HSteamNetConnection, SteamNetConnectionInfo_t const&, void const* bytes, int numBytes) override
	{
		m_joinServer->Send(m_friendNumber, bytes, static_cast<size_t>(numBytes));
		return true;
	}

	virtual void Release() override
	{
		delete this;
	}

private:

	std::shared_ptr<JoinServerClient> m_joinServer;
	uint32_t m_friendNumber = 0;
};



//----------------------------------------------------------------------------------------------------------------------
// For one message from the join server
//
class JoinServerReceiveContext : public ISteamNetworkingSignalingRecvContext
{
public:

	JoinServerReceiveContext(std::shared_ptr<JoinServerClient> const& joinServer, uint32_t friendNumber, bool isHost)
		: m_joinServer(joinServer)
		, m_friendNumber(friendNumber)
		, m_isHost(isHost)
	{
	}
	virtual ~JoinServerReceiveContext() = default;

	virtual ISteamNetworkingConnectionSignaling* OnConnectRequest(HSteamNetConnection, SteamNetworkingIdentity const&, int) override
	{
		return m_isHost ? new JoinServerSignaling(m_joinServer, m_friendNumber) : nullptr;
	}

	virtual void SendRejectionSignal(SteamNetworkingIdentity const&, void const* bytes, int numBytes) override
	{
		m_joinServer->Send(m_friendNumber, bytes, static_cast<size_t>(numBytes));
	}

private:

	std::shared_ptr<JoinServerClient> m_joinServer;
	uint32_t m_friendNumber = 0;
	bool m_isHost = false;
};



//----------------------------------------------------------------------------------------------------------------------
// When the port is taken for IPv6, the library quietly opens it for IPv4 alone. Then two hosts share a port, and players can end
// up at the wrong one. This tests it for both together, which is how the library opens it first.
//
static bool IsPortFree(uint16_t port)
{
	SOCKET const testSocket = socket(AF_INET6, SOCK_DGRAM, IPPROTO_UDP);
	if (testSocket == INVALID_SOCKET)
	{
		return true; // Can't tell
	}

	DWORD const isIPv6Only = FALSE;
	setsockopt(testSocket, IPPROTO_IPV6, IPV6_V6ONLY, reinterpret_cast<char const*>(&isIPv6Only), sizeof(isIPv6Only));
	BOOL const isExclusive = TRUE;
	setsockopt(testSocket, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, reinterpret_cast<char const*>(&isExclusive), sizeof(isExclusive));

	sockaddr_in6 address = {};
	address.sin6_family = AF_INET6;
	address.sin6_port = htons(port);
	address.sin6_addr = in6addr_any;
	int const result = bind(testSocket, reinterpret_cast<sockaddr const*>(&address), sizeof(address));
	closesocket(testSocket);
	return result == 0;
}



//----------------------------------------------------------------------------------------------------------------------
SteamSocketsTransport::SteamSocketsTransport(std::string const& joinServerUrl)
{
	if (s_transports.empty())
	{
		SteamNetworkingErrMsg error = {};
		SteamNetworkingIdentity const identity = MakeIdentity();
		GUARANTEE_OR_DIE(GameNetworkingSockets_Init(&identity, error), StringUtils::StringF("Couldn't start networking: %s", error));
	}
	if (!joinServerUrl.empty())
	{
		m_joinServer = std::make_shared<JoinServerClient>(joinServerUrl);
		m_browserFriends = std::make_unique<WebRtcHost>();
	}
	s_transports.push_back(this);
}



//----------------------------------------------------------------------------------------------------------------------
// The library sends from its own thread, which stops with it, so goodbyes get a moment to go out
//
SteamSocketsTransport::~SteamSocketsTransport()
{
	SteamSocketsTransport::Stop();
	if (m_hasClosedConnections)
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(s_goodbyeAtExitMilliseconds));
	}
	CloseRetiredListenSocket();
	StopRetiredJoinServer();

	s_transports.erase(std::remove(s_transports.begin(), s_transports.end(), this), s_transports.end());
	if (s_transports.empty())
	{
		GameNetworkingSockets_Kill();
	}
}



//----------------------------------------------------------------------------------------------------------------------
bool SteamSocketsTransport::Listen(std::string const& address, std::string& out_error)
{
	bool const wasHosting = m_retiredListenSocket != k_HSteamListenSocket_Invalid;
	CloseRetiredListenSocket(); // It could be using the same port

	SteamNetworkingIPAddr localAddress;
	localAddress.Clear();
	std::string const anyIPWithPort = "[::]:" + address;
	bool const isValid = localAddress.ParseString(anyIPWithPort.c_str());
	if (!isValid || localAddress.m_port == 0)
	{
		out_error = StringUtils::StringF("\"%s\" isn't a port", address.c_str());
		return false;
	}

	std::vector<SteamNetworkingConfigValue_t> const options = GetConnectionOptions(reinterpret_cast<void*>(&OnConnectionStatusChanged));
	bool isPortFree = IsPortFree(localAddress.m_port);
	for (int numTries = 1; wasHosting && !isPortFree && numTries < s_triesForPort; ++numTries)
	{
		std::this_thread::sleep_for(std::chrono::milliseconds(s_millisecondsBetweenTries));
		isPortFree = IsPortFree(localAddress.m_port);
	}
	if (isPortFree)
	{
		m_listenSocket = SteamNetworkingSockets()->CreateListenSocketIP(localAddress, static_cast<int>(options.size()), options.data());
	}
	if (m_listenSocket == k_HSteamListenSocket_Invalid)
	{
		out_error = StringUtils::StringF("Couldn't open port %s. Another program may be using it.", address.c_str());
		return false;
	}

	if (m_joinServer != nullptr)
	{
		std::vector<SteamNetworkingConfigValue_t> const codeOptions = GetCodeConnectionOptions(reinterpret_cast<void*>(&OnConnectionStatusChanged));
		m_codeListenSocket = SteamNetworkingSockets()->CreateListenSocketP2P(s_virtualPort, static_cast<int>(codeOptions.size()), codeOptions.data());
		if (m_codeListenSocket != k_HSteamListenSocket_Invalid)
		{
			m_isJoinServerRetired = false;
			m_joinServer->StartHost();
		}
	}
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
NetConnectionID SteamSocketsTransport::Connect(std::string const& address)
{
	uint32_t handle = k_HSteamNetConnection_Invalid;
	SteamNetworkingIPAddr hostAddress;
	hostAddress.Clear();
	bool const isCode = m_joinServer != nullptr && JoinServerClient::IsCode(address);
	if (isCode)
	{
		handle = ConnectWithCode(address);
	}
	else if (hostAddress.ParseString(address.c_str()) && hostAddress.m_port != 0)
	{
		std::vector<SteamNetworkingConfigValue_t> const options = GetConnectionOptions(reinterpret_cast<void*>(&OnConnectionStatusChanged));
		handle = SteamNetworkingSockets()->ConnectByIPAddress(hostAddress, static_cast<int>(options.size()), options.data());
	}

	if (handle == k_HSteamNetConnection_Invalid)
	{
		NetConnectionID const failedID = m_nextConnectionID++;
		std::string const details = isCode ? "This version of the game can't use codes" : StringUtils::StringF("\"%s\" isn't a valid address", address.c_str());
		AddDisconnectedEvent(failedID, NetDisconnectReason::CouldNotConnect, details);
		return failedID;
	}
	NetConnectionID const connectionID = AddConnection(handle, isCode);
	if (isCode)
	{
		m_codeConnectionID = connectionID;
	}
	return connectionID;
}



//----------------------------------------------------------------------------------------------------------------------
uint32_t SteamSocketsTransport::ConnectWithCode(std::string const& code)
{
	std::string capitals;
	for (char const character : code)
	{
		capitals += static_cast<char>(toupper(static_cast<unsigned char>(character)));
	}
	m_isJoinServerRetired = false;
	m_joinServer->StartJoin(capitals);

	std::vector<SteamNetworkingConfigValue_t> const options = GetCodeConnectionOptions(reinterpret_cast<void*>(&OnConnectionStatusChanged));
	JoinServerSignaling* signaling = new JoinServerSignaling(m_joinServer, 0); // The library deletes it, also if this fails
	return SteamNetworkingSockets()->ConnectP2PCustomSignaling(signaling, nullptr, s_virtualPort, static_cast<int>(options.size()), options.data());
}



//----------------------------------------------------------------------------------------------------------------------
// A reliable message that can't be sent would leave the other side missing something for good, so that ends the connection
//
void SteamSocketsTransport::Send(NetConnectionID connectionID, std::vector<uint8_t> const& bytes, NetDelivery delivery)
{
	if (m_browserFriends != nullptr && m_browserFriends->HasConnection(connectionID))
	{
		m_browserFriends->Send(connectionID, bytes, delivery);
		return;
	}
	int const connectionIndex = FindConnectionIndex(connectionID);
	if (connectionIndex < 0)
	{
		return;
	}

	SteamSocketsConnection const connection = m_connections[connectionIndex];
	bool const isReliable = (delivery == NetDelivery::Reliable);
	int const flags = isReliable ? k_nSteamNetworkingSend_Reliable : k_nSteamNetworkingSend_Unreliable;
	EResult const result = SteamNetworkingSockets()->SendMessageToConnection(connection.m_handle, bytes.data(), static_cast<uint32_t>(bytes.size()), flags, nullptr);
	if (isReliable && result == k_EResultLimitExceeded)
	{
		std::string const details = "Too much was waiting to be sent";
		Disconnect(connectionID, NetDisconnectReason::ConnectionLost, details);
		AddDisconnectedEvent(connectionID, NetDisconnectReason::ConnectionLost, details);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SteamSocketsTransport::Disconnect(NetConnectionID connectionID, NetDisconnectReason reason, std::string const& details)
{
	if (m_browserFriends != nullptr && m_browserFriends->HasConnection(connectionID))
	{
		m_browserFriends->Disconnect(connectionID, reason, details);
		m_hasClosedConnections = true;
		return;
	}
	int const connectionIndex = FindConnectionIndex(connectionID);
	if (connectionIndex < 0)
	{
		return;
	}

	SteamSocketsConnection const connection = m_connections[connectionIndex];
	m_connections.erase(m_connections.begin() + connectionIndex);
	if (connection.m_isFromCode && connection.m_isConnected)
	{
		SendGoodbye(connection, reason, details);
	}
	int const disconnectCode = s_firstDisconnectCode + static_cast<int>(reason);
	SteamNetworkingSockets()->CloseConnection(connection.m_handle, disconnectCode, details.c_str(), true);
	m_hasClosedConnections = true;
}



//----------------------------------------------------------------------------------------------------------------------
// The library drops a connection from a code before it told the other side, who then waits about 15 seconds. This is an ordinary
// message, and those do arrive before it closes.
//
void SteamSocketsTransport::SendGoodbye(SteamSocketsConnection const& connection, NetDisconnectReason reason, std::string const& details) const
{
	std::vector<uint8_t> bytes = { s_goodbyeFirstByte, static_cast<uint8_t>(reason) };
	bytes.insert(bytes.end(), details.begin(), details.end());
	SteamNetworkingSockets()->SendMessageToConnection(connection.m_handle, bytes.data(), static_cast<uint32_t>(bytes.size()), k_nSteamNetworkingSend_ReliableNoNagle, nullptr);
}



//----------------------------------------------------------------------------------------------------------------------
void SteamSocketsTransport::HandleGoodbye(SteamSocketsConnection const& connection, uint8_t const* bytes, size_t numBytes)
{
	size_t const headerSize = 2;
	NetDisconnectReason reason = NetDisconnectReason::Unknown;
	std::string details;
	if (numBytes >= headerSize)
	{
		uint8_t const reasonIndex = bytes[1];
		reason = reasonIndex < static_cast<uint8_t>(NetDisconnectReason::Count) ? static_cast<NetDisconnectReason>(reasonIndex) : reason;
		details.assign(bytes + headerSize, bytes + numBytes);
	}

	SteamNetworkingSockets()->CloseConnection(connection.m_handle, 0, nullptr, false);
	NetConnectionID const connectionID = connection.m_id;
	m_connections.erase(m_connections.begin() + FindConnectionIndex(connectionID));
	AddDisconnectedEvent(connectionID, reason, details);
}



//----------------------------------------------------------------------------------------------------------------------
void SteamSocketsTransport::Stop()
{
	while (!m_connections.empty())
	{
		SteamSocketsConnection const& connection = m_connections.back();
		Disconnect(connection.m_id, NetDisconnectReason::Unknown, "");
	}
	if (m_browserFriends != nullptr)
	{
		m_browserFriends->Stop();
	}
	m_events.clear();
	m_codeConnectionID = s_invalidNetConnectionID;
	if (m_joinServer != nullptr && m_joinServer->GetState() != JoinServerState::Off)
	{
		m_isJoinServerRetired = true;
		m_joinServerRetiredSeconds = 0.f;
	}

	if (m_listenSocket != k_HSteamListenSocket_Invalid)
	{
		CloseRetiredListenSocket();
		m_retiredCodeListenSocket = m_codeListenSocket;
		m_codeListenSocket = k_HSteamListenSocket_Invalid;
		m_retiredListenSocket = m_listenSocket;
		m_retiredSeconds = 0.f;
		m_listenSocket = k_HSteamListenSocket_Invalid;
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SteamSocketsTransport::Update(float deltaSeconds)
{
	if (m_retiredListenSocket != k_HSteamListenSocket_Invalid)
	{
		m_retiredSeconds += deltaSeconds;
		if (m_retiredSeconds > s_goodbyeSeconds)
		{
			CloseRetiredListenSocket();
		}
	}

	if (m_isJoinServerRetired)
	{
		m_joinServerRetiredSeconds += deltaSeconds;
		if (m_joinServerRetiredSeconds > s_goodbyeSeconds)
		{
			StopRetiredJoinServer();
		}
	}
	UpdateJoinServer();
	UpdateBrowserFriends(deltaSeconds);

	// This calls OnConnectionStatusChanged for every transport, not only this one
	SteamNetworkingSockets()->RunCallbacks();

	std::vector<SteamSocketsConnection> const connections = m_connections; // A goodbye takes one out
	for (SteamSocketsConnection const& connection : connections)
	{
		if (connection.m_isConnected)
		{
			ReceiveMessages(connection);
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Passes on what the other side said, and gives up on a code that can't work
//
void SteamSocketsTransport::UpdateJoinServer()
{
	if (m_joinServer == nullptr)
	{
		return;
	}
	bool const isHost = m_codeListenSocket != k_HSteamListenSocket_Invalid;
	JoinServerMessage message;
	while (m_joinServer->PollMessage(message))
	{
		if (WebRtcHost::IsOffer(message.m_bytes))
		{
			if (isHost)
			{
				m_browserFriends->HandleOffer(message.m_friendNumber, message.m_bytes, m_nextConnectionID++);
			}
			continue;
		}
		JoinServerReceiveContext context(m_joinServer, message.m_friendNumber, isHost);
		SteamNetworkingSockets()->ReceivedP2PCustomSignal(message.m_bytes.data(), static_cast<int>(message.m_bytes.size()), &context);
	}

	int const connectionIndex = FindConnectionIndex(m_codeConnectionID);
	if (connectionIndex < 0 || m_connections[connectionIndex].m_isConnected)
	{
		return;
	}
	JoinServerState const state = m_joinServer->GetState();
	if (state == JoinServerState::WrongCode || state == JoinServerState::Failed)
	{
		std::string const details = state == JoinServerState::WrongCode ? "Nobody is hosting with that code" : "Couldn't reach the join server";
		NetConnectionID const connectionID = m_codeConnectionID;
		Disconnect(connectionID, NetDisconnectReason::CouldNotConnect, details);
		AddDisconnectedEvent(connectionID, NetDisconnectReason::CouldNotConnect, details);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SteamSocketsTransport::UpdateBrowserFriends(float deltaSeconds)
{
	if (m_browserFriends == nullptr)
	{
		return;
	}
	m_browserFriends->Update(deltaSeconds);

	JoinServerMessage answer;
	while (m_browserFriends->PollAnswer(answer))
	{
		m_joinServer->Send(answer.m_friendNumber, answer.m_bytes.data(), answer.m_bytes.size());
	}
	NetTransportEvent event;
	while (m_browserFriends->PollEvent(event))
	{
		m_events.push_back(std::move(event));
	}
}



//----------------------------------------------------------------------------------------------------------------------
std::string SteamSocketsTransport::GetJoinCode() const
{
	return m_joinServer != nullptr ? m_joinServer->GetCode() : "";
}



//----------------------------------------------------------------------------------------------------------------------
bool SteamSocketsTransport::IsListenSocket(uint32_t listenSocket) const
{
	return listenSocket != k_HSteamListenSocket_Invalid && (listenSocket == m_listenSocket || listenSocket == m_codeListenSocket);
}



//----------------------------------------------------------------------------------------------------------------------
bool SteamSocketsTransport::PollEvent(NetTransportEvent& out_event)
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
// The library gives -1 for what it doesn't know yet
//
NetConnectionStats SteamSocketsTransport::GetStats(NetConnectionID connectionID) const
{
	if (m_browserFriends != nullptr && m_browserFriends->HasConnection(connectionID))
	{
		return m_browserFriends->GetStats(connectionID);
	}

	NetConnectionStats stats;
	int const connectionIndex = FindConnectionIndex(connectionID);
	if (connectionIndex < 0)
	{
		return stats;
	}

	SteamSocketsConnection const& connection = m_connections[connectionIndex];
	SteamNetConnectionRealTimeStatus_t status = {};
	EResult const result = SteamNetworkingSockets()->GetConnectionRealTimeStatus(connection.m_handle, &status, 0, nullptr);
	if (result != k_EResultOK)
	{
		return stats;
	}
	if (status.m_nPing >= 0)
	{
		stats.m_pingSeconds = static_cast<float>(status.m_nPing) * 0.001f;
	}
	if (status.m_flConnectionQualityLocal >= 0.f)
	{
		stats.m_packetLoss = 1.f - status.m_flConnectionQualityLocal;
	}
	return stats;
}



//----------------------------------------------------------------------------------------------------------------------
void SteamSocketsTransport::SetBadConnection(float latencySeconds, float lossChance)
{
	ISteamNetworkingUtils* utils = SteamNetworkingUtils();
	utils->SetGlobalConfigValueInt32(k_ESteamNetworkingConfig_FakePacketLag_Send, static_cast<int32_t>(latencySeconds * 1000.f));
	utils->SetGlobalConfigValueFloat(k_ESteamNetworkingConfig_FakePacketLoss_Send, lossChance * 100.f);
}



//----------------------------------------------------------------------------------------------------------------------
// Only gets called from RunCallbacks. It could be about a transport that is gone by now, so none of them matching is fine.
//
void SteamSocketsTransport::OnConnectionStatusChanged(SteamNetConnectionStatusChangedCallback_t* info)
{
	for (SteamSocketsTransport* transport : s_transports)
	{
		if (transport->IsListenSocket(info->m_info.m_hListenSocket) || transport->FindConnectionIndexByHandle(info->m_hConn) >= 0)
		{
			transport->HandleStatusChanged(*info);
			return;
		}
	}

	// Someone connecting to a host that just stopped
	if (info->m_info.m_eState == k_ESteamNetworkingConnectionState_Connecting)
	{
		int const disconnectCode = s_firstDisconnectCode + static_cast<int>(NetDisconnectReason::HostLeft);
		SteamNetworkingSockets()->CloseConnection(info->m_hConn, disconnectCode, nullptr, false);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SteamSocketsTransport::HandleStatusChanged(SteamNetConnectionStatusChangedCallback_t const& info)
{
	int const connectionIndex = FindConnectionIndexByHandle(info.m_hConn);
	switch (info.m_info.m_eState)
	{
		case k_ESteamNetworkingConnectionState_Connecting:
		{
			if (connectionIndex >= 0)
			{
				return; // One that this side started
			}
			EResult const result = SteamNetworkingSockets()->AcceptConnection(info.m_hConn);
			if (result != k_EResultOK)
			{
				SteamNetworkingSockets()->CloseConnection(info.m_hConn, 0, nullptr, false);
				return;
			}
			AddConnection(info.m_hConn, info.m_info.m_hListenSocket == m_codeListenSocket);
			break;
		}
		case k_ESteamNetworkingConnectionState_Connected:
		{
			if (connectionIndex < 0)
			{
				return;
			}
			SteamSocketsConnection& connection = m_connections[connectionIndex];
			connection.m_isConnected = true;

			NetTransportEvent event;
			event.m_type = NetTransportEventType::Connected;
			event.m_connectionID = connection.m_id;
			m_events.push_back(event);
			break;
		}
		case k_ESteamNetworkingConnectionState_ClosedByPeer:
		case k_ESteamNetworkingConnectionState_ProblemDetectedLocally:
		{
			HandleClosed(info);
			break;
		}
		default:
		{
			break;
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
// What arrived before it closed is still waiting, and has to come out before the Disconnected event
//
void SteamSocketsTransport::HandleClosed(SteamNetConnectionStatusChangedCallback_t const& info)
{
	int connectionIndex = FindConnectionIndexByHandle(info.m_hConn);
	if (connectionIndex < 0)
	{
		return;
	}

	SteamSocketsConnection const connection = m_connections[connectionIndex];
	if (connection.m_isConnected)
	{
		ReceiveMessages(connection);
		connectionIndex = FindConnectionIndex(connection.m_id);
		if (connectionIndex < 0)
		{
			return; // There was a goodbye
		}
	}

	NetDisconnectReason reason = connection.m_isConnected ? NetDisconnectReason::ConnectionLost : NetDisconnectReason::CouldNotConnect;
	std::string details = info.m_info.m_szEndDebug;
	int const reasonIndex = info.m_info.m_eEndReason - s_firstDisconnectCode;
	bool const isOurReason = reasonIndex >= 0 && reasonIndex < static_cast<int>(NetDisconnectReason::Count);
	if (info.m_info.m_eState == k_ESteamNetworkingConnectionState_ClosedByPeer && isOurReason)
	{
		reason = static_cast<NetDisconnectReason>(reasonIndex);
		if (details == s_defaultCloseText)
		{
			details.clear();
		}
	}

	SteamNetworkingSockets()->CloseConnection(info.m_hConn, 0, nullptr, false);
	m_connections.erase(m_connections.begin() + connectionIndex);
	AddDisconnectedEvent(connection.m_id, reason, details);
}



//----------------------------------------------------------------------------------------------------------------------
NetConnectionID SteamSocketsTransport::AddConnection(uint32_t handle, bool isFromCode)
{
	SteamSocketsConnection connection;
	connection.m_id = m_nextConnectionID++;
	connection.m_handle = handle;
	connection.m_isFromCode = isFromCode;
	m_connections.push_back(connection);
	return connection.m_id;
}



//----------------------------------------------------------------------------------------------------------------------
int SteamSocketsTransport::FindConnectionIndex(NetConnectionID connectionID) const
{
	for (size_t i = 0; i < m_connections.size(); ++i)
	{
		SteamSocketsConnection const& connection = m_connections[i];
		if (connection.m_id == connectionID)
		{
			return static_cast<int>(i);
		}
	}
	return -1;
}



//----------------------------------------------------------------------------------------------------------------------
int SteamSocketsTransport::FindConnectionIndexByHandle(uint32_t handle) const
{
	for (size_t i = 0; i < m_connections.size(); ++i)
	{
		SteamSocketsConnection const& connection = m_connections[i];
		if (connection.m_handle == handle)
		{
			return static_cast<int>(i);
		}
	}
	return -1;
}



//----------------------------------------------------------------------------------------------------------------------
void SteamSocketsTransport::ReceiveMessages(SteamSocketsConnection const& connection)
{
	std::array<SteamNetworkingMessage_t*, 32> messages = {};
	int numMessages = 0;
	do
	{
		numMessages = SteamNetworkingSockets()->ReceiveMessagesOnConnection(connection.m_handle, messages.data(), static_cast<int>(messages.size()));
		for (int i = 0; i < numMessages; ++i)
		{
			SteamNetworkingMessage_t* message = messages[i];
			uint8_t const* bytes = static_cast<uint8_t const*>(message->GetData());
			bool const isGoodbye = connection.m_isFromCode && message->GetSize() > 0 && bytes[0] == s_goodbyeFirstByte;
			if (isGoodbye)
			{
				HandleGoodbye(connection, bytes, message->GetSize());
				for (int unreadIndex = i; unreadIndex < numMessages; ++unreadIndex)
				{
					messages[unreadIndex]->Release();
				}
				return;
			}

			NetTransportEvent event;
			event.m_type = NetTransportEventType::Message;
			event.m_connectionID = connection.m_id;
			event.m_bytes.assign(bytes, bytes + message->GetSize());
			m_events.push_back(std::move(event));
			message->Release();
		}
	} while (numMessages > 0);
}



//----------------------------------------------------------------------------------------------------------------------
void SteamSocketsTransport::AddDisconnectedEvent(NetConnectionID connectionID, NetDisconnectReason reason, std::string const& details)
{
	NetTransportEvent event;
	event.m_type = NetTransportEventType::Disconnected;
	event.m_connectionID = connectionID;
	event.m_reason = reason;
	event.m_details = details;
	m_events.push_back(std::move(event));
}



//----------------------------------------------------------------------------------------------------------------------
void SteamSocketsTransport::StopRetiredJoinServer()
{
	if (m_isJoinServerRetired)
	{
		m_joinServer->Stop();
		m_isJoinServerRetired = false;
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SteamSocketsTransport::CloseRetiredListenSocket()
{
	if (m_retiredListenSocket != k_HSteamListenSocket_Invalid)
	{
		SteamNetworkingSockets()->CloseListenSocket(m_retiredListenSocket);
		m_retiredListenSocket = k_HSteamListenSocket_Invalid;
	}
	if (m_retiredCodeListenSocket != k_HSteamListenSocket_Invalid)
	{
		SteamNetworkingSockets()->CloseListenSocket(m_retiredCodeListenSocket);
		m_retiredCodeListenSocket = k_HSteamListenSocket_Invalid;
	}
}



#endif // NETWORK_USE_STEAM_SOCKETS
