// Bradley Christensen - 2022-2026
#pragma once
#include <cstdint>
#include <string>
#include <vector>



enum class NetDisconnectReason : uint8_t;



//----------------------------------------------------------------------------------------------------------------------
// What a game in a browser (BrowserTransport) and its host (WebRtcHost) agree on.
//
// Through the join server: "WRTC" and then the SDP. An offer from the friend, and an answer from the host.
//
// Then there are 2 data channels, which both sides know the numbers of. Messages on the reliable one are cut in parts, since browsers
// limit how much can be sent at once. A part starts with a byte that is 1 for the last one and 0 for the others.
//
namespace WebRtcMessages
{
	constexpr uint16_t s_reliableChannel = 0;
	constexpr uint16_t s_unreliableChannel = 1;
	constexpr size_t s_maxPartBytes = 64 * 1024; // Every browser can take this much at once
	constexpr size_t s_maxUnreliableWaiting = 64 * 1024; // With more than this still to be sent, a new unreliable message is dropped instead of arriving late
	constexpr char const* s_signalStart = "WRTC";
	constexpr char const* s_stunServers[] = { "stun:stun.cloudflare.com:3478", "stun:stun.l.google.com:19302" }; // BrowserTransport has them in its JavaScript

	std::vector<std::vector<uint8_t>> Split(std::vector<uint8_t> const& message);
	bool AddPart(std::vector<uint8_t>& unfinishedMessage, std::vector<uint8_t> const& part, bool& out_isFinished); // False if the other side sent nonsense

	// The last message before disconnecting on purpose, which says why
	std::vector<uint8_t> MakeGoodbye(NetDisconnectReason reason, std::string const& details);
	bool IsGoodbye(std::vector<uint8_t> const& message);
	void ReadGoodbye(std::vector<uint8_t> const& message, NetDisconnectReason& out_reason, std::string& out_details);
}
