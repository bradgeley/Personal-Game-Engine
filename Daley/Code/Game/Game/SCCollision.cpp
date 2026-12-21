// Bradley Christensen - 2022-2026
#include "SCCollision.h"



// ForEachEnemyInTile and ForEachTileInListWithEnemies are templates, defined in SCCollision.h



//----------------------------------------------------------------------------------------------------------------------
bool SCCollision::GetEnemyRangeInTile(EnemyLayer layer, int tileIndex, int& out_start, int& out_end) const
{
	out_start = 0;
	out_end = 0;

	EnemyLayerBuckets const& buckets = GetLayer(layer);
	if (buckets.m_sortedEnemies.empty() || buckets.m_bucketIndices.empty())
	{
		return false;
	}

	int const startingIndex = buckets.m_bucketIndices[tileIndex];
	if (startingIndex == -1)
	{
		return false;
	}

	int const numTilesInWorld = static_cast<int>(buckets.m_bucketIndices.size());
	int const numEnemies = static_cast<int>(buckets.m_sortedEnemies.size());
	out_start = startingIndex;
	out_end = (tileIndex + 1 < numTilesInWorld) ? buckets.m_bucketIndices[tileIndex + 1] : numEnemies;
	return out_end > out_start;
}
