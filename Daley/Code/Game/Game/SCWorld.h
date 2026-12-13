// Bradley Christensen - 2022-2026
#pragma once
#include "WorldSettings.h"
#include "Tile.h"
#include "TowerPlacementRequest.h"
#include "Engine/Assets/AssetID.h"
#include "Engine/Core/TagQuery.h"
#include "Engine/DataStructures/BitArray.h"
#include "Engine/Math/AABB2.h"
#include "Engine/Math/IntVec2.h"
#include "Engine/Math/FastGrid.h"
#include "Engine/Math/GeometryUtils.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/Renderer/RendererUtils.h"
#include <vector>



class BinaryArchive;
class AssetManager;
class Chunk;
class Renderer;
class RandomNumberGenerator;
class VertexBuffer;
struct SCEntityFactory;
struct SystemContext;
struct TowerPlacementRequest;



//----------------------------------------------------------------------------------------------------------------------
struct PlacedTower
{
	EntityID    m_entityID      = EntityID::Invalid;
    IntVec2     m_dims          = IntVec2::OneVector;
    IntVec2     m_botLeftTile   = IntVec2::ZeroVector;
};



//----------------------------------------------------------------------------------------------------------------------
class SCWorld
{
public:

    void GenerateVBO(Renderer& renderer, AssetManager& assetManager);
    void GenerateLightmap(Renderer& renderer);
	void OnMapGenerationComplete();

    void Shutdown();

    bool IsTileSolid(int tileIndex) const;
    bool IsTileSolid(IntVec2 const& worldCoords) const;

	bool IsTileVisible(int tileIndex) const;
	bool IsTileVisible(IntVec2 const& worldCoords) const;

    bool IsTileOnPath(int tileIndex) const;
    bool IsTileOnPath(IntVec2 const& worldCoords) const;
    bool IsLocationOnPath(Vec2 const& worldPos) const;

	bool IsTileInGoal(int tileIndex) const;
	bool IsTileInGoal(IntVec2 const& worldCoords) const;
    bool IsLocationInGoal(Vec2 const& worldPos) const;

    bool DoesTileMatchTagQuery(IntVec2 const& worldCoords, TagQuery const& tagQuery) const;
    bool DoesTileMatchTagQuery(Vec2 const& worldPos, TagQuery const& tagQuery) const;

	bool DoTilesInRegionMatchQuery(IntVec2 const& bottomLeftTileCoords, IntVec2 const& topRightTileCoords, TagQuery const& tagQuery) const;

    void CacheValidSpawnLocations();
    void CacheVisiblePathTiles();
    void CacheGoalTiles();

    // Reachability, matching the flow field: 4-way movement over walkable tiles (path or goal, and not solid)
    static TagQuery GetWalkableTileTagQuery(); // Also used by the flow field, so they always agree
    static bool IsTileInPlayableWorld(IntVec2 const& tileCoords);
    void FloodFillWalkableTilesFromGoal(std::vector<uint8_t>& out_reached) const; // out_reached is indexed by tile index, 1 = reachable from the goal
    bool CanGoalReachAllEdgePathTiles() const;
    Vec2 GetRandomSpawnLocation(RandomNumberGenerator& rng) const;
    Vec2 GetRandomSpawnLocation_SeededNoise(int pos, int seed, RandomNumberGenerator& rng) const;

    uint8_t GetTileCost(int tileIndex) const;

	bool SetTile(IntVec2 const& tileCoords, Tile const& tile);
	bool SetTile(int tileIndex, Tile const& tile);
	void RefreshWalkableTiles(); // Rebuilds m_walkableTiles from scratch. Call after writing m_tiles without SetTile (e.g. map gen filling the grid)

	// Loading needs a generated map to write over, so the grids exist. It rebuilds everything cached from the tiles, and
	// marks all of them dirty so their lighting and verts get redone.
	void Serialize(BinaryArchive& archive);

    // For each func - return false means stop iterating, true means keep iterating.
    void ForEachVisibleTile(const std::function<bool(IntVec2 const&, int)>& func) const;

    void ForEachPlayableTile(const std::function<bool(IntVec2 const&)>& func) const;
	void ForEachPlayableNeighboringTile(IntVec2 const& tileCoords, std::function<bool(IntVec2 const&)> const& func) const;
    // These run per tower/projectile per frame, so they take the callable directly (templates, defined below)
    // instead of a std::function, which heap-allocates for any lambda with more than a few captures.
    template<typename Func> void ForEachPlayableTileOverlappingCapsule(Vec2 const& start, Vec2 const& end, float radius, Func const& func) const;
    template<typename Func> void ForEachPlayableTileOverlappingCircle(Vec2 const& pos, float radius, Func const& func) const;
    template<typename Func> void ForEachPlayableTileOverlappingCircle(Vec2 const& pos, float radius, TagQuery tileTagQuery, Func const& func) const;
    template<typename Func> void ForEachPathTileOverlappingCircle(Vec2 const& pos, float radius, Func const& func) const;
    template<typename Func> void ForEachPathTileInRange(Vec2 const& pos, float minRadius, float maxRadius, Func const& func) const;
    template<typename Func> void ForEachPlayableTileOverlappingAABB(AABB2 const& aabb, Func const& func) const;
	template<typename Func> void ForEachPlayableTileInRegion(IntVec2 const& bottomLeftTileCoords, IntVec2 const& topRightTileCoords, Func const& func) const;
    void ForEachPlayableEdgeTile(std::function<bool(IntVec2 const&)> const& func) const;
    void ForEachCachedEdgePathTile(std::function<bool(IntVec2 const&)> const& func) const;

