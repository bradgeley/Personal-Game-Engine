// Bradley Christensen - 2022-2025
#include "SCollisionHash.h"
#include "Engine/ECS/SystemContext.h"
#include "SCCamera.h"
#include "CCollision.h"
#include "CTransform.h"
#include "SCWorld.h"
#include "SCCollision.h"
#include "Chunk.h"
#include "Engine/Core/ErrorUtils.h"
#include <thread>



//----------------------------------------------------------------------------------------------------------------------
void SCollisionHash::Startup()
{
	AddWriteDependencies<SCWorld, SCCollision>();
    AddReadDependencies<CCollision, CTransform, SCCamera>();

    // Hashing entities can be split, since it is a read only operation until the combine phase
    int numThreads = std::thread::hardware_concurrency() - 1;
	m_systemSplittingNumJobs = numThreads - 1;
}



//----------------------------------------------------------------------------------------------------------------------
void SCollisionHash::PreRun(SystemContext const& context) const
{
    SCWorld& world = context.GetSingleton<SCWorld>();
	SCCamera const& camera = context.GetSingletonConst<SCCamera>();
    SCCollision& scCollision = context.GetSingleton<SCCollision>();

    // clear out stale data and remove any chunk entries that are no longer loaded
    for (auto it = scCollision.m_chunkCollisionData.begin(); it != scCollision.m_chunkCollisionData.end();)
    {
		IntVec2 chunkCoords = it->first;
		ChunkCollisionData& chunkCollisionData = it->second;

        // Clear out stale data
        chunkCollisionData.m_chunkBucket.clear();
        for (auto& tileBucket : chunkCollisionData.m_tileBuckets)
        {
            tileBucket.second.clear();
        }

        if (!world.IsChunkLoaded(chunkCoords))
        {
            // Erase the main collision data for this chunk
            it = scCollision.m_chunkCollisionData.erase(it);

			// Erase the per-thread collision data for this chunk
            for (auto& perThreadCollisionData : scCollision.m_perThreadCollisionData)
            {
                perThreadCollisionData.erase(chunkCoords);
			}
        }
        else
        {
            it++;
        }
    }

	// Optimization: only update collision hashes for entities that are within the collision hash radius of the active camera
    scCollision.m_collisionUpdateBounds = AABB2::ZeroToOne;
    scCollision.m_collisionUpdateBounds = camera.m_camera.GetTranslatedOrthoBounds2D();
    scCollision.m_collisionUpdateBounds.SetDimsAboutCenter(Vec2(StaticWorldSettings::s_collisionHashRadius * 2.f, StaticWorldSettings::s_collisionHashRadius * 2.f));
	scCollision.m_perThreadCollisionData.resize(m_systemSplittingNumJobs);
}



//----------------------------------------------------------------------------------------------------------------------
void SCollisionHash::Run(SystemContext const& context) const
{
    SCWorld& world = context.GetSingleton<SCWorld>();
    SCCollision& scCollision = context.GetSingleton<SCCollision>();
    auto& transStorage = context.GetArrayStorageConst<CTransform>();
    auto& collStorage = context.GetArrayStorageConst<CCollision>();

    // Hash entities for this split system
    for (GroupIter it = context.Iterate<CTransform, CCollision>(); it.IsValid(); ++it)
    {
        CCollision const& coll = *collStorage.Get(it);
        if (!coll.IsCollisionEnabled())
        {
            continue;
        }

        CTransform const& trans = transStorage[it];

        Vec2 pos = trans.m_pos + coll.m_offset;
        float radius = coll.m_radius + world.m_worldSettings.m_collisionHashWiggleRoom;

        if (!scCollision.m_collisionUpdateBounds.IsPointInside(pos))
        {
            continue;
		}

		std::unordered_map<IntVec2, ChunkCollisionData>& thisThreadCollisionData = context.m_didSystemSplit ? scCollision.m_perThreadCollisionData[context.m_systemSplittingJobID] : scCollision.m_chunkCollisionData;

        world.ForEachActiveChunkOverlappingCircle(pos, radius, [&](Chunk const& chunk)
        {
            thisThreadCollisionData[chunk.m_chunkCoords].m_chunkBucket.push_back(it.GetEntityID());
            return true; // continue iterating
        });

        world.ForEachWorldCoordsOverlappingCircle(pos, radius, [&](WorldCoords const& worldCoords, Chunk& chunk)
        {
            ChunkCollisionData& threadChunkCollisionData = thisThreadCollisionData[worldCoords.m_chunkCoords];
            int tileIndex = chunk.m_tiles.GetIndexForCoords(worldCoords.m_localTileCoords);
            threadChunkCollisionData.m_tileBuckets[tileIndex].push_back(it.GetEntityID());
            return true; // continue iterating
        });
    }
}



//----------------------------------------------------------------------------------------------------------------------
void SCollisionHash::PostRun(SystemContext const& context) const
{
    auto& scCollision = context.GetSingleton<SCCollision>();

    int numEntitiesHashed = 0;
    int numEntitiesHashedTiles = 0;

    for (auto& perThreadCollisionData : scCollision.m_perThreadCollisionData)
    {
        for (auto& chunkCollisionPair : perThreadCollisionData)
        {
            IntVec2 const& chunkCoords = chunkCollisionPair.first;
            ChunkCollisionData& threadChunkCollisionData = chunkCollisionPair.second;
            ChunkCollisionData& mainChunkCollisionData = scCollision.m_chunkCollisionData[chunkCoords];

            mainChunkCollisionData.m_chunkBucket.insert(mainChunkCollisionData.m_chunkBucket.end(), threadChunkCollisionData.m_chunkBucket.begin(), threadChunkCollisionData.m_chunkBucket.end());
			numEntitiesHashed += static_cast<int>(threadChunkCollisionData.m_chunkBucket.size());

            threadChunkCollisionData.m_chunkBucket.clear();

            for (auto it = threadChunkCollisionData.m_tileBuckets.begin(); it != threadChunkCollisionData.m_tileBuckets.end(); ++it)
            {
                EntityBucket& threadTileBucket = it->second;
                EntityBucket& mainTileBucket = mainChunkCollisionData.m_tileBuckets[it->first];
                mainTileBucket.insert(mainTileBucket.end(), threadTileBucket.begin(), threadTileBucket.end());
				numEntitiesHashedTiles += static_cast<int>(threadTileBucket.size());

                threadTileBucket.clear();
            }
        }
	}

	ASSERT_OR_DIE(numEntitiesHashedTiles >= numEntitiesHashed, "SCollisionHash::PostRun - Mismatch in number of entities hashed between chunk and tile buckets.");
}
