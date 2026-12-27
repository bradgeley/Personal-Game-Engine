// Bradley Christensen - 2022-2026
#include "JoinServerClient.h"



#if defined(NETWORK_USE_STEAM_SOCKETS)



#include <array>
#include <cctype>
#include <chrono>
#include <cstring>

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <Windows.h>
#include <winhttp.h>

#pragma comment(lib, "winhttp.lib")



//----------------------------------------------------------------------------------------------------------------------
static constexpr size_t s_codeLength = 6;
static constexpr size_t s_maxMessageBytes = 16 * 1024; // More than the server passes on
static constexpr size_t s_maxWaiting = 256; // Messages in each direction. Losing one is fine, they get sent again
static constexpr int s_timeoutMilliseconds = 8000; // For each part of connecting
static constexpr std::chrono::seconds s_timeBetweenTries(5);
static constexpr DWORD s_switchingProtocols = 101;
static constexpr DWORD s_notFound = 404;



//----------------------------------------------------------------------------------------------------------------------
// The server's addresses, codes and secrets are all plain ASCII
//
static std::wstring ToWide(std::string const& text)
{
	return std::wstring(text.begin(), text.end());
}



//----------------------------------------------------------------------------------------------------------------------
// Of a text value in the server's one kind of JSON message. Empty if it isn't there
//
static std::string GetJsonText(std::string const& json, std::string const& key)
{
	std::string const start = "\"" + key + "\":\"";
	size_t const startIndex = json.find(start);
	if (startIndex == std::string::npos)
	{
		return "";
	}
	size_t const valueIndex = startIndex + start.size();
	size_t const endIndex = json.find('"', valueIndex);
	return endIndex == std::string::npos ? "" : json.substr(valueIndex, endIndex - valueIndex);
}



//----------------------------------------------------------------------------------------------------------------------
bool JoinServerClient::IsCode(std::string const& text)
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
JoinServerClient::JoinServerClient(std::string const& url)
	: m_url(url)
{
}



//----------------------------------------------------------------------------------------------------------------------
JoinServerClient::~JoinServerClient()
{
	Stop();
}



//----------------------------------------------------------------------------------------------------------------------
void JoinServerClient::StartHost()
{
	Stop();
	m_isHost = true;
	m_joinCode.clear();
	Start();
}



//----------------------------------------------------------------------------------------------------------------------
void JoinServerClient::StartJoin(std::string const& code)
{
	Stop();
	m_isHost = false;
	m_joinCode = code;
	Start();
}



//----------------------------------------------------------------------------------------------------------------------
void JoinServerClient::Start()
{
	m_isStopping = false;
	m_state = JoinServerState::Connecting;
	m_receiveThread = std::thread(&JoinServerClient::RunReceiving, this);
	m_sendThread = std::thread(&JoinServerClient::RunSending, this);
}



//----------------------------------------------------------------------------------------------------------------------
// Closing the handles ends whatever the threads are waiting for
//
void JoinServerClient::Stop()
{
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		m_isStopping = true;
		CloseHandles();
	}
	m_changed.notify_all();
	if (m_receiveThread.joinable())
	{
		m_receiveThread.join();
	}
	if (m_sendThread.joinable())
	{
		m_sendThread.join();
	}

	std::lock_guard<std::mutex> lock(m_mutex);
	m_state = JoinServerState::Off;
	m_code.clear();
	m_secret.clear();
	m_outgoing.clear();
	m_incoming.clear();
}



//----------------------------------------------------------------------------------------------------------------------
void JoinServerClient::Send(uint32_t friendNumber, void const* bytes, size_t numBytes)
{
	uint8_t const* firstByte = static_cast<uint8_t const*>(bytes);
	JoinServerMessage message;
	message.m_friendNumber = friendNumber;
	message.m_bytes.assign(firstByte, firstByte + numBytes);
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		if (m_isStopping || m_state == JoinServerState::Off || m_outgoing.size() >= s_maxWaiting)
		{
			return;
		}
		m_outgoing.push_back(std::move(message));
	}
	m_changed.notify_all();
}



