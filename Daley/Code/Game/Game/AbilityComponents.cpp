// Bradley Christensen - 2022-2026
#include "AbilityComponents.h"
#include "AbilityComponentDefs.h"
#include "CAbility.h"
#include "CHealth.h"
#include "CCollision.h"
#include "CommonNames.h"
#include "CPlaceable.h"
#include "CTransform.h"
#include "SCCollision.h"
#include "SCFlowField.h"
#include "SCWorld.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/Math/Noise.h"
#include <algorithm>



//----------------------------------------------------------------------------------------------------------------------
AbilityTargetingComponent::AbilityTargetingComponent(AbilityTargetingComponentDef const& def)
{
	m_maxRange = def.m_maxRange;
}



//----------------------------------------------------------------------------------------------------------------------
float AbilityTargetingComponent::GetMaxRange(CAbility const& ability) const
{
	float rangeModifier = 1.f + ability.m_attributes.GetValue(AttributeNames::RangeMulti, 0.f);
    return m_maxRange * rangeModifier;
}



//----------------------------------------------------------------------------------------------------------------------
void AbilityTargetingComponent::UpdateCachedTiles(SystemContext const& context, CAbility const& ability, Vec2 const& location)
{
    if (location != m_cachedLocation)
    {
		m_needsCacheUpdate = 1;
    }

	float maxRange = GetMaxRange(ability);
	if (maxRange != m_cachedMaxRange)
	{
        m_needsCacheUpdate = 1;
		m_cachedMaxRange = maxRange;
	}

    // Placing or removing a tower on the path changes which path tiles are walkable, and the distances to the goal
    SCWorld const& world = context.GetSingletonConst<SCWorld>();
    if (world.m_pathSolidnessVersion != m_cachedPathSolidnessVersion)
    {
        m_needsCacheUpdate = 1;
    }

    if (m_needsCacheUpdate)
    {
		m_cachedLocation = location;
		m_cachedPathSolidnessVersion = world.m_pathSolidnessVersion;
		m_needsCacheUpdate = 0;

        m_cachedTilesInRange.clear();
        m_hasPathTilesInRange = false;

        world.ForEachPathTileInRange(location, 0.f, maxRange, [&](IntVec2 const& worldCoords)
        {
            m_hasPathTilesInRange = true;

			// Skip path tiles under towers: no enemy can be in them, so searching them for targets is wasted work
			Tile const& tile = world.m_tiles.Get(worldCoords);
			if (tile.IsSolid())
			{
				return true;
			}
			int tileIndex = world.m_tiles.GetIndexForCoords(worldCoords);
            m_cachedTilesInRange.push_back(tileIndex);
            return true;
        });

        // Sort closest to the goal first, so target searches can stop at the first enemies found. Searching for the
        // enemies furthest from the goal walks the list backwards.
        SCFlowField const& flowfield = context.GetSingletonConst<SCFlowField>();
        std::sort(m_cachedTilesInRange.begin(), m_cachedTilesInRange.end(), [&](int a, int b)
        {
            return flowfield.m_toGoalFlowField.m_distanceField.Get(a) < flowfield.m_toGoalFlowField.m_distanceField.Get(b);
        });
    }
}



//----------------------------------------------------------------------------------------------------------------------
void AbilityTargetingComponent::AppendDebugString(EntityDebugContext& debugContext) const
{
	float maxRange = GetMaxRange(*debugContext.m_abilityComp);
    debugContext.m_debugString += StringUtils::StringF("Range: %.1f\n", maxRange);
}



//----------------------------------------------------------------------------------------------------------------------
AbilityAoETargetingComponent::AbilityAoETargetingComponent(AbilityTargetingComponentDef const& def) : AbilityTargetingComponent(def)
{

}



//----------------------------------------------------------------------------------------------------------------------
float AbilityAoETargetingComponent::GetMaxRange(CAbility const& ability) const
{
    float rangeModifier = 1.f;
    rangeModifier += ability.m_attributes.GetValue(AttributeNames::RangeMulti, 0.f);
    rangeModifier += ability.m_attributes.GetValue(AttributeNames::AreaOfEffectMulti, 0.f);
    return m_maxRange * rangeModifier;
}



