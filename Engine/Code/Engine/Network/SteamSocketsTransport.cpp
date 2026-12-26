// Bradley Christensen - 2022-2026
#include "SteamSocketsTransport.h"



#if defined(NETWORK_USE_STEAM_SOCKETS)



#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include <steam/isteamnetworkingutils.h>
#include <steam/steamnetworkingsockets.h>
#include <algorithm>
#include <array>
#include <chrono>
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
static char const* s_defaultCloseText = "Application closed connection"; // What the library says when no details were given

std::vector<SteamSocketsTransport*> SteamSocketsTransport::s_transports;



//----------------------------------------------------------------------------------------------------------------------
static std::array<SteamNetworkingConfigValue_t, 3> GetConnectionOptions(void* statusChangedCallback)
{
	std::array<SteamNetworkingConfigValue_t, 3> options;
	options[0].SetPtr(k_ESteamNetworkingConfig_Callback_ConnectionStatusChanged, statusChangedCallback);
	options[1].SetInt32(k_ESteamNetworkingConfig_IP_AllowWithoutAuth, s_noAuthentication);
	options[2].SetInt32(k_ESteamNetworkingConfig_SendBufferSize, s_sendBufferBytes);
	return options;
}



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
SteamSocketsTransport::SteamSocketsTransport()
{
	if (s_transports.empty())
	{
		SteamNetworkingErrMsg error = {};
		GUARANTEE_OR_DIE(GameNetworkingSockets_Init(nullptr, error), StringUtils::StringF("Couldn't start networking: %s", error));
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

	s_transports.erase(std::remove(s_transports.begin(), s_transports.end(), this), s_transports.end());
	if (s_transports.empty())
	{
		GameNetworkingSockets_Kill();
	}
}



//----------------------------------------------------------------------------------------------------------------------
bool SteamSocketsTransport::Listen(std::string const& address, std::string& out_error)
{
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

	std::array<SteamNetworkingConfigValue_t, 3> const options = GetConnectionOptions(reinterpret_cast<void*>(&OnConnectionStatusChanged));
	if (IsPortFree(localAddress.m_port))
	{
		m_listenSocket = SteamNetworkingSockets()->CreateListenSocketIP(localAddress, static_cast<int>(options.size()), options.data());
	}
	if (m_listenSocket == k_HSteamListenSocket_Invalid)
	{
		out_error = StringUtils::StringF("Couldn't open port %s. Another program may be using it.", address.c_str());
		return false;
	}
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
NetConnectionID SteamSocketsTransport::Connect(std::string const& address)
{
	uint32_t handle = k_HSteamNetConnection_Invalid;
	SteamNetworkingIPAddr hostAddress;
	hostAddress.Clear();
	if (hostAddress.ParseString(address.c_str()) && hostAddress.m_port != 0)
	{
		std::array<SteamNetworkingConfigValue_t, 3> const options = GetConnectionOptions(reinterpret_cast<void*>(&OnConnectionStatusChanged));
		handle = SteamNetworkingSockets()->ConnectByIPAddress(hostAddress, static_cast<int>(options.size()), options.data());
	}

	if (handle == k_HSteamNetConnection_Invalid)
	{
		NetConnectionID const failedID = m_nextConnectionID++;
		AddDisconnectedEvent(failedID, NetDisconnectReason::CouldNotConnect, StringUtils::StringF("\"%s\" isn't a valid address", address.c_str()));
		return failedID;
	}
	return AddConnection(handle);
}



//----------------------------------------------------------------------------------------------------------------------
// A reliable message that can't be sent would leave the other side missing something for good, so that ends the connection
//
void SteamSocketsTransport::Send(NetConnectionID connectionID, std::vector<uint8_t> const& bytes, NetDelivery delivery)
{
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
	int const connectionIndex = FindConnectionIndex(connectionID);
	if (connectionIndex < 0)
	{
		return;
	}

	SteamSocketsConnection const connection = m_connections[connectionIndex];
	m_connections.erase(m_connections.begin() + connectionIndex);
	int const disconnectCode = s_firstDisconnectCode + static_cast<int>(reason);
	SteamNetworkingSockets()->CloseConnection(connection.m_handle, disconnectCode, details.c_str(), true);
	m_hasClosedConnections = true;
}



//----------------------------------------------------------------------------------------------------------------------
void SteamSocketsTransport::Stop()
{
	while (!m_connections.empty())
	{
		SteamSocketsConnection const& connection = m_connections.back();
		Disconnect(connection.m_id, NetDisconnectReason::Unknown, "");
	}
	m_events.clear();

	if (m_listenSocket != k_HSteamListenSocket_Invalid)
	{
		CloseRetiredListenSocket();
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

	// This calls OnConnectionStatusChanged for every transport, not only this one
	SteamNetworkingSockets()->RunCallbacks();

	for (SteamSocketsConnection const& connection : m_connections)
	{
		if (connection.m_isConnected)
		{
			ReceiveMessages(connection);
		}
	}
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
		HSteamListenSocket const listenSocket = info->m_info.m_hListenSocket;
		bool const isListener = (listenSocket != k_HSteamListenSocket_Invalid) && (listenSocket == transport->m_listenSocket);
		if (isListener || transport->FindConnectionIndexByHandle(info->m_hConn) >= 0)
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
			AddConnection(info.m_hConn);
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
	int const connectionIndex = FindConnectionIndexByHandle(info.m_hConn);
	if (connectionIndex < 0)
	{
		return;
	}

	SteamSocketsConnection const connection = m_connections[connectionIndex];
	if (connection.m_isConnected)
	{
		ReceiveMessages(connection);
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
NetConnectionID SteamSocketsTransport::AddConnection(uint32_t handle)
{
	SteamSocketsConnection connection;
	connection.m_id = m_nextConnectionID++;
	connection.m_handle = handle;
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
void SteamSocketsTransport::CloseRetiredListenSocket()
{
	if (m_retiredListenSocket != k_HSteamListenSocket_Invalid)
	{
		SteamNetworkingSockets()->CloseListenSocket(m_retiredListenSocket);
		m_retiredListenSocket = k_HSteamListenSocket_Invalid;
	}
}



#endif // NETWORK_USE_STEAM_SOCKETS
