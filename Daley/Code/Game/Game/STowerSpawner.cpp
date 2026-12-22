// Bradley Christensen - 2022-2026
#include "STowerSpawner.h"
#include "Ability.h"
#include "AbilityDef.h"
#include "CAbility.h"
#include "CTower.h"
#include "CommonNames.h"
#include "EntityDef.h"
#include "FlavorDef.h"
#include "SCEntityFactory.h"
#include "SCFloatingText.h"
#include "SCRandomNumberGenerator.h"
#include "SCRunData.h"
#include "SCWorld.h"
#include "SEntityFactory.h"
#include "SFlowField.h"
#include "SInput.h"
#include "ToppingDef.h"
#include "TowerVeterancy.h"
#include "WorldSettings.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/Debug/DevConsoleUtils.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Math/RandomNumberGenerator.h"



//----------------------------------------------------------------------------------------------------------------------
static constexpr uint8_t s_ghostAlpha = 110;
static Rgba8 const s_hiddenFlavorTint = Rgba8(150, 150, 150, s_ghostAlpha); // Random Flavor ghosts, see CPlaceable::m_isFlavorHidden

Name GetRandomFlavor(RandomNumberGenerator& rng, CTower const* excludedFlavors);
bool AddFlavorToTower(EntityID entity, Name flavorName, bool isBaseFlavor, SystemContext const& context);
ToppingDef const* GetRandomTopping(RandomNumberGenerator& rng, ToppingList const& excludedToppings);
bool AddToppingToTower(EntityID tower, ToppingDef const& toppingDef, SystemContext const& context);



//----------------------------------------------------------------------------------------------------------------------
void STowerSpawner::Startup()
{
	AddWriteAllDependencies(); // Spawns towers..

    DevConsoleUtils::AddDevConsoleCommand("FillMap", STowerSpawner::FillMapWithTower, "flavor", DevConsoleArgType::Name);
}



//----------------------------------------------------------------------------------------------------------------------
void STowerSpawner::Shutdown() const
{
	DevConsoleUtils::RemoveDevConsoleCommand("FillMap", STowerSpawner::FillMapWithTower);
}



//----------------------------------------------------------------------------------------------------------------------
// The player can place several towers in one frame, and each one spends gold and can raise the cost of the next. So check
// the cost again right before each one is placed.
//
static void UpdatePlacementCost(TowerPlacementRequest& request, RunData const& runData)
{
	if (request.m_placeableIndex == -1)
	{
		return;
	}

	PlaceableTower const& tower = runData.m_placeableTowers[request.m_placeableIndex];
	request.m_cost = tower.m_cost;
	request.m_canAfford = SInput::CanAffordTower(tower, runData);
}



//----------------------------------------------------------------------------------------------------------------------
static void UpdateSwirlCost(TowerSwirlRequest& request, RunData const& runData)
{
	if (request.m_placeableIndex == -1)
	{
		return;
	}

	PlaceableTower const& tower = runData.m_placeableTowers[request.m_placeableIndex];
	request.m_cost = StaticGameSettings::s_baseSwirlCost + tower.m_cost;
	request.m_canAfford = SInput::CanAffordSwirl(tower, runData);
}



//----------------------------------------------------------------------------------------------------------------------
void STowerSpawner::Run(SystemContext const& context) const
{
	// Read Dependencies
	RunData const& runData = *context.GetSingletonConst<SCRunData>().m_data;

	// Write Dependencies
	SCEntityFactory& factory = context.GetSingleton<SCEntityFactory>();

    // Tower Removal

    for (TowerRemovalRequest const& removalRequest : factory.m_towerRemovals)
    {
		ProcessTowerRemovalRequest(removalRequest, context);
    }

	factory.m_towerRemovals.clear();

    // Ghosts. Before new placements, so the ones that were there first get the space

	UpdateGhostTowers(context);

    // Swirls

    for (TowerSwirlRequest& swirlRequest : factory.m_towerSwirls)
    {
		UpdateSwirlCost(swirlRequest, runData);
		ProcessTowerSwirlRequest(swirlRequest, context);
    }

	factory.m_towerSwirls.clear();

    // Toppings

    for (TowerToppingRequest const& toppingRequest : factory.m_towerToppings)
    {
		ProcessTowerToppingRequest(toppingRequest, context);
    }

	factory.m_towerToppings.clear();

    // Tower Placement

    for (TowerPlacementRequest& placementInfo : factory.m_towerPlacements)
    {
		UpdatePlacementCost(placementInfo, runData);
		ProcessTowerPlacementRequest(placementInfo, context);
    }

	factory.m_towerPlacements.clear();
}



//----------------------------------------------------------------------------------------------------------------------
// Takes the world non-const only to test the placement in place: the tiles it touches are put back before returning,
// so the world is unchanged afterwards.
//
TowerPlacementResult STowerSpawner::CanPlaceTower(TowerPlacementRequest const& request, SCWorld& world) const
{
	if (request.m_canAfford == false)
	{
		return TowerPlacementResult::CannotAfford;
	}

    IntVec2 tileCoords;
	for (tileCoords.x = request.m_botLeftTileCoords.x; tileCoords.x <= request.m_topRightTileCoords.x; ++tileCoords.x)
	{
		for (tileCoords.y = request.m_botLeftTileCoords.y; tileCoords.y <= request.m_topRightTileCoords.y; ++tileCoords.y)
		{
			if (!world.IsTileVisible(tileCoords))
			{
				return TowerPlacementResult::OffVisibleMap;
			}
		}
	}

    if (!world.DoTilesInRegionMatchQuery(request.m_botLeftTileCoords, request.m_topRightTileCoords, request.m_tileTagQuery))
    {
        return TowerPlacementResult::Blocked;
    }

    if (!WillChangePath(request, world))
    {
        return TowerPlacementResult::Success;
    }

    return TestPathsWithTowerPlaced(request, world);
}



