// Bradley Christensen - 2022-2026
#include "SCWorld.h"
#include "RenderDepth.h"
#include "SCRenderer.h"
#include "TileDef.h"
#include "WorldShaderCPU.h"
#include "Engine/Assets/AssetManager.h"
#include "Engine/Assets/GridSpriteSheet.h"
#include "Engine/Assets/Image.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/ECS/AdminSystem.h"
#include "Engine/Math/GeometryUtils.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/Math/Noise.h"
#include "Engine/Math/RandomNumberGenerator.h"
#include "Engine/Renderer/Texture.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Renderer/VertexBuffer.h"
#include "Engine/Renderer/VertexUtils.h"
#include "Engine/Renderer/Vertex_PCU.h"



//----------------------------------------------------------------------------------------------------------------------
IntVec2 s_neighborOffsets[8] =
{
	IntVec2(1, 0),
	IntVec2(-1, 0),
	IntVec2(0, 1),
	IntVec2(0, -1),
	IntVec2(1, 1),
	IntVec2(-1, -1),
	IntVec2(-1, 1),
	IntVec2(1, -1)
};



//----------------------------------------------------------------------------------------------------------------------
void SCWorld::GenerateVBO(Renderer& renderer, AssetManager& assetManager)
{
	if (!m_isVBODirty)
	{
		return;
	}

	Vec2 tileDims = Vec2(StaticWorldSettings::s_tileWidth, StaticWorldSettings::s_tileWidth);
	Vec2 lightmapUVsStepSize = Vec2(1.f / StaticWorldSettings::s_visibleWorldWidth, 1.f / StaticWorldSettings::s_visibleWorldHeight);
	Vec2 lightmapUVsHalfStepSize = lightmapUVsStepSize * 0.5f;

	// Get sprite sheet ready
	AssetID terrainID = assetManager.LoadSynchronous<GridSpriteSheet>("Data/SpriteSheets/Terrain.xml");
	GridSpriteSheet const* terrainSpriteSheet = assetManager.Get<GridSpriteSheet>(terrainID);
	ASSERT_OR_DIE(terrainSpriteSheet != nullptr, "SCWorld::GenerateMapVBO - Failed to load terrain sprite sheet");

	// Get VBO ready
	if (m_vbo == RendererUtils::InvalidID)
	{
		m_vbo = renderer.MakeVertexBuffer<TerrainVertex>(StaticWorldSettings::s_numVertsInVisibleWorld);
	}	
	
	VertexBuffer& vbo = *renderer.GetVertexBuffer(m_vbo);
	vbo.Resize(StaticWorldSettings::s_numVertsInVisibleWorld);

	Vec2 worldMins = Vec2(0.f, 0.f) + Vec2(StaticWorldSettings::s_worldOffsetX, StaticWorldSettings::s_worldOffsetY);
	Vec2 worldDims = Vec2(StaticWorldSettings::s_worldWidth, StaticWorldSettings::s_worldWidth);
	Vec2 worldMaxs = worldMins + worldDims;
	AABB2 worldBounds = AABB2(worldMins, worldMaxs);

	ForEachVisibleTile([&](IntVec2 const& worldCoords, int visibleTileIndex)
	{
		int tileIndex = m_tiles.GetIndexForCoords(worldCoords);
		Tile& tile = m_tiles.GetRef(tileIndex);
		if (!tile.IsVertsDirty())
		{
			return true; // keep iterating
		}
		tile.SetVertsDirty(false);

		TileDef const* tileDef = TileDef::GetTileDef(static_cast<uint8_t>(tile.m_id));
		ASSERT_OR_DIE(tileDef != nullptr, "Chunk::Generate - Failed to find TileDef for tile id.");

		Vec2 mins = worldMins + Vec2(worldCoords.x, worldCoords.y) * StaticWorldSettings::s_tileWidth;
		Vec2 maxs = mins + tileDims;
		AABB2 uvs = terrainSpriteSheet->GetSpriteUVs(tileDef->m_spriteIndex);

		float staticLighting01 = static_cast<float>(tile.m_staticLighting) / 255.f;
		Rgba8 tint = tileDef->m_tint * staticLighting01;

		float z = RenderDepth::s_world;
		Vec3 bottomRightPoint = Vec3(maxs.x, mins.y, z);
		Vec3 topRightPoint = Vec3(maxs.x, maxs.y, z);
		Vec3 bottomLeftPoint = Vec3(mins.x, mins.y, z);
		Vec3 topLeftPoint = Vec3(mins.x, maxs.y, z);

		// UVs
		Vec2 const& topRightUVs = uvs.maxs;
		Vec2 const& bottomLeftUVs = uvs.mins;
		Vec2 bottomRightUVs = Vec2(uvs.maxs.x, uvs.mins.y);
		Vec2 topLeftUVs = Vec2(uvs.mins.x, uvs.maxs.y);

		// Lightmap UVs (Lightmap is only large enough to cover the visible world, so we need to use visible world relative coords)
		IntVec2 visibleWorldRelativeCoords = GetVisibleWorldRelativeCoords(worldCoords);
		Vec2 lightmapUVs = lightmapUVsHalfStepSize + Vec2(visibleWorldRelativeCoords.x, visibleWorldRelativeCoords.y) * lightmapUVsStepSize;

		// Write verts
		int firstVertIndex = visibleTileIndex * 6;
		TerrainVertex* firstVert = vbo.GetData<TerrainVertex>(firstVertIndex);
		*(firstVert) = TerrainVertex(bottomLeftPoint, tint, bottomLeftUVs, lightmapUVs);
		*(firstVert + 1) = TerrainVertex(bottomRightPoint, tint, bottomRightUVs, lightmapUVs);
		*(firstVert + 2) = TerrainVertex(topRightPoint, tint, topRightUVs, lightmapUVs);
		*(firstVert + 3) = TerrainVertex(bottomLeftPoint, tint, bottomLeftUVs, lightmapUVs);
		*(firstVert + 4) = TerrainVertex(topRightPoint, tint, topRightUVs, lightmapUVs);
		*(firstVert + 5) = TerrainVertex(topLeftPoint, tint, topLeftUVs, lightmapUVs);
		return true; // keep iterating
	});

	// The debug grid never changes, so only build it once (this function reruns every time a tile changes)
	if (m_debugVBO == RendererUtils::InvalidID)
	{
		m_debugVBO = renderer.MakeVertexBuffer<Vertex_PCU>();
		VertexBuffer& debugVBO = *renderer.GetVertexBuffer(m_debugVBO);
		VertexUtils::AddVertsForWireGrid(debugVBO, worldBounds, IntVec2(StaticWorldSettings::s_numTilesInRow, StaticWorldSettings::s_numTilesInRow), StaticWorldSettings::s_tileGridDebugDrawThickness, Rgba8::Black);
		VertexUtils::AddVertsForWireBox2D(debugVBO, worldBounds, 0.03f, Rgba8::Red);
		VertexUtils::AddVertsForArrow2D(debugVBO, Vec2(0.f, 0.f), Vec2(1.f, 0.f), StaticWorldSettings::s_worldOriginDebugDrawThickness, Rgba8::Red);
		VertexUtils::AddVertsForArrow2D(debugVBO, Vec2(0.f, 0.f), Vec2(0.f, 1.f), StaticWorldSettings::s_worldOriginDebugDrawThickness, Rgba8::Blue);
	}

	m_isVBODirty = false;
	assetManager.Release(terrainID);
}



