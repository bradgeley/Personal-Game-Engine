// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/DataStructures/BitArray.h"
#include "Engine/Math/FastGrid.h"
#include "Engine/Math/IntVec2.h"
#include "Engine/Math/Vec2.h"
#include "FlowGenerationCoords.h"
#include "WorldSettings.h"
#include <queue>



//----------------------------------------------------------------------------------------------------------------------
class FlowField
{
public:

	FlowField();

	bool Seed(IntVec2 const& tileCoords);
	bool SeedUnsafe(IntVec2 const& tileCoords); // Call if you've already validated the tile coords
	void AddSeedsToOpenList();

	void Reset();

	bool IsWalkable(IntVec2 const& tileCoords) const; // Coords must be valid

	Vec2 GetFlowAtTileCoords(IntVec2 const& tileCoords) const;
	float GetDistanceAtTileCoords(IntVec2 const& tileCoords) const;
	float GetInterpDistanceAtWorldPos(Vec2 const& worldPos) const;

public:

	std::priority_queue<FlowGenerationCoords> m_openList;

	bool m_hasGeneratedFlow = false;
	std::vector<IntVec2> m_seeds;
	FastGrid<uint8_t, StaticWorldSettings::s_worldSizePowerOfTwo> m_costField;
	FastGrid<float, StaticWorldSettings::s_worldSizePowerOfTwo> m_distanceField;
	FastGrid<Vec2, StaticWorldSettings::s_worldSizePowerOfTwo> m_gradient;
	BitArray<StaticWorldSettings::s_numTilesInWorld> m_consideredCells;
	BitArray<StaticWorldSettings::s_numTilesInWorld> m_walkableCells; // Copy of SCWorld::m_walkableTiles, taken once per rebuild by SFlowField::SetCostField
};

