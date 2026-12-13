// Bradley Christensen - 2022-2026
#pragma once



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

	void WaitForNextFrame(int maxFPS); // 0 or less means no cap

private:

	void WaitSeconds(double seconds);

private:

	void* m_timerHandle = nullptr; // HANDLE
	double m_nextFrameTime = 0.0;
};