//----------------------------------------------------------------------------------------------------------------------
void SCWorld::GenerateLightmap(Renderer& renderer)
{
	if (m_lightmap == RendererUtils::InvalidID)
	{
		m_lightmap = renderer.MakeTexture();
	}

	Vec2 tileDims = Vec2(StaticWorldSettings::s_tileWidth, StaticWorldSettings::s_tileWidth);

	Image image = Image(IntVec2(static_cast<int>(StaticWorldSettings::s_visibleWorldWidth), static_cast<int>(StaticWorldSettings::s_visibleWorldHeight)), Rgba8::TransparentBlack);
	image.SetName("WorldLightmap");
	Grid<Rgba8>& pixelGrid = image.GetPixelsRef();

	ForEachVisibleTile([&](IntVec2 const& worldCoords, int)
	{
		// Lightmap is only large enough to cover the visible world, so we need to use visible world relative coords
		IntVec2 visibleWorldRelativeCoords = GetVisibleWorldRelativeCoords(worldCoords);
		int tileIndex = m_tiles.GetIndexForCoords(worldCoords);
		Tile const& tile = m_tiles.GetRef(tileIndex);
		pixelGrid.Set(visibleWorldRelativeCoords, Rgba8(tile.GetIndoorLighting255(), tile.GetOutdoorLighting255(), 0, 0));
		return true; // keep iterating
	});

	Texture* lightmapTex = renderer.GetTexture(m_lightmap);
	lightmapTex->CreateFromImage(image, false, false);
}



//----------------------------------------------------------------------------------------------------------------------
void SCWorld::OnMapGenerationComplete()
{
	CacheValidSpawnLocations();
	CacheVisiblePathTiles();
	CacheGoalTiles();

	m_tileOccupancy.SetAll(EntityID::Invalid);
}



//----------------------------------------------------------------------------------------------------------------------
void SCWorld::Shutdown()
{
	SCRenderer& scRenderer = g_ecs->GetSingleton<SCRenderer>();
	Renderer* renderer = scRenderer.GetRenderer();

	m_tileOccupancy.Clear();
	m_cachedSpawnLocations.clear();
	m_cachedVisiblePathTiles.clear();
	m_cachedGoalTiles.clear();
	m_generatedTowers.clear();
	m_numEnemiesInTile.Clear();

	m_tiles.Clear();	
	m_walkableTiles.SetAll(false);
	renderer->ReleaseTexture(m_lightmap);
	renderer->ReleaseVertexBuffer(m_vbo);
	renderer->ReleaseVertexBuffer(m_debugVBO); // Made in every config by GenerateVBO
	m_lightmap = RendererUtils::InvalidID;
	m_vbo = RendererUtils::InvalidID;
	m_debugVBO = RendererUtils::InvalidID;
}



