// Bradley Christensen - 2022-2025
#include "SHealth.h"
#include "Engine/ECS/SystemContext.h"
#include "CHealth.h"
#include "Engine/Math/MathUtils.h"



//----------------------------------------------------------------------------------------------------------------------
void SHealth::Startup()
{
	AddWriteDependencies<CHealth>();
}



//----------------------------------------------------------------------------------------------------------------------
void SHealth::Run(SystemContext const& context) const
{
	auto& healthStorage = context.GetArrayStorage<CHealth>();

	for (auto it = context.Iterate<CHealth>(); it.IsValid(); ++it)
	{
		CHealth& health = healthStorage[it];

		if (health.m_currentHealth <= 0.f)
		{
			// Pre-regen death check, read by Death system
			health.SetHealthReachedZero(true);
		}

		if (!health.GetRegenSuppressed())
		{
			health.m_currentHealth += health.m_healthRegen * context.m_deltaSeconds;
		}

		health.m_currentHealth = MathUtils::Clamp(health.m_currentHealth, 0.f, health.m_maxHealth);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SHealth::Shutdown() const
{

}
