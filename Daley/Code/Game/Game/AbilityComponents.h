// Bradley Christensen - 2022-2026
#pragma once
#include "CollisionChannel.h"
#include "DamageRules.h"
#include "EntityDebugContext.h"
#include "GameCommon.h"
#include "HitPayload.h"
#include "Engine/Core/Name.h"
#include "Engine/ECS/EntityID.h"
#include "Engine/Math/Grid.h"
#include "Engine/Math/IntVec2.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/Math/Vec2.h"
#include "Engine/Renderer/Rgba8.h"
#include <optional>
#include <set>
#include <vector>



class BinaryArchive;
struct CAbility;
struct CTime;
struct AbilityPuddleComponentDef;
struct AbilitySplashComponentDef;
struct AbilityChainComponentDef;
struct AbilityCooldownComponentDef;
struct AbilityCritComponentDef;
struct AbilityMultishotComponentDef;
struct AbilityOnHitComponentDef;
struct AbilityRenderComponentDef;
struct AbilityScalingComponentDef;
struct AbilityTargetingComponentDef;
struct SystemContext;



//----------------------------------------------------------------------------------------------------------------------
struct AbilityCooldownComponent
{
public:

	AbilityCooldownComponent() = default;
	AbilityCooldownComponent(AbilityCooldownComponentDef const& def);

	float GetCooldown(CAbility const& ability) const;

	// Call when the cooldown is up but no target was found: waits a short random delay before the next search, instead
	// of searching every frame
	void SleepAfterFailedSearch(float timeBetweenAttacks, EntityID owner);

	void AppendDebugString(EntityDebugContext& debugContext) const;

public:

	float m_cooldownSeconds = 0.f;
	float m_accumulatedTime = 0.f;
	uint32_t m_numFailedSearches = 0; // Varies the random retarget delay from one sleep to the next
};



//----------------------------------------------------------------------------------------------------------------------
struct AbilityTargetingComponent
{
public:

	AbilityTargetingComponent() = default;
	AbilityTargetingComponent(AbilityTargetingComponentDef const& def);

	virtual float GetMaxRange(CAbility const& ability) const;

	void UpdateCachedTiles(SystemContext const& context, CAbility const& ability, Vec2 const& location);

	void AppendDebugString(EntityDebugContext& debugContext) const;

public:

	float m_maxRange = 0.f;

	float m_cachedMaxRange = 0.f;
	uint8_t m_needsCacheUpdate = 1;
	Vec2 m_cachedLocation = Vec2::ZeroVector;
	uint32_t m_cachedPathSolidnessVersion = 0; // SCWorld::m_pathSolidnessVersion when the tiles were cached
	std::vector<int> m_cachedTilesInRange;  // Walkable (non-solid) path tiles in range
	bool m_hasPathTilesInRange = false;     // Any path tiles in range at all, including ones under towers
};



//----------------------------------------------------------------------------------------------------------------------
struct AbilityAoETargetingComponent : public AbilityTargetingComponent
{
public:

	AbilityAoETargetingComponent() = default;
	AbilityAoETargetingComponent(AbilityTargetingComponentDef const& def);

	virtual float GetMaxRange(CAbility const& ability) const override;

	bool FindTargets(SystemContext const& context, CAbility const& ability, int maxTargets = -1);

public:

	std::vector<EntityID> m_targets;
};



//----------------------------------------------------------------------------------------------------------------------
struct AbilityAdjacentTargetingComponent
{
public:

	AbilityAdjacentTargetingComponent() = default;

	bool FindTargets(SystemContext const& context, EntityID owner);

public:

	std::set<EntityID> m_targets;
};



//----------------------------------------------------------------------------------------------------------------------
// The targets of one volley: x is which projectile/beam in the volley, y is 0 for its first target, then its chain
// targets in order. Every target in the volley is in one place, so chains from different projectiles in the same volley
// never pick the same enemy. Fixed size with inline storage, since towers search every frame they're off cooldown.
//
struct VolleyTargets
{
public:

	static constexpr int s_maxX = StaticGameSettings::s_maxVolleyTargets;
	static constexpr int s_maxY = 1 + StaticGameSettings::s_maxChainTargets;

	// Sets the used size (clamped to the max) and clears those targets to invalid
	inline void Initialize(IntVec2 const& dimensions)
	{
		m_dimensions.x = MathUtils::Clamp(dimensions.x, 0, s_maxX);
		m_dimensions.y = MathUtils::Clamp(dimensions.y, 0, s_maxY);
		for (int x = 0; x < m_dimensions.x; ++x)
		{
			for (int y = 0; y < m_dimensions.y; ++y)
			{
				m_targets[x][y] = EntityID::Invalid;
			}
		}
	}