//----------------------------------------------------------------------------------------------------------------------
bool SCWorld::IsTileSolid(int tileIndex) const
{
	Tile const& tile = m_tiles.GetRef(tileIndex);
	return tile.IsSolid();
}



//----------------------------------------------------------------------------------------------------------------------
bool SCWorld::IsTileSolid(IntVec2 const& worldCoords) const
{
	Tile const& tile = m_tiles.GetRef(worldCoords);
	return tile.IsSolid();
}



//----------------------------------------------------------------------------------------------------------------------
bool SCWorld::IsTileVisible(int tileIndex) const
{
	IntVec2 tileCoords = m_tiles.GetCoordsForIndex(tileIndex);
	return IsTileVisible(tileCoords);
}



//----------------------------------------------------------------------------------------------------------------------
bool SCWorld::IsTileVisible(IntVec2 const& worldCoords) const
{
	return worldCoords.x >= StaticWorldSettings::s_visibleWorldBeginIndexX && worldCoords.x <= StaticWorldSettings::s_visibleWorldEndIndexX
		&& worldCoords.y >= StaticWorldSettings::s_visibleWorldBeginIndexY && worldCoords.y <= StaticWorldSettings::s_visibleWorldEndIndexY;
}



//----------------------------------------------------------------------------------------------------------------------
bool SCWorld::IsTileOnPath(int tileIndex) const
{
	Tile const& tile = m_tiles.GetRef(tileIndex);
	return tile.IsPath();
}



//----------------------------------------------------------------------------------------------------------------------
bool SCWorld::IsTileOnPath(IntVec2 const& worldCoords) const
{
	Tile const& tile = m_tiles.GetRef(worldCoords);
	return tile.IsPath();
}



