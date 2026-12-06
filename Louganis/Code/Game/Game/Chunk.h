// Bradley Christensen - 2022-2025
#pragma once
#include "Engine/ECS/EntityID.h"
#include "Engine/Events/EventDelegate.h"
#include "Engine/Math/AABB2.h"
#include "Engine/Math/FastGrid.h"
#include "Engine/Renderer/RendererUtils.h"
#include "SpawnInfo.h"
#include "Tile.h"
#include "TileGeneratedData.h"
#include "WorldSettings.h"
#include <vector>



struct WorldSettings;
class WorldCoords;
class Image;
class Renderer;
class AssetManager;



//----------------------------------------------------------------------------------------------------------------------
class Chunk
{
public:

	void Generate(IntVec2 const& chunkCoords, WorldSettings const& worldSettings, Renderer& renderer, std::vector<SpawnInfo>& out_spawnInfos);
	void GenerateVBO(Renderer& renderer, AssetManager& assetManager);
	void GenerateLightmap(Renderer& renderer);
	void GenerateLightmapImage(Image& out_image);
	static TileGeneratedData GenerateTileData(IntVec2 const& globalTileCoords, WorldSettings const& worldSettings);
	void Destroy(Renderer& renderer);

	bool IsTileSolid(IntVec2 const& localTileCoords) const;
	bool IsTileSolid(int localTileIndex) const;
	uint8_t GetCost(int localTileIndex) const;

	void SetTile(IntVec2 const& localTileCoords, Tile tile);

public:

	IntVec2 m_chunkCoords;
	AABB2 m_chunkBounds;
	bool m_isLightingDirty = true;
	bool m_isVBODirty = true;
	bool m_solidnessChanged = false;
	FastGrid<Tile, StaticWorldSettings::s_worldChunkSizePowerOfTwo> m_tiles;
	VertexBufferID m_vbo = RendererUtils::InvalidID;
	TextureID m_lightmap = RendererUtils::InvalidID; // R8G8
	std::vector<EntityID> m_spawnedEntities; 
#if defined(_DEBUG)
	VertexBufferID m_debugVBO = RendererUtils::InvalidID;
#endif
};