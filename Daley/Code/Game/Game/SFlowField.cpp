// Bradley Christensen - 2022-2026
#include "SFlowField.h"
#include "SCWorld.h"
#include "SCFlowField.h"
#include "WorldSettings.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/Performance/ScopedTimer.h"
#include <queue>
#include <cfloat>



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

    RebuildFlowField(scFlowField.m_toGoalFlowField, world);
}



//----------------------------------------------------------------------------------------------------------------------
void SFlowField::RebuildFlowField(FlowField& flowField, SCWorld const& world)
{
    {
        ScopedTimer timer("Reset Flow Field");
        flowField.Reset();
    }

    SeedFlowField(flowField, world);
    SetCostField(flowField, world);
    GenerateFlow(flowField);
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
void SFlowField::SetCostField(FlowField& flowField, SCWorld const& world)
{
	ScopedTimer timer("- Set Cost Field");

    // SCWorld keeps its walkable tiles up to date as tiles change, so copying them is all that's needed
    flowField.m_walkableCells = world.m_walkableTiles;

    // Cost is only read for walkable tiles, so only fill those
    BitArray<StaticWorldSettings::s_numTilesInWorld> const& walkableCells = flowField.m_walkableCells;
    for (int index : walkableCells.SetBits())
    {
        flowField.m_costField.Set(index, world.GetTileCost(index));
    }
}



//----------------------------------------------------------------------------------------------------------------------
// Needs SetCostField first, for walkability and cost
void SFlowField::GenerateFlow(FlowField& flowField)
{
    ScopedTimer timer("GenerateFlow");

    GenerateDistanceField(flowField);
    GenerateGradient(flowField);
	flowField.m_hasGeneratedFlow = true;
}



//----------------------------------------------------------------------------------------------------------------------
// Distance of the neighbor if it's walkable, otherwise leaves out_minDistance alone. Caller checks it's in bounds.
inline void MinWalkableNeighborDistance(int neighborIndex, FlowField const& flowField, float& out_minDistance)
{
    if (!flowField.m_walkableCells.Get(neighborIndex))
    {
        return;
    }
    float neighborDistance = flowField.m_distanceField.Get(neighborIndex);
    if (out_minDistance > neighborDistance)
    {
        out_minDistance = neighborDistance;
    }
}



//----------------------------------------------------------------------------------------------------------------------
float CalculateDistance_Dijkstra(int tileIndex, FlowField const& flowField)
{
    int cost = static_cast<int>(flowField.m_costField.Get(tileIndex));
    float minNeighborDistance = StaticWorldSettings::s_maximumFlowDistance;

    int neighborIndex = -1;
    if (flowField.m_distanceField.GetIndexEastOf(tileIndex, neighborIndex))
    {
        MinWalkableNeighborDistance(neighborIndex, flowField, minNeighborDistance);
    }
    if (flowField.m_distanceField.GetIndexWestOf(tileIndex, neighborIndex))
    {
        MinWalkableNeighborDistance(neighborIndex, flowField, minNeighborDistance);
    }
    if (flowField.m_distanceField.GetIndexNorthOf(tileIndex, neighborIndex))
    {
        MinWalkableNeighborDistance(neighborIndex, flowField, minNeighborDistance);
    }
    if (flowField.m_distanceField.GetIndexSouthOf(tileIndex, neighborIndex))
    {
        MinWalkableNeighborDistance(neighborIndex, flowField, minNeighborDistance);
    }

    float result = minNeighborDistance + static_cast<float>(cost);
    return result;
}



//----------------------------------------------------------------------------------------------------------------------
float CalculateDistance_FMM(int tileIndex, FlowField const& flowField)
{
    int cost = static_cast<int>(flowField.m_costField.Get(tileIndex));

    float dx = FLT_MAX; // dx = min( neighborWestDistance, neighborEastDistance );
    float dy = FLT_MAX; // dy = min( neighborNorthDistance, neighborSouthDistance );

    // nofn = neighbor of neighbor
    int nofnIndex = -1;
    if (flowField.m_distanceField.GetIndexEastOf(tileIndex, nofnIndex))
    {
        MinWalkableNeighborDistance(nofnIndex, flowField, dx);
    }
    if (flowField.m_distanceField.GetIndexWestOf(tileIndex, nofnIndex))
    {
        MinWalkableNeighborDistance(nofnIndex, flowField, dx);
    }
    if (flowField.m_distanceField.GetIndexNorthOf(tileIndex, nofnIndex))
    {
        MinWalkableNeighborDistance(nofnIndex, flowField, dy);
    }
    if (flowField.m_distanceField.GetIndexSouthOf(tileIndex, nofnIndex))
    {
        MinWalkableNeighborDistance(nofnIndex, flowField, dy);
    }

    // Delta = 2 * cost^2 - (dx-dy)^2;  (eikonal update; cost is the slowness W(j))
    // if Delta >= 0
    //     D(j) = (dx + dy + sqrt(Delta)) / 2;
    // else
    //     D(j) = min(dx + W(j), dy + W(j));
    // end

    float dxMinusDy = dx - dy;
    float delta = 2.f * static_cast<float>(cost * cost) - dxMinusDy * dxMinusDy; // Not PowF: this runs per neighbor, and powf is a library call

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
// Updates the neighbor's distance from its own neighbors, and queues it if that got shorter. Caller checks it's in bounds.
inline void ConsiderNeighbor_DistanceField(int neighborIndex, FlowField& flowField, bool useDijkstra)
{
    if (flowField.m_consideredCells.Get(neighborIndex))
    {
        return;
    }
    if (!flowField.m_walkableCells.Get(neighborIndex))
    {
        return;
    }

    float calculatedNeighborDistance = useDijkstra ? CalculateDistance_Dijkstra(neighborIndex, flowField) : CalculateDistance_FMM(neighborIndex, flowField);
    if (calculatedNeighborDistance < flowField.m_distanceField.Get(neighborIndex))
    {
        flowField.m_distanceField.Set(neighborIndex, calculatedNeighborDistance);
        flowField.m_openList.emplace(neighborIndex, calculatedNeighborDistance);
    }
}



//----------------------------------------------------------------------------------------------------------------------
void SFlowField::GenerateDistanceField(FlowField& flowField, bool useDijkstra /*= false*/)
{
    ScopedTimer timer("- Generate Distance Field");

    flowField.AddSeedsToOpenList();

    while (!flowField.m_openList.empty())
    {
        int currentIndex = flowField.m_openList.top().m_tileIndex;
        flowField.m_openList.pop();

        if (!flowField.m_walkableCells.Get(currentIndex))
        {
            continue;
        }
        if (!flowField.m_consideredCells.TrySet(currentIndex))
        {
            continue;
        }

        // Only process neighbors that are inside the grid bounds
        int neighborIndex = -1;
        if (flowField.m_distanceField.GetIndexEastOf(currentIndex, neighborIndex))
        {
            ConsiderNeighbor_DistanceField(neighborIndex, flowField, useDijkstra);
        }
        if (flowField.m_distanceField.GetIndexWestOf(currentIndex, neighborIndex))
        {
            ConsiderNeighbor_DistanceField(neighborIndex, flowField, useDijkstra);
        }
        if (flowField.m_distanceField.GetIndexNorthOf(currentIndex, neighborIndex))
        {
            ConsiderNeighbor_DistanceField(neighborIndex, flowField, useDijkstra);
        }
        if (flowField.m_distanceField.GetIndexSouthOf(currentIndex, neighborIndex))
        {
            ConsiderNeighbor_DistanceField(neighborIndex, flowField, useDijkstra);
        }
    }
}



//----------------------------------------------------------------------------------------------------------------------
void SFlowField::GenerateGradient(FlowField& flowField)
{
    ScopedTimer timer("- Generate Gradient");

    BitArray<StaticWorldSettings::s_numTilesInWorld> const& reachedCells = flowField.m_consideredCells;

    for (int currentTileIndex : reachedCells.SetBits())
    {
        Vec2& gradient = flowField.m_gradient.GetRef(currentTileIndex);
        float currentTileDistance = flowField.m_distanceField.Get(currentTileIndex);

		int eastTileIndex = -1;
		int westTileIndex = -1;
		int northTileIndex = -1;
		int southTileIndex = -1;

		bool isEastValid = flowField.m_distanceField.GetIndexEastOf(currentTileIndex, eastTileIndex) && flowField.m_walkableCells.Get(eastTileIndex);
		bool isWestValid = flowField.m_distanceField.GetIndexWestOf(currentTileIndex, westTileIndex) && flowField.m_walkableCells.Get(westTileIndex);
		bool isNorthValid = flowField.m_distanceField.GetIndexNorthOf(currentTileIndex, northTileIndex) && flowField.m_walkableCells.Get(northTileIndex);
		bool isSouthValid = flowField.m_distanceField.GetIndexSouthOf(currentTileIndex, southTileIndex) && flowField.m_walkableCells.Get(southTileIndex);

		float eastDistance = isEastValid ? flowField.m_distanceField.Get(eastTileIndex) : currentTileDistance;
		float westDistance = isWestValid ? flowField.m_distanceField.Get(westTileIndex) : currentTileDistance;
		float northDistance = isNorthValid ? flowField.m_distanceField.Get(northTileIndex) : currentTileDistance;
		float southDistance = isSouthValid ? flowField.m_distanceField.Get(southTileIndex) : currentTileDistance;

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