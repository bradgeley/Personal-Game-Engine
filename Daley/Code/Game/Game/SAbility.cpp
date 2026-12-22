// Bradley Christensen - 2022-2026
#include "SAbility.h"
#include "Ability.h"
#include "CAbility.h"
#include "CHealth.h"
#include "CPlaceable.h"
#include "CTime.h"
#include "CTransform.h"
#include "Engine/ECS/SystemContext.h"



//----------------------------------------------------------------------------------------------------------------------
void SAbility::Startup()
{
	AddWriteAllDependencies(); // Abilities spawn things

	m_runWhilePaused = true;
}



//----------------------------------------------------------------------------------------------------------------------
void SAbility::Shutdown() const
{
}



//----------------------------------------------------------------------------------------------------------------------
void SAbility::Run(SystemContext const& context) const
{
	// Read Dependencies
	auto& transStorage = context.GetArrayStorageConst<CTransform>();

	// Write Dependencies
	auto& abilityStorage = context.GetMapStorage<CAbility>();
	auto& healthStorage = context.GetArrayStorage<CHealth>();
	auto& timeStorage = context.GetArrayStorage<CTime>();
	// Spawning, anything else that abilities use

	// Only auras set these flags, and they only update when time moves. While paused, keep last frame's state so the
	// effects still show, instead of clearing them with nothing to set them again.
	bool abilitiesUpdateThisFrame = context.m_deltaSeconds > 0.f;
	if (abilitiesUpdateThisFrame)
	{
		for (auto it = context.Iterate<CHealth>(); it.IsValid(); ++it)
		{
			CHealth& health = healthStorage[it];
			health.SetIsProtectedThisFrame(false);
			health.SetIsSuppressingBurnThisFrame(false);
			health.SetIsSuppressingPoisonThisFrame(false);
			health.m_physicalThisFrame = 0.f;
			health.m_poisonThisFrame = 0.f;
			health.m_burnThisFrame = 0.f;
		}

		for (auto it = context.Iterate<CTime>(); it.IsValid(); ++it)
		{
			CTime& time = timeStorage[it];
			time.SetIsHastedThisFrame(false);
			time.SetIsSlowedThisFrame(false);
			time.SetIsSlowImmuneThisFrame(false);
		}
	}

	for (auto it = context.Iterate<CAbility, CTime, CTransform>(); it.IsValid(); ++it)
	{
		CAbility& ability = abilityStorage[it];
		CTime const& time = timeStorage[it];
		CTransform const& transform = transStorage[it];

		if (ability.m_needsAttributeRebuild)
		{
			ability.RebuildAttributes(context, it.GetEntityID());
		}

		if (!abilitiesUpdateThisFrame)
		{
			continue;
		}

		CPlaceable const* placeable = context.GetComponentConst<CPlaceable>(it.GetEntityID()); // Enemies don't have one
		if (placeable && placeable->m_isGhost)
		{
			continue;
		}

		float timeDilation = time.m_clock.GetTimeDilationF();

		for (Ability* abilityInstance : ability.m_abilities)
		{
			if (abilityInstance->IsSleeping())
			{
				continue; // Nothing it could target from where it is, see Ability::SleepUntilRangeChanges
			}
			abilityInstance->Update(context, ability, transform.m_pos, timeDilation);
		}
	}
}
