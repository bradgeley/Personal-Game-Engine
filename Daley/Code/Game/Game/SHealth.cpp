// Bradley Christensen - 2022-2026
#include "SHealth.h"
#include "CHealth.h"
#include "GameCommon.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/ECS/SystemContext.h"
#include <thread>



//----------------------------------------------------------------------------------------------------------------------
void SHealth::Startup()
{
	AddWriteDependencies<CHealth>();

	m_runWhilePaused = false;
	m_systemSplittingNumJobs = std::thread::hardware_concurrency() - 1;
}



//----------------------------------------------------------------------------------------------------------------------
void SHealth::Run(SystemContext const& context) const
{
	// Write Dependencies
	auto& healthStorage = context.GetArrayStorage<CHealth>();

	for (auto it = context.Iterate<CHealth>(); it.IsValid(); ++it)
	{
		CHealth& health = healthStorage[it];

		if (health.GetHealthReachedZero())
		{
			// Been dead
			continue;
		}

		// Immunity
		if (health.m_immunityDurationLeft > 0.f)
		{
			health.m_immunityDurationLeft = MathUtils::Max(health.m_immunityDurationLeft - context.m_deltaSeconds, 0.f);
		}

		// Calculate vulnerability multi
		health.m_physTakenMultiplier = 1.f + (MathUtils::PowF(health.m_currentVulnerability, StaticGameSettings::s_vulnerabilityExponent) / 100.f);

		// Regen/Poison
		float regenAmount = health.GetRegenSuppressed() ? 0.f : health.m_healthRegen;
		float poisonAmount = health.m_currentPoison;
		float healthPerSecond = regenAmount - poisonAmount;

		health.m_currentHealth += healthPerSecond * context.m_deltaSeconds;
		health.m_poisonThisFrame += poisonAmount * context.m_deltaSeconds;

		// Burn
		if (health.m_currentBurn > 0.f)
		{
			float decayFactor = MathUtils::ExpF(-StaticGameSettings::s_burnDecayK * context.m_deltaSeconds);
			float oldBurn = health.m_currentBurn;
			float newBurn = oldBurn * decayFactor;
			float damageTakenFromBurn = (oldBurn * StaticGameSettings::s_oneOverBurnDecayK) * (1.f - decayFactor);
			health.m_currentHealth -= damageTakenFromBurn;
			health.m_currentBurn = newBurn;
			health.m_burnThisFrame += damageTakenFromBurn;
		}

		if (health.m_currentHealth <= 0.0)
		{
			health.SetHealthReachedZero(true);
		}

		health.m_currentHealth = MathUtils::Clamp(health.m_currentHealth, 0.0, health.m_maxHealth);
	}
}
