// Bradley Christensen - 2022-2026
#pragma once
#include <cstdint>

class BinaryArchive;



//----------------------------------------------------------------------------------------------------------------------
// A clock but simpler, smaller, and with no hierarchy or internal data ptr
//
class IndependentClock
{
	friend struct ClockInternalData;

public:

	IndependentClock();

	void Update();
	void Update(double deltaSeconds);

	double GetDeltaSeconds() const;
	float GetDeltaSecondsF() const;

	double GetCurrentTimeSeconds() const;
	float GetCurrentTimeSecondsF() const;

	double GetTimeDilation() const;
	float GetTimeDilationF() const;

	void SetTimeDilation(double timeDilation);

	void Serialize(BinaryArchive& archive); // Not the real time of the last update, so only for clocks that get passed their delta seconds

protected:

	double m_deltaSeconds = 0.0;
	double m_currentTimeSeconds = 0.0;
	double m_timeDilation = 1.0;

private:

	uint64_t m_lastUpdatedTimeNano = 0;
};

