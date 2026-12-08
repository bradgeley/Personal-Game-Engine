// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/ECS/EntityID.h"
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
class SCCollision
{
public:

	// Return true to keep iterating. Takes the callable directly instead of a std::function, which would heap-allocate
	// for most lambdas, and this runs per tile, per tower, per frame.
	template<typename Func>
	void ForEachEnemyInTile(int tileIndex, Func const& callback) const;

	// Calls func(tileIndex) for each tile in tileIndices that has any enemies, in list order. Return true to keep iterating.
	// For searching many tiles (e.g. every tile in range of a tower) where most are empty, so empty tiles cost no call.
	template<typename Func>
	void ForEachTileInListWithEnemies(std::vector<int> const& tileIndices, Func const& func) const;

public:

	// All enemies, sorted by their bucket index. Todo: have an array of these, 1 for each collision layer
	std::vector<EntityID> m_sortedEnemies; 

	// Index: Tile bucket index. E.g. index 0 == tile index 0 in the world
	// Value: Index into m_sortedEnemies for the first entity in that bucket.
	// If the value at index 5 is 10, then the first entity in bucket 5 is m_sortedEnemies[10].
	// A bucket runs up to the next bucket's start (or the end of m_sortedEnemies for the last tile), so an empty bucket
	// has the same value as the next one.
	std::vector<int> m_enemyBucketIndices;

	std::vector<int> m_activeEnemyBuckets; // List of buckets with live enemies in them at this moment
	std::vector<std::vector<EntityID>> m_enemySortBuckets; // index: tileIndex, value: list of enemies in that tile
};



//----------------------------------------------------------------------------------------------------------------------
template<typename Func>
void SCCollision::ForEachEnemyInTile(int tileIndex, Func const& callback) const
{
	if (m_sortedEnemies.empty())
	{
		return;
	}

	if (m_enemyBucketIndices.empty())
	{
		return;
	}

	int startingIndex = m_enemyBucketIndices[tileIndex];
	if (startingIndex == -1)
	{
		return;
	}

	int endingIndex = (tileIndex + 1 < (int) m_enemyBucketIndices.size()) ? m_enemyBucketIndices[tileIndex + 1] : (int) m_sortedEnemies.size();

	for (int i = startingIndex; i < endingIndex; ++i)
	{
		EntityID entityID = m_sortedEnemies[i];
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
	if (m_sortedEnemies.empty() || m_enemyBucketIndices.empty())
	{
		return;
	}

	// Raw pointers: this runs over every tile in range of every searching tower, so checked std access adds up in Debug
	int const* tiles = tileIndices.data();
	int const* firstEnemyIndexPerTile = m_enemyBucketIndices.data();
	int numTilesInWorld = static_cast<int>(m_enemyBucketIndices.size());
	int numEnemies = static_cast<int>(m_sortedEnemies.size());
	int numTiles = static_cast<int>(tileIndices.size());

	for (int i = 0; i < numTiles; ++i)
	{
		int tileIndex = tiles[i];
		int firstEnemyIndex = firstEnemyIndexPerTile[tileIndex];
		int endEnemyIndex = (tileIndex + 1 < numTilesInWorld) ? firstEnemyIndexPerTile[tileIndex + 1] : numEnemies;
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