//----------------------------------------------------------------------------------------------------------------------
// For a tower that would make a path tile solid: checks the paths still work with it placed. This used to copy the whole
// world's tile grids (~0.5 MB) for every placement; instead, write the occupied tiles straight into the grid (not through
// SetTile, so no dirty flags or other side effects), test, then put the original tiles back.
//
TowerPlacementResult STowerSpawner::TestPathsWithTowerPlaced(TowerPlacementRequest const& request, SCWorld& world) const
{
    std::vector<std::pair<int, Tile>> originalTiles;
    world.ForEachPlayableTileInRegion(request.m_botLeftTileCoords, request.m_topRightTileCoords, [&](IntVec2 const& worldCoords)
    {
        int tileIndex = world.m_tiles.GetIndexForCoords(worldCoords);
        Tile tile = world.m_tiles.Get(tileIndex);
        originalTiles.emplace_back(tileIndex, tile);

        tile.SetIsSolid(true);
        tile.SetIsOccupied(true);
        world.m_tiles.Set(tileIndex, tile);
        return true; // keep iterating
    });

    TowerPlacementResult result = CheckPathsWithTowerPlaced(request, world);

    for (auto const& [tileIndex, originalTile] : originalTiles)
    {
        world.m_tiles.Set(tileIndex, originalTile);
    }

    return result;
}



//----------------------------------------------------------------------------------------------------------------------
static IntVec2 const s_pathCheckNeighborOffsets[4] = { IntVec2(1, 0), IntVec2(-1, 0), IntVec2(0, 1), IntVec2(0, -1) };



//----------------------------------------------------------------------------------------------------------------------
// Fast, local check. Any route that used to cross the tower's tiles came in through one walkable tile next to the tower
// and left through another. So if all the walkable tiles next to the tower are still connected to each other (without
// going through it), every route can go around it and nothing has been cut off. Searches only a small box around the
// tower. Returns false when it can't show that (the tower may split the path), and the caller does the full check.
//
// Assumes everything was connected before this placement, which holds because every earlier placement passed this check.
//
static bool AreTowerNeighborsStillConnected(TowerPlacementRequest const& request, SCWorld const& world)
{
    constexpr int s_searchMargin = 4; // Tiles around the tower to search for a way around it
    TagQuery const walkableQuery = SCWorld::GetWalkableTileTagQuery();

    // Walkable tiles directly next to the tower (not diagonal: movement is 4-way)
    thread_local std::vector<IntVec2> s_neighbors;
    s_neighbors.clear();
    auto addIfWalkable = [&](IntVec2 const& coords)
    {
        if (SCWorld::IsTileInPlayableWorld(coords) && walkableQuery.Resolve(world.m_tiles.Get(coords).m_tags))
        {
            s_neighbors.push_back(coords);
        }
    };
    IntVec2 const& botLeft = request.m_botLeftTileCoords;
    IntVec2 const& topRight = request.m_topRightTileCoords;
    for (int x = botLeft.x; x <= topRight.x; ++x)
    {
        addIfWalkable(IntVec2(x, botLeft.y - 1));
        addIfWalkable(IntVec2(x, topRight.y + 1));
    }
    for (int y = botLeft.y; y <= topRight.y; ++y)
    {
        addIfWalkable(IntVec2(botLeft.x - 1, y));
        addIfWalkable(IntVec2(topRight.x + 1, y));
    }

    if (s_neighbors.size() <= 1)
    {
        return true; // A dead end or isolated spot: nothing else routed through it
    }

    // Flood fill from the first neighbor, staying inside the box, and see if it reaches all the others
    IntVec2 boxMins = botLeft - IntVec2(s_searchMargin, s_searchMargin);
    IntVec2 boxMaxs = topRight + IntVec2(s_searchMargin, s_searchMargin);
    int boxWidth = boxMaxs.x - boxMins.x + 1;
    int boxHeight = boxMaxs.y - boxMins.y + 1;
    auto boxIndex = [&](IntVec2 const& coords) { return (coords.y - boxMins.y) * boxWidth + (coords.x - boxMins.x); };

    thread_local std::vector<uint8_t> s_visited;
    thread_local std::vector<IntVec2> s_open;
    s_visited.assign(boxWidth * boxHeight, 0);
    s_open.clear();

    s_visited[boxIndex(s_neighbors[0])] = 1;
    s_open.push_back(s_neighbors[0]);
    while (!s_open.empty())
    {
        IntVec2 coords = s_open.back();
        s_open.pop_back();
        for (IntVec2 const& offset : s_pathCheckNeighborOffsets)
        {
            IntVec2 next = coords + offset;
            if (next.x < boxMins.x || next.y < boxMins.y || next.x > boxMaxs.x || next.y > boxMaxs.y)
            {
                continue;
            }
            uint8_t& visited = s_visited[boxIndex(next)];
            if (visited || !SCWorld::IsTileInPlayableWorld(next) || !walkableQuery.Resolve(world.m_tiles.Get(next).m_tags))
            {
                continue;
            }
            visited = 1;
            s_open.push_back(next);
        }
    }

    for (IntVec2 const& neighbor : s_neighbors)
    {
        if (!s_visited[boxIndex(neighbor)])
        {
            return false;
        }
    }
    return true;
}



//----------------------------------------------------------------------------------------------------------------------
static bool AreEnemiesInRegion(IntVec2 const& botLeftTileCoords, IntVec2 const& topRightTileCoords, SCWorld const& world)
{
    bool foundEnemy = false;
    world.ForEachPlayableTileInRegion(botLeftTileCoords, topRightTileCoords, [&](IntVec2 const& tileCoords)
    {
        foundEnemy = world.m_numEnemiesInTile.Get(tileCoords) > 0;
        return !foundEnemy; // stop iterating once there's one
    });
    return foundEnemy;
}



