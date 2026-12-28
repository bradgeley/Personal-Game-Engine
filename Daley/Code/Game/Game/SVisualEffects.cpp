// Bradley Christensen - 2022-2026
#include "SVisualEffects.h"
#include "CAnimation.h"
#include "CHealth.h"
#include "CommonNames.h"
#include "CRender.h"
#include "CTime.h"
#include "SCAssetManager.h"
#include "SCRenderer.h"
#include "SpriteShaderCPU.h"
#include "Engine/Assets/AssetManager.h"
#include "Engine/Assets/GridSpriteSheet.h"
#include "Engine/ECS/AdminSystem.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Renderer/InstanceBuffer.h"
#include "Engine/Renderer/Renderer.h"



//----------------------------------------------------------------------------------------------------------------------
void SVisualEffects::Startup()
{
	AddReadDependencies<CHealth, CTime, SCAssetManager>();
	AddWriteDependencies<CAnimation, CRender, SCRenderer>();

	SCAssetManager& scAssetManager = g_ecs->GetSingleton<SCAssetManager>();
	AssetManager& assetManager = *scAssetManager.GetAssetManager();

	SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
	Renderer& renderer = *scRenderer.GetRenderer();
	scRenderer.m_statusEffectsSpriteSheet = assetManager.AsyncLoad<GridSpriteSheet>("Data/SpriteSheets/StatusEffects.xml");
	scRenderer.m_instancesPerSpriteSheet[scRenderer.m_statusEffectsSpriteSheet] = renderer.MakeInstanceBuffer<SpriteInstance>();
}



//----------------------------------------------------------------------------------------------------------------------
void SVisualEffects::Shutdown() const
{
    SCAssetManager& scAssetManager = g_ecs->GetSingleton<SCAssetManager>();
    AssetManager& assetManager = *scAssetManager.GetAssetManager();

    SCRenderer const& scRenderer = g_ecs->GetSingleton<SCRenderer>();
	assetManager.Release(scRenderer.m_statusEffectsSpriteSheet);
}



//----------------------------------------------------------------------------------------------------------------------
// Starts the animation if it isn't playing yet, and adds its sprite at the entity's position. animDef is null until the
// sprite sheet is loaded.
//
static void UpdateStatusEffect(SpriteAnimation& anim, SpriteAnimationDef const* animDef, float deltaSeconds, CRender const& render, float scale, float depth, float orientation, InstanceBuffer& ibo)
{
    if (animDef == nullptr)
    {
        return;
    }
    if (!anim.IsValid())
    {
        anim.ChangeDef(*animDef, true);
    }
    if (!anim.IsValid())
    {
        return;
    }
    anim.Update(deltaSeconds);

    SpriteInstance instance;
    instance.m_dims = Vec2(render.m_renderRadius * 2.f, render.m_renderRadius * 2.f) * scale;
    instance.m_position = Vec3(render.GetRenderPosition(), depth);
    instance.m_spriteIndex = anim.GetCurrentSpriteIndex();
    instance.m_outlineRgba = Rgba8::TransparentBlack;
    instance.m_indoorLight = 255;
    instance.m_outdoorLight = 255;
    instance.m_orientation = orientation;
    ibo.AddInstance(instance);
}