//----------------------------------------------------------------------------------------------------------------------
bool AbilityAoETargetingComponent::FindTargets(SystemContext const& context, CAbility const& ability, int maxTargets /*= -1*/)
{
	SCCollision const& scCollision = context.GetSingletonConst<SCCollision>();
	auto& healthStorage = context.GetArrayStorage<CHealth>();
	auto& transformStorage = context.GetArrayStorageConst<CTransform>();
	auto& collisionStorage = context.GetArrayStorageConst<CCollision>();

	float maxRange = GetMaxRange(ability);

    m_targets.clear();
    m_targets.reserve(maxTargets > 0 ? maxTargets : 32);

    scCollision.ForEachTileInListWithEnemies(m_cachedTilesInRange, [&](int tileIndex)
    {
        scCollision.ForEachEnemyInTile(tileIndex, [&](EntityID entityID)
        {
            if (!context.IsValid(entityID))
            {
                return true;
            }

            CHealth& healthComp = healthStorage[entityID];

            if (healthComp.GetHealthReachedZero())
            {
                return true;
            }

            CTransform const& transform = transformStorage[entityID];
            CCollision const& collision = collisionStorage[entityID];
            float range = collision.m_radius + maxRange; // Add target's radius to the range
            float rangeSquared = range * range;
            float distSquared = MathUtils::GetDistanceSquared2D(transform.m_pos, m_cachedLocation);
            if (distSquared > rangeSquared)
            {
                return true;
            }

            m_targets.push_back(entityID);

            if (maxTargets > 0 && m_targets.size() >= maxTargets)
            {
                return false;
            }
            return true;
        });

        bool foundEnoughTargets = (maxTargets > 0 && m_targets.size() >= maxTargets);
        return !foundEnoughTargets;
    });

	return !m_targets.empty();
}



//----------------------------------------------------------------------------------------------------------------------
bool AbilityAdjacentTargetingComponent::FindTargets(SystemContext const& context, EntityID owner)
{
    SCWorld const& world = context.GetSingletonConst<SCWorld>();

    m_targets.clear();

	CPlaceable const& placeableComp = *context.GetComponentConst<CPlaceable>(owner);

    IntVec2 botLeft = placeableComp.m_botLeftTile - IntVec2::OneVector;
    IntVec2 topRight = placeableComp.m_botLeftTile + placeableComp.m_dims;
    world.ForEachPlayableTileInRegion(botLeft, topRight, [&](IntVec2 const& worldCoords)
    {
		EntityID occupant = world.GetTileOccupant(worldCoords);
        if (occupant != EntityID::Invalid && occupant != owner)
        {
            m_targets.insert(occupant);
        }
        return true;
    });

    return !m_targets.empty();
}



//----------------------------------------------------------------------------------------------------------------------
AbilityPrecisionTargetingComponent::AbilityPrecisionTargetingComponent(AbilityTargetingComponentDef const& def) : AbilityTargetingComponent(def)
{

}



//----------------------------------------------------------------------------------------------------------------------
bool AbilityPrecisionTargetingComponent::FindTargets(SystemContext const& context, EntityID owner, int maxTargets /*= 1*/,
    int maxChains /*= 0*/, float maxChainDistance /*= 1.f*/)
{
    if (maxTargets <= 0)
    {
        return false;
	}

    m_targetChains.Initialize(IntVec2(maxTargets, 1 + maxChains));
    maxTargets = m_targetChains.GetDimensions().x; // May have been clamped to the volley limits
    maxChains = m_targetChains.GetDimensions().y - 1;

    TargetPriority priority = TargetPriority::First;
    CPlaceable const* placeable = context.GetComponentConst<CPlaceable>(owner);
    if (placeable != nullptr)
    {
        priority = placeable->m_targetPriority;
    }

    int numTargets = 0;

    if (priority == TargetPriority::Rare)
    {
        // Each rarity layer only has the few enemies of that rarity, so searching them first is cheap
        EnemyLayer const rarityLayers[] = { EnemyLayer::Boss, EnemyLayer::Rare, EnemyLayer::Magic };
        for (EnemyLayer layer : rarityLayers)
        {
            if (numTargets >= maxTargets)
            {
                break;
            }
            AddTargetsInLayer(context, layer, false, maxTargets, maxChains, maxChainDistance, numTargets);
        }
    }

    if (numTargets < maxTargets)
    {
        bool reverseOrder = (priority == TargetPriority::Last);
        AddTargetsInLayer(context, EnemyLayer::All, reverseOrder, maxTargets, maxChains, maxChainDistance, numTargets);
    }

    return numTargets > 0;
}



