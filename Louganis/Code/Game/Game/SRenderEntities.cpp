// Bradley Christensen - 2022-2026
#include "SRenderEntities.h"
#include "SCAssetManager.h"
#include "SCRenderer.h"
#include "Engine/ECS/SystemContext.h"
#include "CAnimation.h"
#include "Chunk.h"
#include "CRender.h"
#include "SCCamera.h"
#include "SCWorld.h"
#include "SpriteShaderCPU.h"
#include "Engine/Assets/AssetManager.h"
#include "Engine/Assets/GridSpriteSheet.h"
#include "Engine/Assets/ShaderAsset.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/Renderer/InstanceBuffer.h"
#include "Engine/Renderer/Shader.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Renderer/Vertex_PCU.h"
#include "Engine/Renderer/VertexUtils.h"
#include "Engine/Renderer/VertexBuffer.h"
#include "Engine/Renderer/ConstantBuffer.h"



//----------------------------------------------------------------------------------------------------------------------
// Unit quad centered on the origin with the sprite sheet's aspect ratio (was GridSpriteSheet::GetGenericSpriteQuad)
//
static AABB2 GetGenericSpriteQuad(GridSpriteSheet const& spriteSheet, float size)
{
	AABB2 spriteAABB;
	float spriteAspect = spriteSheet.GetSpriteAspect();
	float halfSize = size * 0.5f;
	if (spriteAspect <= 1.f)
	{
		spriteAABB.mins = Vec2(-halfSize, -halfSize);
		spriteAABB.maxs = spriteAABB.mins + Vec2(2.f * halfSize, 2.f * halfSize / spriteAspect);
	}
	else
	{
		spriteAABB.mins = Vec2(-halfSize * spriteAspect, -halfSize);
		spriteAABB.maxs = spriteAABB.mins + Vec2(2.f * halfSize * spriteAspect, 2.f * halfSize);
	}
	return spriteAABB;
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderEntities::Startup()
{
	SCAssetManager& scAssetManager = g_ecs->GetSingleton<SCAssetManager>();
	AssetManager& assetManager = *scAssetManager.GetAssetManager();

    AddWriteDependencies<SCRenderer>();
    AddReadDependencies<CRender, SCWorld, SCCamera, CAnimation, SCAssetManager>();

    SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
    Renderer& renderer = *scRenderer.GetRenderer();
    scRenderer.m_spriteSheetConstantsBuffer = renderer.MakeConstantBuffer(sizeof(SpriteSheetConstants));

    // Sprite Shader
    scRenderer.m_spriteShaderAsset = assetManager.AsyncLoad<ShaderAsset>("Data/Shaders/SpriteShader.xml");
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderEntities::Run(SystemContext const& context) const
{
	SCAssetManager const& scAssetManager = context.GetSingletonConst<SCAssetManager>();
	AssetManager const& assetManager = *scAssetManager.GetAssetManager();

    auto& renderStorage = context.GetArrayStorageConst<CRender>();
    auto& animStorage = context.GetArrayStorageConst<CAnimation>();
    SCCamera const& scCamera = context.GetSingletonConst<SCCamera>();
    SCWorld const& scWorld = context.GetSingletonConst<SCWorld>();
    SCRenderer& scRenderer = context.GetSingleton<SCRenderer>();
    Renderer& renderer = *scRenderer.GetRenderer();

    ShaderAsset const* spriteShaderAsset = assetManager.Get<ShaderAsset>(scRenderer.m_spriteShaderAsset);
    if (spriteShaderAsset)
    {
        scRenderer.m_spriteShaderID = spriteShaderAsset->GetShaderID();
    }
    else
    {
        scRenderer.m_spriteShaderID = RendererUtils::InvalidID;
        return;
    }

    AABB2 cameraBounds = scCamera.m_camera.GetTranslatedOrthoBounds2D();

    // Clear last frame's instances
    for (auto it : scRenderer.m_entityVBOsBySpriteSheet)
    {
        InstanceBufferID iboID = scRenderer.instancesPerSpriteSheet[it.first];
        InstanceBuffer* ibo = renderer.GetInstanceBuffer(iboID);
        if (ibo)
        {
            ibo->ClearInstances();
        }
    }

    // Push back an instance for every entity in camera view this frame
    for (auto renderIt = context.Iterate<CRender, CAnimation>(); renderIt.IsValid(); ++renderIt)
    {
        CRender const& render = *renderStorage.Get(renderIt);
        if (!render.GetIsInCameraView())
        {
            continue;
        }

        CAnimation const& anim = *animStorage.Get(renderIt);
        if (anim.m_gridSpriteSheet == AssetID::Invalid || !anim.m_animInstance.IsValid())
        {
            continue;
        }

        GridSpriteSheet const* spriteSheet = assetManager.Get<GridSpriteSheet>(anim.m_gridSpriteSheet);
        if (!spriteSheet)
        {
            // not loaded yet
            continue;
        }

        // Get or create vertex buffer for this sprite sheet
        if (scRenderer.m_entityVBOsBySpriteSheet.find(anim.m_gridSpriteSheet) == scRenderer.m_entityVBOsBySpriteSheet.end())
        {
            scRenderer.m_entityVBOsBySpriteSheet[anim.m_gridSpriteSheet] = renderer.MakeVertexBuffer<Vertex_PCU>();
            VertexBufferID vboID = scRenderer.m_entityVBOsBySpriteSheet[anim.m_gridSpriteSheet];

            VertexBuffer& vbo = *renderer.GetVertexBuffer(vboID);
            VertexUtils::AddVertsForAABB2(vbo, GetGenericSpriteQuad(*spriteSheet, 1.f), render.m_tint); // UVs will be passed deduced via information in the sprite instance data in the shader
        }

        // Get or create instance buffer for this sprite sheet
        if (scRenderer.instancesPerSpriteSheet.find(anim.m_gridSpriteSheet) == scRenderer.instancesPerSpriteSheet.end())
        {
            scRenderer.instancesPerSpriteSheet[anim.m_gridSpriteSheet] = renderer.MakeInstanceBuffer<SpriteInstance>();
        }
        InstanceBufferID iboID = scRenderer.instancesPerSpriteSheet[anim.m_gridSpriteSheet];
        InstanceBuffer& ibo = *renderer.GetInstanceBuffer(iboID);

        SpriteInstance instance;
        float instanceDepth = MathUtils::RangeMap(render.GetRenderPosition().y - (render.m_renderRadius * 0.5f), cameraBounds.mins.y - 100.f, cameraBounds.maxs.y + 100.f, 0.05f, 0.95f);
        instance.m_position = Vec3(render.GetRenderPosition(), instanceDepth); // todo: z-order
        instance.m_orientation = render.GetRenderOrientation();
        instance.m_scale = render.m_renderRadius;
        instance.m_rgba = render.m_tint;
        instance.m_rgba = render.m_tint;
        instance.m_spriteIndex = anim.m_animInstance.GetCurrentSpriteIndex();

        WorldCoords worldCoords = scWorld.GetWorldCoordsAtLocation(render.m_pos); // actual pos here, lighting is from the tile the entity is standing on
        Chunk* chunk = scWorld.GetActiveChunk(worldCoords);
        if (chunk)
        {
            Tile& tile = chunk->m_tiles.GetRef(worldCoords.m_localTileCoords);
            instance.m_indoorLight = tile.GetIndoorLighting255();
            instance.m_outdoorLight = tile.GetOutdoorLighting255();
        }

        ibo.AddInstance(instance);
    }

    // 1 Draw call per sprite sheet
    for (auto pair : scRenderer.m_entityVBOsBySpriteSheet)
    {
        AssetID assetID = pair.first;
        VertexBufferID vboID = pair.second;
        InstanceBufferID iboID = scRenderer.instancesPerSpriteSheet[assetID];

        GridSpriteSheet const* spriteSheet = assetManager.Get<GridSpriteSheet>(assetID);
        VertexBuffer* vbo = renderer.GetVertexBuffer(vboID);
        InstanceBuffer* ibo = renderer.GetInstanceBuffer(iboID);
        ConstantBuffer* spriteCbo = renderer.GetConstantBuffer(scRenderer.m_spriteSheetConstantsBuffer);

        ASSERT_OR_DIE(spriteSheet != nullptr, "SRenderEntities::Run - Invalid sprite sheet asset.");
        ASSERT_OR_DIE(vbo != nullptr, "SRenderEntities::Run - Invalid vertex buffer.");
        ASSERT_OR_DIE(ibo != nullptr, "SRenderEntities::Run - Invalid instance buffer.");
        ASSERT_OR_DIE(spriteCbo != nullptr, "SRenderEntities::Run - Invalid constant buffer.");

        SpriteSheetConstants spriteSheetConstants;
        spriteSheetConstants.m_layout = spriteSheet->GetLayout();
        spriteSheetConstants.m_edgePadding = spriteSheet->GetEdgePadding();
        spriteSheetConstants.m_innerPadding = spriteSheet->GetInnerPadding();
        spriteSheetConstants.m_textureDims = spriteSheet->GetTextureDimensions();
        spriteCbo->Update(spriteSheetConstants);

        renderer.SetModelConstants(ModelConstants());
        renderer.BindConstantBuffer(scRenderer.m_spriteSheetConstantsBuffer, 5);
        spriteSheet->SetRendererState();
        renderer.BindShader(scRenderer.m_spriteShaderID);
        renderer.DrawInstanced(*vbo, *ibo);
    }
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderEntities::Shutdown() const
{
	SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
	SCAssetManager& scAssetManager = g_ecs->GetSingleton<SCAssetManager>();

    ASSERT_OR_DIE(scAssetManager.GetAssetManager() != nullptr, "SRenderEntities::Shutdown - Asset manager is null.");
    ASSERT_OR_DIE(scRenderer.GetRenderer() != nullptr, "SRenderEntities::Shutdown - Renderer is null.");

	Renderer& renderer = *scRenderer.GetRenderer();
	AssetManager& assetManager = *scAssetManager.GetAssetManager();

    for (auto it : scRenderer.m_entityVBOsBySpriteSheet)
    {
        assetManager.Release(it.first);
        renderer.ReleaseVertexBuffer(it.second);
    }

    renderer.ReleaseConstantBuffer(scRenderer.m_spriteSheetConstantsBuffer);
    scRenderer.m_spriteShaderID = RendererUtils::InvalidID;
    assetManager.Release(scRenderer.m_spriteShaderAsset);
}
