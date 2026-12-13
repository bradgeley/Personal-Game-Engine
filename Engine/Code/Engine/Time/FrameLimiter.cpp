// Bradley Christensen - 2022-2026
#include "Engine/Time/FrameLimiter.h"
#include "Engine/Time/Time.h"
#include <chrono>
#include <thread>

#if defined(_WIN32)
#define WIN32_LEAN_AND_MEAN
#include "Windows.h"
#endif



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
	#if defined(_WIN32)
		if (m_timerHandle)
		{
			::CloseHandle(m_timerHandle);
		}
	#endif
}



//----------------------------------------------------------------------------------------------------------------------
void FrameLimiter::WaitForNextFrame(int maxFPS)
{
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
	WaitSeconds(m_nextFrameTime - now);
}



//----------------------------------------------------------------------------------------------------------------------
void FrameLimiter::WaitSeconds(double seconds)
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
