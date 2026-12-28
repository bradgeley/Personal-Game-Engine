// Bradley Christensen - 2022-2026
#include "MapGeneratorComponent.h"
#include "BiomeDef.h"
#include "EntityDef.h"
#include "MapGenerator.h"
#include "MapGeneratorComponentDef.h"
#include "SCWorld.h"
#include "SInput.h" // todo: Weird include for function, move it later
#include "TileDef.h"
#include "TileSelectorComponent.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Debug/DevConsoleUtils.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/Math/Noise.h"
#include "Engine/Math/RandomNumberGenerator.h"
#include "Engine/Performance/ScopedTimer.h"
#include <climits>
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
static TagQuery MakeNotCastleTagQuery()
{
	TagQuery query;
	query.m_doesNotHaveAnyTags |= static_cast<uint8_t>(TileTag::IsCastle);
	return query;
}



//----------------------------------------------------------------------------------------------------------------------
static TagQuery const s_notCastleTagQuery = MakeNotCastleTagQuery(); // Generated entities stay off castle tiles



//----------------------------------------------------------------------------------------------------------------------
MapGeneratorComponent::MapGeneratorComponent(MapGeneratorComponentDef const& def) : m_def(&def)
{
}



//----------------------------------------------------------------------------------------------------------------------
int MapGeneratorComponent::GetRunOrder() const
{
	return m_def->m_runOrder;
}



//----------------------------------------------------------------------------------------------------------------------
TileGeneratorComponent::TileGeneratorComponent(TileGeneratorComponentDef const& def) : MapGeneratorComponent(def)
{
}



//----------------------------------------------------------------------------------------------------------------------
TileGeneratorComponentDef const& TileGeneratorComponent::GetDef() const
{
	return *static_cast<TileGeneratorComponentDef const*>(m_def);
}



//----------------------------------------------------------------------------------------------------------------------
bool TileGeneratorComponent::Generate(MapGenerator& generator, SCWorld& world)
{
	ScopedTimer timer("TileGeneratorComponent::Generate");

	TileGeneratorComponentDef const& def = GetDef();

	TileDef const* tileDef = TileDef::GetTileDef(def.m_tileName);
	if (!tileDef)
	{
		ERROR_AND_DIE(StringUtils::StringF("TileDef not found for tile: %s", def.m_tileName.ToCStr()));
	}

	Tile defaultTile = tileDef->GetDefaultTile(def.m_tileName);

	TileSelectorComponent* selector = generator.GetTileSelectorComponentByName(def.m_tileSelectorName);
	if (!selector)
	{
		ERROR_AND_DIE(StringUtils::StringF("TileSelectorComponent not found: %s", def.m_tileSelectorName.ToCStr()));
	}

	selector->ForEachSelectedTile(generator, world, [&](IntVec2 const& tileCoords)
	{
		world.SetTile(tileCoords, defaultTile);
		return true; // Continue iterating
	});

	return true;
}



//----------------------------------------------------------------------------------------------------------------------
EntityGeneratorComponent::EntityGeneratorComponent(EntityGeneratorComponentDef const& def) : MapGeneratorComponent(def)
{
}



//----------------------------------------------------------------------------------------------------------------------
EntityGeneratorComponentDef const& EntityGeneratorComponent::GetDef() const
{
	return *static_cast<EntityGeneratorComponentDef const*>(m_def);
}



//----------------------------------------------------------------------------------------------------------------------
bool EntityGeneratorComponent::Generate(MapGenerator& generator, SCWorld& world)
{
	ScopedTimer timer("EntityGeneratorComponent::Generate");

	EntityGeneratorComponentDef const& def = GetDef();

	EntityDef const* entityDef = EntityDef::GetEntityDef(def.m_entityName);
	if (!entityDef)
	{
		ERROR_AND_DIE(StringUtils::StringF("EntityDef not found for entity: %s", def.m_entityName.ToCStr()));
	}

	TileSelectorComponent* selector = generator.GetTileSelectorComponentByName(def.m_tileSelectorName);
	if (!selector)
	{
		ERROR_AND_DIE(StringUtils::StringF("TileSelectorComponent not found: %s", def.m_tileSelectorName.ToCStr()));
	}


	selector->ForEachSelectedTile(generator, world, [&](IntVec2 const& tileCoords)
	{
		TowerPlacementRequest placementInfo = SInput::MakeTowerPlacementRequest(def.m_entityName, Name::Invalid, world.GetTileCenter(tileCoords), world, true);
		if (!world.DoTilesInRegionMatchQuery(placementInfo.m_botLeftTileCoords, placementInfo.m_topRightTileCoords, s_notCastleTagQuery))
		{
			return true; // The whole footprint, so a 2x2 tree can't hang over a castle tile either
		}

		world.m_generatedTowers.push_back(placementInfo);
		return true; // Continue iterating
	});

	return true;
}



//----------------------------------------------------------------------------------------------------------------------
DiscGoalGeneratorComponent::DiscGoalGeneratorComponent(DiscGoalGeneratorComponentDef const& def) : MapGeneratorComponent(def)
{
}



//----------------------------------------------------------------------------------------------------------------------
DiscGoalGeneratorComponentDef const& DiscGoalGeneratorComponent::GetDef() const
{
	return *static_cast<DiscGoalGeneratorComponentDef const*>(m_def);
}



