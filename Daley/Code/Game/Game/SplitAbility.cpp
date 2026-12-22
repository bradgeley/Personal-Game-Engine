// Bradley Christensen - 2022-2026
#include "SplitAbility.h"
#include "CCollision.h"
#include "CDeath.h"
#include "CEnemy.h"
#include "CEntityName.h"
#include "CHealth.h"
#include "CMovement.h"
#include "CTags.h"
#include "EntityDef.h"
#include "SCEntityFactory.h"
#include "SCWorld.h"
#include "SGoal.h"
#include "SplitAbilityDef.h"
#include "WorldRaycast.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/ECS/SystemContext.h"



//----------------------------------------------------------------------------------------------------------------------
SplitAbility::SplitAbility(SplitAbilityDef const& def) : Ability(def)
{
}



//----------------------------------------------------------------------------------------------------------------------
// Remembers whether it has split instead of checking for the frame its owner died on, because abilities don't update while
// the game is paused
//
void SplitAbility::Update(SystemContext const& context, CAbility const&, Vec2 const& location, float)
{
	if (m_hasSplit)
	{
		return;
	}

	CHealth const* ownerHealth = context.GetComponentConst<CHealth>(m_owner);
	if (!ownerHealth || !ownerHealth->GetHealthReachedZero())
	{
		return;
	}

	m_hasSplit = true;
	Split(context, location);
}



//----------------------------------------------------------------------------------------------------------------------
void SplitAbility::Split(SystemContext const& context, Vec2 const& location) const
{
	SplitAbilityDef const& def = *static_cast<SplitAbilityDef const*>(m_abilityDef);

	// Read Dependencies
	SCWorld const& world = context.GetSingletonConst<SCWorld>();
	CCollision const* collision = context.GetComponentConst<CCollision>(m_owner);
	CDeath const* death = context.GetComponentConst<CDeath>(m_owner);
	CEnemy const* enemy = context.GetComponentConst<CEnemy>(m_owner);
	CEntityName const* entityName = context.GetComponentConst<CEntityName>(m_owner);
	CHealth const* health = context.GetComponentConst<CHealth>(m_owner);
	CMovement const* movement = context.GetComponentConst<CMovement>(m_owner);
	CTags const* tags = context.GetComponentConst<CTags>(m_owner);
	if (def.m_numSplits <= 0 || !collision || !death || !enemy || !entityName || !health || !movement || !tags)
	{
		return;
	}

	EntityDef const* entityDef = EntityDef::GetEntityDef(entityName->m_defName);
	if (!entityDef || !entityDef->m_health.has_value() || !entityDef->m_death.has_value())
	{
		return;
	}

	// Write Dependencies
	SCEntityFactory& factory = context.GetSingleton<SCEntityFactory>();

	float const oneOverNumSplits = 1.f / static_cast<float>(def.m_numSplits);

	SpawnInfo spawnInfo;
	spawnInfo.m_def = entityDef;
	spawnInfo.m_spawnScale = def.m_sizeMultiplier;
	spawnInfo.m_spawnHealthMultiplier = static_cast<float>(health->m_maxHealth * def.m_healthRatio / entityDef->m_health->m_maxHealth);
	spawnInfo.m_spawnSpeedMultiplier = movement->m_movementSpeedMultiplier;

	// Together the copies give as much exp, and do as much damage to the player, as the original
	float const normalExpReward = entityDef->m_death->m_expReward;
	spawnInfo.m_spawnExpMultiplier = (normalExpReward > 0.f) ? death->m_expReward * oneOverNumSplits / normalExpReward : 0.f;

	float const originalLeakDamage = SGoal::GetDamageToPlayer(*tags, enemy->m_rarity) * enemy->m_leakDamageMultiplier;
	float const normalLeakDamage = SGoal::GetDamageToPlayer(*tags, EnemyRarity::Normal);
	spawnInfo.m_leakDamageMultiplier = (normalLeakDamage > 0.f) ? originalLeakDamage * oneOverNumSplits / normalLeakDamage : 1.f;

	// Evenly spaced in a circle, starting diagonally so they don't line up with walls
	float const distance = collision->m_radius * def.m_spacing;
	float const degreesPerSplit = 360.f * oneOverNumSplits;
	for (int splitIndex = 0; splitIndex < def.m_numSplits; ++splitIndex)
	{
		float const angleDegrees = 45.f + degreesPerSplit * static_cast<float>(splitIndex);
		Vec2 const direction = Vec2::MakeFromUnitCircleDegrees(angleDegrees);
		spawnInfo.m_spawnPos = GetWalkableLocationNear(world, location, direction, distance);
		factory.m_entitiesToSpawn.push_back(spawnInfo); // SEntityFactory spawns them later this frame
	}
}



//----------------------------------------------------------------------------------------------------------------------
Ability* SplitAbility::DeepCopy() const
{
	return new SplitAbility(*this);
}



//----------------------------------------------------------------------------------------------------------------------
void SplitAbility::SerializeRuntimeState(BinaryArchive& archive)
{
	Ability::SerializeRuntimeState(archive);
	archive.Serialize(m_hasSplit);
}
