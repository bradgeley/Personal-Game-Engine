// Bradley Christensen - 2022-2026
#pragma once
#include <string>



//----------------------------------------------------------------------------------------------------------------------
// Time
//
// Common time related functions
//
namespace Time
{
	double GetCurrentTimeSeconds();
	float GetCurrentTimeSecondsF();
	std::string GetDisplayString(double seconds);

	// Wall clock local time of day, "HH:MM:SS.mmm"
	std::string GetLocalTimeString();
	void GetLocalTimeString(char* outBuffer, size_t bufferSize); // Non-allocating, needs 13+ chars
}