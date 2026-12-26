// Bradley Christensen - 2022-2026
#pragma once
#include <cstdint>
#include <string>
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
// One end of a connection between two computers. Never reused while the game runs.
//
typedef uint32_t NetConnectionID;
constexpr NetConnectionID s_invalidNetConnectionID = 0;



//----------------------------------------------------------------------------------------------------------------------
// A player's place in the session. The host is always 0, and a place is given to someone else once its player has left.
//
typedef uint8_t NetPlayerID;
constexpr NetPlayerID s_hostNetPlayerID = 0;
constexpr NetPlayerID s_invalidNetPlayerID = UINT8_MAX;



//----------------------------------------------------------------------------------------------------------------------
constexpr size_t s_maxNetMessageBytes = 512 * 1024; // Including the header



//----------------------------------------------------------------------------------------------------------------------
enum class NetDelivery : uint8_t
{
	Reliable,	// Always arrives, and in order with the other reliable messages. For things that happen once, like a death.
	Unreliable,	// Can get lost or arrive out of order
	Newest,		// Can get lost, and is dropped if a newer message of the same type is already here. For positions and inputs.
	Count
};



//----------------------------------------------------------------------------------------------------------------------
// These are sent to the other computer, so add new ones just before Count
//
enum class NetDisconnectReason : uint8_t
{
	Unknown,
	Left,				// A player quit
	HostLeft,			// The host quit, which ends the session for everyone
	Kicked,
	Refused,			// The host's game said no, such as to a wrong invite code
	SessionFull,
	VersionMismatch,
	TooManyJoining,
	BadMessage,			// The other side sent something that makes no sense
	JoinTimedOut,
	CouldNotConnect,	// Nobody answered at that address
	ConnectionLost,
	Count
};

char const* GetNetDisconnectReasonText(NetDisconnectReason reason);



//----------------------------------------------------------------------------------------------------------------------
struct NetConnectionStats
{
	float m_pingSeconds = 0.f; // There and back
	float m_packetLoss = 0.f; // 0 to 1
};
