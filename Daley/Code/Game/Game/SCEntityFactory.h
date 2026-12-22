// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/ECS/EntityID.h"
#include "SpawnInfo.h"
#include "TowerPlacementRequest.h"
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
struct SCEntityFactory
{
public:

    std::vector<SpawnInfo> m_entitiesToSpawn;
    std::vector<EntityID> m_entitiesToDestroy;

	std::vector<TowerPlacementRequest> m_towerPlacements;	// Managed by STowerSpawner
	std::vector<TowerSwirlRequest> m_towerSwirls;			// Managed by STowerSpawner
	std::vector<TowerToppingRequest> m_towerToppings;		// Managed by STowerSpawner. Not saved
	std::vector<TowerRemovalRequest> m_towerRemovals;		// Managed by STowerSpawner
};
