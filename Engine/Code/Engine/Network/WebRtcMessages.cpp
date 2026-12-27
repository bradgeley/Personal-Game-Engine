// Bradley Christensen - 2022-2026
#include "WebRtcMessages.h"
#include "Engine/Network/NetworkTypes.h"
#include <algorithm>



//----------------------------------------------------------------------------------------------------------------------
static constexpr uint8_t s_goodbyeFirstByte = 255; // Same as in SteamSocketsTransport. NetworkSystem never starts a packet with it
static constexpr size_t s_goodbyeHeaderBytes = 2;



//----------------------------------------------------------------------------------------------------------------------
std::vector<std::vector<uint8_t>> WebRtcMessages::Split(std::vector<uint8_t> const& message)
{
	std::vector<std::vector<uint8_t>> parts;
	size_t start = 0;
	bool isLast = false;
	while (!isLast)
	{
		size_t const end = std::min(start + s_maxPartBytes - 1, message.size());
		isLast = end == message.size();
		std::vector<uint8_t> part;
		part.reserve(end - start + 1);
		part.push_back(isLast ? 1 : 0);
		part.insert(part.end(), message.begin() + start, message.begin() + end);
		parts.push_back(std::move(part));
		start = end;
	}
	return parts;
}



//----------------------------------------------------------------------------------------------------------------------
bool WebRtcMessages::AddPart(std::vector<uint8_t>& unfinishedMessage, std::vector<uint8_t> const& part, bool& out_isFinished)
{
	if (part.empty() || unfinishedMessage.size() + part.size() - 1 > s_maxNetMessageBytes + s_maxPartBytes)
	{
		return false;
	}
	unfinishedMessage.insert(unfinishedMessage.end(), part.begin() + 1, part.end());
	out_isFinished = part[0] != 0;
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
std::vector<uint8_t> WebRtcMessages::MakeGoodbye(NetDisconnectReason reason, std::string const& details)
{
	std::vector<uint8_t> message = { s_goodbyeFirstByte, static_cast<uint8_t>(reason) };
	message.insert(message.end(), details.begin(), details.end());
	return message;
}



//----------------------------------------------------------------------------------------------------------------------
bool WebRtcMessages::IsGoodbye(std::vector<uint8_t> const& message)
{
	return !message.empty() && message[0] == s_goodbyeFirstByte;
}



//----------------------------------------------------------------------------------------------------------------------
void WebRtcMessages::ReadGoodbye(std::vector<uint8_t> const& message, NetDisconnectReason& out_reason, std::string& out_details)
{
	out_reason = NetDisconnectReason::Unknown;
	out_details.clear();
	if (message.size() < s_goodbyeHeaderBytes)
	{
		return;
	}
	uint8_t const reasonIndex = message[1];
	if (reasonIndex < static_cast<uint8_t>(NetDisconnectReason::Count))
	{
		out_reason = static_cast<NetDisconnectReason>(reasonIndex);
	}
	out_details.assign(message.begin() + s_goodbyeHeaderBytes, message.end());
}