//----------------------------------------------------------------------------------------------------------------------
bool SCWorld::IsLocationOnPath(Vec2 const& worldPos) const
{
	Tile const* tile = GetTileAtWorldPos(worldPos);
	if (tile)
	{
		return tile->IsPath();
	}
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool SCWorld::IsTileInGoal(int tileIndex) const
{
	Tile const& tile = m_tiles.GetRef(tileIndex);
	return tile.IsGoal();
}



//----------------------------------------------------------------------------------------------------------------------
bool SCWorld::IsTileInGoal(IntVec2 const& worldCoords) const
{
	Tile const& tile = m_tiles.GetRef(worldCoords);
	return tile.IsGoal();
}



//----------------------------------------------------------------------------------------------------------------------
bool SCWorld::IsLocationInGoal(Vec2 const& worldPos) const
{
	Tile const* tile = GetTileAtWorldPos(worldPos);
	if (tile)
	{
		return tile->IsGoal();
	}
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool SCWorld::DoesTileMatchTagQuery(IntVec2 const& worldCoords, TagQuery const& tagQuery) const
{
	Tile const& tile = m_tiles.GetRef(worldCoords);
	return tagQuery.Resolve(tile.m_tags);
}



//----------------------------------------------------------------------------------------------------------------------
bool SCWorld::DoesTileMatchTagQuery(Vec2 const& worldPos, TagQuery const& tagQuery) const
{
	Tile const* tile = GetTileAtWorldPos(worldPos);
	if (tile)
	{
		return tagQuery.Resolve(tile->m_tags);
	}
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool SCWorld::DoTilesInRegionMatchQuery(IntVec2 const& bottomLeftTileCoords, IntVec2 const& topRightTileCoords, TagQuery const& tagQuery) const
{
	ASSERT_OR_DIE(topRightTileCoords.x >= bottomLeftTileCoords.x && topRightTileCoords.y >= bottomLeftTileCoords.y, "SCWorld::DoTilesInRegionMatchQuery - Invalid region coordinates");

	bool matches = true;

	ForEachPlayableTileInRegion(bottomLeftTileCoords, topRightTileCoords, [&](IntVec2 const& worldCoords)
	{
		if (!DoesTileMatchTagQuery(worldCoords, tagQuery))
		{
			matches = false;
			return false; // stop iterating
		}
		return true; // keep iterating
	});

	return matches;
}



//----------------------------------------------------------------------------------------------------------------------
void SCWorld::CacheValidSpawnLocations()
{
	m_cachedSpawnLocations.clear();
	m_cachedSpawnLocations.reserve(16);

	ForEachPlayableEdgeTile([&](IntVec2 const& tileCoords)
	{
		Tile const& tile = m_tiles.Get(tileCoords);
		if (tile.IsPath())
		{
			m_cachedSpawnLocations.push_back(tileCoords);
		}
		return true;
	});
}



//----------------------------------------------------------------------------------------------------------------------
void SCWorld::CacheVisiblePathTiles()
{
	m_cachedVisiblePathTiles.clear();
	m_cachedVisiblePathTiles.reserve(128);

	ForEachVisibleTile([&](IntVec2 const& worldCoords, int)
	{
		int tileIndex = m_tiles.GetIndexForCoords(worldCoords);

		if (IsTileOnPath(tileIndex))
		{
			m_cachedVisiblePathTiles.push_back(tileIndex);
		}

		return true; // keep iterating
	});
}



//----------------------------------------------------------------------------------------------------------------------
// Goal tiles are only set during map generation, so this only needs to run once per map
//
void SCWorld::CacheGoalTiles()
{
	m_cachedGoalTiles.clear();

	ForEachPlayableTile([&](IntVec2 const& tileCoords)
	{
		if (m_tiles.Get(tileCoords).IsGoal())
		{
			m_cachedGoalTiles.push_back(tileCoords);
		}
		return true; // keep iterating
	});
}



//----------------------------------------------------------------------------------------------------------------------
Vec2 SCWorld::GetRandomSpawnLocation(RandomNumberGenerator& rng) const
{
	if (m_cachedSpawnLocations.empty())
	{
		return Vec2();
	}

	int randomIndex = rng.GetRandomIntInRange(0, static_cast<int>(m_cachedSpawnLocations.size()) - 1);
	IntVec2 tileCoords = m_cachedSpawnLocations[randomIndex];
	AABB2 tileBounds = GetTileBounds(tileCoords);
	Vec2 randomLocationInBounds = rng.GetRandomVecInRange2D(tileBounds.mins, tileBounds.maxs);
	return randomLocationInBounds;
}



//----------------------------------------------------------------------------------------------------------------------
Vec2 SCWorld::GetRandomSpawnLocation_SeededNoise(int pos, int seed, RandomNumberGenerator& rng) const
{
	if (m_cachedSpawnLocations.empty())
	{
		return Vec2();
	}

	float noiseValue = Noise::GetNoiseZeroToOne1D(pos, seed);
	int numOptions = static_cast<int>(m_cachedSpawnLocations.size());
	int randomIndex = static_cast<int>(noiseValue * static_cast<float>(numOptions)) % numOptions;
	IntVec2 tileCoords = m_cachedSpawnLocations[randomIndex];
	AABB2 tileBounds = GetTileBounds(tileCoords);
	Vec2 randomLocationInBounds = rng.GetRandomVecInRange2D(tileBounds.mins, tileBounds.maxs); // Location within tile is negligible, so its ok if its different from run to run (probably)
	return randomLocationInBounds;
}



//----------------------------------------------------------------------------------------------------------------------
uint8_t SCWorld::GetTileCost(int tileIndex) const
{
	Tile tile = m_tiles.Get(tileIndex);
	TileDef const* tileDef = TileDef::GetTileDef(tile.m_id);
	if (tileDef)
	{
		return tileDef->m_cost;
	}
	return static_cast<uint8_t>(255);
}



//----------------------------------------------------------------------------------------------------------------------
bool SCWorld::SetTile(IntVec2 const& tileCoords, Tile const& tile)
{
	int index = m_tiles.GetIndexForCoords(tileCoords);
	return SetTile(index, tile);
}



//----------------------------------------------------------------------------------------------------------------------
bool SCWorld::SetTile(int tileIndex, Tile const& tile)
{
	if (!m_tiles.IsValidIndex(tileIndex))
	{
		return false;
	}

	Tile& existingTile = m_tiles.GetRef(tileIndex);
	if (existingTile == tile)
	{
		return true;
	}

	bool solidnessOfPathTileChanged = (tile.IsPath() != existingTile.IsPath()) || (tile.IsPath() && tile.IsSolid() != existingTile.IsSolid());
	if (solidnessOfPathTileChanged)
	{
		m_solidnessOfPathTileChanged = true;
		++m_pathSolidnessVersion;
	}
	m_isLightingDirty = true;
	m_isVBODirty = true;
		
	existingTile = tile;

	static TagQuery const s_walkableQuery = GetWalkableTileTagQuery();
	if (s_walkableQuery.Resolve(tile.m_tags))
	{
		m_walkableTiles.Set(tileIndex);
	}
	else
	{
		m_walkableTiles.Unset(tileIndex);
	}

	existingTile.SetLightingDirty(true);
	existingTile.SetVertsDirty(true);

	return true;
}



//----------------------------------------------------------------------------------------------------------------------
void SCWorld::ForEachVisibleTile(const std::function<bool(IntVec2 const&, int)>& func) const
{
	int visibleWorldRelativeTileIndex = 0;
	for (int y = StaticWorldSettings::s_visibleWorldBeginIndexY; y <= StaticWorldSettings::s_visibleWorldEndIndexY; ++y)
	{
		for (int x = StaticWorldSettings::s_visibleWorldBeginIndexX; x <= StaticWorldSettings::s_visibleWorldEndIndexX; ++x, ++visibleWorldRelativeTileIndex)
		{
			IntVec2 tileCoords = IntVec2(x, y);
			if (!func(tileCoords, visibleWorldRelativeTileIndex))
			{
				return;
			}
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SCWorld::ForEachPlayableTile(std::function<bool(IntVec2 const&)> const& func) const
{
	for (int y = 0; y <= StaticWorldSettings::s_playableWorldEndIndexY; ++y)
	{
		for (int x = 0; x <= StaticWorldSettings::s_playableWorldEndIndexX; ++x)
		{
			IntVec2 tileCoords = IntVec2(x, y);
			if (!func(tileCoords))
			{
				return;
			}
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SCWorld::ForEachPlayableNeighboringTile(IntVec2 const& tileCoords, std::function<bool(IntVec2 const&)> const& func) const
{
	for (IntVec2 const& neighborOffset : s_neighborOffsets)
	{
		IntVec2 neighborCoords = tileCoords + neighborOffset;
		if (neighborCoords.x > StaticWorldSettings::s_playableWorldEndIndexX || neighborCoords.x < 0 ||
			neighborCoords.y > StaticWorldSettings::s_playableWorldEndIndexY || neighborCoords.y < 0)
		{
			continue;
		}

		if (!func(neighborCoords))
		{
			return;
		}
	}
}




//----------------------------------------------------------------------------------------------------------------------
void SCWorld::ForEachPlayableEdgeTile(const std::function<bool(IntVec2 const&)>& func) const
{
	// Bottom row first, left to right
	for (int y = 0; y < StaticWorldSettings::s_numWorldEdgeTiles; ++y)
	{
		for (int x = 0; x < StaticWorldSettings::s_numTilesInRow; ++x)
		{
			IntVec2 tileCoords = IntVec2(x, y);
			if (!func(tileCoords))
			{
				return;
			}
		}
	}

	// Top row next, left to right
	for (int y = StaticWorldSettings::s_playableWorldEndIndexY - StaticWorldSettings::s_numWorldEdgeTiles + 1; y <= StaticWorldSettings::s_playableWorldEndIndexY; ++y)
	{
		for (int x = 0; x < StaticWorldSettings::s_numTilesInRow; ++x)
		{
			IntVec2 tileCoords = IntVec2(x, y);
			if (!func(tileCoords))
			{
				return;
			}
		}
	}

	// Left column, bottom to top
	for (int y = StaticWorldSettings::s_numWorldEdgeTiles; y <= StaticWorldSettings::s_playableWorldEndIndexY - StaticWorldSettings::s_numWorldEdgeTiles; ++y)
	{
		for (int x = 0; x < StaticWorldSettings::s_numWorldEdgeTiles; ++x)
		{
			IntVec2 tileCoords = IntVec2(x, y);
			if (!func(tileCoords))
			{
				return;
			}
		}
	}

	// Right column, bottom to top
	for (int y = StaticWorldSettings::s_numWorldEdgeTiles; y <= StaticWorldSettings::s_playableWorldEndIndexY - StaticWorldSettings::s_numWorldEdgeTiles; ++y)
	{
		for (int x = StaticWorldSettings::s_playableWorldEndIndexX - StaticWorldSettings::s_numWorldEdgeTiles + 1; x <= StaticWorldSettings::s_playableWorldEndIndexX; ++x)
		{
			IntVec2 tileCoords = IntVec2(x, y);
			if (!func(tileCoords))
			{
				return;
			}
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SCWorld::ForEachCachedEdgePathTile(const std::function<bool(IntVec2 const&)>& func) const
{
	for (IntVec2 const& tileCoords : m_cachedSpawnLocations)
	{
		if (!func(tileCoords))
		{
			return;
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SCWorld::RefreshWalkableTiles()
{
	TagQuery const walkableQuery = GetWalkableTileTagQuery();
	m_walkableTiles.SetAll(false);
	for (int tileIndex = 0; tileIndex < StaticWorldSettings::s_numTilesInWorld; ++tileIndex)
	{
		if (walkableQuery.Resolve(m_tiles.Get(tileIndex).m_tags))
		{
			m_walkableTiles.Set(tileIndex);
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
TagQuery SCWorld::GetWalkableTileTagQuery()
{
	TagQuery walkableQuery;
	walkableQuery.m_hasAnyTags |= static_cast<uint8_t>(TileTag::IsPath);
	walkableQuery.m_hasAnyTags |= static_cast<uint8_t>(TileTag::IsGoal);
	walkableQuery.m_doesNotHaveAnyTags |= static_cast<uint8_t>(TileTag::Solid);
	return walkableQuery;
}



//----------------------------------------------------------------------------------------------------------------------
bool SCWorld::IsTileInPlayableWorld(IntVec2 const& tileCoords)
{
	return tileCoords.x >= 0 && tileCoords.y >= 0 && tileCoords.x <= StaticWorldSettings::s_playableWorldEndIndexX && tileCoords.y <= StaticWorldSettings::s_playableWorldEndIndexY;
}



//----------------------------------------------------------------------------------------------------------------------
// Only reachability matters here, so it's a plain flood fill rather than a flow field with costs and distances.
//
void SCWorld::FloodFillWalkableTilesFromGoal(std::vector<uint8_t>& out_reached) const
{
	static IntVec2 const neighborOffsets[4] = { IntVec2(1, 0), IntVec2(-1, 0), IntVec2(0, 1), IntVec2(0, -1) };
	TagQuery const walkableQuery = GetWalkableTileTagQuery();

	thread_local std::vector<IntVec2> s_open;
	s_open.clear();
	out_reached.assign(m_tiles.Count(), 0);

	// Seed from the goal tiles, like SFlowField::SeedFlowField
	for (IntVec2 const& goalCoords : m_cachedGoalTiles)
	{
		out_reached[m_tiles.GetIndexForCoords(goalCoords)] = 1;
		s_open.push_back(goalCoords);
	}

	while (!s_open.empty())
	{
		IntVec2 coords = s_open.back();
		s_open.pop_back();
		for (IntVec2 const& offset : neighborOffsets)
		{
			IntVec2 next = coords + offset;
			if (!IsTileInPlayableWorld(next))
			{
				continue;
			}
			int nextIndex = m_tiles.GetIndexForCoords(next);
			if (out_reached[nextIndex] || !walkableQuery.Resolve(m_tiles.Get(nextIndex).m_tags))
			{
				continue;
			}
			out_reached[nextIndex] = 1;
			s_open.push_back(next);
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
// True if every edge path tile (where enemies spawn) can walk to the goal. Needs CacheValidSpawnLocations to have run.
//
bool SCWorld::CanGoalReachAllEdgePathTiles() const
{
	thread_local std::vector<uint8_t> s_reached;
	FloodFillWalkableTilesFromGoal(s_reached);

	for (IntVec2 const& tileCoords : m_cachedSpawnLocations)
	{
		if (m_tiles.Get(tileCoords).IsPath() && !s_reached[m_tiles.GetIndexForCoords(tileCoords)])
		{
			return false;
		}
	}
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
EntityID SCWorld::GetTileOccupant(IntVec2 const& tileCoords) const
{
	if (m_tileOccupancy.IsValidCoords(tileCoords))
	{
		return m_tileOccupancy.Get(tileCoords);
	}
	return EntityID::Invalid;
}



//----------------------------------------------------------------------------------------------------------------------
bool SCWorld::SetTileOccupant(IntVec2 const& tileCoords, EntityID entityID)
{
	if (m_tileOccupancy.IsValidCoords(tileCoords))
	{
		EntityID currentOccupant = m_tileOccupancy.Get(tileCoords);
		if (currentOccupant == entityID)
		{
			return true;
		}

		if (currentOccupant != EntityID::Invalid && entityID != EntityID::Invalid)
		{
			ERROR_AND_DIE("SCWorld::SetTileOccupant - Attempting to set tile occupant for a tile that is already occupied by another entity.");
		}

		m_tileOccupancy.Set(tileCoords, entityID);
		return true;
	}
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool SCWorld::IsPointInsideSolidTile(Vec2 const& worldPos) const
{
	int tileIndex = GetTileIndexAtWorldPos(worldPos);
	if (!m_tiles.IsValidIndex(tileIndex))
	{
		return false;
	}
	return IsTileSolid(tileIndex);
}



//----------------------------------------------------------------------------------------------------------------------
Tile const* SCWorld::GetTileAtWorldPos(Vec2 const& worldPos) const
{
	int tileIndex = GetTileIndexAtWorldPos(worldPos);
	if (m_tiles.IsValidIndex(tileIndex))
	{
		return &m_tiles.GetRef(tileIndex);
	}
	else
	{
		return nullptr;
	}
}



//----------------------------------------------------------------------------------------------------------------------
Tile* SCWorld::GetTileAtWorldPos(Vec2 const& worldPos)
{
	int tileIndex = GetTileIndexAtWorldPos(worldPos);
	if (m_tiles.IsValidIndex(tileIndex))
	{
		return &m_tiles.GetRef(tileIndex);
	}
	else
	{
		return nullptr;
	}
}



//----------------------------------------------------------------------------------------------------------------------
AABB2 SCWorld::GetVisibleWorldBounds()
{
	AABB2 result;
	result.mins.x = StaticWorldSettings::s_visibleWorldMinsX;
	result.mins.y = StaticWorldSettings::s_visibleWorldMinsY;
	result.maxs.x = StaticWorldSettings::s_visibleWorldMaxsX;
	result.maxs.y = StaticWorldSettings::s_visibleWorldMaxsY;
	return result;
}



//----------------------------------------------------------------------------------------------------------------------
AABB2 SCWorld::GetPlayableWorldBounds()
{
	AABB2 result;
	result.mins.x = StaticWorldSettings::s_playableWorldMinsX;
	result.mins.y = StaticWorldSettings::s_playableWorldMinsY;
	result.maxs.x = StaticWorldSettings::s_playableWorldMaxsX;
	result.maxs.y = StaticWorldSettings::s_playableWorldMaxsY;
	return result;
}



//----------------------------------------------------------------------------------------------------------------------
IntVec2 SCWorld::GetVisibleWorldRelativeCoords(IntVec2 const& worldCoords)
{
	return worldCoords - IntVec2(StaticWorldSettings::s_visibleWorldBeginIndexX, StaticWorldSettings::s_visibleWorldBeginIndexY);
}



//----------------------------------------------------------------------------------------------------------------------
IntVec2 SCWorld::GetTileCoordsAtWorldPos(Vec2 const& worldPos)
{
	Vec2 relativeLocation = worldPos - Vec2(StaticWorldSettings::s_worldOffsetX, StaticWorldSettings::s_worldOffsetY);
	Vec2 globalTileCoords = relativeLocation * StaticWorldSettings::s_oneOverTileWidth;
	return IntVec2(globalTileCoords.GetFloor());
}



//----------------------------------------------------------------------------------------------------------------------
IntVec2 SCWorld::GetTileCoordsAtWorldPosClamped(Vec2 const& worldPos)
{
	Vec2 relativeLocation = worldPos - Vec2(StaticWorldSettings::s_worldOffsetX, StaticWorldSettings::s_worldOffsetY);
	Vec2 globalTileCoords = relativeLocation * StaticWorldSettings::s_oneOverTileWidth;
	globalTileCoords.x = MathUtils::Clamp(globalTileCoords.x, 0.f, static_cast<float>(StaticWorldSettings::s_numTilesInRow - 1));
	globalTileCoords.y = MathUtils::Clamp(globalTileCoords.y, 0.f, static_cast<float>(StaticWorldSettings::s_numTilesInRow - 1));
	return IntVec2(globalTileCoords.GetFloor());
}



//----------------------------------------------------------------------------------------------------------------------
IntVec2 SCWorld::GetTileCoordsAtPlayableWorldPosClamped(Vec2 const& worldPos)
{
	Vec2 relativeLocation = worldPos - Vec2(StaticWorldSettings::s_worldOffsetX, StaticWorldSettings::s_worldOffsetY);
	Vec2 globalTileCoords = relativeLocation * StaticWorldSettings::s_oneOverTileWidth;
	globalTileCoords.x = MathUtils::Clamp(globalTileCoords.x, 0.f, static_cast<float>(StaticWorldSettings::s_numPlayableWorldTilesX - 1));
	globalTileCoords.y = MathUtils::Clamp(globalTileCoords.y, 0.f, static_cast<float>(StaticWorldSettings::s_numPlayableWorldTilesY - 1));
	return IntVec2(globalTileCoords.GetFloor());
}



//----------------------------------------------------------------------------------------------------------------------
IntVec2 SCWorld::GetTileIntersectionCoordsAtWorldPos(Vec2 const& worldPos)
{
	Vec2 relativeLocation = worldPos - Vec2(StaticWorldSettings::s_worldOffsetX, StaticWorldSettings::s_worldOffsetY);
	Vec2 globalTileCoords = relativeLocation * StaticWorldSettings::s_oneOverTileWidth;
	globalTileCoords += Vec2(0.5f, 0.5f); // Half a tile, in tile units (s_tileHalfWidth is in world units)
	return IntVec2(globalTileCoords.GetFloor());
}



//----------------------------------------------------------------------------------------------------------------------
Vec2 SCWorld::GetWorldPosAtTileIntersectionCoords(IntVec2 const& intersectionCoords)
{
	Vec2 tileDims = Vec2(StaticWorldSettings::s_tileWidth, StaticWorldSettings::s_tileWidth);
	Vec2 tileMins = Vec2(intersectionCoords) * StaticWorldSettings::s_tileWidth + Vec2(StaticWorldSettings::s_worldOffsetX, StaticWorldSettings::s_worldOffsetY);
	return tileMins;
}



//----------------------------------------------------------------------------------------------------------------------
int SCWorld::GetTileIndexAtWorldPos(Vec2 const& worldPos) const
{
	IntVec2 tileCoords = GetTileCoordsAtWorldPos(worldPos);
	if (!m_tiles.IsValidCoords(tileCoords))
	{
		return -1;
	}
	int index = m_tiles.GetIndexForCoords(tileCoords);
	return index;
}



//----------------------------------------------------------------------------------------------------------------------
AABB2 SCWorld::GetTileBoundsAtWorldPos(Vec2 const& worldPos)
{
	IntVec2 tileCoords = GetTileCoordsAtWorldPos(worldPos);
	Vec2 tileDims = Vec2(StaticWorldSettings::s_tileWidth, StaticWorldSettings::s_tileWidth);
	AABB2 tileBounds;
	tileBounds.mins = Vec2(tileCoords) * StaticWorldSettings::s_tileWidth + Vec2(StaticWorldSettings::s_worldOffsetX, StaticWorldSettings::s_worldOffsetY);
	tileBounds.maxs = tileBounds.mins + tileDims;
	return tileBounds;
}



//----------------------------------------------------------------------------------------------------------------------
AABB2 SCWorld::GetTileBounds(IntVec2 const& tileCoords)
{
	Vec2 tileDims = Vec2(StaticWorldSettings::s_tileWidth, StaticWorldSettings::s_tileWidth);
	AABB2 tileBounds;
	tileBounds.mins = Vec2(tileCoords) * StaticWorldSettings::s_tileWidth + Vec2(StaticWorldSettings::s_worldOffsetX, StaticWorldSettings::s_worldOffsetY);
	tileBounds.maxs = tileBounds.mins + tileDims;
	return tileBounds;
}



//----------------------------------------------------------------------------------------------------------------------
Vec2 SCWorld::GetTileCenter(IntVec2 const& tileCoords)
{
	Vec2 tileDims = Vec2(StaticWorldSettings::s_tileWidth, StaticWorldSettings::s_tileWidth);
	Vec2 tileMins = Vec2(tileCoords) * StaticWorldSettings::s_tileWidth + Vec2(StaticWorldSettings::s_worldOffsetX, StaticWorldSettings::s_worldOffsetY);
	Vec2 tileCenter = tileMins + tileDims * 0.5f;
	return tileCenter;
}



//----------------------------------------------------------------------------------------------------------------------
// Identical tiles in a row. Most of the world is the same few tiles, so this takes a fraction of the space.
//
struct SavedTileRun
{
	void Serialize(BinaryArchive& archive);

	Name m_tileDefName = Name::Invalid; // TileIDs depend on the order of TileDefs.xml
	Tile m_tile;
	int m_numTiles = 0;
};



//----------------------------------------------------------------------------------------------------------------------
void SavedTileRun::Serialize(BinaryArchive& archive)
{
	archive.Serialize(m_tileDefName, m_tile.m_tags, m_tile.m_lightingValues, m_tile.m_staticLighting, m_numTiles);
}



//----------------------------------------------------------------------------------------------------------------------
static void GetSavedTileRuns(SCWorld const& world, std::vector<SavedTileRun>& out_runs)
{
	for (int tileIndex = 0; tileIndex < StaticWorldSettings::s_numTilesInWorld; ++tileIndex)
	{
		// Every tile gets marked dirty when loading
		Tile tile = world.m_tiles.Get(tileIndex);
		tile.SetLightingDirty(false);
		tile.SetVertsDirty(false);

		if (!out_runs.empty() && out_runs.back().m_tile == tile)
		{
			out_runs.back().m_numTiles++;
			continue;
		}

		TileDef const* tileDef = TileDef::GetTileDef(tile.m_id);
		SavedTileRun run;
		run.m_tileDefName = tileDef ? tileDef->m_name : Name::Invalid;
		run.m_tile = tile;
		run.m_numTiles = 1;
		out_runs.push_back(run);
	}
}



//----------------------------------------------------------------------------------------------------------------------
static void ApplySavedTileRuns(BinaryArchive& archive, SCWorld& world, std::vector<SavedTileRun> const& runs)
{
	int tileIndex = 0;
	for (SavedTileRun const& run : runs)
	{
		if (TileDef::GetTileDef(run.m_tileDefName) == nullptr)
		{
			archive.SetError(StringUtils::StringF("Tile def %s no longer exists", run.m_tileDefName.ToCStr()));
			return;
		}
		if (run.m_numTiles <= 0 || run.m_numTiles > StaticWorldSettings::s_numTilesInWorld - tileIndex)
		{
			archive.SetError("The world is a different size now");
			return;
		}

		Tile tile = run.m_tile;
		tile.m_id = TileDef::GetTileDefID(run.m_tileDefName);
		tile.SetLightingDirty(true);
		tile.SetVertsDirty(true);
		for (int i = 0; i < run.m_numTiles; ++i)
		{
			world.m_tiles.Set(tileIndex++, tile);
		}
	}

	if (tileIndex != StaticWorldSettings::s_numTilesInWorld)
	{
		archive.SetError("The world is a different size now");
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SCWorld::Serialize(BinaryArchive& archive)
{
	std::vector<SavedTileRun> tileRuns;
	if (archive.IsWriting())
	{
		GetSavedTileRuns(*this, tileRuns);
	}

	archive.Serialize(m_mapDefName, tileRuns);
	if (archive.IsWriting() || archive.HasError())
	{
		return;
	}

	ApplySavedTileRuns(archive, *this, tileRuns);
	RefreshWalkableTiles();
	OnMapGenerationComplete(); // Rebuilds the cached tile lists and clears occupancy, which SaveGame fills in from the towers

	m_generatedTowers.clear(); // Already placed, or removed since
	m_isLightingDirty = true;
	m_isVBODirty = true;
	++m_pathSolidnessVersion;
}