//----------------------------------------------------------------------------------------------------------------------
void AbilityPrecisionTargetingComponent::AddTargetsInLayer(SystemContext const& context, EnemyLayer layer, bool reverseOrder,
    int maxTargets, int maxChains, float maxChainDistance, int& numTargets)
{
    SCCollision const& scCollision = context.GetSingletonConst<SCCollision>();
    auto& healthStorage = context.GetArrayStorageConst<CHealth>();
	auto& transStorage = context.GetArrayStorageConst<CTransform>();

    scCollision.ForEachTileInListWithEnemies(layer, m_cachedTilesInRange, reverseOrder, [&](int tileIndex)
    {
        scCollision.ForEachEnemyInTile(layer, tileIndex, [&](EntityID entityID)
        {
            if (!context.IsValid(entityID))
            {
                return true;
            }
            if (m_targetChains.Contains(entityID))
            {
                return true;
            }

            CHealth const& healthComp = healthStorage[entityID];
			if (!healthComp.GetIsTargetable())
			{
				return true;
			}

            IntVec2 targetCoords = IntVec2(numTargets, 0);
            m_targetChains.Set(targetCoords, entityID);

            Vec2 currentChainPosition = transStorage[entityID].m_pos;

            for (int chainIndex = 0; chainIndex < maxChains; ++chainIndex)
            {
                IntVec2 chainTargetCoords = IntVec2(numTargets, chainIndex + 1);
                EntityID chainTarget = FindChainTarget(context, currentChainPosition, maxChainDistance);
                if (chainTarget == EntityID::Invalid)
                {
                    break;
                }
                m_targetChains.Set(chainTargetCoords, chainTarget);
                currentChainPosition = transStorage[chainTarget].m_pos;
            }

            numTargets++;

            return numTargets < maxTargets;
        });

        return numTargets < maxTargets;
    });
}



//----------------------------------------------------------------------------------------------------------------------
EntityID AbilityPrecisionTargetingComponent::FindChainTarget(SystemContext const& context, Vec2 const& pos, float maxDistance)
{
    SCWorld const& world = context.GetSingletonConst<SCWorld>();
    SCCollision const& scCollision = context.GetSingletonConst<SCCollision>();

	auto& transStorage = context.GetArrayStorageConst<CTransform>();
	auto& healthStorage = context.GetArrayStorageConst<CHealth>();

    float maxDistanceSquared = maxDistance * maxDistance;

    EntityID result = EntityID::Invalid;

	world.ForEachPathTileOverlappingCircle(pos, maxDistance, [&](IntVec2 const& worldCoords)
	{
		int tileIndex = world.m_tiles.GetIndexForCoords(worldCoords);

		scCollision.ForEachEnemyInTile(tileIndex, [&](EntityID entityID)
		{
            if (!context.IsValid(entityID))
            {
                return true;
            }

			if (m_targetChains.Contains(entityID))
			{
				return true; // keep iterating
			}

			CTransform const& transformComp = transStorage[entityID];
			float distSquared = MathUtils::GetDistanceSquared2D(pos, transformComp.m_pos);
			if (distSquared > maxDistanceSquared)
			{
				return true; // keep iterating
			}

			CHealth const& healthComp = healthStorage[entityID];
			if (!healthComp.GetIsTargetable())
			{
                return true; // keep iterating
			}

            result = entityID;
			return false; // found chain target, stop iterating
		});

		return result == EntityID::Invalid; // keep iterating as long as chain target is invalid
	});

    return result;
}



//----------------------------------------------------------------------------------------------------------------------
AbilityCooldownComponent::AbilityCooldownComponent(AbilityCooldownComponentDef const& def)
{
	m_cooldownSeconds = def.m_cooldownSeconds;
}



//----------------------------------------------------------------------------------------------------------------------
float AbilityCooldownComponent::GetCooldown(CAbility const& ability) const
{
	float attackSpeedModifier = ability.m_attributes.GetValue(AttributeNames::AttackSpeedMulti, 0.f);
	float attackSpeed = 1.f + attackSpeedModifier;
    return m_cooldownSeconds * (1.f / attackSpeed);
}



//----------------------------------------------------------------------------------------------------------------------
void AbilityCooldownComponent::SleepAfterFailedSearch(float timeBetweenAttacks, EntityID owner)
{
    // Random per tower and per sleep, from a hash instead of the game's RNG, which would be a singleton fetch on this hot path
    float random01 = Noise::GetNoiseZeroToOne2D(static_cast<int>(owner.GetIndex()), static_cast<int>(m_numFailedSearches), 0);
    ++m_numFailedSearches;

    float delay = MathUtils::Interpolate(StaticGameSettings::s_minTowerRetargetDelay, StaticGameSettings::s_maxTowerRetargetDelay, random01);
    float retryTime = MathUtils::Max(timeBetweenAttacks - delay, 0.f);
    m_accumulatedTime = MathUtils::Clamp(m_accumulatedTime, 0.f, retryTime);
}



