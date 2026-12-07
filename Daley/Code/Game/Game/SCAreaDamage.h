// Bradley Christensen - 2022-2026
#pragma once
#include "HitPayload.h"
#include <cstdint>
#include <vector>



class SCWorld;
struct Vec2;



//----------------------------------------------------------------------------------------------------------------------
// Area damage for one tile, summed over every area hit that overlapped it this frame
//
struct AreaTileDamage
{
	// Payloads can't all be summed together: "multiply by max health" and "ignore resistances" change how the target
	// applies them. So there's one total per combination of those two flags.
	static constexpr int NUM_SLOTS = 4;
	static int GetSlot(HitPayload const& payload) { return (payload.GetMultiplyByMaxHealth() ? 1 : 0) | (payload.GetIgnoreResistances() ? 2 : 0); }

	int			m_tileIndex = -1;
	uint8_t		m_usedSlots = 0;
	HitPayload	m_payloads[NUM_SLOTS];
};



//----------------------------------------------------------------------------------------------------------------------
// SCAreaDamage
//
// Every source of area damage (projectile splash, laser splash, puddles, AoE abilities) adds its payload to each tile
// it overlaps, and SAreaDamage applies each tile's total once to the enemies in it. That's much cheaper than checking
// every enemy near every hit (projectile splash alone was ~97% of SProjectile at high speed with thousands of
// projectiles). Every enemy in an overlapped tile is hit, even if it's just outside the area.
//
// Cleared after each use but keeps its capacity, so it stops allocating once it has grown to fit.
//
class SCAreaDamage
{
public:

	// Adds the payload to every path tile the circle overlaps
	void AddCircle(SCWorld const& world, Vec2 const& pos, float radius, HitPayload const& payload);

	// Adds the payload to each of the given tiles, eg. an ability's cached tiles in range
	void AddTiles(SCWorld const& world, std::vector<int> const& tileIndices, HitPayload const& payload);

	void AddTile(int tileIndex, int numTiles, HitPayload const& payload);
	void Clear();

public:

	std::vector<AreaTileDamage>		m_tileDamage;				// One entry per tile hit this frame
	std::vector<int>				m_tileDamageIndexByTile;	// Tile index -> index into m_tileDamage, or -1
};
