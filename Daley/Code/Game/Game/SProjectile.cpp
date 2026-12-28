// Bradley Christensen - 2022-2026
#include "SProjectile.h"
#include "CProjectile.h"
#include "CPuddle.h"
#include "CTransform.h"
#include "CHealth.h"
#include "CTime.h"
#include "EntityDef.h"
#include "SCAreaDamage.h"
#include "SCAudioSystem.h"
#include "SCRunData.h"
#include "SCEntityFactory.h"
#include "SCWorld.h"
#include "SEntityFactory.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/ECS/SystemContext.h"



//----------------------------------------------------------------------------------------------------------------------
void SProjectile::Startup()
{
	AddWriteAllDependencies();

	m_runWhilePaused = false;
}



//----------------------------------------------------------------------------------------------------------------------
EntityID GetNextValidProjTarget(CProjectile& proj, SystemContext const& context)
{
	while (proj.NextTarget())
	{
		EntityID nextTarget = proj.GetTarget();
		if (nextTarget != EntityID::Invalid && context.IsValid(nextTarget))
		{
			return nextTarget;
		}
	}
	return EntityID::Invalid;
}



//----------------------------------------------------------------------------------------------------------------------
// The target may have died mid flight (the projectile then flies to its last position), so only hit it if it's still alive
//
static void HitMainTarget(SystemContext const& context, CProjectile const& proj, EntityID target)
{
	HitPayload const payload = proj.GetMainTargetPayload();
	if (!payload.HasValue() || target == EntityID::Invalid || !context.IsValid(target))
	{
		return;
	}

	if (payload.IsRelevantToHealth())
	{
		DamageRules const& damageRules = context.GetSingletonConst<SCRunData>().GetDamageRules();
		auto& healthStorage = context.GetArrayStorage<CHealth>();
		CHealth& targetHealth = healthStorage[target];

		targetHealth.TakePayload(payload, damageRules);
	}
	if (payload.IsRelevantToTime())
	{
		auto& timeStorage = context.GetArrayStorage<CTime>();
		CTime& targetTime = timeStorage[target];

		targetTime.TakePayload(payload);
	}
}



//----------------------------------------------------------------------------------------------------------------------
static void SpawnPuddle(SystemContext const& context, CProjectile const& proj)
{
	auto const& puddleOnHit = proj.m_onHitComp.m_puddleOnHit;

	SpawnInfo puddleSpawnInfo;
	puddleSpawnInfo.m_def = EntityDef::GetEntityDef(puddleOnHit.m_puddleDefName);
	ASSERT_OR_DIE(puddleSpawnInfo.m_def != nullptr, StringUtils::StringF("EntityDef not found for name: %s", puddleOnHit.m_puddleDefName.ToCStr()));
	puddleSpawnInfo.m_spawnPos = proj.m_targetPos.value();
	puddleSpawnInfo.m_spawnOrientation = 0.f;
	puddleSpawnInfo.m_spawnLifetime = puddleOnHit.m_durationSeconds;
	puddleSpawnInfo.m_spawnScale = puddleOnHit.m_radius;

	EntityID const puddle = SEntityFactory::SpawnEntity(context, puddleSpawnInfo);
	if (context.IsValid(puddle))
	{
		// Pass along damage, color, to puddle effect
		CPuddle& puddleComp = context.GetComponentRef<CPuddle>(puddle);
		puddleComp.Initialize(puddleOnHit);
	}
}



//----------------------------------------------------------------------------------------------------------------------
static void HitTarget(SystemContext const& context, CProjectile const& proj, EntityID target, Vec2 const& hitPos)
{
	if (!proj.m_onHitComp.IsRelevant())
	{
		return;
	}

	HitMainTarget(context, proj, target);

	if (proj.m_onHitComp.m_splashOnHit.IsRelevant())
	{
		SCWorld const& world = context.GetSingletonConst<SCWorld>();
		SCAreaDamage& areaDamage = context.GetSingleton<SCAreaDamage>();

		// Projectile is doing aoe damage around target. SAreaDamage applies it later this frame.
		areaDamage.AddCircle(world, hitPos, proj.m_onHitComp.m_splashOnHit.m_radius, proj.GetSplashPayload());
	}

	if (proj.m_onHitComp.m_puddleOnHit.IsRelevant())
	{
		SpawnPuddle(context, proj);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SProjectile::Run(SystemContext const& context) const
{
	// Write Dependencies
	auto& factory = context.GetSingleton<SCEntityFactory>();
	auto& projStorage = context.GetPoolStorage<CProjectile>();
	auto& transStorage = context.GetArrayStorage<CTransform>();
	auto& audio = context.GetSingleton<SCAudioSystem>();
	// Spawn Entity (All)

	for (auto it = context.Iterate<CProjectile, CTransform>(); it.IsValid(); ++it)
	{
		CProjectile& proj = projStorage[it];
		EntityID target = proj.GetTarget();
		
		if (target == EntityID::Invalid || !context.IsValid(target))
		{
			if (!proj.m_targetPos.has_value())
			{
				factory.m_entitiesToDestroy.push_back(it.GetEntityID());
				continue;
			}
		}
		else
		{
			CTransform const& targetTransform = transStorage[target];
			proj.m_targetPos = targetTransform.m_pos;
		}

		CTransform& transform = transStorage[it];
		float moveTimeThisFrame = context.m_deltaSeconds + proj.m_accumulatedTime;
		float moveDistThisFrame = proj.m_projSpeed * moveTimeThisFrame;
		Vec2 toTarget = proj.m_targetPos.value() - transform.m_pos;
		Vec2 moveThisFrame = toTarget.GetNormalized() * proj.m_projSpeed * moveTimeThisFrame;
		proj.m_accumulatedTime = 0.f;

		// Perform proj movement
		transform.m_pos += moveThisFrame;
		transform.m_orientation = toTarget.GetAngleDegrees();

		// Check if near destination
		float distSquaredToTarget = toTarget.GetLengthSquared();
		if (distSquaredToTarget > moveDistThisFrame * moveDistThisFrame)
		{
			continue;
		}

		// Projectile hit target
		transform.m_pos = proj.m_targetPos.value();
		audio.PlaySoundEffect(proj.m_hitSound, transform.m_pos);

		EntityID nextTarget = GetNextValidProjTarget(proj, context);
		if (nextTarget == EntityID::Invalid)
		{
			factory.m_entitiesToDestroy.push_back(it.GetEntityID());
		}

		HitTarget(context, proj, target, transform.m_pos);
	}
}