//----------------------------------------------------------------------------------------------------------------------
void AbilityCooldownComponent::AppendDebugString(EntityDebugContext& debugContext) const
{
	ASSERT_OR_DIE(debugContext.m_abilityComp, "AbilityCooldownComponent::AppendDebugString - debugContext.m_abilityComp is null.");
	float cooldown = GetCooldown(*debugContext.m_abilityComp);
	cooldown /= debugContext.m_entityTimeDilation;
    debugContext.m_debugString += StringUtils::StringF("Cooldown: %.3f\n", cooldown);
}



//----------------------------------------------------------------------------------------------------------------------
AbilityCritComponent::AbilityCritComponent(AbilityCritComponentDef const& def)
{
    m_critChance = def.m_critChance;
	m_critMulti = def.m_critMulti;
}



//----------------------------------------------------------------------------------------------------------------------
float AbilityCritComponent::GetCritChance(CAbility const& ability) const
{
	return m_critChance + ability.m_attributes.GetValue(AttributeNames::CritChance, 0.f);
}



//----------------------------------------------------------------------------------------------------------------------
float AbilityCritComponent::GetCritMultiplier(CAbility const& ability) const
{
    float critMultiplier = 1.f + StaticGameSettings::s_baseCritMultiplier;
	critMultiplier += m_critMulti;
	critMultiplier += ability.m_attributes.GetValue(AttributeNames::CritMulti, 0.f);
	return critMultiplier;
}



//----------------------------------------------------------------------------------------------------------------------
void AbilityCritComponent::AppendDebugString(EntityDebugContext& debugContext) const
{
    if (m_critChance <= 0.f)
    {
        return;
	}
    debugContext.m_debugString += StringUtils::StringF("Crit Chance: %.1f%%\n", m_critChance * 100.f);
    debugContext.m_debugString += StringUtils::StringF("Crit Multi: x%.2f\n", (1.f + StaticGameSettings::s_baseCritMultiplier + m_critMulti));
}



//----------------------------------------------------------------------------------------------------------------------
AbilityScalingComponent::AbilityScalingComponent(AbilityScalingComponentDef const& def)
{
	m_type = def.m_type;
	m_ignoreResistances = def.m_ignoreResistances;

    m_physical = def.m_physical;
	m_burn = def.m_burn;
	m_poison = def.m_poison;
    m_vulnerability = def.m_vulnerability;
	m_slow = def.m_slow;
	m_haste = def.m_haste;
}



//----------------------------------------------------------------------------------------------------------------------
HitPayload AbilityScalingComponent::CalculateHitPayload(CAbility const& ability, bool didCrit, float critMultiplier, DamageRules const& damageRules) const
{
    HitPayload result;
	result.SetDidCrit(didCrit);
	result.SetMultiplyByMaxHealth(m_type == AbilityScalingType::RatioOfMaxHealth);
	result.SetIgnoreResistances(m_ignoreResistances);

    switch (m_type)
    {
		case AbilityScalingType::Attribute:
            result.m_physical       = ability.m_attributes.GetValue(AttributeNames::Physical, 0.f)        * GetPhysicalScaling(ability);
            result.m_burn           = ability.m_attributes.GetValue(AttributeNames::Burn, 0.f)            * GetBurnScaling(ability);
            result.m_poison         = ability.m_attributes.GetValue(AttributeNames::Poison, 0.f)          * GetPoisonScaling(ability);
            result.m_vulnerability  = ability.m_attributes.GetValue(AttributeNames::Vulnerability, 0.f)   * GetVulnerabilityScaling(ability);
            result.m_slowDuration   = ability.m_attributes.GetValue(AttributeNames::Slow, 0.f)            * GetSlowScaling(ability);
            result.m_hasteDuration  = ability.m_attributes.GetValue(AttributeNames::Haste, 0.f)           * GetHasteScaling(ability);
			break;
		case AbilityScalingType::Flat:
			result.m_physical = m_physical;
			result.m_burn = m_burn;
			result.m_poison = m_poison;
			result.m_vulnerability = m_vulnerability;
			result.m_slowDuration = m_slow;
			result.m_hasteDuration = m_haste;
			break;
        case AbilityScalingType::RatioOfMaxHealth: // Max health applied in TakePayload
            result.m_physical = m_physical;
            result.m_burn = m_burn;
            result.m_poison = m_poison;
            result.m_vulnerability = m_vulnerability;
            result.m_slowDuration = m_slow;
            result.m_hasteDuration = m_haste;
            break;
    }

    if (didCrit)
    {
        result.m_physical *= critMultiplier;
        if (damageRules.m_flags & DamageRule::VulnCanCrit)
        {
            result.m_vulnerability *= critMultiplier;
        }
        if (damageRules.m_flags & DamageRule::BurnCanCrit)
        {
            result.m_burn *= critMultiplier;
        }
        if (damageRules.m_flags & DamageRule::PoisonCanCrit)
        {
            result.m_poison *= critMultiplier;
        }
    }

    return result;
}



