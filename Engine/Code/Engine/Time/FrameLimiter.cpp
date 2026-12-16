// Bradley Christensen - 2022-2026
#include "Engine/Time/FrameLimiter.h"
#include "Engine/Time/Time.h"
#include <chrono>
#include <thread>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include "Windows.h"
#include <timeapi.h>
#pragma comment(lib, "winmm.lib")
#endif



//----------------------------------------------------------------------------------------------------------------------
constexpr double SPIN_SECONDS = 0.002; // SleepThenSpin: a 1 ms sleep can take almost 2 ms



//----------------------------------------------------------------------------------------------------------------------
char const* GetFrameLimiterModeName(FrameLimiterMode mode)
{
	switch (mode)
	{
		case FrameLimiterMode::Timer:			return "Timer";
		case FrameLimiterMode::Timer1ms:		return "Timer1ms";
		case FrameLimiterMode::SleepThenSpin:	return "SleepThenSpin";
		case FrameLimiterMode::Spin:			return "Spin";
		default:								return "Unknown";
	}
}



//----------------------------------------------------------------------------------------------------------------------
static void SpinUntil(double time)
{
	while (Time::GetCurrentTimeSeconds() < time)
	{
		#if defined(_WIN32)
			YieldProcessor();
		#endif
	}
}



//----------------------------------------------------------------------------------------------------------------------
FrameLimiter::FrameLimiter()
{
	#if defined(_WIN32)
		// A normal sleep can only wake on Windows' 15.6 ms ticks. Null before Windows 10 1803, which falls back to that.
		m_timerHandle = ::CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
	#endif
}



//----------------------------------------------------------------------------------------------------------------------
FrameLimiter::~FrameLimiter()
{
	SetUses1msTicks(false);

	#if defined(_WIN32)
		if (m_timerHandle)
		{
			::CloseHandle(m_timerHandle);
		}
	#endif
}



//----------------------------------------------------------------------------------------------------------------------
void FrameLimiter::WaitForNextFrame(int maxFPS, FrameLimiterMode mode)
{
	SetUses1msTicks(mode == FrameLimiterMode::Timer1ms || mode == FrameLimiterMode::SleepThenSpin);

	#if defined(__EMSCRIPTEN__)
		// The browser paces frames (requestAnimationFrame), and blocking its main thread would only stall the page
		return;
	#endif

	if (maxFPS <= 0)
	{
		return;
	}

	// From when this frame was due, not when it finished, so waking up a bit late doesn't add up
	m_nextFrameTime += 1.0 / (double) maxFPS;

	double now = Time::GetCurrentTimeSeconds();
	if (m_nextFrameTime <= now)
	{
		m_nextFrameTime = now; // Running late: start over from here, rather than rushing the next frames to catch up
		return;
	}

	switch (mode)
	{
		case FrameLimiterMode::SleepThenSpin:
		{
			while (m_nextFrameTime - Time::GetCurrentTimeSeconds() > SPIN_SECONDS)
			{
				std::this_thread::sleep_for(std::chrono::milliseconds(1));
			}
			SpinUntil(m_nextFrameTime);
			break;
		}
		case FrameLimiterMode::Spin:
		{
			SpinUntil(m_nextFrameTime);
			break;
		}
		default:
		{
			WaitOnTimer(m_nextFrameTime - now);
			break;
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void FrameLimiter::SetUses1msTicks(bool uses1msTicks)
{
	if (m_uses1msTicks == uses1msTicks)
	{
		return;
	}
	m_uses1msTicks = uses1msTicks;

	#if defined(_WIN32)
		if (uses1msTicks)
		{
			::timeBeginPeriod(1);
		}
		else
		{
			::timeEndPeriod(1);
		}
	#endif
}



//----------------------------------------------------------------------------------------------------------------------
void FrameLimiter::WaitOnTimer(double seconds)
{
	#if defined(_WIN32)
		if (m_timerHandle)
		{
			LARGE_INTEGER dueTime = {};
			dueTime.QuadPart = -(LONGLONG) (seconds * 10'000'000.0); // 100 ns units, negative means from now
			if (::SetWaitableTimer(m_timerHandle, &dueTime, 0, nullptr, nullptr, FALSE))
			{
				::WaitForSingleObject(m_timerHandle, INFINITE);
				return;
			}
		}
	#endif

	std::this_thread::sleep_for(std::chrono::duration<double>(seconds));
}
