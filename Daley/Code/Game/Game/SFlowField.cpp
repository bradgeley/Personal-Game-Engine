// Bradley Christensen - 2022-2026
#include "SFlowField.h"
#include "SCWorld.h"
#include "SCFlowField.h"
#include "Tile.h"
#include "WorldSettings.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/Performance/ScopedTimer.h"
#include <queue>



//----------------------------------------------------------------------------------------------------------------------
IntVec2 neighborOffsets[4] = { IntVec2(1,  0),
                               IntVec2(-1,  0),
                               IntVec2(0,  1),
                               IntVec2(0, -1) };



//----------------------------------------------------------------------------------------------------------------------
void SFlowField::Startup()
{
    AddReadDependencies<SCWorld>();
    AddWriteDependencies<SCFlowField>();

    SCFlowField& scFlowField = g_ecs->GetSingleton<SCFlowField>();

	scFlowField.m_toGoalFlowField = FlowField();
}



//----------------------------------------------------------------------------------------------------------------------
void SFlowField::Shutdown() const
{
    SCFlowField& scFlowField = g_ecs->GetSingleton<SCFlowField>();
    scFlowField.m_toGoalFlowField.Reset();
}



//----------------------------------------------------------------------------------------------------------------------
void SFlowField::Run(SystemContext const& context) const
{
    // Read Dependencies
    SCWorld const& world = context.GetSingletonConst<SCWorld>();

    if (!world.m_solidnessOfPathTileChanged)
    {
        return;
    }

	// Write Dependencies
    SCFlowField& scFlowField = context.GetSingleton<SCFlowField>();

    scFlowField.m_toGoalFlowField.Reset();

    SeedFlowField(scFlowField.m_toGoalFlowField, world);
    SetCostField(scFlowField.m_toGoalFlowField, world);
    GenerateFlow(scFlowField.m_toGoalFlowField);
}



//----------------------------------------------------------------------------------------------------------------------
void SFlowField::SeedFlowField(FlowField& flowField, SCWorld const& world)
{
    for (IntVec2 const& goalCoords : world.m_cachedGoalTiles)
    {
        flowField.SeedUnsafe(goalCoords);
    }
}



//----------------------------------------------------------------------------------------------------------------------
// Also takes the world's walkable tiles, so generation checks a bit instead of resolving the tag query per neighbor
void SFlowField::SetCostField(FlowField& flowField, SCWorld const& world)
{
	ScopedTimer timer("- Set Cost Field");

    // SCWorld keeps this up to date as tiles change, so there's no need to walk the whole world here
    flowField.m_walkableCells = world.m_walkableTiles;

    // Cost is only read for walkable tiles, so only fill those
    BitArray<StaticWorldSettings::s_numTilesInWorld> const& walkableCells = flowField.m_walkableCells;
    for (int index = walkableCells.GetNextSetIndex(0); index != -1; index = walkableCells.GetNextSetIndex(index + 1))
    {
        flowField.m_costField.Set(index, world.GetTileCost(index));
    }
}



//----------------------------------------------------------------------------------------------------------------------
// Needs SetCostField first, for walkability
void SFlowField::GenerateFlow(FlowField& flowField)
{
    ScopedTimer timer("GenerateFlow");

    GenerateDistanceField(flowField);
    GenerateGradient(flowField);
	flowField.m_hasGeneratedFlow = true;
}



//----------------------------------------------------------------------------------------------------------------------
float CalculateDistance_Dijkstra(IntVec2 const& tileCoords, FlowField const& flowField)
{
    int cost = (int) flowField.m_costField.Get(tileCoords);
    float minNeighborDistance = StaticWorldSettings::s_maximumFlowDistance;

    for (IntVec2 const& nofnOffset : neighborOffsets)
    {
        IntVec2 nofnTileCoords = tileCoords + nofnOffset;
        if (!flowField.m_distanceField.IsValidCoords(nofnTileCoords))
        {
            continue;
        }
        if (!flowField.IsWalkable(nofnTileCoords))
        {
            continue;
        }
        float nofnDistance = flowField.m_distanceField.Get(nofnTileCoords);
        if (nofnDistance < minNeighborDistance)
        {
            minNeighborDistance = nofnDistance;
        }
    }

    float result = minNeighborDistance + (float) cost;
    return result;
}



//----------------------------------------------------------------------------------------------------------------------
float CalculateDistance_FMM(IntVec2 const& tileCoords, FlowField const& flowField)
{
    int cost = (int) flowField.m_costField.Get(tileCoords);

    float dx = FLT_MAX; // dx = min( neighborWestDistance, neighborEastDistance );
    float dy = FLT_MAX; // dy = min( neighborNorthDistance, neighborSouthDistance );

    // nofn = neighbor of neighbor
    for (IntVec2 const& nofnOffset : neighborOffsets)
    {
        IntVec2 nofnTileCoords = tileCoords + nofnOffset;
        if (!flowField.m_distanceField.IsValidCoords(nofnTileCoords))
        {
            continue;
        }
        if (!flowField.IsWalkable(nofnTileCoords))
        {
            continue;
        }
        float nofnDistance = flowField.m_distanceField.Get(nofnTileCoords);
        if (nofnOffset.x != 0 && dx > nofnDistance)
        {
            dx = nofnDistance; // get the minimum of east/west distances
        }
        else if (nofnOffset.y != 0 && dy > nofnDistance)
        {
            dy = nofnDistance; // get the minimum of north/south distances
        }
    }

    // Delta = 2 * cost^2 - (dx-dy)^2;  (eikonal update; cost is the slowness W(j))
    // if Delta >= 0
    //     D(j) = (dx + dy + sqrt(Delta)) / 2;
    // else
    //     D(j) = min(dx + W(j), dy + W(j));
    // end

    float delta = 2.f * (float) (cost * cost) - MathUtils::PowF(dx - dy, 2);

    float result;
    if (delta >= 0)
    {
        result = (dx + dy + MathUtils::SqrtF(delta)) / 2.f;
    }
    else
    {
        result = MathUtils::Min(dx + cost, dy + cost);
    }

    return result;
}



