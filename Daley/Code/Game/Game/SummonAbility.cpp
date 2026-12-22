// Bradley Christensen - 2022-2026
#include "SummonAbility.h"
#include "CCollision.h"
#include "CEnemy.h"
#include "CEntityName.h"
#include "CHealth.h"
#include "CMovement.h"
#include "CommonNames.h"
#include "EntityDef.h"
#include "SCEntityFactory.h"
#include "SCRandomNumberGenerator.h"
#include "SCWorld.h"
#include "SummonAbilityDef.h"
#include "WorldRaycast.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/Math/RandomNumberGenerator.h"



//----------------------------------------------------------------------------------------------------------------------
static float GetHealthMultiplierForRarity(EnemyRarity rarity)
{
	switch (rarity)
	{
		case EnemyRarity::Magic:	return StaticGameSettings::s_magicEnemyHealthMultiplier;
		case EnemyRarity::Rare:		return StaticGameSettings::s_rareEnemyHealthMultiplier;
		default:					return 1.f;
	}
}



//----------------------------------------------------------------------------------------------------------------------
static float GetSpeedMultiplierForRarity(EnemyRarity rarity)
{
	switch (rarity)
	{
		case EnemyRarity::Magic:	return StaticGameSettings::s_magicEnemySpeedMultiplier;
		case EnemyRarity::Rare:		return StaticGameSettings::s_rareEnemySpeedMultiplier;
		default:					return 1.f;
	}
}



//----------------------------------------------------------------------------------------------------------------------
SummonAbility::SummonAbility(SummonAbilityDef const& def) : Ability(def)
{
	m_cooldownComp = def.m_cooldownDef;
}



//----------------------------------------------------------------------------------------------------------------------
void SummonAbility::Update(SystemContext const& context, CAbility const& ability, Vec2 const& location, float timeDilation)
{
	CHealth const* ownerHealth = context.GetComponentConst<CHealth>(m_owner);
	if (!ownerHealth || ownerHealth->GetHealthReachedZero())
	{
		return;
	}

	m_cooldownComp.m_accumulatedTime += context.m_deltaSeconds * timeDilation;

	float const secondsPerSummon = MathUtils::Max(m_cooldownComp.GetCooldown(ability), StaticGameSettings::s_minTowerAttackCooldown);
	while (m_cooldownComp.m_accumulatedTime >= secondsPerSummon)
	{
		m_cooldownComp.m_accumulatedTime -= secondsPerSummon;
		Summon(context, location);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SummonAbility::Summon(SystemContext const& context, Vec2 const& location) const
{
	SummonAbilityDef const& def = *static_cast<SummonAbilityDef const*>(m_abilityDef);

	// Read Dependencies
	SCWorld const& world = context.GetSingletonConst<SCWorld>();
	CCollision const* collision = context.GetComponentConst<CCollision>(m_owner);
	CEnemy const* enemy = context.GetComponentConst<CEnemy>(m_owner);
	CEntityName const* entityName = context.GetComponentConst<CEntityName>(m_owner);
	CHealth const* health = context.GetComponentConst<CHealth>(m_owner);
	CMovement const* movement = context.GetComponentConst<CMovement>(m_owner);
	if (!collision || !enemy || !enemy->m_family.IsValid() || !entityName || !health || !movement)
	{
		return;
	}

	EntityDef const* ownerDef = EntityDef::GetEntityDef(entityName->m_defName);
	if (!ownerDef || !ownerDef->m_health.has_value())
	{
		return;
	}

	std::vector<Name> smallEnemyNames;
	EntityDef::GetAllEntityDefsWithTags({ CommonNames::Small, enemy->m_family }, smallEnemyNames);
	if (smallEnemyNames.empty())
	{
		return;
	}

	// Write Dependencies
	SCEntityFactory& factory = context.GetSingleton<SCEntityFactory>();
	RandomNumberGenerator& rng = *context.GetSingleton<SCRandomNumberGenerator>().GetRNG();

	SpawnInfo spawnInfo;
	spawnInfo.m_def = EntityDef::GetEntityDef(smallEnemyNames[0]);

	// Scaled like the owner (its wave, and affixes like Bulky), but without the owner's rarity bonus
	spawnInfo.m_spawnHealthMultiplier = static_cast<float>(health->m_maxHealth / ownerDef->m_health->m_maxHealth) / GetHealthMultiplierForRarity(enemy->m_rarity);
	spawnInfo.m_spawnSpeedMultiplier = movement->m_movementSpeedMultiplier / GetSpeedMultiplierForRarity(enemy->m_rarity);

	spawnInfo.m_spawnExpMultiplier = 0.f; // Or keeping a summoner alive would be an endless source of exp

	Vec2 const direction = Vec2::MakeFromUnitCircleDegrees(rng.GetRandomFloatInRange(0.f, 360.f));
	spawnInfo.m_spawnPos = GetWalkableLocationNear(world, location, direction, collision->m_radius * def.m_spacing);
	factory.m_entitiesToSpawn.push_back(spawnInfo); // SEntityFactory spawns it later this frame
}



//----------------------------------------------------------------------------------------------------------------------
Ability* SummonAbility::DeepCopy() const
{
	return new SummonAbility(*this);
}



//----------------------------------------------------------------------------------------------------------------------
void SummonAbility::SerializeRuntimeState(BinaryArchive& archive)
{
	Ability::SerializeRuntimeState(archive);
	archive.Serialize(m_cooldownComp.m_accumulatedTime);
}



//----------------------------------------------------------------------------------------------------------------------
void SummonAbility::AppendDebugString(EntityDebugContext& debugContext) const
{
	Ability::AppendDebugString(debugContext);
	m_cooldownComp.AppendDebugString(debugContext);
}