//----------------------------------------------------------------------------------------------------------------------
// Full check, for when the local one can't show the tower is safe: flood fill from the goal over every walkable tile,
// then make sure every edge path tile (where enemies spawn) and every tile with an enemy in it was reached.
//
static TowerPlacementResult CheckEverythingStillReachable(TowerPlacementRequest const& request, SCWorld const& world)
{
    thread_local std::vector<uint8_t> s_reached;
    world.FloodFillWalkableTilesFromGoal(s_reached);

    bool allEdgesReachable = true;
    world.ForEachCachedEdgePathTile([&](IntVec2 const& tileCoords)
    {
        if (world.m_tiles.Get(tileCoords).IsPath() && !s_reached[world.m_tiles.GetIndexForCoords(tileCoords)])
        {
            allEdgesReachable = false;
            return false; // stop iterating
        }
        return true;
    });
    if (!allEdgesReachable)
    {
        return TowerPlacementResult::BlocksPath;
    }
    if (request.m_isGenerated)
    {
        return TowerPlacementResult::Success;
    }

    bool allEnemiesReachable = true;

    world.ForEachPlayableTile([&](IntVec2 const& tileCoords)
    {
        if (world.IsTileOnPath(tileCoords) && world.m_numEnemiesInTile.Get(tileCoords) > 0 && !s_reached[world.m_tiles.GetIndexForCoords(tileCoords)])
        {
            allEnemiesReachable = false;
            return false; // stop iterating
        }
        return true;
    });
    return allEnemiesReachable ? TowerPlacementResult::Success : TowerPlacementResult::BlockedByEnemies;
}



//----------------------------------------------------------------------------------------------------------------------
// Called by TestPathsWithTowerPlaced with the tower's tiles already marked solid in the world. Fails if the tower would cut
// off an edge path tile (where enemies spawn) or an enemy from the goal. BlocksPath wins if it's both, because then the
// enemies aren't the only reason.
//
TowerPlacementResult STowerSpawner::CheckPathsWithTowerPlaced(TowerPlacementRequest const& request, SCWorld const& world) const
{
    // The tower's own tiles are now solid, so anything on them is cut off: an edge path tile, or an enemy standing there
    bool blocksOwnTiles = false;
    world.ForEachCachedEdgePathTile([&](IntVec2 const& tileCoords)
    {
        bool isInTower = tileCoords.x >= request.m_botLeftTileCoords.x && tileCoords.x <= request.m_topRightTileCoords.x
                      && tileCoords.y >= request.m_botLeftTileCoords.y && tileCoords.y <= request.m_topRightTileCoords.y;
        if (isInTower && world.m_tiles.Get(tileCoords).IsPath())
        {
            blocksOwnTiles = true;
            return false; // stop iterating
        }
        return true;
    });
    if (blocksOwnTiles)
    {
        return TowerPlacementResult::BlocksPath;
    }

    if (AreTowerNeighborsStillConnected(request, world))
    {
        bool isBlockedByEnemies = !request.m_isGenerated && AreEnemiesInRegion(request.m_botLeftTileCoords, request.m_topRightTileCoords, world);
        return isBlockedByEnemies ? TowerPlacementResult::BlockedByEnemies : TowerPlacementResult::Success;
    }

    return CheckEverythingStillReachable(request, world); // Includes enemies on the tower's own tiles, which can't be reached
}



//----------------------------------------------------------------------------------------------------------------------
TowerSwirlResult STowerSpawner::CanSwirl(TowerSwirlRequest const& request, SystemContext const& context) const
{
    if (request.m_canAfford == false)
    {
        return TowerSwirlResult::CannotAfford;
    }

    if (!context.IsValid(request.m_towerEntityID) || request.m_flavor == Name::Invalid)
    {
		return TowerSwirlResult::Invalid;
    }

    std::vector<FlavorDef> const& allFlavors = FlavorDef::GetAllFlavorDefs();

    bool flavorIsValid = false;
    for (FlavorDef const& flavor : allFlavors)
    {
		if (flavor.m_name == request.m_flavor)
		{
			flavorIsValid = true;
			break;
		}
    }

    if (!flavorIsValid)
    {
        // Catches Wall1x1 swirls, or other invalid flavors
		return TowerSwirlResult::PlaceableCannotSwirl;
    }

    // Walls and obstacles are placeables too, but have no CTower for a flavor to go into
    CTower const* towerPtr = context.GetComponent<CTower>(request.m_towerEntityID);
    if (!towerPtr || !context.HasComponent<CAbility>(request.m_towerEntityID))
    {
        return TowerSwirlResult::PlaceableCannotSwirl;
    }
    CTower const& tower = *towerPtr;

    // A Random Flavor ghost would give away its flavor through AlreadyHasFlavor. It's always level 1 anyway.
    CPlaceable const* placeable = context.GetComponent<CPlaceable>(request.m_towerEntityID);
    if (placeable && placeable->m_isFlavorHidden)
    {
        return TowerSwirlResult::NotMaxLevel;
    }

    if (!tower.m_toppings.IsEmpty())
    {
        return TowerSwirlResult::HasTopping;
    }

    if (tower.m_flavors.Has(request.m_flavor))
    {
		return TowerSwirlResult::AlreadyHasFlavor;
    }

	RunData const& runData = *context.GetSingleton<SCRunData>().m_data;
    if (tower.m_flavors.GetCount() >= runData.GetIntAttribute(AttributeNames::SwirlLimit, 0))
	{
		return TowerSwirlResult::TowerAtSwirlLimit;
	}

	// Towers earn each swirl by reaching max level, see TowerVeterancy.h
	if (!TowerVeterancy::IsMaxLevel(tower.m_veterancyLevel))
	{
		return TowerSwirlResult::NotMaxLevel;
	}

    return TowerSwirlResult::Success;
}



