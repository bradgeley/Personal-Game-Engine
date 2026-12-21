// Bradley Christensen - 2022-2026
#pragma once
#include "CollisionChannel.h"
#include "Engine/ECS/EntityID.h"
#include <array>
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
// As this is a game focused on high entity counts, we need FAST collision, optimized for lots of enemies.
//
// Hashing:
// This system is the fastest way to hash all entities (assigning them each 1 tile, with no array allocation needed)
//
// Querying:
// To query for collisions in a radius, we first need to create a sorted list of all enemies by their bucket index.
// Then we make a list of indices pointing to where each bucket starts in the sorted list.
// This allows us to quickly find all enemies in a given bucket, so our ForEachTileInRadius func can still run over all
// entities in a radius without the cache misses and allocations of a 1 array-per-tile approach.
//
// Layers:
// The All layer has every enemy. Bosses, rares and magic enemies are also in their own layer, so towers that target
// them first only search those few enemies instead of every enemy in range.
//
struct EnemyLayerBuckets
{
public:

	// Enemies in this layer, sorted by their bucket index
	std::vector<EntityID> m_sortedEnemies;

	// Index: Tile bucket index. E.g. index 0 == tile index 0 in the world
	// Value: Index into m_sortedEnemies for the first entity in that bucket.
	// If the value at index 5 is 10, then the first entity in bucket 5 is m_sortedEnemies[10].
	// A bucket runs up to the next bucket's start (or the end of m_sortedEnemies for the last tile), so an empty bucket
	// has the same value as the next one.
	// Only filled in while the layer has enemies: an empty layer keeps last frame's values, and queries check for that.
	std::vector<int> m_bucketIndices;
};



//----------------------------------------------------------------------------------------------------------------------
class SCCollision
{
public:

	// Return true to keep iterating. Takes the callable directly instead of a std::function, which would heap-allocate
	// for most lambdas, and this runs per tile, per tower, per frame.
	template<typename Func>
	void ForEachEnemyInTile(int tileIndex, Func const& callback) const;
	template<typename Func>
	void ForEachEnemyInTile(EnemyLayer layer, int tileIndex, Func const& callback) const;

	// Calls func(tileIndex) for each tile in tileIndices that has any enemies, in list order (or reverse order).
	// Return true to keep iterating.
	// For searching many tiles (e.g. every tile in range of a tower) where most are empty, so empty tiles cost no call.
	template<typename Func>
	void ForEachTileInListWithEnemies(std::vector<int> const& tileIndices, Func const& func) const;
	template<typename Func>
	void ForEachTileInListWithEnemies(EnemyLayer layer, std::vector<int> const& tileIndices, bool reverseOrder,
		Func const& func) const;

	// The range of m_sortedEnemies holding the enemies in a tile, end exclusive. False (and an empty range) if there are none.
	// For picking from a tile at random instead of walking the whole tile.
	bool GetEnemyRangeInTile(EnemyLayer layer, int tileIndex, int& out_start, int& out_end) const;

	EnemyLayerBuckets const& GetLayer(EnemyLayer layer) const { return m_layers[static_cast<int>(layer)]; }
	EnemyLayerBuckets& GetLayer(EnemyLayer layer) { return m_layers[static_cast<int>(layer)]; }

public:

	std::array<EnemyLayerBuckets, static_cast<int>(EnemyLayer::Count)> m_layers;

	std::vector<int> m_activeEnemyBuckets; // List of buckets with live enemies in them at this moment
	std::vector<std::vector<EntityID>> m_enemySortBuckets; // index: tileIndex, value: list of enemies in that tile
};



//----------------------------------------------------------------------------------------------------------------------
template<typename Func>
void SCCollision::ForEachEnemyInTile(int tileIndex, Func const& callback) const
{
	ForEachEnemyInTile(EnemyLayer::All, tileIndex, callback);
}



//----------------------------------------------------------------------------------------------------------------------
template<typename Func>
void SCCollision::ForEachEnemyInTile(EnemyLayer layer, int tileIndex, Func const& callback) const
{
	EnemyLayerBuckets const& buckets = GetLayer(layer);
	if (buckets.m_sortedEnemies.empty())
	{
		return;
	}

	if (buckets.m_bucketIndices.empty())
	{
		return;
	}

	int startingIndex = buckets.m_bucketIndices[tileIndex];
	if (startingIndex == -1)
	{
		return;
	}

	int numTilesInWorld = static_cast<int>(buckets.m_bucketIndices.size());
	int numEnemies = static_cast<int>(buckets.m_sortedEnemies.size());
	int endingIndex = (tileIndex + 1 < numTilesInWorld) ? buckets.m_bucketIndices[tileIndex + 1] : numEnemies;

	for (int i = startingIndex; i < endingIndex; ++i)
	{
		EntityID entityID = buckets.m_sortedEnemies[i];
		if (!callback(entityID))
		{
			break;
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
template<typename Func>
void SCCollision::ForEachTileInListWithEnemies(std::vector<int> const& tileIndices, Func const& func) const
{
	ForEachTileInListWithEnemies(EnemyLayer::All, tileIndices, false, func);
}



//----------------------------------------------------------------------------------------------------------------------
template<typename Func>
void SCCollision::ForEachTileInListWithEnemies(EnemyLayer layer, std::vector<int> const& tileIndices, bool reverseOrder,
	Func const& func) const
{
	EnemyLayerBuckets const& buckets = GetLayer(layer);
	if (buckets.m_sortedEnemies.empty() || buckets.m_bucketIndices.empty())
	{
		return;
	}

	int numTilesInWorld = static_cast<int>(buckets.m_bucketIndices.size());
	int numEnemies = static_cast<int>(buckets.m_sortedEnemies.size());
	int numTilesInList = static_cast<int>(tileIndices.size());

	for (int i = 0; i < numTilesInList; ++i)
	{
		int tileIndex = reverseOrder ? tileIndices[numTilesInList - 1 - i] : tileIndices[i];

		// A tile's enemies run from its start index up to the next tile's start index
		int firstEnemyIndex = buckets.m_bucketIndices[tileIndex];
		int endEnemyIndex = (tileIndex + 1 < numTilesInWorld) ? buckets.m_bucketIndices[tileIndex + 1] : numEnemies;
		if (firstEnemyIndex == endEnemyIndex)
		{
			continue; // No enemies in this tile
		}
		if (!func(tileIndex))
		{
			break;
		}
	}
}

