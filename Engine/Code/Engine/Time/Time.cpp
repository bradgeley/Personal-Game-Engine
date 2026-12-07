// Bradley Christensen - 2022-2026
#include "Engine/Time/Time.h"
#include "Engine/Core/StringUtils.h"
#include <chrono>
#include <cstdio>
#include <ctime>



//-----------------------------------------------------------------------------------------------
double Time::GetCurrentTimeSeconds()
{
	static std::chrono::high_resolution_clock clock;
	static std::chrono::time_point initialTime = clock.now();
	std::chrono::time_point now = clock.now();
	std::chrono::duration<double> timePassed = now - initialTime;
	return timePassed.count();
}



//-----------------------------------------------------------------------------------------------
float Time::GetCurrentTimeSecondsF()
{
	return static_cast<float>(GetCurrentTimeSeconds());
}



//-----------------------------------------------------------------------------------------------
std::string Time::GetDisplayString(double seconds)
{
	if (seconds >= 3600 * 24 * 365)
	{
		return StringUtils::StringF("%.2f year", seconds / (3600 * 24 * 365));
	}
	if (seconds >= 3600 * 24)
	{
		return StringUtils::StringF("%.2f day", seconds / (3600 * 24));
	}
	if (seconds >= 3600)
	{
		return StringUtils::StringF("%.2f hr", seconds / 3600);
	}
	if (seconds >= 60)
	{
		return StringUtils::StringF("%.2f min", seconds / 60);
	}
	if (seconds >= 0.99)
	{
		return StringUtils::StringF("%.2f sec", seconds);
	}
	if (seconds >= 0.001)
	{
		return StringUtils::StringF("%.1f ms", seconds * 1000);
	}
	if (seconds >= 0.000'001)
	{
		return StringUtils::StringF("%.1f us", seconds * 1000000);
	}
	if (seconds >= 0.000'000'000)
	{
		return StringUtils::StringF("%.1f ns", seconds * 1000000000);
	}

	return StringUtils::StringF("%.2f sec", seconds);
}



//-----------------------------------------------------------------------------------------------
std::string Time::GetLocalTimeString()
{
	char buffer[16];
	GetLocalTimeString(buffer, sizeof(buffer));
	return buffer;
}



//-----------------------------------------------------------------------------------------------
void Time::GetLocalTimeString(char* outBuffer, size_t bufferSize)
{
	auto const now = std::chrono::system_clock::now();
	std::time_t const nowSeconds = std::chrono::system_clock::to_time_t(now);
	int const millis = (int) (std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count() % 1000);

	std::tm localTime = {};
	#if defined(_WIN32)
		localtime_s(&localTime, &nowSeconds);
	#else
		localtime_r(&nowSeconds, &localTime);
	#endif

	snprintf(outBuffer, bufferSize, "%02d:%02d:%02d.%03d", localTime.tm_hour, localTime.tm_min, localTime.tm_sec, millis);
}