//----------------------------------------------------------------------------------------------------------------------
TowerToppingResult STowerSpawner::CanAddTopping(EntityID tower, SystemContext const& context)
{
    if (!context.IsValid(tower))
    {
        return TowerToppingResult::Invalid;
    }

    CTower const* towerComp = context.GetComponentConst<CTower>(tower);
    CPlaceable const* placeable = context.GetComponentConst<CPlaceable>(tower);
    if (!towerComp || !placeable || placeable->m_isGhost)
    {
        return TowerToppingResult::Invalid;
    }

    // Saves from before toppings don't have the limit, so it falls back to the base one
    RunData const& runData = *context.GetSingletonConst<SCRunData>().m_data;
    int const numToppings = towerComp->m_toppings.GetCount();
    int const toppingLimit = runData.GetIntAttribute(AttributeNames::ToppingLimit, StaticGameSettings::s_baseToppingLimit);
    if (numToppings >= toppingLimit || numToppings >= StaticGameSettings::s_absoluteToppingLimit)
    {
        return TowerToppingResult::AtToppingLimit;
    }

    if (numToppings >= static_cast<int>(ToppingDef::GetAllToppingDefs().size()))
    {
        return TowerToppingResult::NoToppingsLeft;
    }

    if (!TowerVeterancy::IsMaxLevel(towerComp->m_veterancyLevel))
    {
        return TowerToppingResult::NotMaxLevel;
    }

    if (!SInput::CanAffordTopping(runData))
    {
        return TowerToppingResult::CannotAfford;
    }

    return TowerToppingResult::Success;
}



