// Bradley Christensen - 2022-2026
#include "SGoal.h"
#include "CHealth.h"
#include "CommonNames.h"
#include "CTags.h"
#include "CTransform.h"
#include "SCDebug.h"
#include "SCEntityFactory.h"
#include "SCRunData.h"
#include "SCWorld.h"
#include "Engine/ECS/SystemContext.h"



//----------------------------------------------------------------------------------------------------------------------
void SGoal::Startup()
{
	AddReadDependencies<CHealth, CTags, CTransform, SCDebug, SCWorld>();
	AddWriteDependencies<SCEntityFactory, SCRunData>();

	m_runWhilePaused = false;
}



//----------------------------------------------------------------------------------------------------------------------
void SGoal::Run(SystemContext const& context) const
{
	// Read Dependencies
	auto const& tagsStorage = context.GetArrayStorageConst<CTags>();
	auto const& transStorage =context.GetArrayStorageConst<CTransform>();
	auto const& world = context.GetSingletonConst<SCWorld>();
	auto const& scDebug = context.GetSingletonConst<SCDebug>();

	// Write Dependencies
	SCEntityFactory& entityFactory = context.GetSingleton<SCEntityFactory>();
	SCRunData& scRunData = context.GetSingleton<SCRunData>();
	RunData& runData = *scRunData.m_data;

	for (auto it = context.Iterate<CTransform, CTags>(); it.IsValid(); ++it)
	{
		CTags const& tags = tagsStorage[it];

		if (!tags.HasTag(CommonNames::Enemy))
		{
			continue;
		}

		// Corpses can slide into the goal after dying; they shouldn't hurt the player
		CHealth const* health = context.GetComponentConst<CHealth>(it.GetEntityID());
		if (health && health->GetHealthReachedZero())
		{
			continue;
		}

		CTransform const& transform = transStorage[it];

		if (world.IsLocationInGoal(transform.m_pos))
		{
			entityFactory.m_entitiesToDestroy.push_back(it.GetEntityID());

			if (!scDebug.m_godMode)
			{
				float damage = GetDamageToPlayerByTags(tags);
				runData.ApplyPlayerDamage(damage);
			}
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
float SGoal::GetDamageToPlayerByTags(CTags const& tags)
{
	float damage = 0.f;
	if (tags.HasTag(CommonNames::Small))
	{
		damage += 1.f;
	}
	else if (tags.HasTag(CommonNames::Medium))
	{
		damage += 3.f;
	}
	else if (tags.HasTag(CommonNames::Large))
	{
		damage += 9.f;
	}
	else if (tags.HasTag(CommonNames::Boss))
	{
		damage += 80.f;
	}
	if (tags.HasTag(CommonNames::Magic))
	{
		damage *= 2.f;
	}
	else if (tags.HasTag(CommonNames::Rare))
	{
		damage *= 5.f;
	}
	return damage;
}
