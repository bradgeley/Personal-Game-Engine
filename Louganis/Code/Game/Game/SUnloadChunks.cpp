// Bradley Christensen - 2022-2025
#include "SUnloadChunks.h"
#include "Engine/ECS/SystemContext.h"
#include "Chunk.h"
#include "CPlayerController.h"
#include "CTransform.h"
#include "EntityDef.h"
#include "SCEntityFactory.h"
#include "SCRenderer.h"
#include "SCWorld.h"



//----------------------------------------------------------------------------------------------------------------------
void SUnloadChunks::Startup()
{
	AddWriteDependencies<SCWorld, SCLoadChunks, SCEntityFactory, SCRenderer>(); // SCRenderer: Chunk::Destroy releases GPU resources
	AddReadDependencies<CTransform>();
}



//----------------------------------------------------------------------------------------------------------------------
void SUnloadChunks::Run(SystemContext const& context) const
{
	SCWorld& world = context.GetSingleton<SCWorld>();
	SCLoadChunks& scLoadChunks = context.GetSingleton<SCLoadChunks>();
	SCEntityFactory& entityFactory = context.GetSingleton<SCEntityFactory>();
	SCRenderer& scRenderer = context.GetSingleton<SCRenderer>();
	Renderer& renderer = *scRenderer.GetRenderer();
	scLoadChunks.m_numUnloadedChunksThisFrame = 0;

	if (!world.GetPlayerChangedWorldCoordsThisFrame() && !world.m_isWorldSeedDirty)
	{
		return;
	}

	auto playerIt = context.Iterate<CTransform, CPlayerController>();
	if (!playerIt.IsValid())
	{
		return;
	}

	auto& transformStorage = context.GetArrayStorageConst<CTransform>();
	CTransform const& playerTransform = *transformStorage.Get(playerIt);

	float unloadRadius = world.GetChunkUnloadRadius();
	float unloadRadiusSquared = unloadRadius * unloadRadius;

	int numChunksUnloaded = 0;
	for (auto chunkIt = world.m_activeChunks.begin(); chunkIt != world.m_activeChunks.end();)
	{
		Chunk* chunk = chunkIt->second;
		IntVec2 const& chunkCoords = chunkIt->first;
		Vec2 chunkCenter = world.CalculateChunkCenter(chunkCoords.x, chunkCoords.y);

		if (chunkCenter.GetDistanceSquaredTo(playerTransform.m_pos) > unloadRadiusSquared || world.m_isWorldSeedDirty)
		{
			chunkIt = world.m_activeChunks.erase(chunkIt);
			entityFactory.m_entitiesToDestroy.insert(entityFactory.m_entitiesToDestroy.end(), chunk->m_spawnedEntities.begin(), chunk->m_spawnedEntities.end());
			chunk->Destroy(renderer);
			delete chunk;
			numChunksUnloaded++;
		}
		else
		{
			chunkIt++;
		}
	}

	scLoadChunks.m_numUnloadedChunksThisFrame = numChunksUnloaded;
}



//----------------------------------------------------------------------------------------------------------------------
void SUnloadChunks::Shutdown() const
{

}