//----------------------------------------------------------------------------------------------------------------------
HitPayload AbilityScalingComponent::CalculateDotPayload(CAbility const& ability, float deltaSeconds) const
{
    // DoT cannot crit
    HitPayload result = CalculateHitPayload(ability, false, 1.f, DamageRules());
	result *= deltaSeconds;
	return result;
}



//----------------------------------------------------------------------------------------------------------------------
float AbilityScalingComponent::GetPhysicalScaling(CAbility const& ability) const
{
    float physMulti = 1.f + ability.m_attributes.GetValue(AttributeNames::PhysicalMulti, 0.f);
    float physScaling = m_physical * physMulti;
    return physScaling;
}



//----------------------------------------------------------------------------------------------------------------------
float AbilityScalingComponent::GetBurnScaling(CAbility const& ability) const
{
    float burnMulti = 1.f + ability.m_attributes.GetValue(AttributeNames::BurnMulti, 0.f);   
    float burnScaling = m_burn * burnMulti;
    return burnScaling;
}



//----------------------------------------------------------------------------------------------------------------------
float AbilityScalingComponent::GetPoisonScaling(CAbility const& ability) const
{
    float poisonMulti = 1.f + ability.m_attributes.GetValue(AttributeNames::PoisonMulti, 0.f);
    float poisonScaling = m_poison * poisonMulti;
    return poisonScaling;
}



//----------------------------------------------------------------------------------------------------------------------
float AbilityScalingComponent::GetVulnerabilityScaling(CAbility const& ability) const
{
	float vulnerabilityMulti = 1.f + ability.m_attributes.GetValue(AttributeNames::VulnerabilityMulti, 0.f);
	float vulnerabilityScaling = m_vulnerability * vulnerabilityMulti;
	return vulnerabilityScaling;
}



//----------------------------------------------------------------------------------------------------------------------
float AbilityScalingComponent::GetSlowScaling(CAbility const& ability) const
{
    float slowMulti = 1.f + ability.m_attributes.GetValue(AttributeNames::SlowMulti, 0.f);
    float slowScaling = m_slow * slowMulti;
    return slowScaling;
}



//----------------------------------------------------------------------------------------------------------------------
float AbilityScalingComponent::GetHasteScaling(CAbility const& ability) const
{
    float hasteMulti = 1.f + ability.m_attributes.GetValue(AttributeNames::HasteMulti, 0.f);
    float hasteScaling = m_haste * hasteMulti;
    return hasteScaling;
}



//----------------------------------------------------------------------------------------------------------------------
void AbilityScalingComponent::AppendDebugString(EntityDebugContext& debugContext) const
{
	if (!IsRelevant())
	{
		return;
	}

	float physScaling = GetPhysicalScaling(*debugContext.m_abilityComp);
	float vulnScaling = GetVulnerabilityScaling(*debugContext.m_abilityComp);
	float burnScaling = GetBurnScaling(*debugContext.m_abilityComp);
	float poisonScaling = GetPoisonScaling(*debugContext.m_abilityComp);
	float slowScaling = GetSlowScaling(*debugContext.m_abilityComp);
	float hasteScaling = GetHasteScaling(*debugContext.m_abilityComp);

    if (physScaling > 0.f)
    {
		debugContext.m_debugString += StringUtils::StringF("Phys (%.2f) ", physScaling);
    }
	if (vulnScaling > 0.f)
	{
		debugContext.m_debugString += StringUtils::StringF("Vuln (%.2f) ", vulnScaling);
	}
	if (burnScaling > 0.f)
	{
		debugContext.m_debugString += StringUtils::StringF("Burn (%.2f) ", burnScaling);
	}
	if (poisonScaling > 0.f)
	{
        debugContext.m_debugString += StringUtils::StringF("Poison (%.2f) ", poisonScaling);
	}
	if (slowScaling > 0.f)
	{
		debugContext.m_debugString += StringUtils::StringF("Slow (%.2f) ", slowScaling);
	}
	if (hasteScaling > 0.f)
	{
		debugContext.m_debugString += StringUtils::StringF("Haste (%.2f) ", hasteScaling);
	}
	debugContext.m_debugString += '\n';
}