	inline IntVec2 GetDimensions() const			{ return m_dimensions; }
	inline EntityID Get(IntVec2 const& coords) const	{ return m_targets[coords.x][coords.y]; }
	inline void Set(IntVec2 const& coords, EntityID entityID) { m_targets[coords.x][coords.y] = entityID; }

	inline bool Contains(EntityID entityID) const
	{
		for (int x = 0; x < m_dimensions.x; ++x)
		{
			for (int y = 0; y < m_dimensions.y; ++y)
			{
				if (m_targets[x][y] == entityID)
				{
					return true;
				}
			}
		}
		return false;
	}

public:

	IntVec2 m_dimensions = IntVec2::ZeroVector;
	EntityID m_targets[s_maxX][s_maxY];
};



//----------------------------------------------------------------------------------------------------------------------
struct AbilityPrecisionTargetingComponent : public AbilityTargetingComponent
{
public:

	AbilityPrecisionTargetingComponent() = default;
	AbilityPrecisionTargetingComponent(AbilityTargetingComponentDef const& def);

	// Searches in the order of the owner's target priority (CPlaceable::m_targetPriority), First for owners without one
	bool FindTargets(SystemContext const& context, EntityID owner, int maxTargets = 1, int maxChains = 0,
		float maxChainDistance = 1.f);
	EntityID FindChainTarget(SystemContext const& context, Vec2 const& pos, float maxDistance);

private:

	// Adds targets from one enemy layer, in the cached tiles' order (closest to goal first) or reversed, until numTargets
	// reaches maxTargets. Skips enemies already in the volley.
	void AddTargetsInLayer(SystemContext const& context, EnemyLayer layer, bool reverseOrder, int maxTargets, int maxChains,
		float maxChainDistance, int& numTargets);

public:

	VolleyTargets m_targetChains;
};



//----------------------------------------------------------------------------------------------------------------------
struct AbilityCritComponent
{
public:

	AbilityCritComponent() = default;
	AbilityCritComponent(AbilityCritComponentDef const& def);

	float GetCritChance(CAbility const& ability) const;
	float GetCritMultiplier(CAbility const& ability) const;

	void AppendDebugString(EntityDebugContext& debugContext) const;

public:

	float m_critChance = 0.f;
	float m_critMulti = 0.f; // Additive with the base 2x crit multiplier
};



//----------------------------------------------------------------------------------------------------------------------
struct AbilityScalingComponent
{
public:

	AbilityScalingComponent() = default;
	AbilityScalingComponent(AbilityScalingComponentDef const& def);

	bool IsRelevant() const { return m_physical != 0.f || m_burn != 0.f || m_poison != 0.f || m_vulnerability != 0.f || m_slow != 0.f || m_haste != 0.f; }
	HitPayload CalculateHitPayload(CAbility const& ability, bool didCrit, float critMultiplier, DamageRules const& damageRules) const;
	HitPayload CalculateDotPayload(CAbility const& ability, float deltaSeconds) const;

	float GetPhysicalScaling(CAbility const& ability) const;
	float GetBurnScaling(CAbility const& ability) const;
	float GetPoisonScaling(CAbility const& ability) const;
	float GetVulnerabilityScaling(CAbility const& ability) const;
	float GetSlowScaling(CAbility const& ability) const;
	float GetHasteScaling(CAbility const& ability) const;

	void AppendDebugString(EntityDebugContext& debugContext) const;

public:

	// Scaling values are multiplied by the entity's ability attributes to determine the final payload
	AbilityScalingType m_type = AbilityScalingType::Attribute;
	bool m_ignoreResistances = false; // todo: flags
	float m_physical = 0.f;
	float m_burn = 0.f;
	float m_poison = 0.f;
	float m_vulnerability = 0.f;
	float m_slow = 0.f;
	float m_haste = 0.f;
};



//----------------------------------------------------------------------------------------------------------------------
struct AbilityChainComponent
{
public:

	AbilityChainComponent() = default;
	AbilityChainComponent(AbilityChainComponentDef const& def);

	int GetMaxChains(CAbility const& ability) const;
	bool IsAtMaxChains(CAbility const& ability) const;
	float GetChainDistance(CAbility const& ability) const;
	float GetChainPayloadMulti(CAbility const& ability) const;
	float GetChainChance(CAbility const& ability) const;

	void AppendDebugString(EntityDebugContext& debugContext) const;

public:

