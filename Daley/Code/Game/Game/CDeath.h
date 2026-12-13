// Bradley Christensen - 2022-2026
#pragma once
#include "CommonNames.h"
#include "Engine/Core/Name.h"
#include <cstdint>

class BinaryArchive;



//----------------------------------------------------------------------------------------------------------------------
enum class DeathTags : uint8_t
{
	IsDead						= 1 << 0,
	DiedThisFrame				= 1 << 1,
};



//----------------------------------------------------------------------------------------------------------------------
struct CDeath
{
public:

    CDeath() = default;
	explicit CDeath(void const* xmlElement);

	bool GetIsDead() const;
	bool GetDiedThisFrame() const;

	void SetIsDead(bool isDead);
	void SetDiedThisFrame(bool diedThisFrame);

    void Serialize(BinaryArchive& archive);

public:

	uint8_t m_deathFlags			= 0;
	float m_timeOfDeathSeconds		= -1.f; // SCTime's time, -1 if still alive
	Name m_deathAnimationName		= CommonNames::Death;
	float m_corpseDurationSeconds	= 1.f; // -1 is infinite, 0 is no corpse
	float m_goldReward				= 0.f;
	float m_expReward				= 0.f;
};
