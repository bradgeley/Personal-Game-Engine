// Bradley Christensen - 2022-2026
#pragma once



//----------------------------------------------------------------------------------------------------------------------
// Network
//
#if defined(_WIN32) && __has_include(<steam/steamnetworkingsockets.h>) && __has_include(<rtc/rtc.hpp>) // Needs BuildScripts/InstallNetworking.ps1
	#define NETWORK_USE_STEAM_SOCKETS
#endif
