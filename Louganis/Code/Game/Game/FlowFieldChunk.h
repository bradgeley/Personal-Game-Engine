// Bradley Christensen - 2022-2025
#pragma once
#include "Engine/DataStructures/BitArray.h"
#include "Engine/Math/AABB2.h"
#include "Engine/Math/FastGrid.h"
#include "WorldSettings.h"



class Chunk;
class SCWorld;
struct NamedProperties;



//----------------------------------------------------------------------------------------------------------------------
class FlowFieldChunk
{
public:

	explicit FlowFieldChunk(Chunk* chunk, SCWorld const* world);

	void HardReset();
	void SoftReset();

	IntVec2 GetChunkCoords() const;
	void SetDistanceFieldAt(IntVec2 const& localTileCoords, float distance);
	void GenerateCostField();
	void ResetConsideredCells();

	Chunk* GetChunk() const;
	AABB2 const& GetChunkBounds() const;
	bool IsTileSolid(IntVec2 const& localTileCoords) const;

protected:

	SCWorld const* m_world = nullptr;
	Chunk* m_chunk = nullptr;
	IntVec2 m_chunkCoords;
	AABB2 m_chunkBounds;

public:

	FastGrid<uint8_t, StaticWorldSettings::s_worldChunkSizePowerOfTwo> m_costField;
	FastGrid<float, StaticWorldSettings::s_worldChunkSizePowerOfTwo> m_distanceField;
	FastGrid<Vec2, StaticWorldSettings::s_worldChunkSizePowerOfTwo> m_gradient;
	BitArray<StaticWorldSettings::s_numTilesInChunk> m_consideredCells;
};