	EntityID GetTileOccupant(IntVec2 const& tileCoords) const;
	bool SetTileOccupant(IntVec2 const& tileCoords, EntityID entityID);

	bool IsPointInsideSolidTile(Vec2 const& worldPos) const;
    int GetTileIndexAtWorldPos(Vec2 const& worldPos) const;
    Tile const* GetTileAtWorldPos(Vec2 const& worldPos) const;
    Tile* GetTileAtWorldPos(Vec2 const& worldPos);

    // Static World Functions
    static AABB2 GetVisibleWorldBounds();
    static AABB2 GetPlayableWorldBounds();

    static IntVec2 GetVisibleWorldRelativeCoords(IntVec2 const& worldCoords); // Returns relative coords where 0,0 is bottom left of visible world
    static IntVec2 GetTileCoordsAtWorldPos(Vec2 const& worldPos);
    static IntVec2 GetTileCoordsAtWorldPosClamped(Vec2 const& worldPos);
    static IntVec2 GetTileCoordsAtPlayableWorldPosClamped(Vec2 const& worldPos); // Clamps world pos to playable world bounds, and returns tile coords

    static IntVec2 GetTileIntersectionCoordsAtWorldPos(Vec2 const& worldPos);
    static Vec2 GetWorldPosAtTileIntersectionCoords(IntVec2 const& intersectionCoords);

    static AABB2 GetTileBoundsAtWorldPos(Vec2 const& worldPos);
    static AABB2 GetTileBounds(IntVec2 const& tileCoords);
    static Vec2 GetTileCenter(IntVec2 const& tileCoords);

public:

    FastGrid<Tile, StaticWorldSettings::s_worldSizePowerOfTwo> m_tiles;
	FastGrid<int, StaticWorldSettings::s_worldSizePowerOfTwo> m_numEnemiesInTile;
	FastGrid<EntityID, StaticWorldSettings::s_worldSizePowerOfTwo> m_tileOccupancy;
	BitArray<StaticWorldSettings::s_numTilesInWorld> m_walkableTiles; // Tiles matching GetWalkableTileTagQuery, kept up to date by SetTile

    bool m_isLightingDirty                      = true;
    bool m_isVBODirty                           = true;
    bool m_solidnessOfPathTileChanged           = false;
    uint32_t m_pathSolidnessVersion             = 0;     // Goes up every time a path tile's solidness changes, so caches of walkable path tiles (e.g. tower targeting) know to rebuild
    VertexBufferID m_vbo                        = RendererUtils::InvalidID;
    TextureID m_lightmap                        = RendererUtils::InvalidID; // R8G8
    VertexBufferID m_debugVBO                   = RendererUtils::InvalidID;

	AssetID m_worldSpriteSheet                  = AssetID::Invalid; // cached in SRenderWorld startup

    // Tracks if the player has moved. todo: move to maybe movement component?
    bool m_playerChangedWorldCoordsThisFrame    = true;
    IntVec2 m_lastKnownPlayerWorldCoords;

    std::vector<TowerPlacementRequest> m_generatedTowers;

	std::vector<IntVec2> m_cachedSpawnLocations;
	std::vector<int> m_cachedVisiblePathTiles;
	std::vector<IntVec2> m_cachedGoalTiles;

protected:

    friend class MapGenerator;
    friend class SSaveLoad;

    // Generation info
	Name m_mapDefName = "Invalid MapDef";
};



//----------------------------------------------------------------------------------------------------------------------
template<typename Func>
void SCWorld::ForEachPlayableTileOverlappingCapsule(Vec2 const& start, Vec2 const& end, float radius, Func const& func) const
{
	AABB2 boundingBox = GeometryUtils::GetCapsuleBounds(start, end, radius);

	ForEachPlayableTileOverlappingAABB(boundingBox, [&](IntVec2 const& worldCoords)
	{
		AABB2 tileBounds = GetTileBounds(worldCoords);
		if (GeometryUtils::DoesCapsuleOverlapAABB(start, end, radius, tileBounds))
		{
			if (!func(worldCoords))
			{
				return false;
			}
		}
		return true;
	});
}