//----------------------------------------------------------------------------------------------------------------------
// A ghost's tiles aren't solid, so enemies can still walk through them
//
bool STowerSpawner::OccupyTilesInWorld(TowerPlacementRequest const& request, SCWorld& world, bool isGhost) const
{
    if (world.DoTilesInRegionMatchQuery(request.m_botLeftTileCoords, request.m_topRightTileCoords, request.m_tileTagQuery))
    {
        world.ForEachPlayableTileInRegion(request.m_botLeftTileCoords, request.m_topRightTileCoords, [&](IntVec2 const& worldCoords)
        {
            Tile tile = world.m_tiles.Get(worldCoords);
			tile.SetIsSolid(!isGhost);
            tile.SetIsOccupied(true);
			world.SetTile(worldCoords, tile);
            return true; // keep iterating
        });

        return true;
    }

    return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool STowerSpawner::WillChangePath(TowerPlacementRequest const& request, SCWorld const& world) const
{
	bool isValidPlacement = world.DoTilesInRegionMatchQuery(request.m_botLeftTileCoords, request.m_topRightTileCoords, request.m_tileTagQuery);
	if (!isValidPlacement)
    {
        return false;
    }

	bool willChangePathSolidness = false;
    world.ForEachPlayableTileInRegion(request.m_botLeftTileCoords, request.m_topRightTileCoords, [&](IntVec2 const& worldCoords)
    {
        // m_solidnessOfPathTileChanged |= (tile.IsPath() != existingTile.IsPath()) || (tile.IsPath() && tile.IsSolid() != existingTile.IsSolid());
        Tile const& tile = world.m_tiles.Get(worldCoords);
        if (!tile.IsPath())
        {
            return true;
        }
		if (!tile.IsSolid())
        {
            willChangePathSolidness = true;
            return false; // at least 1 path tile will change so we can stop iterating
        }
        return true; // keep iterating
    });

    return willChangePathSolidness;
}



//----------------------------------------------------------------------------------------------------------------------
// Makes each ghost a real tower as soon as nothing is in the way. SWorld has already counted the enemies in each tile this
// frame, and SFlowField runs after this, so enemies path around the new tower right away.
//
void STowerSpawner::UpdateGhostTowers(SystemContext const& context) const
{
    // Write Dependencies
    SCWorld& world = context.GetSingleton<SCWorld>();
    auto& placeableStorage = context.GetMapStorage<CPlaceable>();

    for (auto it = context.Iterate<CPlaceable>(); it.IsValid(); ++it)
    {
        CPlaceable& placeable = placeableStorage[it];
        if (!placeable.m_isGhost || placeable.m_blockedPathVersion == world.m_pathSolidnessVersion)
        {
            continue; // A ghost that blocks the path keeps blocking it until some path tile changes
        }

        TowerPlacementRequest request;
        request.m_botLeftTileCoords = placeable.m_botLeftTile;
        request.m_topRightTileCoords = placeable.m_botLeftTile + placeable.m_dims - IntVec2::OneVector;
        if (AreEnemiesInRegion(request.m_botLeftTileCoords, request.m_topRightTileCoords, world))
        {
            continue;
        }

        TowerPlacementResult result = TestPathsWithTowerPlaced(request, world);
        if (result == TowerPlacementResult::BlocksPath)
        {
            placeable.m_blockedPathVersion = world.m_pathSolidnessVersion;
        }
        if (result != TowerPlacementResult::Success)
        {
            continue;
        }

        world.ForEachPlayableTileInRegion(request.m_botLeftTileCoords, request.m_topRightTileCoords, [&](IntVec2 const& worldCoords)
        {
            Tile tile = world.m_tiles.Get(worldCoords);
            tile.SetIsSolid(true);
            world.SetTile(worldCoords, tile);
            return true; // keep iterating
        });

        placeable.m_isGhost = false;
        placeable.m_isFlavorHidden = false;
        if (CRender* render = context.GetComponent<CRender>(it.GetEntityID()))
        {
            render->m_tint = render->m_baseTint;
        }
    }
}



//----------------------------------------------------------------------------------------------------------------------
bool STowerSpawner::ProcessTowerPlacementRequest(TowerPlacementRequest const& request, SystemContext const& context) const
{
    SCWorld& world = context.GetSingleton<SCWorld>();
    SCFloatingText& scFloatingText = context.GetSingleton<SCFloatingText>();
    SCRunData& scRunData = context.GetSingleton<SCRunData>();
    RunData& runData = *scRunData.m_data;

	SCRandomNumberGenerator& scRNG = context.GetSingleton<SCRandomNumberGenerator>();
	RandomNumberGenerator& rng = *scRNG.GetRNG();

    if (context.NumEntities() == MAX_ENTITIES)
    {
        FloatingTextInstance floatingTextInstance;
        floatingTextInstance.m_pos = request.m_worldPos;
        floatingTextInstance.m_lifetimeSeconds = 2.f;
        floatingTextInstance.m_velocity = Vec2(0.f, 1.f);
        floatingTextInstance.m_scale = 1.f;
        floatingTextInstance.m_tint = Rgba8::Red;
		floatingTextInstance.m_text = "Entity limit reached!";
        scFloatingText.m_floatingTextInstances.push_back(floatingTextInstance);
        return false;
    }

    TowerPlacementResult result = CanPlaceTower(request, world);
    bool isGhost = result == TowerPlacementResult::BlockedByEnemies;
    if (result == TowerPlacementResult::Success || isGhost)
    {
        // Saved so the tiles can be put back if the tower fails to spawn
        std::vector<std::pair<IntVec2, Tile>> originalTiles;
        world.ForEachPlayableTileInRegion(request.m_botLeftTileCoords, request.m_topRightTileCoords, [&](IntVec2 const& worldCoords)
        {
            originalTiles.emplace_back(worldCoords, world.m_tiles.Get(worldCoords));
            return true; // keep iterating
        });

        if (!OccupyTilesInWorld(request, world, isGhost))
        {
            return false;
        }

        SpawnInfo spawnInfo;
        spawnInfo.m_spawnPos = request.m_worldPos;
        spawnInfo.m_def = EntityDef::GetEntityDef(request.m_towerEntityName);
        EntityID tower = SEntityFactory::SpawnEntity(context, spawnInfo);

        if (!context.IsValid(tower))
        {
            for (auto const& [worldCoords, tile] : originalTiles)
            {
                world.SetTile(worldCoords, tile);
            }
            return false;
        }

        world.ForEachPlayableTileInRegion(request.m_botLeftTileCoords, request.m_topRightTileCoords, [&](IntVec2 const& worldCoords)
        {
			world.SetTileOccupant(worldCoords, tower);
			return true; // keep iterating
        });

        // Pass data to tower
        bool const isRandomFlavor = request.m_flavorName == Name("RandomFlavor");
        if (request.m_flavorName != Name::Invalid)
        {
			Name flavor = request.m_flavorName;
			if (isRandomFlavor)
			{
				flavor = GetRandomFlavor(rng, context.GetComponent<CTower>(tower));
			}
            AddFlavorToTower(tower, flavor, true, context);
        }
        CPlaceable& placeableComp = *context.GetComponent<CPlaceable>(tower);
        placeableComp.m_botLeftTile = request.m_botLeftTileCoords;
        placeableComp.m_costOfPurchase = request.m_cost;
        placeableComp.m_isGhost = isGhost;
        placeableComp.m_isFlavorHidden = isGhost && isRandomFlavor;

        if (isGhost)
        {
            if (CRender* render = context.GetComponent<CRender>(tower)) // After adding the flavor, which sets the tint
            {
                if (placeableComp.m_isFlavorHidden)
                {
                    render->m_tint = s_hiddenFlavorTint; // m_baseTint keeps the rolled flavor's tint for when it turns real
                }
                else
                {
                    render->m_tint.a = s_ghostAlpha;
                }
            }
        }

        runData.OnTowerPlacementSuccess(request);
    }
    else if (request.m_isPainted)
    {
        return false; // The brush passes over lots of spots that can't take a tower, so no floating text for each
    }
    else if (!request.m_isGenerated)
    {
        FloatingTextInstance floatingTextInstance;
        floatingTextInstance.m_pos = request.m_worldPos;
        floatingTextInstance.m_lifetimeSeconds = 2.f;
        floatingTextInstance.m_velocity = Vec2(0.f, 1.f);
        floatingTextInstance.m_scale = 1.f;
        floatingTextInstance.m_tint = Rgba8::Red;

        if (result == TowerPlacementResult::Blocked)
        {
            floatingTextInstance.m_text = "Blocked!";
        }
        else if (result == TowerPlacementResult::BlocksPath)
        {
            floatingTextInstance.m_text = "Cannot block path!";
        }
        else if (result == TowerPlacementResult::CannotAfford)
        {
            floatingTextInstance.m_text = "Cannot Afford!";
        }
        else if (result == TowerPlacementResult::OffVisibleMap)
        {
            floatingTextInstance.m_text = "Cannot build there!";
        }

        scFloatingText.m_floatingTextInstances.push_back(floatingTextInstance);
        return false;
    }
    return true;
}



//----------------------------------------------------------------------------------------------------------------------
bool STowerSpawner::ProcessTowerSwirlRequest(TowerSwirlRequest const& request, SystemContext const& context) const
{
    SCFloatingText& scFloatingText = context.GetSingleton<SCFloatingText>();
	RunData& runData = *context.GetSingleton<SCRunData>().m_data;

    TowerSwirlResult result = CanSwirl(request, context);

    if (result != TowerSwirlResult::Success && request.m_isPainted)
    {
        return false; // The brush passes over lots of towers that can't take the swirl, so no floating text for each
    }

    if (result != TowerSwirlResult::Success)
    {
        // floating text
        FloatingTextInstance floatingTextInstance;
        floatingTextInstance.m_pos = request.m_worldPos;
        floatingTextInstance.m_lifetimeSeconds = 2.f;
        floatingTextInstance.m_velocity = Vec2(0.f, 1.f);
        floatingTextInstance.m_scale = 1.f;
        floatingTextInstance.m_tint = Rgba8::Red;

        if (result == TowerSwirlResult::Invalid)
        {
            floatingTextInstance.m_text = "Invalid!";
        }
        else if (result == TowerSwirlResult::TowerAtSwirlLimit)
        {
            floatingTextInstance.m_text = "At swirl limit!";
        }
        else if (result == TowerSwirlResult::NotMaxLevel)
        {
            floatingTextInstance.m_text = "Not max level!";
        }
        else if (result == TowerSwirlResult::CannotAfford)
        {
            floatingTextInstance.m_text = "Cannot Afford!";
        }
        else if (result == TowerSwirlResult::AlreadyHasFlavor)
        {
            floatingTextInstance.m_text = "Already has flavor!";
        }
        else if (result == TowerSwirlResult::PlaceableCannotSwirl)
        {
            floatingTextInstance.m_text = "Cannot swirl that!";
        }
        else if (result == TowerSwirlResult::HasTopping)
        {
            floatingTextInstance.m_text = "Already topped!";
        }

        scFloatingText.m_floatingTextInstances.push_back(floatingTextInstance);
        return false;
    }

    // SwirlTower
	Name flavor = request.m_flavor;
    if (flavor == Name("RandomFlavor"))
    {
		RandomNumberGenerator& rng = *context.GetSingleton<SCRandomNumberGenerator>().GetRNG();
		flavor = GetRandomFlavor(rng, context.GetComponent<CTower>(request.m_towerEntityID));
    }
    AddFlavorToTower(request.m_towerEntityID, flavor, false, context);

	// Subtract swirl cost from player
    runData.OnSwirlSuccess(request);

    // Add swirl cost to tower
	CPlaceable& placeableComp = *context.GetComponent<CPlaceable>(request.m_towerEntityID);
	placeableComp.m_costOfPurchase += request.m_cost;

	// The tower earns its next swirl from level 1 again
	CTower* towerComp = context.GetComponent<CTower>(request.m_towerEntityID);
	if (towerComp)
	{
		towerComp->m_experience = 0.f;
		towerComp->m_veterancyLevel = 1;
	}
    return true;
}



//----------------------------------------------------------------------------------------------------------------------
static char const* GetToppingFailedText(TowerToppingResult result)
{
    switch (result)
    {
        case TowerToppingResult::AtToppingLimit:    return "Already topped!";
        case TowerToppingResult::NoToppingsLeft:    return "Has every topping!";
        case TowerToppingResult::NotMaxLevel:       return "Not max level!";
        case TowerToppingResult::CannotAfford:      return "Cannot Afford!";
        default:                                    return "Cannot top that!";
    }
}



//----------------------------------------------------------------------------------------------------------------------
bool STowerSpawner::ProcessTowerToppingRequest(TowerToppingRequest const& request, SystemContext const& context) const
{
    EntityID const tower = request.m_towerEntityID;
    if (!context.IsValid(tower))
    {
        return false; // Sold on the same frame
    }

    SCFloatingText& scFloatingText = context.GetSingleton<SCFloatingText>();
    CTransform const& transform = *context.GetComponentConst<CTransform>(tower);

    FloatingTextInstance floatingTextInstance;
    floatingTextInstance.m_pos = transform.m_pos;
    floatingTextInstance.m_lifetimeSeconds = 2.f;
    floatingTextInstance.m_velocity = Vec2(0.f, 1.f);
    floatingTextInstance.m_scale = 1.f;

    TowerToppingResult const result = CanAddTopping(tower, context);
    if (result != TowerToppingResult::Success)
    {
        floatingTextInstance.m_tint = Rgba8::Red;
        floatingTextInstance.m_text = GetToppingFailedText(result);
        scFloatingText.m_floatingTextInstances.push_back(floatingTextInstance);
        return false;
    }

    RandomNumberGenerator& rng = *context.GetSingleton<SCRandomNumberGenerator>().GetRNG();
    CTower const& towerComp = *context.GetComponentConst<CTower>(tower);
    ToppingDef const* toppingDef = GetRandomTopping(rng, towerComp.m_toppings);
    if (!toppingDef || !AddToppingToTower(tower, *toppingDef, context))
    {
        return false;
    }

    RunData& runData = *context.GetSingleton<SCRunData>().m_data;
    runData.m_attributes.AddValue(AttributeNames::Gold, -StaticGameSettings::s_baseToppingCost);

    CPlaceable& placeable = *context.GetComponent<CPlaceable>(tower);
    placeable.m_costOfPurchase += StaticGameSettings::s_baseToppingCost;

    floatingTextInstance.m_tint = Rgba8::Gold;
    floatingTextInstance.m_hasOutline = true;
    floatingTextInstance.m_text = StringUtils::StringF("%s!", toppingDef->m_displayName.ToCStr());
    scFloatingText.m_floatingTextInstances.push_back(floatingTextInstance);
    return true;
}



//----------------------------------------------------------------------------------------------------------------------
bool STowerSpawner::ProcessTowerRemovalRequest(TowerRemovalRequest const& request, SystemContext const& context) const
{
    // Read Dependencies
    auto const& placeableStorage = context.GetMapStorageConst<CPlaceable>();
    auto const& transformStorage = context.GetArrayStorageConst<CTransform>();

    // Write Dependencies
    SCWorld& world = context.GetSingleton<SCWorld>();
    SCFloatingText& scFloatingText = context.GetSingleton<SCFloatingText>();
    SCRunData& scRunData = context.GetSingleton<SCRunData>();
    RunData& runData = *scRunData.m_data;

    if (!context.IsValid(request.m_towerEntityID))
    {
        return false;
    }

    CTransform const& transform = transformStorage[request.m_towerEntityID];
    CPlaceable const& placeable = placeableStorage[request.m_towerEntityID];

    if (CTags const* tags = context.GetComponent<CTags>(request.m_towerEntityID))
    {
        if (tags->HasTag(CommonNames::Obstacle))
        {
            FloatingTextInstance floatingTextInstance;
            floatingTextInstance.m_lifetimeSeconds = 2.f;
            floatingTextInstance.m_pos = request.m_worldPos;
            floatingTextInstance.m_velocity = Vec2(0.f, 1.f);
            floatingTextInstance.m_text = "Cannot sell obstacles!";
            floatingTextInstance.m_tint = Rgba8::Red;
            scFloatingText.m_floatingTextInstances.push_back(floatingTextInstance);
            return false;
        }
    }

	// The sell limit only applies to player sells, not other removals (e.g. Restart clearing every tower). Selling a ghost is
	// more like canceling it, so that doesn't count either.
	bool usesSell = request.m_isSell && !placeable.m_isGhost;
	int sellsUsed = runData.GetIntAttribute(AttributeNames::SellsUsed, 0);
	int sellLimit = runData.GetIntAttribute(AttributeNames::SellLimit, 0);
    if (usesSell && sellsUsed >= sellLimit)
    {
        FloatingTextInstance floatingTextInstance;
        floatingTextInstance.m_lifetimeSeconds = 2.f;
        floatingTextInstance.m_pos = request.m_worldPos;
        floatingTextInstance.m_velocity = Vec2(0.f, 1.f);
        floatingTextInstance.m_text = "Sell limit reached!";
        floatingTextInstance.m_tint = Rgba8::Red;
        scFloatingText.m_floatingTextInstances.push_back(floatingTextInstance);
        return false;
    }

	if (usesSell)
	{
		runData.m_attributes.AddValue(AttributeNames::SellsUsed, 1.f);
	}

    AABB2 towerBounds = AABB2(transform.m_pos, static_cast<float>(placeable.m_dims.x) * 0.5f, static_cast<float>(placeable.m_dims.y) * 0.5f);
    towerBounds.Squeeze(0.1f);

    world.ForEachPlayableTileOverlappingAABB(towerBounds, [&](IntVec2 const& worldCoords)
    {
		world.SetTileOccupant(worldCoords, EntityID::Invalid);
        Tile tile = world.m_tiles.Get(worldCoords);
        tile.SetIsSolid(false);
        tile.SetIsOccupied(false);
        world.SetTile(worldCoords, tile);
        return true;
    });

    if (request.m_isSell)
    {
        float refund = runData.ApplySell(placeable.m_costOfPurchase, placeable.m_isGhost);
		sellsUsed = runData.GetIntAttribute(AttributeNames::SellsUsed, 0);
		sellLimit = runData.GetIntAttribute(AttributeNames::SellLimit, 0);

        FloatingTextInstance floatingTextInstance;
        floatingTextInstance.m_lifetimeSeconds = 2.f;
        floatingTextInstance.m_pos = transform.m_pos;
        floatingTextInstance.m_velocity = Vec2(0.f, 1.f);
        floatingTextInstance.m_text = usesSell ? StringUtils::StringF("+$%.1f (%i remaining)", refund, sellLimit - sellsUsed) : StringUtils::StringF("+$%.1f", refund);
        floatingTextInstance.m_tint = Rgba8::Green;
        floatingTextInstance.m_scale = 1.5f;
        scFloatingText.m_floatingTextInstances.push_back(floatingTextInstance);
    }

    context.DestroyEntity(request.m_towerEntityID);
    return true;
}



//----------------------------------------------------------------------------------------------------------------------
Name GetRandomFlavor(RandomNumberGenerator& rng, CTower const* excludedFlavors)
{
    std::vector<FlavorDef> const& allFlavors = FlavorDef::GetAllFlavorDefs();
	std::vector<FlavorDef const*> validFlavors;

	for (FlavorDef const& flavor : allFlavors)
	{
		if ((!excludedFlavors || !excludedFlavors->m_flavors.Has(flavor.m_name)) && flavor.m_name != "RandomFlavor")
		{
			validFlavors.push_back(&flavor);
		}
	}

	if (!validFlavors.empty())
	{
		int randomIndex = rng.GetRandomIntInRange(0, (int) validFlavors.size() - 1);
		return validFlavors[randomIndex]->m_name;
	}

	return Name::Invalid;
}



//----------------------------------------------------------------------------------------------------------------------
bool AddFlavorToTower(EntityID tower, Name flavorName, bool isBaseFlavor, SystemContext const& context)
{
	FlavorDef const* flavorDef = FlavorDef::GetFlavorDef(flavorName);
	ASSERT_OR_DIE(flavorDef, StringUtils::StringF("AddFlavorToTower: FlavorDef not found for flavor: %s", flavorName.ToCStr()).c_str());

	ASSERT_OR_DIE(context.IsValid(tower), StringUtils::StringF("AddFlavorToTower: Invalid tower entity: %u", tower.GetIndex()).c_str());

	CTower* towerComp = context.GetComponent<CTower>(tower);
    if (!towerComp)
    {
        return false; // A wall or obstacle
    }

	if (!towerComp->m_flavors.Add(*flavorDef))
	{
		return false; // Already has it, or is full
	}

    if (!isBaseFlavor)
    {
        if (CAnimation* animComp = context.GetComponent<CAnimation>(tower))
        {
            animComp->m_renderStyle = SpriteRenderStyle::Swirl;
        }
    }

	CAbility* abilityComp = context.GetComponent<CAbility>(tower);
	ASSERT_OR_DIE(abilityComp, StringUtils::StringF("AddFlavorToTower: CAbility component not found for tower entity: %u", tower.GetIndex()).c_str());

    abilityComp->m_needsAttributeRebuild = true;

    // Handle attributes
	abilityComp->m_attributes += flavorDef->m_attributes;

    // Flags
	abilityComp->m_globalFlags.m_flags |= flavorDef->m_abilityFlags.m_flags;

    // Handle abilities
    if (isBaseFlavor)
    {
        for (auto& ability : flavorDef->m_abilities)
        {
            if (ability == Name::Invalid)
            {
                continue;
            }

            AbilityDef const* abilityDef = AbilityDef::GetAbilityDef(ability);
            ASSERT_OR_DIE(abilityDef, StringUtils::StringF("AddFlavorToTower: AbilityDef not found for ability: %s", ability.ToCStr()).c_str());

            Ability* abilityInstance = abilityDef->MakeAbilityInstance();
            ASSERT_OR_DIE(abilityInstance, StringUtils::StringF("AddFlavorToTower: Failed to create Ability instance for ability: %s", ability.ToCStr()).c_str());
            abilityInstance->Initialize(context, tower);

            abilityComp->m_abilities.push_back(abilityInstance);
        }

        // Handle cosmetics

        CAnimation* animComp = context.GetComponent<CAnimation>(tower);
        ASSERT_OR_DIE(animComp, StringUtils::StringF("AddFlavorToTower: CAnimation component not found for tower entity: %u", tower.GetIndex()).c_str());

        animComp->m_spriteSheetName = flavorDef->m_spriteSheetName;
        animComp->m_defaultAnimationName = flavorDef->m_animName;

        CRender* renderComp = context.GetComponent<CRender>(tower);
        ASSERT_OR_DIE(renderComp, StringUtils::StringF("AddFlavorToTower: CRender component not found for tower entity: %u", tower.GetIndex()).c_str());

        renderComp->m_baseTint = flavorDef->m_tint;
        renderComp->m_tint = flavorDef->m_tint;
    }

    // Todo: handle swirl cosmetics

	return true;
}



//----------------------------------------------------------------------------------------------------------------------
// Null if the tower already has them all
//
ToppingDef const* GetRandomTopping(RandomNumberGenerator& rng, ToppingList const& excludedToppings)
{
	std::vector<ToppingDef const*> validToppings;
	for (ToppingDef const& toppingDef : ToppingDef::GetAllToppingDefs())
	{
		if (!excludedToppings.Has(toppingDef.m_name))
		{
			validToppings.push_back(&toppingDef);
		}
	}

	if (validToppings.empty())
	{
		return nullptr;
	}
	int const randomIndex = rng.GetRandomIntInRange(0, static_cast<int>(validToppings.size()) - 1);
	return validToppings[randomIndex];
}



//----------------------------------------------------------------------------------------------------------------------
// If the topping has an ability, it replaces the tower's abilities for good. So with several toppings, the last one added
// that has an ability wins. The flavors stay, and their attributes and flags still go into whatever ability the tower has.
//
bool AddToppingToTower(EntityID tower, ToppingDef const& toppingDef, SystemContext const& context)
{
	CTower* towerComp = context.GetComponent<CTower>(tower);
	CAbility* abilityComp = context.GetComponent<CAbility>(tower);
	if (!towerComp || !abilityComp || !towerComp->m_toppings.Add(toppingDef))
	{
		return false;
	}

	abilityComp->m_globalFlags.m_flags |= toppingDef.m_abilityFlags.m_flags;

	if (toppingDef.m_ability != Name::Invalid)
	{
		AbilityDef const* abilityDef = AbilityDef::GetAbilityDef(toppingDef.m_ability);
		ASSERT_OR_DIE(abilityDef, StringUtils::StringF("AddToppingToTower: AbilityDef not found for ability: %s", toppingDef.m_ability.ToCStr()).c_str());

		for (Ability* oldAbility : abilityComp->m_abilities)
		{
			delete oldAbility;
		}
		abilityComp->m_abilities.clear();

		Ability* newAbility = abilityDef->MakeAbilityInstance();
		newAbility->Initialize(context, tower);
		abilityComp->m_abilities.push_back(newAbility);
	}

	abilityComp->RebuildAttributes(context, tower); // Adds the topping's attributes
	return true;
}


//----------------------------------------------------------------------------------------------------------------------
bool STowerSpawner::FillMapWithTower(NamedProperties& properties)
{
	SCWorld& world = g_ecs->GetSingleton<SCWorld>();
	SCEntityFactory& factory = g_ecs->GetSingleton<SCEntityFactory>();

	Name towerEntityName = "Tower2x2"; // todo:
	Name towerFlavorName = properties.Get<Name>("flavor", Name("Vanilla"));

	world.ForEachVisibleTile([&](IntVec2 const& worldCoords, int)
	{
		TowerPlacementRequest placementInfo = SInput::MakeTowerPlacementRequest(towerEntityName, towerFlavorName, world.GetTileBounds(worldCoords).GetCenter(), world, true);
        placementInfo.m_isGenerated = true;
        factory.m_towerPlacements.push_back(placementInfo);
		return true; // keep iterating
	});


    return false;
}