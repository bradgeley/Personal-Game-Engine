// Bradley Christensen - 2022-2026
#include "LightningAbility.h"
#include "CHealth.h"
#include "CPuddle.h"
#include "CTime.h"
#include "CTower.h"
#include "CTransform.h"
#include "EntityDef.h"
#include "LightningAbilityDef.h"
#include "RenderDepth.h"
#include "SCAreaDamage.h"
#include "SCAudioSystem.h"
#include "SCCollision.h"
#include "SCRandomNumberGenerator.h"
#include "SCRunData.h"
#include "SCVeterancy.h"
#include "SCWorld.h"
#include "SEntityFactory.h"
#include "TowerVeterancy.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Math/GeometryUtils.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/Math/RandomNumberGenerator.h"
#include "Engine/Renderer/VertexBuffer.h"
#include "Engine/Renderer/VertexUtils.h"



//----------------------------------------------------------------------------------------------------------------------
static constexpr float s_skyStrikeHeight = 6.f;		// Main strikes come down from this far above the target
static constexpr float s_skyStrikeLean = 0.5f;		// ...and this far to the right, so they don't look perfectly vertical
static constexpr float s_maxKinkRatio = 0.15f;		// Biggest sideways kink, as a fraction of the segment's length
static constexpr float s_maxKinkDistance = 0.75f;	// ...but never more than this, so long bolts don't go wild
static constexpr float s_coreThickness = 0.12f;
static constexpr float s_glowThickness = 0.4f;
static constexpr uint8_t s_coreAlpha = 255;
static constexpr uint8_t s_glowAlpha = 90;



