// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/ECS/System.h"
#include "TowerPlacementRequest.h"



struct NamedProperties;
struct SCEntityFactory;
struct TowerPlacementRequest;
struct TowerSwirlRequest;
struct TowerToppingRequest;
class SCWorld;



//----------------------------------------------------------------------------------------------------------------------
enum class TowerPlacementResult
{
    Success,
    Blocked,
    OffVisibleMap,
    BlocksPath,
    BlockedByEnemies, // Enemies are the only reason it can't be built, so it becomes a ghost
    CannotAfford,
};



//----------------------------------------------------------------------------------------------------------------------
enum class TowerSwirlResult
{
    Success,
    Invalid,
    TowerAtSwirlLimit,
    CannotAfford,
    AlreadyHasFlavor,
    PlaceableCannotSwirl, // For when trying to swirl a wall1x1 into a tower, for example
    NotMaxLevel, // Towers can only be swirled at max veterancy level
    HasTopping, // A topping finishes a tower
};



//----------------------------------------------------------------------------------------------------------------------
enum class TowerToppingResult
{
    Success,
    Invalid, // Walls, obstacles and ghosts
    AtToppingLimit,
    NoToppingsLeft, // It already has every topping there is
    NotMaxLevel,
    CannotAfford,
};



//----------------------------------------------------------------------------------------------------------------------
class STowerSpawner : public System
{
public:

    STowerSpawner(Name name = "TowerSpawner", Rgba8 const& debugTint = Rgba8::LightGray) : System(name, debugTint) {};
    void Startup() override;
    void Shutdown() const override;
    void Run(SystemContext const& context) const override;

    TowerPlacementResult CanPlaceTower(TowerPlacementRequest const& request, SCWorld& world) const;
    TowerPlacementResult TestPathsWithTowerPlaced(TowerPlacementRequest const& request, SCWorld& world) const;
    TowerPlacementResult CheckPathsWithTowerPlaced(TowerPlacementRequest const& request, SCWorld const& world) const;
	TowerSwirlResult CanSwirl(TowerSwirlRequest const& request, SystemContext const& context) const;
	static TowerToppingResult CanAddTopping(EntityID tower, SystemContext const& context); // Also used by the tower card
    bool OccupyTilesInWorld(TowerPlacementRequest const& request, SCWorld& world, bool isGhost) const;
	bool WillChangePath(TowerPlacementRequest const& request, SCWorld const& world) const;

	void UpdateGhostTowers(SystemContext const& context) const;
	bool ProcessTowerPlacementRequest(TowerPlacementRequest const& request, SystemContext const& context) const;
	bool ProcessTowerSwirlRequest(TowerSwirlRequest const& request, SystemContext const& context) const;
	bool ProcessTowerToppingRequest(TowerToppingRequest const& request, SystemContext const& context) const;
	bool ProcessTowerRemovalRequest(TowerRemovalRequest const& request, SystemContext const& context) const;

    static bool FillMapWithTower(NamedProperties& properties);
};
