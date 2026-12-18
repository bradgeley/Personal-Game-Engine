// Bradley Christensen - 2022-2026
#include "PassiveAoEAbility.h"
#include "CAbility.h"
#include "CTags.h"
#include "CTime.h"
#include "CTransform.h"
#include "SCAreaDamage.h"
#include "SCAudioSystem.h"
#include "SCCollision.h"
#include "SCRenderer.h"
#include "SCVeterancy.h"
#include "SCWorld.h"
#include "DiscShaderCPU.h"
#include "PassiveAoEAbilityDef.h"
#include "RenderDepth.h"
#include "TowerVeterancy.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Math/GeometryUtils.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Renderer/InstanceBuffer.h"
#include "Engine/Renderer/VertexBuffer.h"
#include "Engine/Renderer/VertexUtils.h"



//----------------------------------------------------------------------------------------------------------------------
static void SlowEnemiesInTiles(SystemContext const& context, std::vector<int> const& tileIndices)
{
	// Read Dependencies
	SCCollision const& collision = context.GetSingletonConst<SCCollision>();

	// Write Dependencies
	auto& timeStorage = context.GetArrayStorage<CTime>();

	for (int tileIndex : tileIndices)
	{
		collision.ForEachEnemyInTile(tileIndex, [&](EntityID entityID)
		{
			if (context.IsValid(entityID))
			{
				CTime& time = timeStorage[entityID];
				time.SetIsSlowedThisFrame(true);
			}
			return true;
		});
	}
}



//----------------------------------------------------------------------------------------------------------------------
PassiveAoEAbility::PassiveAoEAbility(PassiveAoEAbilityDef const& def) : Ability(def)
{
	m_targetingComp = def.m_targetingDef;
	m_puddleComp = def.m_puddleDef;
	m_loopSound = def.m_loopSound;
}



//----------------------------------------------------------------------------------------------------------------------
void PassiveAoEAbility::Update(SystemContext const& context, CAbility const& ability, Vec2 const& location, float timeDilation)
{
    ASSERT_OR_DIE(m_abilityDef, "PassiveAoEAbility::Update - m_abilityDef is null.");

	// Read Dependencies
	SCWorld const& world = context.GetSingletonConst<SCWorld>();

    // Write Dependencies
	auto& areaDamage = context.GetSingleton<SCAreaDamage>();

	float deltaSeconds = context.m_deltaSeconds * timeDilation;
	RolledPuddleComponent payload = m_puddleComp.CalculateDotPayload(ability, deltaSeconds);
    if (!payload.IsRelevant())
    {
        return;
    }

    m_targetingComp.UpdateCachedTiles(context, ability, location);
	// Only checks that something is in range: the damage goes to every enemy in the tiles in range (see SCAreaDamage)
	if (!m_targetingComp.FindTargets(context, ability, 1))
	{
		return;
	}

	// Every working tower with the same sound adds to one shared loop, see SCAudioSystem::AddLoopedSoundSource
	SCAudioSystem& audio = context.GetSingleton<SCAudioSystem>();
	audio.AddLoopedSoundSource(m_loopSound, location);

	SCVeterancy& veterancy = context.GetSingleton<SCVeterancy>();
	veterancy.AddExperience(m_owner, TowerVeterancy::GetExperienceOverTime(ability, deltaSeconds));

	// Passive AoE towers can only slow 1 frame at a time
	HitPayload areaPayload = payload.m_payload;
	if (areaPayload.m_slowDuration > 0.f)
	{
		SlowEnemiesInTiles(context, m_targetingComp.m_cachedTilesInRange);
	}
	areaPayload.m_slowDuration = 0.f;

	// SAreaDamage applies it later this frame
	areaDamage.AddTiles(world, m_targetingComp.m_cachedTilesInRange, areaPayload);
}



//----------------------------------------------------------------------------------------------------------------------
void PassiveAoEAbility::Render(SystemContext const& context, CAbility const& ability, Vec2 const& location, AbilityRenderContext& renderContext) const
{
	float radius = m_targetingComp.GetMaxRange(ability);
	if (!GeometryUtils::DoesDiscOverlapAABB(location, radius, renderContext.m_cameraBounds))
	{
		return;
	}

	CTags const& ownerTags = *context.GetComponentUnsafe<CTags>(m_owner);
	Rgba8 flavorTint = ownerTags.GetFlavorTint();

    DiscRenderInstance discInstance;
    discInstance.m_position = Vec3(location, RenderDepth::s_groundEffects);
    discInstance.m_radius = radius;
	discInstance.m_tint = flavorTint;
    discInstance.m_tint.a = 25;
    renderContext.m_discIBO->AddInstance(discInstance);
}



//----------------------------------------------------------------------------------------------------------------------
Ability* PassiveAoEAbility::DeepCopy() const
{
    PassiveAoEAbility* copy = new PassiveAoEAbility(*reinterpret_cast<PassiveAoEAbilityDef const*>(m_abilityDef));
    *copy = *this;
	return copy;
}



//----------------------------------------------------------------------------------------------------------------------
void PassiveAoEAbility::CopyTransientDataTo(Ability&) const
{

}



//----------------------------------------------------------------------------------------------------------------------
void PassiveAoEAbility::AddDebugVerts(VertexBuffer& out_vbo, SystemContext const& context, CAbility const& ability) const
{
    CTransform const* transform = context.GetComponentUnsafe<CTransform>(m_owner);
    if (transform)
    {
        AddDebugVertsAtLocation(out_vbo, context, ability, transform->m_pos);
    }
}



//----------------------------------------------------------------------------------------------------------------------
void PassiveAoEAbility::AddDebugVertsAtLocation(VertexBuffer& out_vbo, SystemContext const&, CAbility const& ability, Vec2 const& location) const
{
    float maxRange = m_targetingComp.GetMaxRange(ability);
    if (maxRange > 0.f)
    {
        VertexUtils::AddVertsForWireDisc2D(out_vbo, location, maxRange, 0.1f, 32, Rgba8::Orange);
    }
}



//----------------------------------------------------------------------------------------------------------------------
void PassiveAoEAbility::AppendDebugString(EntityDebugContext& debugContext) const
{
    Ability::AppendDebugString(debugContext);

	m_targetingComp.AppendDebugString(debugContext);
    m_puddleComp.AppendDebugString(debugContext);
}



//----------------------------------------------------------------------------------------------------------------------
HitPayload PassiveAoEAbility::GetDotPayload(float deltaSeconds) const
{
	HitPayload payload;

	payload.m_physical = m_puddleComp.m_scaling.m_physical * deltaSeconds;
	payload.m_burn = m_puddleComp.m_scaling.m_burn * deltaSeconds;
	payload.m_poison = m_puddleComp.m_scaling.m_poison * deltaSeconds;
	payload.m_slowDuration = m_puddleComp.m_scaling.m_slow * deltaSeconds;
	payload.m_hasteDuration = m_puddleComp.m_scaling.m_haste * deltaSeconds;
    
    return payload;
}