//----------------------------------------------------------------------------------------------------------------------
AbilityChainComponent::AbilityChainComponent(AbilityChainComponentDef const& def)
{
    m_chainChance = def.m_chainChance;
    m_chainDistance = def.m_chainDistance;
	m_chainPayloadMulti = def.m_chainPayloadMulti;
    m_maxChains = def.m_maxChains;
}



//----------------------------------------------------------------------------------------------------------------------
int AbilityChainComponent::GetMaxChains(CAbility const& ability) const
{
	// Clamped: CProjectile only has room for s_maxChainTargets chains, and ChainCount attributes stack on top of the def
	int maxChains = m_maxChains + static_cast<int>(ability.m_attributes.GetValue(AttributeNames::ChainCount, 0));
	return MathUtils::Clamp(maxChains, 0, StaticGameSettings::s_maxChainTargets);
}



//----------------------------------------------------------------------------------------------------------------------
bool AbilityChainComponent::IsAtMaxChains(CAbility const& ability) const
{
	int const maxChains = m_maxChains + static_cast<int>(ability.m_attributes.GetValue(AttributeNames::ChainCount, 0));
	return maxChains >= StaticGameSettings::s_maxChainTargets;
}



//----------------------------------------------------------------------------------------------------------------------
float AbilityChainComponent::GetChainDistance(CAbility const& ability) const
{
	return m_chainDistance * (1.f + ability.m_attributes.GetValue(AttributeNames::ChainDistanceMulti, 0.f));
}



//----------------------------------------------------------------------------------------------------------------------
float AbilityChainComponent::GetChainPayloadMulti(CAbility const&) const
{
    return m_chainPayloadMulti; // + ability.m_attributes.GetValue(EAbilityAttribute::ChainPayloadMulti); // todo:
}



//----------------------------------------------------------------------------------------------------------------------
float AbilityChainComponent::GetChainChance(CAbility const& ability) const
{
	return m_chainChance + ability.m_attributes.GetValue(AttributeNames::ChainChance, 0.f);
}



//----------------------------------------------------------------------------------------------------------------------
void AbilityChainComponent::AppendDebugString(EntityDebugContext& debugContext) const
{
	if (m_maxChains <= 0)
	{
		return;
	}
    debugContext.m_debugString += StringUtils::StringF("Chain Chance: %.1f%%\n", m_chainChance * 100.f);
    debugContext.m_debugString += StringUtils::StringF("Max Chains: %d\n", m_maxChains);
}



//----------------------------------------------------------------------------------------------------------------------
AbilityMultishotComponent::AbilityMultishotComponent(AbilityMultishotComponentDef const& def)
{
	m_additionalTargets = def.m_additionalTargets;
}



//----------------------------------------------------------------------------------------------------------------------
int AbilityMultishotComponent::GetAdditionalTargets(CAbility const& ability) const
{
	// Clamped: a volley only has room for s_maxVolleyTargets targets (including the first), and Multishot attributes stack on top of the def
    int additionalTargets = m_additionalTargets + static_cast<int>(ability.m_attributes.GetValue(AttributeNames::Multishot, 0));
    return MathUtils::Clamp(additionalTargets, 0, StaticGameSettings::s_maxVolleyTargets - 1);
}



//----------------------------------------------------------------------------------------------------------------------
bool AbilityMultishotComponent::IsAtMaxAdditionalTargets(CAbility const& ability) const
{
	int const additionalTargets = m_additionalTargets + static_cast<int>(ability.m_attributes.GetValue(AttributeNames::Multishot, 0));
	return additionalTargets >= StaticGameSettings::s_maxVolleyTargets - 1;
}



//----------------------------------------------------------------------------------------------------------------------
void AbilityMultishotComponent::AppendDebugString(EntityDebugContext& debugContext) const
{
    if (m_additionalTargets <= 0)
    {
        return;
    }

	debugContext.m_debugString += StringUtils::StringF("Additional Targets: %d\n", m_additionalTargets);
}



//----------------------------------------------------------------------------------------------------------------------
AbilityRenderComponent::AbilityRenderComponent(AbilityRenderComponentDef const& def)
{
    m_tint = def.m_tint;
	m_renderDuration = def.m_renderDuration;
}



