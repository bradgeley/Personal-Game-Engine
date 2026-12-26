// Bradley Christensen - 2022-2026
#include "NetworkTypes.h"



//----------------------------------------------------------------------------------------------------------------------
char const* GetNetDisconnectReasonText(NetDisconnectReason reason)
{
	switch (reason)
	{
		case NetDisconnectReason::Left:				return "Left the game";
		case NetDisconnectReason::HostLeft:			return "The host left the game";
		case NetDisconnectReason::Kicked:			return "Removed by the host";
		case NetDisconnectReason::Refused:			return "The host refused the connection";
		case NetDisconnectReason::SessionFull:		return "The game is full";
		case NetDisconnectReason::VersionMismatch:	return "The host has a different version of the game";
		case NetDisconnectReason::TooManyJoining:	return "Too many people are joining at once";
		case NetDisconnectReason::BadMessage:		return "Received a message that makes no sense";
		case NetDisconnectReason::JoinTimedOut:		return "Joining took too long";
		case NetDisconnectReason::CouldNotConnect:	return "Couldn't reach the host";
		case NetDisconnectReason::ConnectionLost:	return "Lost the connection";
		default:									return "Disconnected";
	}
}
