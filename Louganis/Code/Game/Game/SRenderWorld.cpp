// Bradley Christensen - 2022-2025
#include "SRenderWorld.h"
#include "SCAssetManager.h"
#include "SCRenderer.h"
#include "Engine/ECS/SystemContext.h"
#include "Chunk.h"
#include "SCCamera.h"
#include "SCWorld.h"
#include "WorldShaderCPU.h"
#include "Engine/Assets/AssetManager.h"
#include "Engine/Assets/GridSpriteSheet.h"
#include "Engine/Assets/ShaderAsset.h"
#include "Engine/Core/EngineCommon.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Renderer/ConstantBuffer.h"
#include "Engine/Renderer/Renderer.h"



//----------------------------------------------------------------------------------------------------------------------
void DrawChunk(Chunk* chunk, Renderer& renderer, AssetManager& assetManager);



//----------------------------------------------------------------------------------------------------------------------
void DrawChunk(Chunk* chunk, Renderer& renderer, AssetManager& assetManager)
{
    if (!chunk)
    {
        return;
    }

    chunk->GenerateVBO(renderer, assetManager);

	renderer.BindTexture(chunk->m_lightmap, 1);
    renderer.DrawVertexBuffer(chunk->m_vbo);
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderWorld::Startup()
{
	SCAssetManager& scAssetManager = g_ecs->GetSingleton<SCAssetManager>();
	AssetManager& assetManager = *scAssetManager.GetAssetManager();

    AddWriteDependencies<SCRenderer, SCAssetManager>();
    AddReadDependencies<SCCamera, SCWorld>();

    SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
    Renderer& renderer = *scRenderer.GetRenderer();
	scRenderer.m_staticWorldConstantsBuffer = renderer.MakeConstantBuffer(sizeof(StaticWorldConstants));

    StaticWorldConstants worldConstants;
	worldConstants.m_chunkWidth = StaticWorldSettings::s_chunkWidth;
	worldConstants.m_numTilesInRow = StaticWorldSettings::s_numTilesInRow;
	worldConstants.m_tileWidth = StaticWorldSettings::s_tileWidth;

	ConstantBuffer* worldConstantsBuffer = renderer.GetConstantBuffer(scRenderer.m_staticWorldConstantsBuffer);
    worldConstantsBuffer->Update(worldConstants);

	scRenderer.m_worldShaderAsset = assetManager.AsyncLoad<ShaderAsset>("Data/Shaders/WorldShader.xml");

    // This is mostly to ref count the sheet so it stays loaded
    SCWorld& scWorld = g_ecs->GetSingleton<SCWorld>();
	scWorld.m_worldSpriteSheet = assetManager.AsyncLoad<GridSpriteSheet>("Data/SpriteSheets/Terrain.xml");
	ASSERT_OR_DIE(scWorld.m_worldSpriteSheet != AssetID::Invalid, "Failed to load world sprite sheet in SRenderWorld::Startup");
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderWorld::Run(SystemContext const& context) const
{
	SCAssetManager& scAssetManager = context.GetSingleton<SCAssetManager>();
	AssetManager& assetManager = *scAssetManager.GetAssetManager();

	SCRenderer& scRenderer = context.GetSingleton<SCRenderer>();
	Renderer& renderer = *scRenderer.GetRenderer();
    SCWorld const& world = context.GetSingletonConst<SCWorld>();
	SCCamera const& scCamera = context.GetSingletonConst<SCCamera>();

	GridSpriteSheet const* worldSpriteSheet = assetManager.Get<GridSpriteSheet>(world.m_worldSpriteSheet);
    if (worldSpriteSheet)
    {
        worldSpriteSheet->SetRendererState();
    }
    else
    {
        return;
    }

	ShaderAsset const* shaderAsset = assetManager.Get<ShaderAsset>(scRenderer.m_worldShaderAsset);
    if (shaderAsset)
    {
		scRenderer.m_worldShaderID = shaderAsset->GetShaderID();
    }
    else
    {
		scRenderer.m_worldShaderID = RendererUtils::InvalidID;
        return;
    }

    renderer.BindShader(scRenderer.m_worldShaderID);
	renderer.BindConstantBuffer(scRenderer.m_staticWorldConstantsBuffer, StaticWorldConstants::GetSlot());
	renderer.BindConstantBuffer(scRenderer.m_lightingConstantsBuffer, LightingConstants::GetSlot());

    AABB2 cameraOrthoBounds2D = scCamera.m_camera.GetTranslatedOrthoBounds2D();

    world.ForEachChunkOverlappingAABB(cameraOrthoBounds2D, [&renderer, &assetManager](Chunk& chunk)
    {
        DrawChunk(&chunk, renderer, assetManager);
        return true;
    });
}



//----------------------------------------------------------------------------------------------------------------------
void SRenderWorld::Shutdown() const
{
	SCAssetManager& scAssetManager = g_ecs->GetSingleton<SCAssetManager>();
	AssetManager& assetManager = *scAssetManager.GetAssetManager();

    auto& scWorld = g_ecs->GetSingleton<SCWorld>();
	assetManager.Release(scWorld.m_worldSpriteSheet);

    SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
    Renderer& renderer = *scRenderer.GetRenderer();
	assetManager.Release(scRenderer.m_worldShaderAsset);
	renderer.ReleaseConstantBuffer(scRenderer.m_staticWorldConstantsBuffer);
}