//----------------------------------------------------------------------------------------------------------------------
void SVisualEffects::Run(SystemContext const& context) const
{
    // Read Dependencies
    auto const& healthStorage = context.GetArrayStorageConst<CHealth>();
    auto const& timeStorage = context.GetArrayStorageConst<CTime>();
    SCAssetManager const& scAssetManager = context.GetSingletonConst<SCAssetManager>();
    AssetManager const& assetManager = *scAssetManager.GetAssetManager();

    // Write Dependencies
    auto& renderStorage = context.GetArrayStorage<CRender>();
    auto& animStorage = context.GetArrayStorage<CAnimation>();
    SCRenderer& scRenderer = context.GetSingleton<SCRenderer>();
    Renderer const& renderer = *scRenderer.GetRenderer();

    GridSpriteSheet const* statusEffectsSpriteSheet = assetManager.Get<GridSpriteSheet>(scRenderer.m_statusEffectsSpriteSheet);
    SpriteAnimationDef const* burnAnimDef = statusEffectsSpriteSheet ? statusEffectsSpriteSheet->GetAnimationDef(AttributeNames::Burn) : nullptr;
    SpriteAnimationDef const* hasteAnimDef = statusEffectsSpriteSheet ? statusEffectsSpriteSheet->GetAnimationDef(AttributeNames::Haste) : nullptr;
    SpriteAnimationDef const* slowAnimDef = statusEffectsSpriteSheet ? statusEffectsSpriteSheet->GetAnimationDef(AttributeNames::Slow) : nullptr;

    InstanceBufferID iboID = scRenderer.m_instancesPerSpriteSheet[scRenderer.m_statusEffectsSpriteSheet];
    InstanceBuffer* ibo = renderer.GetInstanceBuffer(iboID);
    ASSERT_OR_DIE(ibo != nullptr, "SVisualEffects::Run - Invalid instance buffer.");

    for (auto it = context.Iterate<CHealth, CRender, CAnimation>(); it.IsValid(); ++it)
    {
        CRender& render = renderStorage[it];
        if (!render.GetIsInCameraView())
        {
            continue;
        }

        CHealth const& health = healthStorage[it];

        float vulnerabilitySaturation = health.GetVulnerabilitySaturation();
        render.m_outlineTint = (vulnerabilitySaturation > 0.05f) ? Rgba8::Purple : render.m_baseOutlineTint;

        // Tint the entity green based on poison
        float poisonSaturation = health.GetPoisonSaturation();
        render.m_tint = Rgba8::Lerp(render.m_baseTint, Rgba8::Green, poisonSaturation);

        // Render a sprite underlay for burning entities
        float burnSaturation = health.GetBurnSaturation();
        if (burnSaturation > 0.f)
        {
            CAnimation& anim = animStorage[it];

            float const orientation = 17.f * static_cast<float>(it.m_currentIndex);
            UpdateStatusEffect(anim.m_burnInstance, burnAnimDef, context.m_deltaSeconds, render, burnSaturation, RenderDepth::s_groundEffects, orientation, *ibo);
        }
    }

    auto healthBit = context.GetComponentBitMask<CHealth>();

    for (auto it = context.Iterate<CTime, CRender, CAnimation>(); it.IsValid(); ++it)
    {
        CRender const& render = renderStorage[it];
        if (!render.GetIsInCameraView())
        {
            continue;
        }

        if (context.HasComponentsUnsafe(it.m_currentIndex, healthBit))
        {
            // Skip stuff with health component (enemies)
            continue;
        }

        CTime const& time = timeStorage[it];
        if (time.IsHasted())
        {
            CAnimation& anim = animStorage[it];
            UpdateStatusEffect(anim.m_hasteInstance, hasteAnimDef, context.m_deltaSeconds, render, 1.f, RenderDepth::s_statusOverlay, 0.f, *ibo);
        }

        if (time.IsSlowed())
        {
            CAnimation& anim = animStorage[it];
            UpdateStatusEffect(anim.m_slowInstance, slowAnimDef, context.m_deltaSeconds, render, 1.f, RenderDepth::s_statusOverlay, 0.f, *ibo);
        }
    }
}


// Update Status Effect animations
// GridSpriteSheet const* statusEffectsSpriteSheet = assetManager.Get<GridSpriteSheet>(anim.m_statusEffectsSpriteSheet);
// if (statusEffectsSpriteSheet)
// {
//     if (SpriteAnimationDef const* burnAnimDef = statusEffectsSpriteSheet->GetAnimationDef("burn"))
//     {
//         anim.m_burnInstance.ChangeDef(*burnAnimDef);
//         anim.m_burnInstance.Update(context.m_deltaSeconds);
//     }
//     if (SpriteAnimationDef const* hasteAnimDef = statusEffectsSpriteSheet->GetAnimationDef("haste"))
//     {
//         anim.m_hasteInstance.ChangeDef(*hasteAnimDef);
//         anim.m_hasteInstance.Update(context.m_deltaSeconds);
//     }
// }