// Bradley Christensen - 2022-2026
#include "SRenderEntities.h"
#include "CAnimation.h"
#include "CRender.h"
#include "SCAssetManager.h"
#include "SCCamera.h"
#include "SCRenderer.h"
#include "SCWorld.h"
#include "SpriteShaderCPU.h"
#include "Engine/Assets/AssetManager.h"
#include "Engine/Assets/GridSpriteSheet.h"
#include "Engine/Assets/ShaderAsset.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/ECS/AdminSystem.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Renderer/ConstantBuffer.h"
#include "Engine/Renderer/InstanceBuffer.h"
#include "Engine/Renderer/Renderer.h"
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
void SRenderEntities::Startup()
{
    AddReadDependencies<CAnimation, CRender, SCCamera>();
    AddWriteDependencies<SCAssetManager, SCRenderer>();

	SCAssetManager& scAssetManager = g_ecs->GetSingleton<SCAssetManager>();
	AssetManager& assetManager = *scAssetManager.GetAssetManager();

    SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
    Renderer& renderer = *scRenderer.GetRenderer();

    scRenderer.m_spriteSheetConstantsBuffer = renderer.MakeConstantBuffer(sizeof(SpriteSheetConstants));

    // Sprite Shader
    scRenderer.m_spriteShaderAsset = assetManager.AsyncLoad<ShaderAsset>("Data/Shaders/SpriteShader.xml");
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderEntities::Shutdown() const
{
    SCAssetManager& scAssetManager = g_ecs->GetSingleton<SCAssetManager>();
    AssetManager& assetManager = *scAssetManager.GetAssetManager();

    SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
    Renderer& renderer = *scRenderer.GetRenderer();

    // Sprite sheets are owned by CAnimation (and SVisualEffects), so only the instance buffers are released here
    for (auto it : scRenderer.m_instancesPerSpriteSheet)
    {
        renderer.ReleaseInstanceBuffer(it.second);
    }
    scRenderer.m_spriteSheetBatchesThisFrame.clear(); // Points at the buffers just released

    renderer.ReleaseConstantBuffer(scRenderer.m_spriteSheetConstantsBuffer);
    assetManager.Release(scRenderer.m_spriteShaderAsset);
}



//----------------------------------------------------------------------------------------------------------------------
// Finds the batch for a sprite sheet, looking the sheet up (and creating its instance buffer) the first time it's used
// this frame. There are only a handful of sheets, so a short linear search replaces several hash lookups and a mutex
// lock per entity.
//
static SpriteSheetBatch GetSpriteSheetBatch(AssetID sheetID, AssetManager& assetManager, SCRenderer& scRenderer)
{
    std::vector<SpriteSheetBatch>& batches = scRenderer.m_spriteSheetBatchesThisFrame;
    for (SpriteSheetBatch const& batch : batches)
    {
        if (batch.m_sheetID == sheetID)
        {
            return batch;
        }
    }

    // First entity using this sheet this frame
    SpriteSheetBatch batch;
    batch.m_sheetID = sheetID;
    batch.m_spriteSheet = assetManager.Get<GridSpriteSheet>(sheetID);
    if (batch.m_spriteSheet)
    {
        Renderer& renderer = *scRenderer.GetRenderer();

        // Get or create instance buffer for this sprite sheet
        auto it = scRenderer.m_instancesPerSpriteSheet.find(sheetID);
        if (it == scRenderer.m_instancesPerSpriteSheet.end())
        {
            it = scRenderer.m_instancesPerSpriteSheet.emplace(sheetID, renderer.MakeInstanceBuffer<SpriteInstance>()).first;
        }
        batch.m_ibo = renderer.GetInstanceBuffer(it->second);
        ASSERT_OR_DIE(batch.m_ibo != nullptr, "SRenderEntities::Run - Invalid instance buffer.");
    }
    batches.push_back(batch);
    return batch;
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderEntities::Run(SystemContext const& context) const
{
    // Read Dependencies
    auto& animStorage = context.GetArrayStorageConst<CAnimation>();
    auto& renderStorage = context.GetArrayStorageConst<CRender>();
    SCCamera const& scCamera = context.GetSingletonConst<SCCamera>();

	// Write Dependencies
    SCRenderer& scRenderer = context.GetSingleton<SCRenderer>();
    Renderer& renderer = *scRenderer.GetRenderer();

    SCAssetManager& scAssetManager = context.GetSingleton<SCAssetManager>();
    AssetManager& assetManager = *scAssetManager.GetAssetManager();

    ShaderAsset const* spriteShaderAsset = assetManager.Get<ShaderAsset>(scRenderer.m_spriteShaderAsset);
    if (spriteShaderAsset == nullptr)
    {
        return;
    }

    ShaderID spriteShaderID = spriteShaderAsset->GetShaderID();
    AABB2 cameraBounds = scCamera.m_worldCamera.GetTranslatedOrthoBounds2D();

    // Default depth comes from how high up the screen a sprite's base is: higher up = further back. It's a linear map that
    // only depends on the camera, so work out its scale and offset once: depth = baseY * depthPerY + depthAtZeroY
    float minExpectedSpriteBaseY = cameraBounds.mins.y - RenderConstants::s_maxExpectedSpriteHeight;
    float depthPerY = (RenderConstants::s_maxSpriteRenderDepth - RenderConstants::s_minSpriteRenderDepth) / (cameraBounds.maxs.y - minExpectedSpriteBaseY);
    float depthAtZeroY = RenderConstants::s_minSpriteRenderDepth - minExpectedSpriteBaseY * depthPerY;

    // Sprite sheets used this frame, each looked up once
    scRenderer.m_spriteSheetBatchesThisFrame.clear();

    // Push back an instance for every entity in camera view this frame
    for (auto it = context.Iterate<CRender, CAnimation>(); it.IsValid(); ++it)
    {
        CRender const& render = renderStorage[it];
        if (!render.GetIsInCameraView())
        {
            continue;
        }

        CAnimation const& anim = animStorage[it];
		if (anim.m_renderStyle != SpriteRenderStyle::Sprite || anim.m_gridSpriteSheet == AssetID::Invalid || !anim.m_animInstance.IsValid())
		{
			continue;
		}

        SpriteSheetBatch const batch = GetSpriteSheetBatch(anim.m_gridSpriteSheet, assetManager, scRenderer);
        if (!batch.m_spriteSheet)
        {
            // not loaded yet
            continue;
        }
        GridSpriteSheet const* spriteSheet = batch.m_spriteSheet;

        Vec2 renderPos = render.GetRenderPosition();
		float renderDepth = render.m_depthOverride;
        if (renderDepth == RenderConstants::s_invalidSpriteRenderDepth)
        {
            // If not overriden, do depth based on y location on the screen, so things get farther back the higher up on the screen they are rendered.
            float baseY = renderPos.y - render.m_renderRadius;
            renderDepth = baseY * depthPerY + depthAtZeroY;
		}

        SpriteInstance instance;
        instance.m_position = Vec3(renderPos, renderDepth);
        instance.m_orientation = render.GetRenderOrientation();
        instance.m_rgba = render.m_tint;
		instance.m_outlineRgba = render.m_outlineTint;
        instance.m_dims = spriteSheet->GetSpriteDimensions() * render.m_renderRadius * 2.f;
		instance.m_indoorLight = 255; // todo:
		instance.m_outdoorLight = 255; // todo:
        instance.m_spriteIndex = anim.m_animInstance.GetCurrentSpriteIndex();

        batch.m_ibo->AddInstance(instance);
    }

    // 1 Draw call per sprite sheet, then clear out the instances drawn
    for (auto const& [assetID, iboID] : scRenderer.m_instancesPerSpriteSheet)
    {
        InstanceBuffer* ibo = renderer.GetInstanceBuffer(iboID);
        if (!ibo || ibo->GetNumInstances() == 0)
        {
            continue;
		}

        GridSpriteSheet const* spriteSheet = assetManager.Get<GridSpriteSheet>(assetID);
        if (!spriteSheet)
        {
            // May be reloading right now, so skip drawing this frame, but still clear the instances
            ibo->ClearInstances();
            continue;
        }

        ConstantBuffer* spriteCbo = renderer.GetConstantBuffer(scRenderer.m_spriteSheetConstantsBuffer);

        ASSERT_OR_DIE(spriteCbo != nullptr, "SRenderEntities::Run - Invalid constant buffer.");

        SpriteSheetConstants spriteSheetConstants;
        spriteSheetConstants.m_layout = spriteSheet->GetLayout();
        spriteSheetConstants.m_edgePadding = spriteSheet->GetEdgePadding();
        spriteSheetConstants.m_innerPadding = spriteSheet->GetInnerPadding();
        spriteSheetConstants.m_textureDims = spriteSheet->GetTextureDimensions();
        spriteCbo->Update(spriteSheetConstants);

        renderer.BindConstantBuffer(scRenderer.m_spriteSheetConstantsBuffer, SpriteSheetConstants::GetSlot());
        spriteSheet->SetRendererState();
        renderer.BindShader(spriteShaderID);
        renderer.DrawInstanced(6, *ibo); // Uploads the instances to the GPU, so the CPU copy can be cleared right away
        ibo->ClearInstances();
    }
}