//----------------------------------------------------------------------------------------------------------------------
bool DiscGoalGeneratorComponent::Generate(MapGenerator& generator, SCWorld& world)
{
	ScopedTimer timer("DiscGoalGeneratorComponent::Generate");

	DiscGoalGeneratorComponentDef const& def = GetDef();

	float goalCenterX = StaticWorldSettings::s_visibleWorldMinsX + (StaticWorldSettings::s_visibleWorldWidth * def.m_alignment.x);
	float goalCenterY = StaticWorldSettings::s_visibleWorldMinsY + (StaticWorldSettings::s_visibleWorldHeight * def.m_alignment.y);

	float goalRadius = def.m_radius;
	goalRadius *= 0.99f;

	Vec2 goalCenter = Vec2(goalCenterX, goalCenterY);

	BiomeDef const* biomeDef = generator.GetBiomeDef();
	Name tileName = biomeDef->m_goalTile;

	// Set goal tiles after path tiles, so they take precedence if they overlap
	Tile goalTile = TileDef::GetDefaultTile(tileName);
	goalTile.SetIsGoal(true);
	goalTile.SetIsPath(true);

	world.ForEachPlayableTileOverlappingCircle(goalCenter, goalRadius, [&world, &goalTile](IntVec2 const& tileCoords)
	{
		world.SetTile(tileCoords, goalTile);
		return true;
	});

	return true;
}



//----------------------------------------------------------------------------------------------------------------------
RectGoalGeneratorComponent::RectGoalGeneratorComponent(RectGoalGeneratorComponentDef const& def) : MapGeneratorComponent(def)
{
}



//----------------------------------------------------------------------------------------------------------------------
RectGoalGeneratorComponentDef const& RectGoalGeneratorComponent::GetDef() const
{
	return *static_cast<RectGoalGeneratorComponentDef const*>(m_def);
}



//----------------------------------------------------------------------------------------------------------------------
bool RectGoalGeneratorComponent::Generate(MapGenerator& generator, SCWorld& world)
{
	ScopedTimer timer("RectGoalGeneratorComponent::Generate");

	RectGoalGeneratorComponentDef const& def = GetDef();

	float goalCenterX = StaticWorldSettings::s_visibleWorldMinsX + (StaticWorldSettings::s_visibleWorldWidth * def.m_alignment.x);
	float goalCenterY = StaticWorldSettings::s_visibleWorldMinsY + (StaticWorldSettings::s_visibleWorldHeight * def.m_alignment.y);

	Vec2 goalCenter = Vec2(goalCenterX, goalCenterY);
	AABB2 goalBounds = AABB2(goalCenter, static_cast<float>(def.m_dims.x) * 0.5f, static_cast<float>(def.m_dims.y) * 0.5f);
	goalBounds.Squeeze(0.01f); // Make sure we don't count tiles past the end of the AABB if it lines up perfectly with tile edges

	BiomeDef const* biomeDef = generator.GetBiomeDef();
	Name tileName = biomeDef->m_goalTile;

	// Set goal tiles after path tiles, so they take precedence if they overlap
	Tile goalTile = TileDef::GetDefaultTile(tileName);
	goalTile.SetIsGoal(true);
	goalTile.SetIsPath(true);

	world.ForEachPlayableTileOverlappingAABB(goalBounds, [&world, &goalTile](IntVec2 const& tileCoords)
	{
		world.SetTile(tileCoords, goalTile);
		return true;
	});

	return true;
}



//----------------------------------------------------------------------------------------------------------------------
// Castle generation
//
// A castle is just two lists of rects:
//   1. Base: one big rect centered on the goal. If earlier castles are there, it grows to wrap them.
//   2. Offshoots: a few small rects stuck onto the sides of the base (never onto each other)
//   3. Bastions: 2x2 pockets just off the base's corners, each walled in on its own
// The base and offshoots make up the courtyard. Every tile that touches the castle but isn't part of it gets a wall,
// except path and goal tiles.
//----------------------------------------------------------------------------------------------------------------------
struct CastleRect
{
	IntVec2 m_mins; // Inclusive
	IntVec2 m_maxs; // Inclusive
};



//----------------------------------------------------------------------------------------------------------------------
struct CastleShape
{
	std::vector<CastleRect> m_courtyard; // The base, then the offshoots
	std::vector<CastleRect> m_bastions;	 // The 2x2 pockets
};



//----------------------------------------------------------------------------------------------------------------------
static int const s_castleOffshootGap = 2;			// Offshoots stay this far apart, so walls never fill a thin slit between two of them
static int const s_castleOffshootAttempts = 20;		// Random tries per offshoot before giving up on it
static int const s_castleMinWallPieceSize = 3;		// Wall pieces smaller than this (left where a path clips a corner) are dropped

// Base corners, each with the diagonal pointing away from the base: bottom left, bottom right, top left, top right
static int const s_castleNumCorners = 4;
static IntVec2 const s_castleCornerDirs[s_castleNumCorners] = { IntVec2(-1, -1), IntVec2(1, -1), IntVec2(-1, 1), IntVec2(1, 1) };



//----------------------------------------------------------------------------------------------------------------------
static bool IsInWorldGrid(IntVec2 const& tileCoords)
{
	return tileCoords.x >= 0 && tileCoords.x < StaticWorldSettings::s_numTilesInRow && tileCoords.y >= 0 && tileCoords.y < StaticWorldSettings::s_numTilesInRow;
}



//----------------------------------------------------------------------------------------------------------------------
static int GetCastleTileIndex(IntVec2 const& tileCoords)
{
	return tileCoords.y * StaticWorldSettings::s_numTilesInRow + tileCoords.x;
}



//----------------------------------------------------------------------------------------------------------------------
static bool IsInRect(CastleRect const& rect, IntVec2 const& tileCoords)
{
	return tileCoords.x >= rect.m_mins.x && tileCoords.x <= rect.m_maxs.x && tileCoords.y >= rect.m_mins.y && tileCoords.y <= rect.m_maxs.y;
}



