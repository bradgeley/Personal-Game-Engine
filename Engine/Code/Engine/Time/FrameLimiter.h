// Bradley Christensen - 2022-2026
#pragma once
#include <cstdint>



//----------------------------------------------------------------------------------------------------------------------
// How to wait for the next frame. Swap between them with the SetFrameLimiterMode console command.
//
enum class FrameLimiterMode : uint8_t
{
	Timer,			// High-resolution timer. Windows sometimes fires it several ms late.
	Timer1ms,		// Same, but also asks Windows for 1 ms ticks, which keeps the timer on time
	SleepThenSpin,	// 1 ms sleeps, then spins for the last 2 ms. More exact, but costs some CPU every frame
	Spin,			// Never sleeps. The most exact, but keeps a whole CPU core busy
	Count
};

char const* GetFrameLimiterModeName(FrameLimiterMode mode);



//----------------------------------------------------------------------------------------------------------------------
// Frame Limiter
//
// Caps the frame rate by waiting until the next frame is due. Call once per frame.
//
class FrameLimiter
{
public:

	FrameLimiter();
	FrameLimiter(FrameLimiter const& copy) = delete;
	~FrameLimiter();

	void WaitForNextFrame(int maxFPS, FrameLimiterMode mode = FrameLimiterMode::Timer1ms); // maxFPS of 0 or less means no cap

private:

	void WaitOnTimer(double seconds);
	void SetUses1msTicks(bool uses1msTicks);

private:

	void* m_timerHandle = nullptr; // HANDLE
	bool m_uses1msTicks = false;
	double m_nextFrameTime = 0.0;
};