//----------------------------------------------------------------------------------------------------------------------
void SFlowField::GenerateDistanceField(FlowField& flowField, bool useDijkstra /*= false*/)
{
    ScopedTimer timer("- Generate Distance Field");

    flowField.AddSeedsToOpenList();

    while (!flowField.m_openList.empty())
    {
        FlowGenerationCoords flowGenCoords = flowField.m_openList.top();
        flowField.m_openList.pop();

        IntVec2 const& currentTileCoords = flowGenCoords.m_tileCoords;

        int currentIndex = flowField.m_distanceField.GetIndexForCoords(currentTileCoords);

        if (flowField.m_consideredCells.Get(currentIndex))
        {
            continue;
        }
        if (!flowField.IsWalkable(flowGenCoords.m_tileCoords))
        {
            continue;
        }
        flowField.m_consideredCells.Set(currentIndex);

        for (IntVec2 const& neighborOffset : neighborOffsets)
        {
            IntVec2 neighborTileCoords = flowGenCoords.m_tileCoords + neighborOffset;
            if (!flowField.m_distanceField.IsValidCoords(neighborTileCoords))
            {
                continue;
			}
            int neighborLocalTileIndex = flowField.m_distanceField.GetIndexForCoords(neighborTileCoords);
            if (flowField.m_consideredCells.Get(neighborLocalTileIndex))
            {
                continue;
            }
            if (!flowField.IsWalkable(neighborTileCoords))
            {
                continue;
            }

            float calculatedNeighborDistance;
            if (useDijkstra)
            {
				calculatedNeighborDistance = CalculateDistance_Dijkstra(neighborTileCoords, flowField);
            }
            else
            {
				calculatedNeighborDistance = CalculateDistance_FMM(neighborTileCoords, flowField);
            }

            if (calculatedNeighborDistance < flowField.m_distanceField.Get(neighborTileCoords))
            {
                flowField.m_distanceField.Set(neighborTileCoords, calculatedNeighborDistance);
                flowField.m_openList.emplace(neighborTileCoords, calculatedNeighborDistance);
            }
        }
    }
}



//----------------------------------------------------------------------------------------------------------------------
void SFlowField::GenerateGradient(FlowField& flowField)
{
    ScopedTimer timer("- Generate Gradient");

    // A tile's gradient only needs its neighbors' final distances, so no queue is needed: just visit the tiles the
    // distance pass reached (m_consideredCells). Every other tile stays zero (FlowField::Reset clears the last rebuild's).
    BitArray<StaticWorldSettings::s_numTilesInWorld> const& reachedCells = flowField.m_consideredCells;
    for (int currentTileIndex = reachedCells.GetNextSetIndex(0); currentTileIndex != -1; currentTileIndex = reachedCells.GetNextSetIndex(currentTileIndex + 1))
    {
        Vec2& gradient = flowField.m_gradient.GetRef(currentTileIndex);
        IntVec2 currentTileCoords = flowField.m_gradient.GetCoordsForIndex(currentTileIndex);
        float currentTileDistance = flowField.m_distanceField.Get(currentTileCoords);

        // Boundary aware differentiation
		IntVec2 northTile = currentTileCoords + IntVec2(0, 1);
		IntVec2 southTile = currentTileCoords + IntVec2(0, -1);
		IntVec2 eastTile = currentTileCoords + IntVec2(1, 0);
		IntVec2 westTile = currentTileCoords + IntVec2(-1, 0);

		bool isNorthValid = flowField.m_gradient.IsValidCoords(northTile) && flowField.IsWalkable(northTile);
		bool isSouthValid = flowField.m_gradient.IsValidCoords(southTile) && flowField.IsWalkable(southTile);
		bool isEastValid = flowField.m_gradient.IsValidCoords(eastTile) && flowField.IsWalkable(eastTile);
		bool isWestValid = flowField.m_gradient.IsValidCoords(westTile) && flowField.IsWalkable(westTile);

		float northDistance = isNorthValid ? flowField.m_distanceField.Get(northTile) : currentTileDistance;
		float southDistance = isSouthValid ? flowField.m_distanceField.Get(southTile) : currentTileDistance;
		float eastDistance = isEastValid ? flowField.m_distanceField.Get(eastTile) : currentTileDistance;
		float westDistance = isWestValid ? flowField.m_distanceField.Get(westTile) : currentTileDistance;

        float dY = northDistance - southDistance;
		float dX = eastDistance - westDistance;

        if (MathUtils::IsNearlyZero(dX) && MathUtils::IsNearlyZero(dY))
        {
            gradient = Vec2::ZeroVector;
        }
        else
        {
            gradient = -1.f * Vec2(dX, dY).GetNormalized();
		}
    }
}