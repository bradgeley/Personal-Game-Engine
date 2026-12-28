// Bradley Christensen - 2022-2026
#include "SCAreaDamage.h"
#include "SCWorld.h"



//----------------------------------------------------------------------------------------------------------------------
void SCAreaDamage::AddCircle(SCWorld const& world, Vec2 const& pos, float radius, HitPayload const& payload)
{
	if (!payload.HasValue())
	{
		return;
	}

	int numTiles = world.m_tiles.Count();
	world.ForEachPathTileOverlappingCircle(pos, radius, [&](IntVec2 const& worldCoords)
	{
		AddTile(world.m_tiles.GetIndexForCoords(worldCoords), numTiles, payload);
		return true;
	});
}



//----------------------------------------------------------------------------------------------------------------------
void SCAreaDamage::AddTiles(SCWorld const& world, std::vector<int> const& tileIndices, HitPayload const& payload)
{
	if (!payload.HasValue())
	{
		return;
	}

	int numTiles = world.m_tiles.Count();
	for (int tileIndex : tileIndices)
	{
		AddTile(tileIndex, numTiles, payload);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SCAreaDamage::AddTile(int tileIndex, int numTiles, HitPayload const& payload)
{
	if (static_cast<int>(m_tileDamageIndexByTile.size()) != numTiles)
	{
		// The world changed size, so any damage already gathered points at the wrong tiles
		m_tileDamage.clear();
		m_tileDamageIndexByTile.assign(numTiles, -1);
	}

	int& tileDamageIndex = m_tileDamageIndexByTile[tileIndex];
	if (tileDamageIndex == -1)
	{
		tileDamageIndex = static_cast<int>(m_tileDamage.size());
		AreaTileDamage& newTileDamage = m_tileDamage.emplace_back();
		newTileDamage.m_tileIndex = tileIndex;
	}

	AreaTileDamage& tileDamage = m_tileDamage[tileDamageIndex];
	int slot = AreaTileDamage::GetSlot(payload);
	HitPayload& total = tileDamage.m_payloads[slot];
	if ((tileDamage.m_usedSlots & (1 << slot)) == 0)
	{
		tileDamage.m_usedSlots |= static_cast<uint8_t>(1 << slot);
		total = HitPayload();
		total.SetMultiplyByMaxHealth(payload.GetMultiplyByMaxHealth());
		total.SetIgnoreResistances(payload.GetIgnoreResistances());
	}

	total.m_physical		+= payload.m_physical;
	total.m_burn			+= payload.m_burn;
	total.m_poison			+= payload.m_poison;
	total.m_vulnerability	+= payload.m_vulnerability;
	total.m_slowDuration	+= payload.m_slowDuration;
	total.m_hasteDuration	+= payload.m_hasteDuration;
}



//----------------------------------------------------------------------------------------------------------------------
void SCAreaDamage::Clear()
{
	for (AreaTileDamage const& tileDamage : m_tileDamage)
	{
		m_tileDamageIndexByTile[tileDamage.m_tileIndex] = -1;
	}
	m_tileDamage.clear();
}