//----------------------------------------------------------------------------------------------------------------------
bool JoinServerClient::PollMessage(JoinServerMessage& out_message)
{
	std::lock_guard<std::mutex> lock(m_mutex);
	if (m_incoming.empty())
	{
		return false;
	}
	out_message = std::move(m_incoming.front());
	m_incoming.pop_front();
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
JoinServerState JoinServerClient::GetState() const
{
	std::lock_guard<std::mutex> lock(m_mutex);
	return m_state;
}



//----------------------------------------------------------------------------------------------------------------------
std::string JoinServerClient::GetCode() const
{
	std::lock_guard<std::mutex> lock(m_mutex);
	return m_code;
}



//----------------------------------------------------------------------------------------------------------------------
std::string JoinServerClient::GetPath() const
{
	if (!m_isHost)
	{
		return "/join/" + m_joinCode;
	}
	std::lock_guard<std::mutex> lock(m_mutex);
	return m_secret.empty() ? "/host" : "/host?code=" + m_code + "&secret=" + m_secret;
}



//----------------------------------------------------------------------------------------------------------------------
// The mutex has to be locked
//
void JoinServerClient::CloseHandles()
{
	for (void** handle : { &m_webSocket, &m_request, &m_connection })
	{
		if (*handle != nullptr)
		{
			WinHttpCloseHandle(*handle);
			*handle = nullptr;
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
// A host connects again until it's stopped. A friend tries once.
//
void JoinServerClient::RunReceiving()
{
	HINTERNET const session = WinHttpOpen(L"JoinServerClient", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0);
	if (session != nullptr)
	{
		WinHttpSetTimeouts(session, s_timeoutMilliseconds, s_timeoutMilliseconds, s_timeoutMilliseconds, s_timeoutMilliseconds);
	}

	bool isTryingAgain = true;
	while (isTryingAgain)
	{
		if (session != nullptr)
		{
			Connect(session);
		}

		std::unique_lock<std::mutex> lock(m_mutex);
		CloseHandles();
		if (m_state != JoinServerState::WrongCode)
		{
			m_state = m_isHost ? JoinServerState::Connecting : JoinServerState::Failed;
		}
		if (m_isHost)
		{
			m_changed.wait_for(lock, s_timeBetweenTries, [this]() { return m_isStopping; });
		}
		isTryingAgain = m_isHost && !m_isStopping;
	}

	if (session != nullptr)
	{
		WinHttpCloseHandle(session);
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Returns when the connection is over, or when there never was one
//
void JoinServerClient::Connect(void* session)
{
	std::wstring const url = ToWide(m_url);
	std::array<wchar_t, 256> hostName = {};
	URL_COMPONENTS parts = {};
	parts.dwStructSize = sizeof(parts);
	parts.lpszHostName = hostName.data();
	parts.dwHostNameLength = static_cast<DWORD>(hostName.size());
	if (!WinHttpCrackUrl(url.c_str(), 0, 0, &parts))
	{
		return;
	}

	std::wstring const path = ToWide(GetPath());
	HINTERNET request = nullptr;
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		if (m_isStopping)
		{
			return;
		}
		m_connection = WinHttpConnect(session, hostName.data(), parts.nPort, 0);
		if (m_connection == nullptr)
		{
			return;
		}
		DWORD const flags = parts.nScheme == INTERNET_SCHEME_HTTPS ? WINHTTP_FLAG_SECURE : 0;
		m_request = WinHttpOpenRequest(m_connection, L"GET", path.c_str(), nullptr, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, flags);
		request = m_request;
	}
	if (request == nullptr
		|| !WinHttpSetOption(request, WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0)
		|| !WinHttpSendRequest(request, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0)
		|| !WinHttpReceiveResponse(request, nullptr))
	{
		return;
	}

	DWORD status = 0;
	DWORD statusSize = sizeof(status);
	WinHttpQueryHeaders(request, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &statusSize, WINHTTP_NO_HEADER_INDEX);
	HINTERNET webSocket = nullptr;
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		if (m_isStopping)
		{
			return;
		}
		if (status == s_notFound && !m_isHost)
		{
			m_state = JoinServerState::WrongCode;
		}
		if (status != s_switchingProtocols)
		{
			return;
		}
		m_webSocket = WinHttpWebSocketCompleteUpgrade(request, 0);
		webSocket = m_webSocket;
		if (webSocket == nullptr)
		{
			return;
		}
		DWORD noTimeout = 0; // Nothing arrives for hours while nobody joins
		WinHttpSetOption(webSocket, WINHTTP_OPTION_RECEIVE_TIMEOUT, &noTimeout, sizeof(noTimeout));
		m_state = JoinServerState::Connected;
	}
	m_changed.notify_all();
	ReceiveUntilClosed(webSocket);
}



//----------------------------------------------------------------------------------------------------------------------
void JoinServerClient::ReceiveUntilClosed(void* webSocket)
{
	std::vector<uint8_t> message;
	std::array<uint8_t, 4096> buffer = {};
	while (true)
	{
		DWORD numBytes = 0;
		WINHTTP_WEB_SOCKET_BUFFER_TYPE type = WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE;
		DWORD const error = WinHttpWebSocketReceive(webSocket, buffer.data(), static_cast<DWORD>(buffer.size()), &numBytes, &type);
		if (error != NO_ERROR || type == WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE)
		{
			return;
		}
		message.insert(message.end(), buffer.begin(), buffer.begin() + numBytes);
		if (message.size() > s_maxMessageBytes)
		{
			return;
		}

		if (type == WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE)
		{
			HandleText(std::string(message.begin(), message.end()));
			message.clear();
		}
		else if (type == WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE)
		{
			JoinServerMessage newMessage;
			size_t const headerSize = m_isHost ? sizeof(newMessage.m_friendNumber) : 0;
			if (message.size() > headerSize)
			{
				memcpy(&newMessage.m_friendNumber, message.data(), headerSize);
				newMessage.m_bytes.assign(message.begin() + headerSize, message.end());
				std::lock_guard<std::mutex> lock(m_mutex);
				if (m_incoming.size() < s_maxWaiting)
				{
					m_incoming.push_back(std::move(newMessage));
				}
			}
			message.clear();
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void JoinServerClient::HandleText(std::string const& text)
{
	std::string const code = GetJsonText(text, "code");
	std::string const secret = GetJsonText(text, "secret");
	if (m_isHost && IsCode(code) && !secret.empty())
	{
		std::lock_guard<std::mutex> lock(m_mutex);
		m_code = code;
		m_secret = secret;
	}
}



//----------------------------------------------------------------------------------------------------------------------
void JoinServerClient::RunSending()
{
	while (true)
	{
		std::vector<uint8_t> bytes;
		HINTERNET webSocket = nullptr;
		{
			std::unique_lock<std::mutex> lock(m_mutex);
			m_changed.wait(lock, [this]() { return m_isStopping || (m_webSocket != nullptr && !m_outgoing.empty()); });
			if (m_isStopping)
			{
				return;
			}
			JoinServerMessage const message = std::move(m_outgoing.front());
			m_outgoing.pop_front();
			if (m_isHost)
			{
				bytes.resize(sizeof(message.m_friendNumber));
				memcpy(bytes.data(), &message.m_friendNumber, sizeof(message.m_friendNumber));
			}
			bytes.insert(bytes.end(), message.m_bytes.begin(), message.m_bytes.end());
			webSocket = m_webSocket;
		}
		// If this fails, receiving fails too, and that thread takes care of it
		WinHttpWebSocketSend(webSocket, WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE, bytes.data(), static_cast<DWORD>(bytes.size()));
	}
}



#endif // NETWORK_USE_STEAM_SOCKETS
