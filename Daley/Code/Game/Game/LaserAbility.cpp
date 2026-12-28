// Bradley Christensen - 2022-2026
#include "LaserAbility.h"
#include "CAbility.h"
#include "CHealth.h"
#include "CTime.h"
#include "CTower.h"
#include "CTransform.h"
#include "LaserAbilityDef.h"
#include "RenderDepth.h"
#include "SCAreaDamage.h"
#include "SCAudioSystem.h"
#include "SCRunData.h"
#include "SCVeterancy.h"
#include "SCWorld.h"
#include "SEntityFactory.h"
#include "TowerVeterancy.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Math/GeometryUtils.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Renderer/VertexBuffer.h"
#include "Engine/Renderer/VertexUtils.h"



//----------------------------------------------------------------------------------------------------------------------
LaserAbility::LaserAbility(LaserAbilityDef const& def) : Ability(def)
{
    m_targetingComp = def.m_targetingDef;
	m_onHitComp = def.m_onHitDef;
	m_renderComp = def.m_renderDef;
	m_usesFlavorTint = def.m_usesFlavorTint;
	m_chainComp = def.m_chainDef;
	m_multishotComp = def.m_multishotDef;
	m_loopSound = def.m_loopSound;
}



//----------------------------------------------------------------------------------------------------------------------
void LaserAbility::Update(SystemContext const& context, CAbility const& ability, Vec2 const& location, float timeDilation)
{
	ASSERT_OR_DIE(m_abilityDef, "LaserAbility::Update - m_abilityDef is null.");

	float deltaSeconds = context.m_deltaSeconds * timeDilation;
    if (deltaSeconds == 0.f)
    {
        return;
    }

	SCWorld const& world = context.GetSingletonConst<SCWorld>();
	auto& areaDamage = context.GetSingleton<SCAreaDamage>();
	DamageRules const& damageRules = context.GetSingletonConst<SCRunData>().GetDamageRules();

	auto& healthStorage = context.GetArrayStorage<CHealth>();
	auto& timeStorage = context.GetArrayStorage<CTime>();
	auto& transformStorage = context.GetArrayStorage<CTransform>();
     
    // Cache tiles in range as optimization, so we never search non path tiles that are out of range
    m_targetingComp.UpdateCachedTiles(context, ability, location);

    int maxTargets = m_multishotComp.GetAdditionalTargets(ability) + 1;
    int maxChains = m_chainComp.GetMaxChains(ability);
    float chainDistance = m_chainComp.GetChainDistance(ability);

    if (!m_targetingComp.FindTargets(context, m_owner, maxTargets, maxChains, chainDistance))
    {
        return;
    }

    RolledOnHitComponent const payload = RollDamageAndEffects(ability, deltaSeconds);
	if (!payload.IsRelevant())
	{
		return;
	}

	// Every firing laser with the same sound adds to one shared loop, see SCAudioSystem::AddLoopedSoundSource
	SCAudioSystem& audio = context.GetSingleton<SCAudioSystem>();
	audio.AddLoopedSoundSource(m_loopSound, location);

	SCVeterancy& veterancy = context.GetSingleton<SCVeterancy>();
	veterancy.AddExperience(m_owner, TowerVeterancy::GetExperienceOverTime(ability, deltaSeconds));

    for (int targetIndex = 0; targetIndex < m_targetingComp.m_targetChains.GetDimensions().x; ++targetIndex)
    {
        float chainPayloadMulti = 1.f;

        for (int chainIndex = 0; chainIndex < m_targetingComp.m_targetChains.GetDimensions().y; ++chainIndex)
        {
            EntityID target = m_targetingComp.m_targetChains.Get(IntVec2(targetIndex, chainIndex));
            if (target == EntityID::Invalid)
            {
                break;
            }

			HitPayload chainPayload = payload.m_payload;
            chainPayload *= chainPayloadMulti;

            chainPayloadMulti *= m_chainComp.m_chainPayloadMulti;

            if (chainPayload.IsRelevantToHealth())
            {
                CHealth& healthComp = healthStorage[target];
                healthComp.TakePayload(chainPayload, damageRules);
            }

            if (chainPayload.IsRelevantToTime())
            {
                CTime& timeComp = timeStorage[target];
				timeComp.TakePayload(chainPayload);
            }

            if (payload.m_splashOnHit.IsRelevant())
            {
                // SAreaDamage applies it later this frame
                CTransform const& splashOrigin = transformStorage[target];
                areaDamage.AddCircle(world, splashOrigin.m_pos, payload.m_splashOnHit.m_radius, payload.m_splashOnHit.m_payload);
            }
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void LaserAbility::Render(SystemContext const& context, CAbility const&, Vec2 const& location, AbilityRenderContext& renderContext) const
{
    // Adds to the shared laser vbo, which SRenderLasers draws once after everything the lasers go over
    constexpr float laserThickness = 0.25f;
    VertexBuffer& vbo = *renderContext.m_laserVBO;

    Rgba8 tint = m_renderComp.m_tint;
    if (m_usesFlavorTint)
    {
        tint = CTower::GetFlavorTint(context.GetComponentConst<CTower>(m_owner));
        tint.a = m_renderComp.m_tint.a;
    }

    for (int targetIndex = 0; targetIndex < m_targetingComp.m_targetChains.GetDimensions().x; ++targetIndex)
    {
        Vec2 currentChainStartLocation = location;

        for (int chainIndex = 0; chainIndex < m_targetingComp.m_targetChains.GetDimensions().y; ++chainIndex)
        {
            EntityID target = m_targetingComp.m_targetChains.Get(IntVec2(targetIndex, chainIndex));
            if (!context.IsValid(target))
            {
                continue;
            }

            if (CTransform const* transform = context.GetComponentUnsafe<CTransform>(target))
            {
                bool isOnScreen = GeometryUtils::DoesLineIntersectAABB2(currentChainStartLocation, transform->m_pos, renderContext.m_cameraBounds);
                if (isOnScreen)
                {
                    VertexUtils::AddVertsForLine2D(vbo, currentChainStartLocation, transform->m_pos, laserThickness, tint, RenderDepth::s_lasers);
                }
                currentChainStartLocation = transform->m_pos; // The next link starts here even if this one was off screen
            }
        }
    }
}



//----------------------------------------------------------------------------------------------------------------------
Ability* LaserAbility::DeepCopy() const
{
    LaserAbility* copy = new LaserAbility(*reinterpret_cast<LaserAbilityDef const*>(m_abilityDef));
    *copy = *this;
	return copy;
}



//----------------------------------------------------------------------------------------------------------------------
void LaserAbility::CopyTransientDataTo(Ability&) const
{

}



//----------------------------------------------------------------------------------------------------------------------
void LaserAbility::AddDebugVerts(VertexBuffer& out_vbo, SystemContext const& context, CAbility const& ability) const
{
    CTransform const* transform = context.GetComponentUnsafe<CTransform>(m_owner);
    if (transform)
    {
        AddDebugVertsAtLocation(out_vbo, context, ability, transform->m_pos);
    }
}



//----------------------------------------------------------------------------------------------------------------------
void LaserAbility::AddDebugVertsAtLocation(VertexBuffer& out_vbo, SystemContext const&, CAbility const& ability, Vec2 const& location) const
{
    float maxRange = m_targetingComp.GetMaxRange(ability);
    if (maxRange > 0.f)
    {
        VertexUtils::AddVertsForWireDisc2D(out_vbo, location, maxRange, 0.1f, 32, Rgba8::Orange);
    }
}



//----------------------------------------------------------------------------------------------------------------------
void LaserAbility::AppendDebugString(EntityDebugContext& debugContext) const
{
    Ability::AppendDebugString(debugContext);

	m_cooldownComp.AppendDebugString(debugContext);
	m_critComp.AppendDebugString(debugContext);
    m_targetingComp.AppendDebugString(debugContext);    
    m_onHitComp.AppendDebugString(debugContext);
	m_chainComp.AppendDebugString(debugContext);
	m_multishotComp.AppendDebugString(debugContext);
}



//----------------------------------------------------------------------------------------------------------------------
RolledOnHitComponent LaserAbility::RollDamageAndEffects(CAbility const& ability, float deltaSeconds) const
{
	RolledOnHitComponent rolledHitResult;

    AbilityFlags combinedFlags = m_abilityDef->m_innateFlags + ability.m_globalFlags;
    bool canHit = combinedFlags.HasFlag(AbilityFlag::Hit);
    bool canSplash = combinedFlags.HasFlag(AbilityFlag::Splash);
	// Lasers have no puddles, so the Puddle flag also turns on their splash (intended, 2026-12-07)
	bool canSplashOrPuddle = canSplash || combinedFlags.HasFlag(AbilityFlag::Puddle);

    if (canHit && m_onHitComp.m_scaling.IsRelevant())
    {
        rolledHitResult.m_payload = m_onHitComp.m_scaling.CalculateDotPayload(ability, deltaSeconds);
    }

    if (canSplashOrPuddle && m_onHitComp.m_splashOnHit.IsRelevant())
    {
        rolledHitResult.m_splashOnHit = m_onHitComp.m_splashOnHit.CalculateDotPayload(ability, deltaSeconds);
    }

	return rolledHitResult;
}