//----------------------------------------------------------------------------------------------------------------------
void AbilityRenderComponent::AppendDebugString(EntityDebugContext&) const
{

}



//----------------------------------------------------------------------------------------------------------------------
bool RolledSplashComponent::IsRelevant() const
{
    return m_radius > 0.f && m_payload.HasValue();
}



//----------------------------------------------------------------------------------------------------------------------
void RolledSplashComponent::AppendDebugString(EntityDebugContext& debugContext) const
{
    if (!IsRelevant())
    {
        return;
    }
    debugContext.m_debugString += StringUtils::StringF("---Rolled AOE Hit---\n");
    m_payload.AppendDebugString(debugContext);
}



//----------------------------------------------------------------------------------------------------------------------
AbilitySplashComponent::AbilitySplashComponent(AbilitySplashComponentDef const& def)
{
    m_radius = def.m_radius;
    m_scaling = def.m_scaling;
    m_renderComp = def.m_renderDef;
}



//----------------------------------------------------------------------------------------------------------------------
bool AbilitySplashComponent::IsRelevant() const
{
	float radius = m_radius;
	bool hasRadius = radius > 0.f;
	if (!hasRadius)
	{
		return false;
	}

	bool hasPayload = m_scaling.IsRelevant();
    return hasPayload;
}



//----------------------------------------------------------------------------------------------------------------------
float AbilitySplashComponent::GetRadius(CAbility const& ability) const
{
	float areaModifier = 1.f + ability.m_attributes.GetValue(AttributeNames::AreaOfEffectMulti, 0.f);
	return m_radius * areaModifier;
}



//----------------------------------------------------------------------------------------------------------------------
RolledSplashComponent AbilitySplashComponent::CalculateSplashPayload(CAbility const& ability, bool didCrit, float critMultiplier, DamageRules const& damageRules) const
{
    RolledSplashComponent result;
	result.m_radius = GetRadius(ability);
	result.m_payload = m_scaling.CalculateHitPayload(ability, didCrit, critMultiplier, damageRules);
    return result;
}



//----------------------------------------------------------------------------------------------------------------------
RolledSplashComponent AbilitySplashComponent::CalculateDotPayload(CAbility const& ability, float deltaSeconds) const
{
    RolledSplashComponent result;
    result.m_radius = GetRadius(ability);
    result.m_payload = m_scaling.CalculateDotPayload(ability, deltaSeconds);
    return result;
}



//----------------------------------------------------------------------------------------------------------------------
void AbilitySplashComponent::AppendDebugString(EntityDebugContext& debugContext) const
{
    if (!IsRelevant())
    {
		return;
	}   

    debugContext.m_debugString += StringUtils::StringF("---AOE Hit---\n");

	float radius = m_radius;
    if (radius > 0.f)
    {
        debugContext.m_debugString += StringUtils::StringF("Radius: %.1f\n", radius);
    }
	m_scaling.AppendDebugString(debugContext);
}



//----------------------------------------------------------------------------------------------------------------------
bool RolledPuddleComponent::IsRelevant() const
{
	return m_payload.HasValue() && m_radius > 0.f;
}



//----------------------------------------------------------------------------------------------------------------------
void RolledPuddleComponent::AppendDebugString(EntityDebugContext& debugContext) const
{
	m_payload.AppendDebugString(debugContext);
}



//----------------------------------------------------------------------------------------------------------------------
AbilityPuddleComponent::AbilityPuddleComponent(AbilityPuddleComponentDef const& def)
{
    m_puddleDefName = def.m_puddleDefName;
    m_radius = def.m_radius;
    m_durationSeconds = def.m_durationSeconds;
	m_scaling = def.m_scaling;
	m_renderComp = def.m_renderDef;
}



//----------------------------------------------------------------------------------------------------------------------
bool AbilityPuddleComponent::IsRelevant() const
{
	if (m_puddleDefName == Name::Invalid)
	{
		return false;
	}

	bool hasPayload = m_scaling.IsRelevant();
	return hasPayload;
}



//----------------------------------------------------------------------------------------------------------------------
float AbilityPuddleComponent::GetRadius(CAbility const& ability) const
{
    float areaModifier = 1.f + ability.m_attributes.GetValue(AttributeNames::AreaOfEffectMulti, 0.f);
    return m_radius * areaModifier;
}



//----------------------------------------------------------------------------------------------------------------------
float AbilityPuddleComponent::GetDuration(CAbility const&) const
{
    return m_durationSeconds;
}