//----------------------------------------------------------------------------------------------------------------------
// Damages the target, and splashes and puddles where it stands. payloadMulti shrinks each time a bolt hops.
//
static void StrikeTarget(SystemContext const& context, EntityID target, RolledOnHitComponent const& rolledHit, float payloadMulti, Rgba8 const& flavorTint, DamageRules const& damageRules)
{
	auto& healthStorage = context.GetArrayStorage<CHealth>();
	auto& timeStorage = context.GetArrayStorage<CTime>();
	auto& transformStorage = context.GetArrayStorage<CTransform>();
	auto& puddleStorage = context.GetArrayStorage<CPuddle>();
	SCWorld const& world = context.GetSingletonConst<SCWorld>();
	SCAreaDamage& areaDamage = context.GetSingleton<SCAreaDamage>();

	Vec2 const targetPos = transformStorage[target].m_pos;

	HitPayload payload = rolledHit.m_payload;
	payload *= payloadMulti;
	if (payload.IsRelevantToHealth())
	{
		CHealth& healthComp = healthStorage[target];
		healthComp.TakePayload(payload, damageRules);
	}
	if (payload.IsRelevantToTime())
	{
		CTime& timeComp = timeStorage[target];
		timeComp.TakePayload(payload);
	}

	if (rolledHit.m_splashOnHit.IsRelevant())
	{
		// SAreaDamage applies it later this frame
		HitPayload splashPayload = rolledHit.m_splashOnHit.m_payload;
		splashPayload *= payloadMulti;
		areaDamage.AddCircle(world, targetPos, rolledHit.m_splashOnHit.m_radius, splashPayload);
	}

	if (rolledHit.m_puddleOnHit.IsRelevant())
	{
		SpawnInfo puddleSpawnInfo;
		puddleSpawnInfo.m_def = EntityDef::GetEntityDef(rolledHit.m_puddleOnHit.m_puddleDefName);
		ASSERT_OR_DIE(puddleSpawnInfo.m_def != nullptr, StringUtils::StringF("EntityDef not found for name: %s", rolledHit.m_puddleOnHit.m_puddleDefName.ToCStr()));
		puddleSpawnInfo.m_spawnPos = targetPos;
		puddleSpawnInfo.m_spawnOrientation = 0.f;
		puddleSpawnInfo.m_spawnLifetime = rolledHit.m_puddleOnHit.m_durationSeconds;
		puddleSpawnInfo.m_spawnScale = rolledHit.m_puddleOnHit.m_radius;

		EntityID puddle = SEntityFactory::SpawnEntity(context, puddleSpawnInfo);
		if (context.IsValid(puddle))
		{
			ASSERT_OR_DIE(context.HasComponentsUnsafe(puddle.GetIndex(), context.GetComponentBitMask<CPuddle>()), "Spawned puddle does not have CPuddle component.");
			RolledPuddleComponent puddleOnHit = rolledHit.m_puddleOnHit;
			puddleOnHit.m_payload *= payloadMulti;
			puddleOnHit.m_renderComp.m_tint = flavorTint;
			puddleOnHit.m_renderComp.m_tint.a = 50;
			CPuddle& puddleComp = puddleStorage[puddle];
			puddleComp.Initialize(puddleOnHit);
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
static bool HasBoltHit(LightningBolt const& bolt, EntityID entityID)
{
	for (int i = 0; i < bolt.m_numHitTargets; ++i)
	{
		if (bolt.m_hitTargets[i] == entityID)
		{
			return true;
		}
	}
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
static void AddBoltHit(LightningBolt& bolt, EntityID entityID)
{
	if (bolt.m_numHitTargets < LightningBolt::s_maxHitTargets)
	{
		bolt.m_hitTargets[bolt.m_numHitTargets] = entityID;
		++bolt.m_numHitTargets;
	}
}



//----------------------------------------------------------------------------------------------------------------------
// The first enemy in the tile the bolt can hop to, between the two distances. Starts at a random spot in the tile, so
// every enemy in a crowded tile gets picked, but usually only looks at one or two of them. Invalid if there's none.
//
static EntityID FindChainTargetInTile(SystemContext const& context, LightningBolt const& bolt, int tileIndex, float minDistanceSquared,
	float maxDistanceSquared, RandomNumberGenerator& rng)
{
	SCCollision const& scCollision = context.GetSingletonConst<SCCollision>();
	auto const& transStorage = context.GetArrayStorageConst<CTransform>();
	auto const& healthStorage = context.GetArrayStorageConst<CHealth>();

	int start = 0;
	int end = 0;
	if (!scCollision.GetEnemyRangeInTile(EnemyLayer::All, tileIndex, start, end))
	{
		return EntityID::Invalid;
	}

	std::vector<EntityID> const& sortedEnemies = scCollision.GetLayer(EnemyLayer::All).m_sortedEnemies;
	int const numEnemies = end - start;
	int const firstOffset = rng.GetRandomIntInRange(0, numEnemies - 1);
	for (int i = 0; i < numEnemies; ++i)
	{
		EntityID const entityID = sortedEnemies[start + (firstOffset + i) % numEnemies];
		if (!context.IsValid(entityID) || HasBoltHit(bolt, entityID))
		{
			continue;
		}

		CHealth const& healthComp = healthStorage[entityID];
		if (!healthComp.GetIsTargetable())
		{
			continue;
		}

		CTransform const& transformComp = transStorage[entityID];
		float const distSquared = MathUtils::GetDistanceSquared2D(bolt.m_pos, transformComp.m_pos);
		if (distSquared >= minDistanceSquared && distSquared <= maxDistanceSquared)
		{
			return entityID;
		}
	}
	return EntityID::Invalid;
}



//----------------------------------------------------------------------------------------------------------------------
// Picks random tiles from the list until one has an enemy to hop to. Tiles with none are taken out, so it uses up the list.
//
static EntityID PickChainTargetFromTiles(SystemContext const& context, LightningBolt const& bolt, std::vector<int>& tileIndices,
	float minDistanceSquared, float maxDistanceSquared, RandomNumberGenerator& rng)
{
	while (!tileIndices.empty())
	{
		int const pickIndex = rng.GetRandomIntInRange(0, static_cast<int>(tileIndices.size()) - 1);
		EntityID const target = FindChainTargetInTile(context, bolt, tileIndices[pickIndex], minDistanceSquared, maxDistanceSquared, rng);
		if (target != EntityID::Invalid)
		{
			return target;
		}
		tileIndices[pickIndex] = tileIndices.back();
		tileIndices.pop_back();
	}
	return EntityID::Invalid;
}



//----------------------------------------------------------------------------------------------------------------------
// Kept between hops so they don't allocate. Thread local in case abilities ever update on more than one thread.
static thread_local std::vector<int> s_chainTilesInRange;
static thread_local std::vector<int> s_chainTilesFarEnough;



//----------------------------------------------------------------------------------------------------------------------
// A random enemy the bolt hasn't hit yet, preferring ones at least minDistance away so the hops look erratic and spread
// out. Falls back to any enemy within maxDistance if none are that far.
//
// Picks a random tile with enemies, then a random enemy in it, instead of looking at every enemy in range: stress tests
// pile hundreds of enemies into a bolt's range, and this runs for every hop.
//
static EntityID FindRandomChainTarget(SystemContext const& context, LightningBolt const& bolt, float minDistance, float maxDistance, RandomNumberGenerator& rng)
{
	SCWorld const& world = context.GetSingletonConst<SCWorld>();
	SCCollision const& scCollision = context.GetSingletonConst<SCCollision>();

	float const minDistanceSquared = minDistance * minDistance;
	float const maxDistanceSquared = maxDistance * maxDistance;

	s_chainTilesInRange.clear();
	s_chainTilesFarEnough.clear();
	world.ForEachPathTileOverlappingCircle(bolt.m_pos, maxDistance, [&](IntVec2 const& worldCoords)
	{
		int const tileIndex = world.m_tiles.GetIndexForCoords(worldCoords);
		int start = 0;
		int end = 0;
		if (!scCollision.GetEnemyRangeInTile(EnemyLayer::All, tileIndex, start, end))
		{
			return true; // keep iterating
		}
		s_chainTilesInRange.push_back(tileIndex);

		// Leaves out tiles that are entirely closer than minDistance
		AABB2 const tileBounds = SCWorld::GetTileBounds(worldCoords);
		float const tileFarthestDistance = (tileBounds.GetCenter() - bolt.m_pos).GetLength() + tileBounds.GetHalfDimensions().GetLength();
		if (tileFarthestDistance >= minDistance)
		{
			s_chainTilesFarEnough.push_back(tileIndex);
		}
		return true; // keep iterating
	});

	EntityID const farTarget = PickChainTargetFromTiles(context, bolt, s_chainTilesFarEnough, minDistanceSquared, maxDistanceSquared, rng);
	if (farTarget != EntityID::Invalid)
	{
		return farTarget;
	}
	return PickChainTargetFromTiles(context, bolt, s_chainTilesInRange, 0.f, maxDistanceSquared, rng);
}



//----------------------------------------------------------------------------------------------------------------------
LightningAbility::LightningAbility(LightningAbilityDef const& def) : Ability(def)
{
	m_strikeSound = def.m_strikeSound;
	m_chainSound = def.m_chainSound;
	m_chainIntervalMin = def.m_chainIntervalMin;
	m_chainIntervalMax = def.m_chainIntervalMax;
	m_chainMinDistanceRatio = def.m_chainMinDistanceRatio;
	m_boltDuration = def.m_boltDuration;

	m_cooldownComp = def.m_cooldownDef;
	m_targetingComp = def.m_targetingDef;
	m_critComp = def.m_critDef;
	m_onHitComp = def.m_onHitDef;
	m_chainComp = def.m_chainDef;
	m_multishotComp = def.m_multishotDef;
}



//----------------------------------------------------------------------------------------------------------------------
void LightningAbility::Update(SystemContext const& context, CAbility const& ability, Vec2 const& location, float timeDilation)
{
	ASSERT_OR_DIE(m_abilityDef, "LightningAbility::Update - m_abilityDef is null.");

	float deltaSeconds = context.m_deltaSeconds * timeDilation;

	// Bolts keep hopping while the tower is on cooldown
	UpdateSegments(context.m_deltaSeconds);
	if (!m_bolts.empty())
	{
		UpdateBolts(context, ability, deltaSeconds);
	}

	m_cooldownComp.m_accumulatedTime += deltaSeconds;

	float timeBetweenAttacks = m_cooldownComp.GetCooldown(ability);
	timeBetweenAttacks = MathUtils::Max(timeBetweenAttacks, StaticGameSettings::s_minTowerAttackCooldown);

	if (m_cooldownComp.m_accumulatedTime <= timeBetweenAttacks)
	{
		return;
	}

	// Cache tiles in range as optimization, so we never search non path tiles that are out of range
	m_targetingComp.UpdateCachedTiles(context, ability, location);
	if (!m_targetingComp.m_hasPathTilesInRange)
	{
		// Enemies only walk on the path, so nothing can come in range until the range changes. Nothing can be hopping
		// either, since bolts only start on enemies in range.
		SleepUntilRangeChanges();
		return;
	}

	// Chains happen later, one hop at a time, so only the main targets are searched for here
	int maxTargets = m_multishotComp.GetAdditionalTargets(ability) + 1;
	if (!m_targetingComp.FindTargets(context, m_owner, maxTargets, 0, 0.f))
	{
		m_cooldownComp.SleepAfterFailedSearch(timeBetweenAttacks, m_owner);
		return;
	}

	RandomNumberGenerator& rng = *context.GetSingleton<SCRandomNumberGenerator>().GetRNG();
	DamageRules const& damageRules = context.GetSingletonConst<SCRunData>().GetDamageRules();
	SCAudioSystem& audio = context.GetSingleton<SCAudioSystem>();
	SCVeterancy& veterancy = context.GetSingleton<SCVeterancy>();
	auto const& transStorage = context.GetArrayStorageConst<CTransform>();
	float attackExperience = TowerVeterancy::GetAttackExperience(ability, m_cooldownComp.m_cooldownSeconds);
	Rgba8 flavorTint = CTower::GetFlavorTint(context.GetComponentConst<CTower>(m_owner));
	int maxChains = m_chainComp.GetMaxChains(ability);

	// Lightning is slow, so a frame never has room for more than one volley: the rest of the time is dropped
	m_cooldownComp.m_accumulatedTime = MathUtils::Min(m_cooldownComp.m_accumulatedTime - timeBetweenAttacks, timeBetweenAttacks);

	audio.PlaySoundEffect(m_strikeSound, location); // Once for the whole volley
	veterancy.AddExperience(m_owner, attackExperience);

	for (int targetIndex = 0; targetIndex < m_targetingComp.m_targetChains.GetDimensions().x; ++targetIndex)
	{
		EntityID target = m_targetingComp.m_targetChains.Get(IntVec2(targetIndex, 0));
		if (target == EntityID::Invalid || !context.IsValid(target))
		{
			continue;
		}

		RolledOnHitComponent rolledHit = RollDamageAndEffects(ability, rng, damageRules);
		StrikeTarget(context, target, rolledHit, 1.f, flavorTint, damageRules);

		Vec2 const targetPos = transStorage[target].m_pos;
		AddSegment(targetPos + Vec2(s_skyStrikeLean, s_skyStrikeHeight), targetPos, rng);

		if (maxChains <= 0)
		{
			continue;
		}

		LightningBolt bolt;
		bolt.m_pos = targetPos;
		bolt.m_chainsRemaining = maxChains;
		bolt.m_timeUntilNextChain = rng.GetRandomFloatInRange(m_chainIntervalMin, m_chainIntervalMax);
		bolt.m_rolledHit = rolledHit;
		AddBoltHit(bolt, target);
		m_bolts.push_back(bolt);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void LightningAbility::UpdateSegments(float deltaSeconds)
{
	for (int i = static_cast<int>(m_segments.size()) - 1; i >= 0; --i)
	{
		LightningSegment& segment = m_segments[i];
		segment.m_secondsRemaining -= deltaSeconds;
		if (segment.m_secondsRemaining <= 0.f)
		{
			m_segments[i] = m_segments.back();
			m_segments.pop_back();
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void LightningAbility::UpdateBolts(SystemContext const& context, CAbility const& ability, float deltaSeconds)
{
	RandomNumberGenerator& rng = *context.GetSingleton<SCRandomNumberGenerator>().GetRNG();
	DamageRules const& damageRules = context.GetSingletonConst<SCRunData>().GetDamageRules();
	SCAudioSystem& audio = context.GetSingleton<SCAudioSystem>();
	auto const& transStorage = context.GetArrayStorageConst<CTransform>();
	Rgba8 flavorTint = CTower::GetFlavorTint(context.GetComponentConst<CTower>(m_owner));

	float maxDistance = m_chainComp.GetChainDistance(ability);
	float minDistance = maxDistance * m_chainMinDistanceRatio;
	float chainPayloadMulti = m_chainComp.GetChainPayloadMulti(ability);

	for (int i = static_cast<int>(m_bolts.size()) - 1; i >= 0; --i)
	{
		LightningBolt& bolt = m_bolts[i];
		bolt.m_timeUntilNextChain -= deltaSeconds;
		if (bolt.m_timeUntilNextChain > 0.f)
		{
			continue;
		}

		EntityID target = FindRandomChainTarget(context, bolt, minDistance, maxDistance, rng);
		if (target != EntityID::Invalid)
		{
			bolt.m_payloadMulti *= chainPayloadMulti;
			StrikeTarget(context, target, bolt.m_rolledHit, bolt.m_payloadMulti, flavorTint, damageRules);

			Vec2 const targetPos = transStorage[target].m_pos;
			AddSegment(bolt.m_pos, targetPos, rng);
			audio.PlaySoundEffect(m_chainSound, targetPos);

			bolt.m_pos = targetPos;
			AddBoltHit(bolt, target);
			--bolt.m_chainsRemaining;
			bolt.m_timeUntilNextChain = rng.GetRandomFloatInRange(m_chainIntervalMin, m_chainIntervalMax);
		}

		if (target == EntityID::Invalid || bolt.m_chainsRemaining <= 0)
		{
			m_bolts[i] = m_bolts.back();
			m_bolts.pop_back();
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void LightningAbility::AddSegment(Vec2 const& start, Vec2 const& end, RandomNumberGenerator& rng)
{
	LightningSegment segment;
	segment.m_start = start;
	segment.m_end = end;
	segment.m_secondsRemaining = m_boltDuration;
	for (float& kinkOffset : segment.m_kinkOffsets)
	{
		kinkOffset = rng.GetRandomFloatInRange(-1.f, 1.f);
	}
	m_segments.push_back(segment);
}



//----------------------------------------------------------------------------------------------------------------------
// Draws a jagged line with kinks at even steps along it, offset sideways
//
static void AddVertsForJaggedLine(VertexBuffer& vbo, LightningSegment const& segment, float thickness, Rgba8 const& tint)
{
	Vec2 const toEnd = segment.m_end - segment.m_start;
	float const length = toEnd.GetLength();
	Vec2 const sideways = toEnd.GetNormalized().GetRotated90();
	float const maxKink = MathUtils::Min(length * s_maxKinkRatio, s_maxKinkDistance);

	Vec2 previous = segment.m_start;
	for (int kinkIndex = 0; kinkIndex < LightningSegment::s_numKinks; ++kinkIndex)
	{
		float const t = static_cast<float>(kinkIndex + 1) / static_cast<float>(LightningSegment::s_numKinks + 1);
		Vec2 const kink = segment.m_start + toEnd * t + sideways * (segment.m_kinkOffsets[kinkIndex] * maxKink);
		VertexUtils::AddVertsForLine2D(vbo, previous, kink, thickness, tint, RenderDepth::s_lasers);
		previous = kink;
	}
	VertexUtils::AddVertsForLine2D(vbo, previous, segment.m_end, thickness, tint, RenderDepth::s_lasers);
}



//----------------------------------------------------------------------------------------------------------------------
void LightningAbility::Render(SystemContext const& context, CAbility const&, Vec2 const&, AbilityRenderContext& renderContext) const
{
	if (m_segments.empty())
	{
		return;
	}

	// Adds to the shared laser vbo, which SRenderAbilities draws once after every ability has rendered
	VertexBuffer& vbo = *renderContext.m_laserVBO;
	Rgba8 const flavorTint = CTower::GetFlavorTint(context.GetComponentConst<CTower>(m_owner));

	for (LightningSegment const& segment : m_segments)
	{
		if (!GeometryUtils::DoesLineIntersectAABB2(segment.m_start, segment.m_end, renderContext.m_cameraBounds))
		{
			continue;
		}

		float const fade = MathUtils::Clamp(segment.m_secondsRemaining / m_boltDuration, 0.f, 1.f);

		Rgba8 glowTint = flavorTint;
		glowTint.a = static_cast<uint8_t>(static_cast<float>(s_glowAlpha) * fade);
		AddVertsForJaggedLine(vbo, segment, s_glowThickness, glowTint);

		Rgba8 coreTint = Rgba8::White;
		coreTint.a = static_cast<uint8_t>(static_cast<float>(s_coreAlpha) * fade);
		AddVertsForJaggedLine(vbo, segment, s_coreThickness, coreTint);
	}
}



//----------------------------------------------------------------------------------------------------------------------
Ability* LightningAbility::DeepCopy() const
{
	LightningAbility* copy = new LightningAbility(*reinterpret_cast<LightningAbilityDef const*>(m_abilityDef));
	*copy = *this;
	return copy;
}



//----------------------------------------------------------------------------------------------------------------------
void LightningAbility::CopyTransientDataTo(Ability& other) const
{
	LightningAbility& otherLightning = static_cast<LightningAbility&>(other);

	otherLightning.m_cooldownComp.m_accumulatedTime = m_cooldownComp.m_accumulatedTime;
	otherLightning.m_bolts = m_bolts;
	otherLightning.m_segments = m_segments;
}



//----------------------------------------------------------------------------------------------------------------------
void LightningAbility::AddDebugVerts(VertexBuffer& out_vbo, SystemContext const& context, CAbility const& ability) const
{
	CTransform const* transform = context.GetComponentUnsafe<CTransform>(m_owner);
	if (transform)
	{
		AddDebugVertsAtLocation(out_vbo, context, ability, transform->m_pos);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void LightningAbility::AddDebugVertsAtLocation(VertexBuffer& out_vbo, SystemContext const&, CAbility const& ability, Vec2 const& location) const
{
	float maxRange = m_targetingComp.GetMaxRange(ability);
	if (maxRange > 0.f)
	{
		VertexUtils::AddVertsForWireDisc2D(out_vbo, location, maxRange, 0.1f, 32, Rgba8::Orange);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void LightningAbility::AppendDebugString(EntityDebugContext& debugContext) const
{
	Ability::AppendDebugString(debugContext);
	debugContext.m_debugString += StringUtils::StringF("Live Bolts: %i\n", static_cast<int>(m_bolts.size()));

	m_cooldownComp.AppendDebugString(debugContext);
	m_targetingComp.AppendDebugString(debugContext);
	m_critComp.AppendDebugString(debugContext);
	m_onHitComp.AppendDebugString(debugContext);
	m_multishotComp.AppendDebugString(debugContext);
	m_chainComp.AppendDebugString(debugContext);
}



//----------------------------------------------------------------------------------------------------------------------
RolledOnHitComponent LightningAbility::RollDamageAndEffects(CAbility const& ability, RandomNumberGenerator& rng, DamageRules const& damageRules) const
{
	RolledOnHitComponent rolledHitResult;

	bool didCrit = false;
	float critChance = m_critComp.GetCritChance(ability);
	float critMultiplier = m_critComp.GetCritMultiplier(ability);
	if (critChance > 0.f)
	{
		float critRoll = rng.GetRandomFloatZeroToOne();
		didCrit = critRoll < critChance;
	}

	AbilityFlags combinedFlags = m_abilityDef->m_innateFlags + ability.m_globalFlags;

	if (combinedFlags.HasFlag(AbilityFlag::Hit) && m_onHitComp.m_scaling.IsRelevant())
	{
		rolledHitResult.m_payload = m_onHitComp.m_scaling.CalculateHitPayload(ability, didCrit, critMultiplier, damageRules);
	}

	if (combinedFlags.HasFlag(AbilityFlag::Splash) && m_onHitComp.m_splashOnHit.IsRelevant())
	{
		rolledHitResult.m_splashOnHit = m_onHitComp.m_splashOnHit.CalculateSplashPayload(ability, didCrit, critMultiplier, damageRules);
	}

	if (combinedFlags.HasFlag(AbilityFlag::Puddle) && m_onHitComp.m_puddleOnHit.IsRelevant())
	{
		rolledHitResult.m_puddleOnHit = m_onHitComp.m_puddleOnHit.CalculatePuddlePayload(ability);
	}

	return rolledHitResult;
}



//----------------------------------------------------------------------------------------------------------------------
void LightningAbility::SerializeRuntimeState(BinaryArchive& archive)
{
	Ability::SerializeRuntimeState(archive);
	archive.Serialize(m_cooldownComp.m_accumulatedTime, m_cooldownComp.m_numFailedSearches);
}