//----------------------------------------------------------------------------------------------------------------------
static bool IsRectInside(CastleRect const& inner, CastleRect const& outer)
{
	return IsInRect(outer, inner.m_mins) && IsInRect(outer, inner.m_maxs);
}



//----------------------------------------------------------------------------------------------------------------------
static bool DoRectsOverlap(CastleRect const& a, CastleRect const& b)
{
	return a.m_mins.x <= b.m_maxs.x && b.m_mins.x <= a.m_maxs.x && a.m_mins.y <= b.m_maxs.y && b.m_mins.y <= a.m_maxs.y;
}



//----------------------------------------------------------------------------------------------------------------------
static CastleRect GrowRect(CastleRect const& rect, int amount)
{
	return CastleRect{ rect.m_mins - IntVec2(amount, amount), rect.m_maxs + IntVec2(amount, amount) };
}



//----------------------------------------------------------------------------------------------------------------------
static bool IsInAnyRect(std::vector<CastleRect> const& rects, IntVec2 const& tileCoords)
{
	for (CastleRect const& rect : rects)
	{
		if (IsInRect(rect, tileCoords))
		{
			return true;
		}
	}
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
static bool IsInsideCastle(CastleShape const& castle, IntVec2 const& tileCoords)
{
	return IsInAnyRect(castle.m_courtyard, tileCoords) || IsInAnyRect(castle.m_bastions, tileCoords);
}



//----------------------------------------------------------------------------------------------------------------------
// Step 1: the base. It has to cover the goal (and any earlier castle) plus goalPadding, and is otherwise a random size
// between baseMinDims and baseMaxDims, centered on what it covers. Returns false if there's no goal to build around.
static bool MakeCastleBase(SCWorld const& world, CastleGeneratorComponentDef const& def, RandomNumberGenerator& rng, CastleRect const& bounds, CastleRect& out_base)
{
	CastleRect mustCover = CastleRect{ IntVec2(INT_MAX, INT_MAX), IntVec2(INT_MIN, INT_MIN) };
	for (int y = StaticWorldSettings::s_visibleWorldBeginIndexY; y <= StaticWorldSettings::s_visibleWorldEndIndexY; ++y)
	{
		for (int x = StaticWorldSettings::s_visibleWorldBeginIndexX; x <= StaticWorldSettings::s_visibleWorldEndIndexX; ++x)
		{
			IntVec2 tileCoords = IntVec2(x, y);
			if (world.IsTileInGoal(tileCoords) || world.m_tiles.Get(tileCoords).IsCastle())
			{
				mustCover.m_mins = IntVec2(MathUtils::Min(mustCover.m_mins.x, x), MathUtils::Min(mustCover.m_mins.y, y));
				mustCover.m_maxs = IntVec2(MathUtils::Max(mustCover.m_maxs.x, x), MathUtils::Max(mustCover.m_maxs.y, y));
			}
		}
	}
	if (mustCover.m_mins.x > mustCover.m_maxs.x)
	{
		return false;
	}
	mustCover = GrowRect(mustCover, def.m_goalPadding);

	int width = rng.GetRandomIntInRange(def.m_baseMinDims.x, def.m_baseMaxDims.x);
	int height = rng.GetRandomIntInRange(def.m_baseMinDims.y, def.m_baseMaxDims.y);
	width = MathUtils::Max(width, mustCover.m_maxs.x - mustCover.m_mins.x + 1);
	height = MathUtils::Max(height, mustCover.m_maxs.y - mustCover.m_mins.y + 1);

	IntVec2 center = (mustCover.m_mins + mustCover.m_maxs) / 2;
	out_base.m_mins = center - IntVec2(width / 2, height / 2);
	out_base.m_maxs = out_base.m_mins + IntVec2(width - 1, height - 1);

	// Keep it on screen, with room for walls and bastions
	out_base.m_mins = IntVec2(MathUtils::Max(out_base.m_mins.x, bounds.m_mins.x), MathUtils::Max(out_base.m_mins.y, bounds.m_mins.y));
	out_base.m_maxs = IntVec2(MathUtils::Min(out_base.m_maxs.x, bounds.m_maxs.x), MathUtils::Min(out_base.m_maxs.y, bounds.m_maxs.y));
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
// Step 2: one offshoot, on a random side of the base at a random spot along it. Rejected (returns false) if it would
// go off screen or come within s_castleOffshootGap of another offshoot.
static bool TryAddCastleOffshoot(CastleGeneratorComponentDef const& def, RandomNumberGenerator& rng, CastleRect const& base, CastleRect const& bounds, std::vector<CastleRect>& offshoots)
{
	int side = rng.GetRandomIntInRange(0, 3); // 0 left, 1 right, 2 bottom, 3 top
	int depth = rng.GetRandomIntInRange(def.m_offshootDepthRange.x, def.m_offshootDepthRange.y);
	int width = rng.GetRandomIntInRange(def.m_offshootWidthRange.x, def.m_offshootWidthRange.y);

	bool isOnLeftOrRight = side == 0 || side == 1;
	int sideMin = isOnLeftOrRight ? base.m_mins.y : base.m_mins.x;
	int sideMax = isOnLeftOrRight ? base.m_maxs.y : base.m_maxs.x;
	width = MathUtils::Min(width, sideMax - sideMin + 1);
	int start = rng.GetRandomIntInRange(sideMin, sideMax - width + 1);

	CastleRect offshoot;
	if (side == 0)
	{
		offshoot = CastleRect{ IntVec2(base.m_mins.x - depth, start), IntVec2(base.m_mins.x - 1, start + width - 1) };
	}
	else if (side == 1)
	{
		offshoot = CastleRect{ IntVec2(base.m_maxs.x + 1, start), IntVec2(base.m_maxs.x + depth, start + width - 1) };
	}
	else if (side == 2)
	{
		offshoot = CastleRect{ IntVec2(start, base.m_mins.y - depth), IntVec2(start + width - 1, base.m_mins.y - 1) };
	}
	else
	{
		offshoot = CastleRect{ IntVec2(start, base.m_maxs.y + 1), IntVec2(start + width - 1, base.m_maxs.y + depth) };
	}

	if (!IsRectInside(offshoot, bounds))
	{
		return false;
	}
	for (CastleRect const& other : offshoots)
	{
		if (DoRectsOverlap(GrowRect(offshoot, s_castleOffshootGap), other))
		{
			return false;
		}
	}
	offshoots.push_back(offshoot);
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
// Step 3: a bastion pocket sits diagonally off a base corner, so it only touches the castle at that corner and gets
// walled in on its own. Its 4x4 footprint (the pocket plus its ring of wall) has to be on screen, clear of the rest of
// the castle, and off the path and goal, so the pocket is always a buildable 2x2.
static bool TryMakeCastleBastion(SCWorld const& world, CastleShape const& castle, IntVec2 const& corner, IntVec2 const& dir, CastleRect& out_pocket)
{
	IntVec2 pocketNear = corner + dir;
	IntVec2 pocketFar = corner + dir * 2;
	out_pocket.m_mins = IntVec2(MathUtils::Min(pocketNear.x, pocketFar.x), MathUtils::Min(pocketNear.y, pocketFar.y));
	out_pocket.m_maxs = IntVec2(MathUtils::Max(pocketNear.x, pocketFar.x), MathUtils::Max(pocketNear.y, pocketFar.y));

	CastleRect footprint = GrowRect(out_pocket, 1);
	for (int y = footprint.m_mins.y; y <= footprint.m_maxs.y; ++y)
	{
		for (int x = footprint.m_mins.x; x <= footprint.m_maxs.x; ++x)
		{
			IntVec2 tileCoords = IntVec2(x, y);
			if (tileCoords == corner)
			{
				continue; // The base's own corner tile
			}
			if (!world.IsTileVisible(tileCoords) || IsInsideCastle(castle, tileCoords))
			{
				return false;
			}
			if (world.IsTileOnPath(tileCoords) || world.IsTileInGoal(tileCoords))
			{
				return false;
			}
		}
	}
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
// Tries the base's corners in a random order until numBastions pockets are placed, or the corners run out
static void AddCastleBastions(SCWorld const& world, RandomNumberGenerator& rng, int numBastions, CastleShape& castle)
{
	CastleRect const& base = castle.m_courtyard[0];
	IntVec2 corners[s_castleNumCorners] = { base.m_mins, IntVec2(base.m_maxs.x, base.m_mins.y), IntVec2(base.m_mins.x, base.m_maxs.y), base.m_maxs };
	int order[s_castleNumCorners] = { 0, 1, 2, 3 };
	for (int i = s_castleNumCorners - 1; i > 0; --i)
	{
		int swapWith = rng.GetRandomIntInRange(0, i);
		int temp = order[i];
		order[i] = order[swapWith];
		order[swapWith] = temp;
	}

	int numPlaced = 0;
	for (int i = 0; i < s_castleNumCorners && numPlaced < numBastions; ++i)
	{
		int corner = order[i];
		CastleRect pocket;
		if (TryMakeCastleBastion(world, castle, corners[corner], s_castleCornerDirs[corner], pocket))
		{
			castle.m_bastions.push_back(pocket);
			numPlaced++;
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
static bool IsCastleOutlineTile(CastleShape const& castle, IntVec2 const& tileCoords)
{
	if (IsInsideCastle(castle, tileCoords))
	{
		return false;
	}
	for (int dy = -1; dy <= 1; ++dy)
	{
		for (int dx = -1; dx <= 1; ++dx)
		{
			if (IsInsideCastle(castle, tileCoords + IntVec2(dx, dy)))
			{
				return true;
			}
		}
	}
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
// Collects the wall tiles connected to firstIndex (8-way), and marks them visited
static void GetCastleWallPiece(std::vector<uint8_t> const& isWallTile, int firstIndex, std::vector<uint8_t>& visited, std::vector<IntVec2>& openList, std::vector<IntVec2>& out_piece)
{
	out_piece.clear();
	visited[firstIndex] = 1;
	openList.push_back(IntVec2(firstIndex % StaticWorldSettings::s_numTilesInRow, firstIndex / StaticWorldSettings::s_numTilesInRow));
	while (!openList.empty())
	{
		IntVec2 tile = openList.back();
		openList.pop_back();
		out_piece.push_back(tile);

		for (int dy = -1; dy <= 1; ++dy)
		{
			for (int dx = -1; dx <= 1; ++dx)
			{
				IntVec2 neighbor = tile + IntVec2(dx, dy);
				if (!IsInWorldGrid(neighbor))
				{
					continue;
				}
				int neighborIndex = GetCastleTileIndex(neighbor);
				if (isWallTile[neighborIndex] == 0 || visited[neighborIndex] != 0)
				{
					continue;
				}
				visited[neighborIndex] = 1;
				openList.push_back(neighbor);
			}
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Collects the wall tiles in pieces (8-way connected) of at least s_castleMinWallPieceSize, so a path clipping the
// outline doesn't leave 1 or 2 stray walls behind
static void GetCastleWallsWithoutStubs(std::vector<uint8_t> const& isWallTile, std::vector<IntVec2>& out_walls)
{
	std::vector<uint8_t> visited(isWallTile.size(), 0);
	std::vector<IntVec2> openList;
	std::vector<IntVec2> piece;
	for (int index = 0; index < static_cast<int>(isWallTile.size()); ++index)
	{
		if (isWallTile[index] == 0 || visited[index] != 0)
		{
			continue;
		}

		GetCastleWallPiece(isWallTile, index, visited, openList, piece);
		if (static_cast<int>(piece.size()) >= s_castleMinWallPieceSize)
		{
			out_walls.insert(out_walls.end(), piece.begin(), piece.end());
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Tags the tile as castle, so later generators leave it alone. Stone and other tower-blocking ground becomes plain
// ground first, so walls have no gaps and the bastion pockets can always be built on.
static void MarkCastleTile(SCWorld& world, IntVec2 const& tileCoords, Tile const& groundTile)
{
	Tile tile = world.m_tiles.Get(tileCoords);
	bool isPathOrGoal = tile.IsPath() || tile.IsGoal();
	if (!isPathOrGoal && (tile.IsSolid() || tile.BlocksTowers()))
	{
		tile = groundTile;
	}
	tile.SetIsCastle(true);
	world.SetTile(tileCoords, tile);
}



//----------------------------------------------------------------------------------------------------------------------
// Turns a courtyard tile into a path tile (tagged castle). Tiles of an earlier castle are left as they are, so an outer
// castle doesn't pave over the inner castle's walls and bastion pockets.
static void MarkCastleCourtyardPathTile(SCWorld& world, IntVec2 const& tileCoords, Tile const& pathTile)
{
	Tile const& tile = world.m_tiles.Get(tileCoords);
	if (tile.IsCastle() || tile.IsGoal())
	{
		return;
	}
	world.SetTile(tileCoords, pathTile);
}



//----------------------------------------------------------------------------------------------------------------------
// Step 4: tags every castle tile, and queues a wall on every tile touching the castle, except path and goal tiles.
// With courtyardIsPath, the courtyard becomes path tiles. Bastion pockets stay ground, so towers can go in them.
static void BuildCastleWalls(SCWorld& world, CastleGeneratorComponentDef const& def, bool courtyardIsPath, Tile const& groundTile, Tile const& pathTile, CastleShape const& castle)
{
	std::vector<uint8_t> isWallTile(StaticWorldSettings::s_numTilesInWorld, 0);
	for (int y = StaticWorldSettings::s_visibleWorldBeginIndexY; y <= StaticWorldSettings::s_visibleWorldEndIndexY; ++y)
	{
		for (int x = StaticWorldSettings::s_visibleWorldBeginIndexX; x <= StaticWorldSettings::s_visibleWorldEndIndexX; ++x)
		{
			IntVec2 tileCoords = IntVec2(x, y);
			if (courtyardIsPath && IsInAnyRect(castle.m_courtyard, tileCoords))
			{
				MarkCastleCourtyardPathTile(world, tileCoords, pathTile);
				MarkCastleTile(world, tileCoords, groundTile);
				continue;
			}
			if (IsInsideCastle(castle, tileCoords))
			{
				MarkCastleTile(world, tileCoords, groundTile);
				continue;
			}
			if (!IsCastleOutlineTile(castle, tileCoords))
			{
				continue;
			}
			if (world.IsTileOnPath(tileCoords) || world.IsTileInGoal(tileCoords))
			{
				continue; // Where the path cuts through
			}
			isWallTile[GetCastleTileIndex(tileCoords)] = 1;
		}
	}

	std::vector<IntVec2> walls;
	GetCastleWallsWithoutStubs(isWallTile, walls);
	for (IntVec2 const& tileCoords : walls)
	{
		MarkCastleTile(world, tileCoords, groundTile);
		TowerPlacementRequest wallRequest = SInput::MakeTowerPlacementRequest(def.m_wallEntity, Name::Invalid, world.GetTileCenter(tileCoords), world, true);
		world.m_generatedTowers.push_back(wallRequest);
	}
}



//----------------------------------------------------------------------------------------------------------------------
CastleGeneratorComponent::CastleGeneratorComponent(CastleGeneratorComponentDef const& def) : MapGeneratorComponent(def)
{
}



//----------------------------------------------------------------------------------------------------------------------
CastleGeneratorComponentDef const& CastleGeneratorComponent::GetDef() const
{
	return *static_cast<CastleGeneratorComponentDef const*>(m_def);
}



//----------------------------------------------------------------------------------------------------------------------
bool CastleGeneratorComponent::Generate(MapGenerator& generator, SCWorld& world)
{
	ScopedTimer timer("CastleGeneratorComponent::Generate");

	CastleGeneratorComponentDef const& def = GetDef();

	EntityDef const* wallDef = EntityDef::GetEntityDef(def.m_wallEntity);
	if (!wallDef)
	{
		ERROR_AND_DIE(StringUtils::StringF("EntityDef not found for castle wall: %s", def.m_wallEntity.ToCStr()));
	}

	RandomNumberGenerator rng(static_cast<size_t>(generator.GetSeed()) + def.m_seedOffset);

	// Everything but the bastions stays edgeMargin tiles inside the visible world
	CastleRect bounds;
	bounds.m_mins = IntVec2(StaticWorldSettings::s_visibleWorldBeginIndexX + def.m_edgeMargin, StaticWorldSettings::s_visibleWorldBeginIndexY + def.m_edgeMargin);
	bounds.m_maxs = IntVec2(StaticWorldSettings::s_visibleWorldEndIndexX - def.m_edgeMargin, StaticWorldSettings::s_visibleWorldEndIndexY - def.m_edgeMargin);

	// 1. Base
	CastleRect base;
	if (!MakeCastleBase(world, def, rng, bounds, base))
	{
		DevConsoleUtils::LogError("CastleGeneratorComponent::Generate - No goal tiles to build a castle around. Does a goal generator run first?");
		return false;
	}
	CastleShape castle;
	castle.m_courtyard.push_back(base);

	// 2. Offshoots
	std::vector<CastleRect> offshoots;
	int numOffshoots = rng.GetRandomIntInRange(def.m_offshootCountRange.x, def.m_offshootCountRange.y);
	for (int i = 0; i < numOffshoots; ++i)
	{
		for (int attempt = 0; attempt < s_castleOffshootAttempts; ++attempt)
		{
			if (TryAddCastleOffshoot(def, rng, base, bounds, offshoots))
			{
				break;
			}
		}
	}
	castle.m_courtyard.insert(castle.m_courtyard.end(), offshoots.begin(), offshoots.end());

	// 3. Bastions
	AddCastleBastions(world, rng, def.m_numBastions, castle);

	// 4. Walls
	BiomeDef const* biomeDef = generator.GetBiomeDef();
	Tile groundTile = TileDef::GetDefaultTile(biomeDef->m_baseTile);
	Tile pathTile = TileDef::GetDefaultTile(biomeDef->m_pathTile);
	pathTile.SetIsPath(true);
	bool courtyardIsPath = def.m_courtyardIsPath && biomeDef->m_castleCourtyardIsPath;
	BuildCastleWalls(world, def, courtyardIsPath, groundTile, pathTile, castle);

	return true;
}



//----------------------------------------------------------------------------------------------------------------------
// Path bastions
//----------------------------------------------------------------------------------------------------------------------
static int const s_pathBastionSize = 4; // 2x2 pocket plus a ring of wall



//----------------------------------------------------------------------------------------------------------------------
// Which side of a path bastion the path runs along. Picks rotate through these, so they don't all end up on one side.
enum class PathBastionSide : int
{
	PathOnLeft = 0,
	PathOnRight,
	PathBelow,
	PathAbove,
	Count
};



//----------------------------------------------------------------------------------------------------------------------
// Returns the side of the footprint whose edge is a path tile, or -1 if none
static int GetPathBastionEdgeSide(int x, int y)
{
	bool isLeftOrRight = x == -1 || x == s_pathBastionSize;
	bool isBelowOrAbove = y == -1 || y == s_pathBastionSize;
	if (isLeftOrRight == isBelowOrAbove)
	{
		return -1; // Inside the footprint, or a diagonal corner
	}
	if (isLeftOrRight)
	{
		return x == -1 ? static_cast<int>(PathBastionSide::PathOnLeft) : static_cast<int>(PathBastionSide::PathOnRight);
	}
	return y == -1 ? static_cast<int>(PathBastionSide::PathBelow) : static_cast<int>(PathBastionSide::PathAbove);
}



//----------------------------------------------------------------------------------------------------------------------
// A path bastion's 4x4 footprint (bottom left at botLeft) has to be on screen, off the path and goal, touching the path,
// and clear of castle tiles, with a tile of clearance so it never fuses with a castle wall. out_side is the side
// with the most path along it.
static bool CanPlacePathBastion(SCWorld const& world, IntVec2 const& botLeft, int& out_side)
{
	int numPathTilesPerSide[static_cast<int>(PathBastionSide::Count)] = {};
	for (int y = -1; y <= s_pathBastionSize; ++y)
	{
		for (int x = -1; x <= s_pathBastionSize; ++x)
		{
			IntVec2 tile = botLeft + IntVec2(x, y);
			bool isInFootprint = x >= 0 && x < s_pathBastionSize && y >= 0 && y < s_pathBastionSize;
			if (!world.IsTileVisible(tile) || world.m_tiles.Get(tile).IsCastle())
			{
				return false;
			}
			if (isInFootprint && (world.IsTileOnPath(tile) || world.IsTileInGoal(tile)))
			{
				return false;
			}
			int side = GetPathBastionEdgeSide(x, y);
			if (side >= 0 && world.IsTileOnPath(tile))
			{
				numPathTilesPerSide[side]++;
			}
		}
	}

	out_side = -1;
	int mostPathTiles = 0;
	for (int side = 0; side < static_cast<int>(PathBastionSide::Count); ++side)
	{
		if (numPathTilesPerSide[side] > mostPathTiles)
		{
			mostPathTiles = numPathTilesPerSide[side];
			out_side = side;
		}
	}
	return out_side >= 0;
}



//----------------------------------------------------------------------------------------------------------------------
// The side with the fewest bastions so far that still has candidates, ties broken at random. -1 if none are left.
static int PickPathBastionSide(std::vector<IntVec2> const (&candidatesPerSide)[static_cast<int>(PathBastionSide::Count)], int const (&numPlacedPerSide)[static_cast<int>(PathBastionSide::Count)], RandomNumberGenerator& rng)
{
	int bestSide = -1;
	int numTied = 0;
	for (int side = 0; side < static_cast<int>(PathBastionSide::Count); ++side)
	{
		if (candidatesPerSide[side].empty())
		{
			continue;
		}
		if (bestSide < 0 || numPlacedPerSide[side] < numPlacedPerSide[bestSide])
		{
			bestSide = side;
			numTied = 1;
		}
		else if (numPlacedPerSide[side] == numPlacedPerSide[bestSide])
		{
			numTied++;
			if (rng.GetRandomIntInRange(1, numTied) == 1)
			{
				bestSide = side; // Reservoir pick, so each tied side is equally likely
			}
		}
	}
	return bestSide;
}



//----------------------------------------------------------------------------------------------------------------------
static bool IsFarFromPathBastions(IntVec2 const& botLeft, std::vector<IntVec2> const& placed, int minSpacing)
{
	int minSpacingSq = minSpacing * minSpacing;
	for (IntVec2 const& other : placed)
	{
		IntVec2 delta = botLeft - other;
		if (delta.x * delta.x + delta.y * delta.y < minSpacingSq)
		{
			return false;
		}
	}
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
PathBastionsGeneratorComponent::PathBastionsGeneratorComponent(PathBastionsGeneratorComponentDef const& def) : MapGeneratorComponent(def)
{
}



//----------------------------------------------------------------------------------------------------------------------
PathBastionsGeneratorComponentDef const& PathBastionsGeneratorComponent::GetDef() const
{
	return *static_cast<PathBastionsGeneratorComponentDef const*>(m_def);
}



//----------------------------------------------------------------------------------------------------------------------
bool PathBastionsGeneratorComponent::Generate(MapGenerator& generator, SCWorld& world)
{
	ScopedTimer timer("PathBastionsGeneratorComponent::Generate");

	PathBastionsGeneratorComponentDef const& def = GetDef();

	EntityDef const* wallDef = EntityDef::GetEntityDef(def.m_wallEntity);
	if (!wallDef)
	{
		ERROR_AND_DIE(StringUtils::StringF("EntityDef not found for path bastion wall: %s", def.m_wallEntity.ToCStr()));
	}

	// Grouped by which side the path is on, so picks can rotate through the sides
	std::vector<IntVec2> candidatesPerSide[static_cast<int>(PathBastionSide::Count)];
	int lastX = StaticWorldSettings::s_visibleWorldEndIndexX - s_pathBastionSize + 1;
	int lastY = StaticWorldSettings::s_visibleWorldEndIndexY - s_pathBastionSize + 1;
	for (int y = StaticWorldSettings::s_visibleWorldBeginIndexY; y <= lastY; ++y)
	{
		for (int x = StaticWorldSettings::s_visibleWorldBeginIndexX; x <= lastX; ++x)
		{
			IntVec2 botLeft = IntVec2(x, y);
			int side = -1;
			if (CanPlacePathBastion(world, botLeft, side))
			{
				candidatesPerSide[side].push_back(botLeft);
			}
		}
	}

	// Each pick goes to the side with the fewest so far, so they alternate above/below and left/right of the path
	RandomNumberGenerator rng(static_cast<size_t>(generator.GetSeed()) + def.m_seedOffset);
	int targetCount = rng.GetRandomIntInRange(def.m_countRange.x, def.m_countRange.y);
	int numPlacedPerSide[static_cast<int>(PathBastionSide::Count)] = {};
	std::vector<IntVec2> placed;
	while (static_cast<int>(placed.size()) < targetCount)
	{
		int side = PickPathBastionSide(candidatesPerSide, numPlacedPerSide, rng);
		if (side < 0)
		{
			break; // Out of candidates
		}

		std::vector<IntVec2>& candidates = candidatesPerSide[side];
		int index = rng.GetRandomIntInRange(0, static_cast<int>(candidates.size()) - 1);
		IntVec2 botLeft = candidates[index];
		candidates[index] = candidates.back();
		candidates.pop_back();
		if (IsFarFromPathBastions(botLeft, placed, def.m_minSpacing))
		{
			placed.push_back(botLeft);
			numPlacedPerSide[side]++;
		}
	}

	BiomeDef const* biomeDef = generator.GetBiomeDef();
	Tile groundTile = TileDef::GetDefaultTile(biomeDef->m_baseTile);
	for (IntVec2 const& botLeft : placed)
	{
		for (int y = 0; y < s_pathBastionSize; ++y)
		{
			for (int x = 0; x < s_pathBastionSize; ++x)
			{
				IntVec2 tile = botLeft + IntVec2(x, y);
				MarkCastleTile(world, tile, groundTile);

				bool isPocket = x >= 1 && x <= 2 && y >= 1 && y <= 2;
				if (!isPocket)
				{
					TowerPlacementRequest wallRequest = SInput::MakeTowerPlacementRequest(def.m_wallEntity, Name::Invalid, world.GetTileCenter(tile), world, true);
					world.m_generatedTowers.push_back(wallRequest);
				}
			}
		}
	}

	return true;
}



//----------------------------------------------------------------------------------------------------------------------
PerlinWormPathGeneratorComponent::PerlinWormPathGeneratorComponent(PerlinWormPathGeneratorComponentDef const& def) : MapGeneratorComponent(def)
{
}



//----------------------------------------------------------------------------------------------------------------------
PerlinWormPathGeneratorComponentDef const& PerlinWormPathGeneratorComponent::GetDef() const
{
	return *static_cast<PerlinWormPathGeneratorComponentDef const*>(m_def);
}



//----------------------------------------------------------------------------------------------------------------------
struct PerlinWorm
{
	Vec2 m_pos;
	Vec2 m_dir;
	IntVec2 m_tileCoords;
	float m_grownRadius = 0.f; // Radius gained so far from m_thicknessGrowth. Splits inherit it.
};



//----------------------------------------------------------------------------------------------------------------------
// Once a worm leaves the visible world, it goes straight on until it's out of the whole world
//
static Vec2 GetWormDirOutsideVisibleWorld(IntVec2 const& wormCoords, Vec2 const& wormDir)
{
	Vec2 result = wormDir;
	if (wormCoords.x < StaticWorldSettings::s_visibleWorldBeginIndexX)
	{
		result = Vec2(-1.f, 0.f);
	}
	if (wormCoords.x > StaticWorldSettings::s_visibleWorldEndIndexX)
	{
		result = Vec2(1.f, 0.f);
	}
	if (wormCoords.y < StaticWorldSettings::s_visibleWorldBeginIndexY)
	{
		result = Vec2(0.f, -1.f);
	}
	if (wormCoords.y > StaticWorldSettings::s_visibleWorldEndIndexY)
	{
		result = Vec2(0.f, 1.f);
	}
	return result;
}



//----------------------------------------------------------------------------------------------------------------------
static float GetWormRadius(PerlinWormPathGeneratorComponentDef const& def, PerlinWorm const& worm, float noiseLocation, uint32_t wormSeed)
{
	float radius = def.m_thicknessRange.x;
	float const variance = def.m_thicknessRange.y - def.m_thicknessRange.x;
	float const radiusNoise = Noise::GetPerlinNoise1D_01(noiseLocation, def.m_thicknessNoiseScale, 2, 0.5f, true, wormSeed);
	radius += variance * radiusNoise;
	radius *= 0.5f;

	// Each capsule is a little bigger than the last
	radius += worm.m_grownRadius;
	return MathUtils::Max(radius, 1.f); // minimum radius of 1
}



//----------------------------------------------------------------------------------------------------------------------
static void SetWormPathTiles(SCWorld& world, Tile const& pathTile, Vec2 const& start, Vec2 const& end, float radius)
{
	world.ForEachPlayableTileOverlappingCapsule(start, end, radius, [&world, &pathTile](IntVec2 const& tileCoords)
	{
		if (world.IsTileInGoal(tileCoords))
		{
			return true; // Don't overwrite goal tiles
		}
		world.SetTile(tileCoords, pathTile);
		return true;
	});
}



//----------------------------------------------------------------------------------------------------------------------
bool PerlinWormPathGeneratorComponent::Generate(MapGenerator& generator, SCWorld& world)
{
	ScopedTimer timer("PerlinWormPathGeneratorComponent::Generate");

	PerlinWormPathGeneratorComponentDef const& def = GetDef();

	uint32_t seed = generator.GetSeed() + def.m_seedOffset;

	float startX = StaticWorldSettings::s_visibleWorldMinsX + (StaticWorldSettings::s_visibleWorldWidth * def.m_startPos.x);
	float startY = StaticWorldSettings::s_visibleWorldMinsY + (StaticWorldSettings::s_visibleWorldHeight * def.m_startPos.y);
	Vec2 startPos = Vec2(startX, startY);

	BiomeDef const* biomeDef = generator.GetBiomeDef();
	Tile pathTile = TileDef::GetDefaultTile(biomeDef->m_pathTile);
	pathTile.SetIsPath(true);

	std::vector<PerlinWorm> worms;
	worms.emplace_back(PerlinWorm{ startPos, def.m_startDir.GetNormalized(), world.GetTileCoordsAtWorldPos(startPos) });

	float numWormsProcessed = 0.f;
	int numSplits = 0;

	int splitNoiseLocation = 0;

	while (!worms.empty())
	{
		PerlinWorm worm = worms.front();
		worms.erase(worms.begin());

		numWormsProcessed += 1.f;
		uint32_t wormSeed = seed + static_cast<uint32_t>(numWormsProcessed);

		int maxIterations = 100'000;
		int iterationCount = 0;
		float noiseLocation = 0.f;

		while (world.m_tiles.IsValidCoords(worm.m_tileCoords))
		{
			iterationCount++;
			if (iterationCount > maxIterations)
			{
				DevConsoleUtils::LogError("PerlinWormPathGeneratorComponent::Generate - Reached max iterations while generating paths.");
				break;
			}

			noiseLocation += 0.04f;
			float noiseValue = Noise::GetPerlinNoise1D(noiseLocation, 1.f, 5, 0.5f, 2.f, true, wormSeed);
			Vec2 wormDir = worm.m_dir.GetRotated(noiseValue * 45.f); // todo: parameterize
			IntVec2 wormCoords = world.GetTileCoordsAtWorldPos(worm.m_pos);
			if (!world.IsTileVisible(wormCoords))
			{
				wormDir = GetWormDirOutsideVisibleWorld(wormCoords, wormDir);
			}
			Vec2 nextWormLocation = worm.m_pos + wormDir;

			if (numSplits < def.m_maxSplits)
			{
				float splitNoise = Noise::GetNoiseZeroToOne1D(splitNoiseLocation, seed + iterationCount);
				splitNoiseLocation++;

				bool didSplit = splitNoise < def.m_splitChance;
				if (didSplit)
				{
					numSplits++;
					PerlinWorm splitWorm = worm;
					float splitRotation = iterationCount % 2 == 0 ? def.m_splitAngleDeg : -def.m_splitAngleDeg;
					splitWorm.m_dir = worm.m_dir.GetRotated(splitRotation);
					worms.push_back(splitWorm);
				}
			}

			float capsuleRadius = GetWormRadius(def, worm, noiseLocation, wormSeed);
			worm.m_grownRadius += 0.5f * def.m_thicknessGrowth * (nextWormLocation - worm.m_pos).GetLength(); // Thickness is a diameter
			SetWormPathTiles(world, pathTile, worm.m_pos, nextWormLocation, capsuleRadius);

			worm.m_pos = nextWormLocation;
			worm.m_tileCoords = world.GetTileCoordsAtWorldPos(worm.m_pos);
		}
	}

	return true;
}