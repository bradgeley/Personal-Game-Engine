// Bradley Christensen - 2022-2026
#pragma once
#include "Game/Framework/EngineBuildPreferences.h"



#if defined(NETWORK_USE_STEAM_SOCKETS)



#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
struct JoinServerMessage
{
	uint32_t m_friendNumber = 0; // Host only. Who it's from or for, as the server counts them
	std::vector<uint8_t> m_bytes;
};



//----------------------------------------------------------------------------------------------------------------------
enum class JoinServerState : uint8_t
{
	Off,
	Connecting,
	Connected,
	WrongCode,	// Friend only. Nobody hosts with it
	Failed		// Friend only. A host keeps trying
};



//----------------------------------------------------------------------------------------------------------------------
// Join Server Client
//
// Talks to the server that introduces a friend's game to the host's, over a WebSocket. Klein/JoinServer has one, and says what the
// messages look like. A host gets a short code from it, and keeps that code after losing the connection for a moment.
//
// The network part runs on two threads of its own, so nothing here waits for it except Stop, for a moment. Send can be called from any
// thread.
//
class JoinServerClient
{
public:

	explicit JoinServerClient(std::string const& url); // "https://klein-join.example.workers.dev"
	JoinServerClient(JoinServerClient const&) = delete;
	~JoinServerClient();

	void StartHost();
	void StartJoin(std::string const& code);
	void Stop();

	void Send(uint32_t friendNumber, void const* bytes, size_t numBytes); // Waits its turn until it's connected
	bool PollMessage(JoinServerMessage& out_message); // False when there are none left

	JoinServerState GetState() const;
	std::string GetCode() const; // Host only. Empty until the server gave one

	static bool IsCode(std::string const& text); // It could be one, in capitals or not

private:

	void Start();
	void RunReceiving();
	void RunSending();
	void Connect(void* session);
	void ReceiveUntilClosed(void* webSocket);
	void HandleText(std::string const& text);
	void CloseHandles();
	std::string GetPath() const;

private:

	std::string const m_url;
	bool m_isHost = false; // These two don't change while the threads run
	std::string m_joinCode;
	std::thread m_receiveThread;
	std::thread m_sendThread;

	// Everything below is shared between the threads
	mutable std::mutex m_mutex;
	std::condition_variable m_changed;
	bool m_isStopping = false;
	JoinServerState m_state = JoinServerState::Off;
	std::string m_code;
	std::string m_secret; // Gets the host the same code again
	void* m_connection = nullptr; // WinHTTP handles
	void* m_request = nullptr;
	void* m_webSocket = nullptr;
	std::deque<JoinServerMessage> m_outgoing;
	std::deque<JoinServerMessage> m_incoming;
};



#endif // NETWORK_USE_STEAM_SOCKETS
