// Bradley Christensen - 2022-2026
#include "SRenderSwirls.h"
#include "CAnimation.h"
#include "CRender.h"
#include "CProjectile.h"
#include "CTower.h"
#include "FlavorDef.h"
#include "GameCommon.h"
#include "SCAssetManager.h"
#include "SCRenderer.h"
#include "SCWorld.h"
#include "SpriteShaderCPU.h"
#include "SwirlShaderCPU.h"
#include "Engine/Assets/AssetManager.h"
#include "Engine/Assets/GridSpriteSheet.h"
#include "Engine/Assets/ShaderAsset.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/ECS/AdminSystem.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/Renderer/ConstantBuffer.h"
#include "Engine/Renderer/InstanceBuffer.h"
#include "Engine/Renderer/Renderer.h"



//----------------------------------------------------------------------------------------------------------------------
void SRenderSwirls::Startup()
{
	m_runOnMainThread = true; // Draws
    AddReadDependencies<CAnimation, CRender, CTower, CProjectile>();
    AddWriteDependencies<SCAssetManager, SCRenderer>();

	SCAssetManager& scAssetManager = g_ecs->GetSingleton<SCAssetManager>();
	AssetManager& assetManager = *scAssetManager.GetAssetManager();

    SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
    Renderer& renderer = *scRenderer.GetRenderer();

    // Flavor constants
	scRenderer.m_flavorConstantsBuffer = renderer.MakeConstantBuffer(sizeof(FlavorConstants));
	ConstantBuffer* flavorCbo = renderer.GetConstantBuffer(scRenderer.m_flavorConstantsBuffer);

	FlavorConstants flavorConstants;
	Vec4 magentaRgb = Vec4(1.f, 0.f, 1.f, 1.f); // default to magenta for missing flavors
    flavorConstants.m_flavorTints.fill(magentaRgb);

	auto const& flavorDefs = FlavorDef::GetAllFlavorDefs(); // Ensure flavor defs are loaded before we try to use them
	ASSERT_OR_DIE(flavorDefs.size() <= flavorConstants.m_flavorTints.size(), StringUtils::StringF("SRenderSwirls::Startup - %d flavors, but FlavorConstants only holds %d tints (raise it here and in SwirlShader.hlsl)", static_cast<int>(flavorDefs.size()), static_cast<int>(flavorConstants.m_flavorTints.size())).c_str());
	for (int i = 0; i < static_cast<int>(flavorDefs.size()); ++i)
	{
		FlavorDef const& flavorDef = flavorDefs[i];
		flavorDef.m_tint.GetAsFloats(&flavorConstants.m_flavorTints[i].x);
	}
	flavorCbo->Update(flavorConstants);

    // Swirl Shader
    scRenderer.m_swirlShaderAsset = assetManager.AsyncLoad<ShaderAsset>("Data/Shaders/SwirlShader.xml");

    // Swirl Instances
	scRenderer.m_swirlInstanceBuffer = renderer.MakeInstanceBuffer<SwirlInstance>();
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderSwirls::Shutdown() const
{
    SCAssetManager& scAssetManager = g_ecs->GetSingleton<SCAssetManager>();
    AssetManager& assetManager = *scAssetManager.GetAssetManager();

    SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
    Renderer& renderer = *scRenderer.GetRenderer();

    // Flavor constants
    renderer.ReleaseConstantBuffer(scRenderer.m_flavorConstantsBuffer);

    // Swirl Shader
    assetManager.Release(scRenderer.m_swirlShaderAsset);

    // Swirl Instances
    renderer.ReleaseInstanceBuffer(scRenderer.m_swirlInstanceBuffer);
}



//----------------------------------------------------------------------------------------------------------------------
// Towers and the projectiles they shoot carry flavors. Null for everything else
//
static FlavorList const* GetFlavors(SystemContext const& context, GroupIter const& it)
{
    if (CTower const* tower = context.GetComponentConst<CTower>(it))
    {
        return &tower->m_flavors;
    }
    if (CProjectile const* projectile = context.GetComponentConst<CProjectile>(it))
    {
        return &projectile->m_flavors;
    }
    return nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
static SwirlInstance MakeSwirlInstance(CRender const& render, CAnimation const& anim, FlavorList const& flavors, GridSpriteSheet const& spriteSheet)
{
    SwirlInstance instance;
    instance.m_position = Vec3(render.GetRenderPosition(), render.GetRenderDepth());
    instance.m_orientation = render.GetRenderOrientation();
    instance.m_rgba = render.m_tint;
    instance.m_outlineRgba = render.m_outlineTint;
    instance.m_dims = spriteSheet.GetSpriteDimensions() * render.m_renderRadius * 2.f;
    instance.m_indoorLight = 255; // todo:
    instance.m_outdoorLight = 255; // todo:
    instance.m_spriteIndex = anim.m_animInstance.GetCurrentSpriteIndex();
    instance.m_swirlOffset = anim.m_swirlOffset;

    instance.m_numFlavors = static_cast<uint8_t>(MathUtils::Min(flavors.GetCount(), StaticGameSettings::s_absoluteSwirlLimit)); // Shader only reads s_absoluteSwirlLimit flavor indices
    if (instance.m_numFlavors == 2)
    {
        instance.m_numSwirls = 3;
        instance.m_swirlRotation = 360.f;
    }
    else if (instance.m_numFlavors == 3)
    {
        instance.m_numSwirls = 2;
        instance.m_swirlRotation = 180.f;
    }

    for (int i = 0; i < StaticGameSettings::s_absoluteSwirlLimit; ++i)
    {
        FlavorDef const* flavorDef = flavors.Get(i);
        if (flavorDef)
        {
            instance.m_flavorIndices[i] = static_cast<uint8_t>(flavorDef->m_flavorIndex);
        }
    }
    return instance;
}



//----------------------------------------------------------------------------------------------------------------------
static void DrawSwirls(Renderer& renderer, SCRenderer const& scRenderer, GridSpriteSheet const& spriteSheet, ShaderID swirlShaderID)
{
    InstanceBuffer* ibo = renderer.GetInstanceBuffer(scRenderer.m_swirlInstanceBuffer);
    if (!ibo || ibo->GetNumInstances() == 0)
    {
        return;
    }

    ConstantBuffer* spriteCbo = renderer.GetConstantBuffer(scRenderer.m_spriteSheetConstantsBuffer);
    ASSERT_OR_DIE(spriteCbo != nullptr, "SRenderSwirls::Run - Invalid constant buffer.");

    SpriteSheetConstants spriteSheetConstants;
    spriteSheetConstants.m_layout = spriteSheet.GetLayout();
    spriteSheetConstants.m_edgePadding = spriteSheet.GetEdgePadding();
    spriteSheetConstants.m_innerPadding = spriteSheet.GetInnerPadding();
    spriteSheetConstants.m_textureDims = spriteSheet.GetTextureDimensions();
    spriteCbo->Update(spriteSheetConstants);

    renderer.BindConstantBuffer(scRenderer.m_spriteSheetConstantsBuffer, SpriteSheetConstants::GetSlot());
    renderer.BindConstantBuffer(scRenderer.m_flavorConstantsBuffer, FlavorConstants::GetSlot());
    spriteSheet.SetRendererState();
    renderer.BindShader(swirlShaderID);
    renderer.DrawInstanced(6, *ibo);

    // Clear out instances we rendered
    ibo->ClearInstances();
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderSwirls::Run(SystemContext const& context) const
{
    // Read Dependencies
    auto& animStorage = context.GetArrayStorageConst<CAnimation>();
    auto& renderStorage = context.GetArrayStorageConst<CRender>();

    // Write Dependencies
    SCRenderer& scRenderer = context.GetSingleton<SCRenderer>();
    Renderer& renderer = *scRenderer.GetRenderer();

    SCAssetManager& scAssetManager = context.GetSingleton<SCAssetManager>();
    AssetManager const& assetManager = *scAssetManager.GetAssetManager();

    ShaderAsset const* swirlShaderAsset = assetManager.Get<ShaderAsset>(scRenderer.m_swirlShaderAsset);
    if (swirlShaderAsset == nullptr)
    {
        return;
    }

    GridSpriteSheet const* iceCreamSpriteSheet = nullptr;

    // Push back an instance for every entity in camera view this frame
    for (auto it = context.Iterate<CRender, CAnimation>(); it.IsValid(); ++it)
    {
        CRender const& render = renderStorage[it];
        if (!render.GetIsInCameraView())
        {
            continue;
        }

        CAnimation const& anim = animStorage[it];
        if (anim.m_renderStyle != SpriteRenderStyle::Swirl || anim.m_gridSpriteSheet == AssetID::Invalid || !anim.m_animInstance.IsValid())
        {
            continue;
        }

        FlavorList const* flavors = GetFlavors(context, it);
        if (flavors == nullptr)
        {
            continue;
        }

        GridSpriteSheet const* spriteSheet = assetManager.Get<GridSpriteSheet>(anim.m_gridSpriteSheet);
        if (!spriteSheet)
        {
            // not loaded yet
            continue;
        }

        iceCreamSpriteSheet = spriteSheet; // todo: remove this when we have a swirl shader that can handle multiple sprite sheets

        InstanceBuffer* ibo = renderer.GetInstanceBuffer(scRenderer.m_swirlInstanceBuffer);
        ASSERT_OR_DIE(ibo != nullptr, "SRenderSwirls::Run - Invalid instance buffer.");
        ibo->AddInstance(MakeSwirlInstance(render, anim, *flavors, *spriteSheet));
    }

    // Null if there was nothing to draw, or if it's reloading right now
    if (iceCreamSpriteSheet)
    {
        DrawSwirls(renderer, scRenderer, *iceCreamSpriteSheet, swirlShaderAsset->GetShaderID());
    }
}