	float m_chainChance = StaticGameSettings::s_baseChainChance;
	float m_chainDistance = StaticGameSettings::s_baseChainDistance;
	float m_chainPayloadMulti = StaticGameSettings::s_baseChainPayloadMulti;
	int	m_maxChains = 0;
};



//----------------------------------------------------------------------------------------------------------------------
struct AbilityMultishotComponent
{
public:

	AbilityMultishotComponent() = default;
	AbilityMultishotComponent(AbilityMultishotComponentDef const& def);

	int GetAdditionalTargets(CAbility const& ability) const;
	bool IsAtMaxAdditionalTargets(CAbility const& ability) const;

	void AppendDebugString(EntityDebugContext& debugContext) const;

public:

	int m_additionalTargets = 0;
};



//----------------------------------------------------------------------------------------------------------------------
struct AbilityRenderComponent
{
public:

	void Serialize(BinaryArchive& archive);

	AbilityRenderComponent() = default;
	AbilityRenderComponent(AbilityRenderComponentDef const& def);

	void AppendDebugString(EntityDebugContext& debugContext) const;

public:

	Rgba8 m_tint = Rgba8::White;
	float m_renderDuration = -1.f;
	float m_renderDurationRemaining = -1.f;
};



//----------------------------------------------------------------------------------------------------------------------
struct RolledSplashComponent
{
public:

	void Serialize(BinaryArchive& archive);

	bool IsRelevant() const;

	void AppendDebugString(EntityDebugContext& debugContext) const;

public:

	float m_radius = 0.f;
	HitPayload m_payload;
};



//----------------------------------------------------------------------------------------------------------------------
struct AbilitySplashComponent
{
public:

	AbilitySplashComponent() = default;
	AbilitySplashComponent(AbilitySplashComponentDef const& def);

	bool IsRelevant() const;
	float GetRadius(CAbility const& ability) const;
	RolledSplashComponent CalculateSplashPayload(CAbility const& ability, bool didCrit, float critMultiplier, DamageRules const& damageRules) const;
	RolledSplashComponent CalculateDotPayload(CAbility const& ability, float deltaSeconds) const;

	void AppendDebugString(EntityDebugContext& debugContext) const;

public:

	float m_radius = 0.f;
	AbilityScalingComponent m_scaling;
	std::optional<AbilityRenderComponent> m_renderComp;
};



//----------------------------------------------------------------------------------------------------------------------
struct RolledPuddleComponent
{
public:

	void Serialize(BinaryArchive& archive);

	bool IsRelevant() const;

	void AppendDebugString(EntityDebugContext& debugContext) const;

public:

	Name m_puddleDefName = Name::Invalid;
	float m_radius = 0.f;
	float m_durationSeconds = 0.f;
	HitPayload m_payload;
	AbilityRenderComponent m_renderComp;
};



//----------------------------------------------------------------------------------------------------------------------
struct AbilityPuddleComponent
{
public:

	AbilityPuddleComponent() = default;
	AbilityPuddleComponent(AbilityPuddleComponentDef const& def);

	bool IsRelevant() const;
	float GetRadius(CAbility const& ability) const;
	float GetDuration(CAbility const& ability) const;
	RolledPuddleComponent CalculatePuddlePayload(CAbility const& ability) const;
	RolledPuddleComponent CalculateDotPayload(CAbility const& ability, float deltaSeconds) const;

	void AppendDebugString(EntityDebugContext& debugContext) const;

public:

	Name m_puddleDefName = Name::Invalid;
	float m_radius = 0.f;
	float m_durationSeconds = 0.f;
	AbilityScalingComponent	m_scaling;
	AbilityRenderComponent	m_renderComp;
};



//----------------------------------------------------------------------------------------------------------------------
struct RolledOnHitComponent
{
public:

	void Serialize(BinaryArchive& archive);

	bool IsRelevant() const;

	void AppendDebugString(EntityDebugContext& debugContext) const;

public:

	HitPayload m_payload;
	RolledSplashComponent	m_splashOnHit;
	RolledPuddleComponent	m_puddleOnHit;
};



//----------------------------------------------------------------------------------------------------------------------
struct AbilityOnHitComponent
{
public:

	AbilityOnHitComponent() = default;
	AbilityOnHitComponent(AbilityOnHitComponentDef const& def);

	bool IsRelevant() const;

	void AppendDebugString(EntityDebugContext& debugContext) const;

public:

	AbilityScalingComponent		m_scaling;
	AbilitySplashComponent		m_splashOnHit;
	AbilityPuddleComponent		m_puddleOnHit;
};