//----------------------------------------------------------------------------------------------------------------------
template<typename Func>
void SCWorld::ForEachPlayableTileOverlappingCircle(Vec2 const& pos, float radius, Func const& func) const
{
	AABB2 boundingBox = GeometryUtils::GetDiscBounds(pos, radius);

	ForEachPlayableTileOverlappingAABB(boundingBox, [&](IntVec2 const& worldCoords)
	{
		AABB2 tileBounds = GetTileBounds(worldCoords);
		if (GeometryUtils::DoesDiscOverlapAABB(pos, radius, tileBounds))
		{
			if (!func(worldCoords))
			{
				return false;
			}
		}
		return true;
	});
}



//----------------------------------------------------------------------------------------------------------------------
template<typename Func>
void SCWorld::ForEachPlayableTileOverlappingCircle(Vec2 const& pos, float radius, TagQuery tileTagQuery, Func const& func) const
{
	AABB2 boundingBox = GeometryUtils::GetDiscBounds(pos, radius);

	ForEachPlayableTileOverlappingAABB(boundingBox, [&](IntVec2 const& worldCoords)
	{
		if (!DoesTileMatchTagQuery(worldCoords, tileTagQuery))
		{
			return true;
		}
		AABB2 tileBounds = GetTileBounds(worldCoords);
		if (GeometryUtils::DoesDiscOverlapAABB(pos, radius, tileBounds))
		{
			if (!func(worldCoords))
			{
				return false;
			}
		}
		return true;
	});
}



//----------------------------------------------------------------------------------------------------------------------
template<typename Func>
void SCWorld::ForEachPathTileOverlappingCircle(Vec2 const& pos, float radius, Func const& func) const
{
	AABB2 boundingBox = GeometryUtils::GetDiscBounds(pos, radius);

	ForEachPlayableTileOverlappingAABB(boundingBox, [&](IntVec2 const& worldCoords)
	{
		if (!IsTileOnPath(worldCoords))
		{
			return true;
		}
		AABB2 tileBounds = GetTileBounds(worldCoords);
		if (GeometryUtils::DoesDiscOverlapAABB(pos, radius, tileBounds))
		{
			if (!func(worldCoords))
			{
				return false;
			}
		}
		return true;
	});
}



//----------------------------------------------------------------------------------------------------------------------
template<typename Func>
void SCWorld::ForEachPathTileInRange(Vec2 const& pos, float minRadius, float maxRadius, Func const& func) const
{
	AABB2 boundingBox = GeometryUtils::GetDiscBounds(pos, maxRadius);

	ForEachPlayableTileOverlappingAABB(boundingBox, [&](IntVec2 const& worldCoords)
	{
		if (!IsTileOnPath(worldCoords))
		{
			return true;
		}
		AABB2 tileBounds = GetTileBounds(worldCoords);
		if (GeometryUtils::DoesRingOverlapAABB(pos, minRadius, maxRadius, tileBounds))
		{
			if (!func(worldCoords))
			{
				return false;
			}
		}
		return true;
	});
}



//----------------------------------------------------------------------------------------------------------------------
template<typename Func>
void SCWorld::ForEachPlayableTileOverlappingAABB(AABB2 const& aabb, Func const& func) const
{
	// Start in bot left, and iterate in a grid pattern
	IntVec2 startGlobalTileCoords = GetTileCoordsAtPlayableWorldPosClamped(aabb.mins);
	IntVec2 endGlobalTileCoords = GetTileCoordsAtPlayableWorldPosClamped(aabb.maxs);

	int startX = MathUtils::Min(startGlobalTileCoords.x, endGlobalTileCoords.x);
	int endX = MathUtils::Max(startGlobalTileCoords.x, endGlobalTileCoords.x);

	int startY = MathUtils::Min(startGlobalTileCoords.y, endGlobalTileCoords.y);
	int endY = MathUtils::Max(startGlobalTileCoords.y, endGlobalTileCoords.y);

	for (int x = startX; x <= endX; ++x)
	{
		for (int y = startY; y <= endY; ++y)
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
template<typename Func>
void SCWorld::ForEachPlayableTileInRegion(IntVec2 const& bottomLeftTileCoords, IntVec2 const& topRightTileCoords, Func const& func) const
{
	int minX = MathUtils::Max(0, bottomLeftTileCoords.x);
	int maxX = MathUtils::Min(StaticWorldSettings::s_playableWorldEndIndexX, topRightTileCoords.x);
	int minY = MathUtils::Max(0, bottomLeftTileCoords.y);
	int maxY = MathUtils::Min(StaticWorldSettings::s_playableWorldEndIndexY, topRightTileCoords.y);

	for (int x = minX; x <= maxX; ++x)
	{
		for (int y = minY; y <= maxY; ++y)
		{
			IntVec2 tileCoords = IntVec2(x, y);
			if (!func(tileCoords))
			{
				return;
			}
		}
	}
}

