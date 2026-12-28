// Bradley Christensen - 2022-2026
#include "FlowField.h"
#include "Engine/Math/AABB2.h"



//----------------------------------------------------------------------------------------------------------------------
FlowField::FlowField() :
	m_costField(0),
	m_distanceField(StaticWorldSettings::s_maximumFlowDistance),
	m_gradient(Vec2::ZeroVector),
	m_consideredCells(false),
	m_walkableCells(false)
{
}



//----------------------------------------------------------------------------------------------------------------------
bool FlowField::Seed(IntVec2 const& tileCoords)
{
	if (!m_distanceField.IsValidCoords(tileCoords))
	{
		return false;
	}

	return SeedUnsafe(tileCoords);
}



//----------------------------------------------------------------------------------------------------------------------
bool FlowField::SeedUnsafe(IntVec2 const& tileCoords)
{
	m_seedTiles.push_back(tileCoords);
	m_distanceField.Set(tileCoords, 0.f);
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
void FlowField::AddSeedsToOpenList()
{
	// Only iterate over the playable world. Any flow outside of that is irrelevant since entities cannot go there.
	for (IntVec2 const& seedTile : m_seedTiles)
	{
		m_openList.emplace(m_distanceField.GetIndexForCoords(seedTile), 0.f);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void FlowField::Reset()
{
	m_hasGeneratedFlow = false;
	// No need to clear m_walkableCells or m_costField: SetCostField overwrites the first, and only reads cost for walkable tiles

	// Only tiles the last rebuild reached (still in m_consideredCells) can have a distance or gradient, so reset just those
	// instead of the whole grid. Every tile that gets a distance is walkable, so it's always reached, except the seeds.
	for (int index : m_consideredCells.SetBits())
	{
		m_distanceField.Set(index, StaticWorldSettings::s_maximumFlowDistance);
		m_gradient.Set(index, Vec2::ZeroVector);
	}
	m_consideredCells.SetAll(false);

	// Seeds get a distance of 0 even if they aren't walkable, in which case they're never reached
	for (IntVec2 const& seedTile : m_seedTiles)
	{
		m_distanceField.Set(seedTile, StaticWorldSettings::s_maximumFlowDistance);
	}
	m_seedTiles.clear();
}



//----------------------------------------------------------------------------------------------------------------------
Vec2 FlowField::GetFlowAtTileCoords(IntVec2 const& tileCoords) const
{
	if (m_hasGeneratedFlow && m_gradient.IsValidCoords(tileCoords))
	{
		return m_gradient.Get(tileCoords);
	}
	return Vec2::ZeroVector;
}



//----------------------------------------------------------------------------------------------------------------------
float FlowField::GetDistanceAtTileCoords(IntVec2 const& tileCoords) const
{
	if (m_hasGeneratedFlow && m_distanceField.IsValidCoords(tileCoords))
	{
		return m_distanceField.Get(tileCoords);
	}
	return 0.f;
}



//----------------------------------------------------------------------------------------------------------------------
// Skips tiles that the flow never reached, or that are outside the world
//
static void AddWeightedDistance(FastGrid<float, StaticWorldSettings::s_worldSizePowerOfTwo> const& distanceField, IntVec2 const& tileCoords, float weight, float& distanceSum, float& totalWeight)
{
	// Check coords before reading: Grid::Get doesn't bounds check, and at the world edge these can be -1 or past the end
	if (!distanceField.IsValidCoords(tileCoords))
	{
		return;
	}

	float const distance = distanceField.Get(tileCoords);
	if (distance != StaticWorldSettings::s_maximumFlowDistance)
	{
		distanceSum += distance * weight;
		totalWeight += weight;
	}
}



//----------------------------------------------------------------------------------------------------------------------
float FlowField::GetInterpDistanceAtWorldPos(Vec2 const& worldPos) const
{
	if (!m_hasGeneratedFlow)
	{
		return 0.f;
	}

	Vec2 relativeLocation = worldPos - Vec2(StaticWorldSettings::s_worldOffsetX, StaticWorldSettings::s_worldOffsetY);
	Vec2 globalGridLocation = relativeLocation * StaticWorldSettings::s_oneOverTileWidth;
	IntVec2 centerTileCoords = IntVec2(globalGridLocation.GetFloor());
	if (!m_distanceField.IsValidCoords(centerTileCoords))
	{
		return 0.f;
	}

	Vec2 tileDims = Vec2(StaticWorldSettings::s_tileWidth, StaticWorldSettings::s_tileWidth);
	AABB2 tileBounds;
	tileBounds.mins = Vec2(centerTileCoords) * StaticWorldSettings::s_tileWidth;
	tileBounds.maxs = tileBounds.mins + tileDims;

	Vec2 pivotPt = tileBounds.GetCenter();
	int quadrantX = globalGridLocation.x > pivotPt.x ? 0 : -1;
	int quadrantY = globalGridLocation.y > pivotPt.y ? 0 : -1;
	IntVec2 botLeftTileCoords = centerTileCoords + IntVec2(quadrantX, quadrantY);

	Vec2 botLeftTileCenter = Vec2(botLeftTileCoords) + Vec2(0.5f, 0.5f);
	float tx = MathUtils::Clamp01F(globalGridLocation.x - botLeftTileCenter.x);
	float ty = MathUtils::Clamp01F(globalGridLocation.y - botLeftTileCenter.y);

	float totalWeight = 0.f;
	float distanceSum = 0.f;
	AddWeightedDistance(m_distanceField, botLeftTileCoords, (1.f - tx) * (1.f - ty), distanceSum, totalWeight);
	AddWeightedDistance(m_distanceField, botLeftTileCoords + IntVec2(1, 0), tx * (1.f - ty), distanceSum, totalWeight);
	AddWeightedDistance(m_distanceField, botLeftTileCoords + IntVec2(0, 1), (1.f - tx) * ty, distanceSum, totalWeight);
	AddWeightedDistance(m_distanceField, botLeftTileCoords + IntVec2(1, 1), tx * ty, distanceSum, totalWeight);

	if (totalWeight > 0.f)
	{
		return distanceSum / totalWeight;
	}
	return m_distanceField.Get(centerTileCoords);
}