// Bradley Christensen - 2022-2026
#include "SGoal.h"
#include "CEnemy.h"
#include "CHealth.h"
#include "CommonNames.h"
#include "CTags.h"
#include "SCCollision.h"
#include "SCEntityFactory.h"
#include "SCRunData.h"
#include "SCWorld.h"
#include "Engine/ECS/SystemContext.h"



//----------------------------------------------------------------------------------------------------------------------
void SGoal::Startup()
{
	AddReadDependencies<CEnemy, CHealth, CTags, SCCollision, SCWorld>();
	AddWriteDependencies<SCEntityFactory, SCRunData>();

	m_runWhilePaused = false;
}



//----------------------------------------------------------------------------------------------------------------------
void SGoal::Run(SystemContext const& context) const
{
	// Read Dependencies
	auto const& world = context.GetSingletonConst<SCWorld>();
	auto const& scCollision = context.GetSingletonConst<SCCollision>();

	// Write Dependencies
	SCEntityFactory& entityFactory = context.GetSingleton<SCEntityFactory>();
	RunData& runData = *context.GetSingleton<SCRunData>().m_data;
	bool godMode = runData.m_godMode;

	// Only enemies standing on a goal tile can reach the goal, and SCollisionHash already bucketed every live enemy
	// by tile this frame, so there's no need to look at every entity (most are towers)
	for (IntVec2 const& goalCoords : world.m_cachedGoalTiles)
	{
		int tileIndex = world.m_tiles.GetIndexForCoords(goalCoords);
		scCollision.ForEachEnemyInTile(tileIndex, [&](EntityID enemy)
		{
			HandleEnemyInGoal(context, enemy, godMode, entityFactory, runData);
			return true;
		});
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SGoal::HandleEnemyInGoal(SystemContext const& context, EntityID enemy, bool godMode, SCEntityFactory& entityFactory, RunData& runData)
{
	CEnemy const* enemyComp = context.GetComponentConst<CEnemy>(enemy);
	CTags const* tags = context.GetComponentConst<CTags>(enemy);
	if (!enemyComp || !tags)
	{
		return;
	}

	// Corpses can slide into the goal after dying; they shouldn't hurt the player
	CHealth const* health = context.GetComponentConst<CHealth>(enemy);
	if (health && health->GetHealthReachedZero())
	{
		return;
	}

	entityFactory.m_entitiesToDestroy.push_back(enemy);

	if (!godMode)
	{
		float damage = GetDamageToPlayer(*tags, enemyComp->m_rarity) * enemyComp->m_leakDamageMultiplier;
		runData.ApplyPlayerDamage(damage);
	}
}



//----------------------------------------------------------------------------------------------------------------------
float SGoal::GetDamageToPlayer(CTags const& tags, EnemyRarity rarity)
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
	else if (rarity == EnemyRarity::Boss)
	{
		damage += 80.f;
	}
	if (rarity == EnemyRarity::Magic)
	{
		damage *= 2.f;
	}
	else if (rarity == EnemyRarity::Rare)
	{
		damage *= 5.f;
	}
	return damage;
}