//----------------------------------------------------------------------------------------------------------------------
RolledPuddleComponent AbilityPuddleComponent::CalculatePuddlePayload(CAbility const& ability) const
{
    RolledPuddleComponent result;
    result.m_puddleDefName = m_puddleDefName;
    result.m_radius = GetRadius(ability);
    result.m_durationSeconds = GetDuration(ability);
    result.m_payload = m_scaling.CalculateHitPayload(ability, false, 1.f, DamageRules()); // Puddles can't crit
    result.m_renderComp = m_renderComp;
    return result;
}



//----------------------------------------------------------------------------------------------------------------------
RolledPuddleComponent AbilityPuddleComponent::CalculateDotPayload(CAbility const& ability, float deltaSeconds) const
{
    RolledPuddleComponent result;
	result.m_puddleDefName = m_puddleDefName;
	result.m_radius = GetRadius(ability);
	result.m_durationSeconds = GetDuration(ability);
	result.m_payload = m_scaling.CalculateDotPayload(ability, deltaSeconds);
    result.m_renderComp = m_renderComp;
    return result;
}



//----------------------------------------------------------------------------------------------------------------------
void AbilityPuddleComponent::AppendDebugString(EntityDebugContext& debugContext) const
{
    if (!IsRelevant())
    {
        return;
    }

	float radius = GetRadius(*debugContext.m_abilityComp);
	float duration = GetDuration(*debugContext.m_abilityComp);

    debugContext.m_debugString += StringUtils::StringF("---AOE Effect---\n");
    if (radius > 0.f)
    {
        debugContext.m_debugString += StringUtils::StringF("Radius: %.1f\n", radius);
	}
    debugContext.m_debugString += StringUtils::StringF("Duration: %.1f\n", duration);	

	m_scaling.AppendDebugString(debugContext);
}



//----------------------------------------------------------------------------------------------------------------------
bool RolledOnHitComponent::IsRelevant() const
{
    return m_payload.HasValue() || m_splashOnHit.IsRelevant() || m_puddleOnHit.IsRelevant();
}



//----------------------------------------------------------------------------------------------------------------------
void RolledOnHitComponent::AppendDebugString(EntityDebugContext& debugContext) const
{
    if (!IsRelevant())
    {
        return;
    }
    debugContext.m_debugString += StringUtils::StringF("---Rolled On Hit---\n");
    m_payload.AppendDebugString(debugContext);
    m_splashOnHit.AppendDebugString(debugContext);
    m_puddleOnHit.AppendDebugString(debugContext);
}




//----------------------------------------------------------------------------------------------------------------------
AbilityOnHitComponent::AbilityOnHitComponent(AbilityOnHitComponentDef const& def)
{
    m_scaling = def.m_scaling;
	m_splashOnHit = def.m_splashOnHit;
	m_puddleOnHit = def.m_puddleOnHit;
}



//----------------------------------------------------------------------------------------------------------------------
bool AbilityOnHitComponent::IsRelevant() const
{
	bool hasPayload = m_scaling.IsRelevant() || m_splashOnHit.IsRelevant() || m_puddleOnHit.IsRelevant();
    return hasPayload;
}



//----------------------------------------------------------------------------------------------------------------------
void AbilityOnHitComponent::AppendDebugString(EntityDebugContext& debugContext) const
{
    if (!IsRelevant())
    {
        return;
    }

    debugContext.m_debugString += StringUtils::StringF("---Hit---\n");
	m_scaling.AppendDebugString(debugContext);
    m_splashOnHit.AppendDebugString(debugContext);
    m_puddleOnHit.AppendDebugString(debugContext);
}



//----------------------------------------------------------------------------------------------------------------------
void AbilityRenderComponent::Serialize(BinaryArchive& archive)
{
	archive.Serialize(m_tint, m_renderDuration, m_renderDurationRemaining);
}



//----------------------------------------------------------------------------------------------------------------------
void RolledSplashComponent::Serialize(BinaryArchive& archive)
{
	archive.Serialize(m_radius, m_payload);
}



//----------------------------------------------------------------------------------------------------------------------
void RolledPuddleComponent::Serialize(BinaryArchive& archive)
{
	archive.Serialize(m_puddleDefName, m_radius, m_durationSeconds, m_payload, m_renderComp);
}



//----------------------------------------------------------------------------------------------------------------------
void RolledOnHitComponent::Serialize(BinaryArchive& archive)
{
	archive.Serialize(m_payload, m_splashOnHit, m_puddleOnHit);
}
