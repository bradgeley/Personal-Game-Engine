// Bradley Christensen - 2022-2026
#include "Timer.h"
#include "Clock.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Math/MathUtils.h"



//-----------------------------------------------------------------------------------------------------------------------
Timer::Timer(Clock* parentClock /*= nullptr*/, double durationSeconds /*= 0.0*/, bool looping /*= false*/) 
	: m_parentClock(parentClock), m_durationSeconds(durationSeconds), m_remainingSeconds(durationSeconds), m_looping(looping)
{
}



//-----------------------------------------------------------------------------------------------------------------------
Timer::Timer(double durationSeconds, bool looping)
	: m_parentClock(nullptr), m_durationSeconds(durationSeconds), m_remainingSeconds(durationSeconds), m_looping(looping)
{
}



//-----------------------------------------------------------------------------------------------------------------------
bool Timer::Set(Clock* parentClock, double durationSeconds, bool looping /*= false*/)
{
	ASSERT_OR_DIE(durationSeconds > 0.0, "Timer being set with 0 or negative duration.");

	if (durationSeconds <= 0.0)
	{
		return false;
	}

	m_looping = looping;
	m_parentClock = parentClock;
	m_durationSeconds = durationSeconds;
	m_remainingSeconds = m_durationSeconds;

	return true;
}



//-----------------------------------------------------------------------------------------------------------------------
bool Timer::Update() 
{
	ASSERT_OR_DIE(m_parentClock != nullptr, "Cannot update timer with a null parent clock.");

	// Completed timers are handled in Update(deltaSeconds): non-looping ones report completion once, looping ones (e.g.
	// after ForceComplete) keep going
	if (m_parentClock == nullptr || m_durationSeconds <= 0.0)
	{
		return false;
	}

	double deltaSeconds = m_parentClock->GetDeltaSeconds();
	return Update(deltaSeconds);
}



//-----------------------------------------------------------------------------------------------------------------------
bool Timer::Update(double deltaSeconds)
{
	if (!m_looping && m_remainingSeconds <= 0.0)
	{
		// Already completed, only report completion once
		return false;
	}

	m_remainingSeconds -= deltaSeconds;

	if (m_remainingSeconds <= 0.0)
	{
		if (m_looping)
		{
			m_remainingSeconds += m_durationSeconds;
			if (m_remainingSeconds <= 0.0)
			{
				// We += for more accuracy in 99% of cases, but if we overshot in a single frame (really slow frames or low duration timer), just reset to duration
				m_remainingSeconds = m_durationSeconds;
			}
		}
		else
		{
			m_remainingSeconds = 0.0;
		}
		return true;
	}

	return false;
}



//----------------------------------------------------------------------------------------------------------------------
int Timer::UpdateAndCount(double deltaSeconds)
{
	ASSERT_OR_DIE(m_durationSeconds >= 0.0, "Timer has invalid duration.");

	if (!m_looping && m_remainingSeconds <= 0.0)
	{
		// Already completed, only count the completion once
		return 0;
	}

	m_remainingSeconds -= deltaSeconds;

	if (m_looping)
	{
		if (m_remainingSeconds > 0.0)
		{
			return 0;
		}

		if (m_durationSeconds <= 0.0)
		{
			// Zero duration would divide by zero below. Elapse once per update, same as Update(deltaSeconds).
			m_remainingSeconds = 0.0;
			return 1;
		}

		double overshootAmount = -m_remainingSeconds;

		int numElapsed = static_cast<int>(overshootAmount / m_durationSeconds) + 1; // +1 because we know we elapsed at least once if we are in this branch

		m_remainingSeconds += numElapsed * m_durationSeconds; // add back the duration for each time we elapsed, to get the new remaining seconds

		if (m_remainingSeconds <= 0.0)
		{
			// Rounding: overshoot landed exactly on a multiple of the duration but the division came out just under it
			m_remainingSeconds += m_durationSeconds;
			++numElapsed;
		}

		return numElapsed;
	}
	else if (m_remainingSeconds <= 0.0)
	{
		m_remainingSeconds = 0.0;
		return 1;
	}

	return 0;
}



//----------------------------------------------------------------------------------------------------------------------
Clock* Timer::GetParentClock() const
{
	return m_parentClock;
}



//----------------------------------------------------------------------------------------------------------------------
double Timer::GetDurationSeconds() const
{
	return m_durationSeconds;
}



//----------------------------------------------------------------------------------------------------------------------
double Timer::GetRemainingSeconds() const
{
	return m_remainingSeconds;
}



//----------------------------------------------------------------------------------------------------------------------
double Timer::GetRemainingFraction() const
{
	if (m_durationSeconds <= 0.0)
	{
		return 1.0;
	}
	double remainingFraction = m_remainingSeconds / m_durationSeconds;
	return MathUtils::Clamp01(remainingFraction);
}



//----------------------------------------------------------------------------------------------------------------------
double Timer::GetElapsedFraction() const
{
	if (m_durationSeconds <= 0.0)
	{
		return 0.0;
	}
	double elapsedFraction = 1.0 - (m_remainingSeconds / m_durationSeconds);
	return MathUtils::Clamp01(elapsedFraction);
}




//----------------------------------------------------------------------------------------------------------------------
bool Timer::IsComplete() const
{
	return m_remainingSeconds <= 0.0;
}



//----------------------------------------------------------------------------------------------------------------------
void Timer::ForceComplete()
{
	m_remainingSeconds = 0.0;
}



//----------------------------------------------------------------------------------------------------------------------
void Timer::Serialize(BinaryArchive& archive)
{
	ASSERT_OR_DIE(m_parentClock == nullptr, "Timer::Serialize - The parent clock can't be saved.");
	archive.Serialize(m_durationSeconds, m_remainingSeconds, m_looping);
}
