// Bradley Christensen - 2022-2026
#include "SWorld.h"
#include "BiomeDef.h"
#include "CCollision.h"
#include "MapGeneratorDef.h"
#include "MapGenerator.h"
#include "SCEntityFactory.h"
#include "SCFlowField.h"
#include "SCRunData.h"
#include "SCWorld.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/Debug/DevConsoleUtils.h"
#include "Engine/ECS/AdminSystem.h"
#include "Engine/ECS/SystemContext.h"



//----------------------------------------------------------------------------------------------------------------------
void SWorld::Startup()
{
	AddWriteDependencies<SCWorld>();
	AddReadDependencies<CCollision>();

	DevConsoleUtils::AddDevConsoleCommand("GenerateMap", &SWorld::GenerateMap, "mapGenName", DevConsoleArgType::Name, "seed", DevConsoleArgType::UInt);

	SCRunData const& scRunData = g_ecs->GetSingleton<SCRunData>();
	RunData const& runData = *scRunData.m_data;
	MissionGenData const& missionGenData = runData.m_missionGenData[runData.m_missionIndex];

	NamedProperties props;
	props.Set<Name>("mapGenName", missionGenData.m_mapName);
	props.Set<Name>("biomeName", missionGenData.m_biomeName);
	props.Set<uint32_t>("seed", runData.m_seed + static_cast<uint32_t>(runData.m_missionIndex));
	GenerateMap(props);
}



//----------------------------------------------------------------------------------------------------------------------
void SWorld::Run(SystemContext const& context) const
{
	SCWorld& scWorld = g_ecs->GetSingleton<SCWorld>();
	auto const& collisionStorage = context.GetArrayStorageConst<CCollision>();

	// Update the enemy counts for each tile, for the tower placement system to use. Dead enemies have their collision
	// disabled, so their corpses don't block towers

	scWorld.m_numEnemiesInTile.SetAll(0);

	for (auto it = context.Iterate<CCollision>(); it.IsValid(); ++it)
	{
		CCollision const& collision = collisionStorage[it];
		if (collision.m_spatialPartitionTileIndex == -1 || !collision.IsCollisionEnabled())
		{
			continue;
		}

		if (collision.m_collisionChannel == CollisionChannel::Enemy)
		{
			scWorld.m_numEnemiesInTile.GetRef(collision.m_spatialPartitionTileIndex) += 1;
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SWorld::EndFrame(SystemContext const& context) const
{
	SCWorld& scWorld = context.GetSingleton<SCWorld>();
	scWorld.m_solidnessOfPathTileChanged = false;
}



//----------------------------------------------------------------------------------------------------------------------
void SWorld::Shutdown() const
{
	SCWorld& scWorld = g_ecs->GetSingleton<SCWorld>();
	scWorld.Shutdown();

	DevConsoleUtils::RemoveDevConsoleCommand("GenerateMap", &SWorld::GenerateMap);

}



//----------------------------------------------------------------------------------------------------------------------
bool SWorld::GenerateMap(NamedProperties& params)
{
	Name mapGenName = params.Get<Name>("mapGenName", Name(""));
	Name biomeName = params.Get<Name>("biomeName", Name(""));
	uint32_t seed = params.Get<uint32_t>("seed", 0);

	MapGeneratorDef const* def = MapGeneratorDef::GetMapGeneratorDef(mapGenName);
	if (def == nullptr)
	{
		return false;
	}

	BiomeDef const* biomeDef = BiomeDef::GetBiomeDef(biomeName);
	if (biomeDef == nullptr)
	{
		biomeDef = BiomeDef::GetBiomeDef("forest");
	}

	g_ecs->DestroyAllEntities();

	// Reject invalid maps (e.g. an edge path tile that can't reach the goal) and try the next seed
	constexpr int s_maxGenerationAttempts = 20;
	SCWorld& world = g_ecs->GetSingleton<SCWorld>();
	bool isMapValid = false;
	for (int attempt = 0; attempt < s_maxGenerationAttempts && !isMapValid; ++attempt)
	{
		uint32_t attemptSeed = seed + static_cast<uint32_t>(attempt);
		MapGenerator mapGenerator;
		mapGenerator.Initialize(*def, *biomeDef, attemptSeed);
		isMapValid = mapGenerator.GenerateMap(world);
		if (!isMapValid)
		{
			DevConsoleUtils::LogWarning("SWorld::GenerateMap - map '%s' with seed %u is invalid, retrying with the next seed", mapGenName.ToCStr(), attemptSeed);
		}
	}
	if (!isMapValid)
	{
		DevConsoleUtils::LogError("SWorld::GenerateMap - no valid map '%s' after %i attempts, using the last one", mapGenName.ToCStr(), s_maxGenerationAttempts);
	}

	SCEntityFactory& scEntityFactory = g_ecs->GetSingleton<SCEntityFactory>();
	scEntityFactory.m_towerPlacements.insert(scEntityFactory.m_towerPlacements.end(), world.m_generatedTowers.begin(), world.m_generatedTowers.end());

	SCFlowField& scFlowField = g_ecs->GetSingleton<SCFlowField>();
	scFlowField.m_toGoalFlowField.Reset();

	return false;
}
