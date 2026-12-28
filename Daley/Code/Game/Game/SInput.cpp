// Bradley Christensen - 2022-2026
#include "SInput.h"
#include "CAbility.h"
#include "CEnemy.h"
#include "CHealth.h"
#include "CPlaceable.h"
#include "CRender.h"
#include "EntityDef.h"
#include "GameCommon.h"
#include "GameState.h"
#include "SaveGame.h"
#include "SCCamera.h"
#include "SCEntityFactory.h"
#include "SCEventSystem.h"
#include "SCGameState.h"
#include "SCInputSystem.h"
#include "SCRunData.h"
#include "SCUserInterface.h"
#include "SCWaves.h"
#include "SCWindow.h"
#include "SCWorld.h"
#include "STowerSpawner.h"
#include "ToppingDef.h"
#include "UserSettings.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Events/EventSystem.h"
#include "Engine/Input/InputSystem.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/Math/Vec2.h"
#include "Engine/Time/Clock.h"
#include "Engine/Window/Window.h"
#include <algorithm>
#include <cfloat>
#include <cmath>



// Picking the enemy under the mouse
static constexpr float MIN_ENEMY_PICK_RADIUS = 0.35f;	// So small enemies aren't too hard to hover
static constexpr float MAGIC_ENEMY_PICK_WEIGHT = 1.5f;
static constexpr float RARE_ENEMY_PICK_WEIGHT = 2.f;	// Bosses too

// Painting towers: dragging the placing click keeps placing the picked tower or topping under the mouse. No hold time: it got in the way
// of placing two walls side by side.
static constexpr float PAINT_DRAG_DISTANCE = 0.25f * StaticWorldSettings::s_tileWidth;
static constexpr float PAINT_STEP_DISTANCE = StaticWorldSettings::s_tileHalfWidth;	// So a fast drag doesn't skip spots



//----------------------------------------------------------------------------------------------------------------------




//----------------------------------------------------------------------------------------------------------------------
void SInput::Startup()
{
	AddWriteAllDependencies();

	// An ID left from a mission before could point at some other entity in this one
	SCInputSystem& scInput = g_ecs->GetSingleton<SCInputSystem>();
	scInput.m_inspectedEntity = EntityID::Invalid;
	scInput.m_pinnedEntity = EntityID::Invalid;
	scInput.m_toppingIndex = -1; // This run might not have that slot unlocked

	SCRunData const& scRunData = g_ecs->GetSingleton<SCRunData>();
	RunData const& runData = *scRunData.m_data;

	SCGameState const& game = g_ecs->GetSingleton<SCGameState>();
	GameState& gameState = *game.m_gameState;

	if (runData.m_wantsModifierChoice)
	{
		if (!gameState.IsPaused())
		{
			gameState.TogglePaused();
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
bool SInput::IsGameOver(SCWaves const& waves, RunData const& runData)
{
	bool isVictory = waves.m_wavesFinished;
	bool isDefeat = runData.GetHealth() <= 0.f;
	return isVictory || isDefeat;
}



//----------------------------------------------------------------------------------------------------------------------
static TowerPlacementRequest MakePlayerPlacementRequest(int placeableIndex, Vec2 const& worldPos, SCWorld const& world, RunData const& runData)
{
	PlaceableTower const& tower = runData.m_placeableTowers[placeableIndex];
	bool canAfford = SInput::CanAffordTower(tower, runData);
	TowerPlacementRequest request = SInput::MakeTowerPlacementRequest(tower.m_towerName, tower.m_flavorName, worldPos, world, false, tower.m_cost, canAfford);
	request.m_placeableIndex = placeableIndex;
	return request;
}



//----------------------------------------------------------------------------------------------------------------------
static TowerSwirlRequest MakePlayerSwirlRequest(int placeableIndex, EntityID towerEntityID, Vec2 const& worldPos, RunData const& runData)
{
	PlaceableTower const& tower = runData.m_placeableTowers[placeableIndex];
	bool canAfford = SInput::CanAffordSwirl(tower, runData);
	TowerSwirlRequest request = SInput::MakeTowerSwirlRequest(towerEntityID, tower.m_flavorName, worldPos, tower.m_cost, canAfford);
	request.m_placeableIndex = placeableIndex;
	return request;
}



//----------------------------------------------------------------------------------------------------------------------
static EntityID GetTowerAtWorldPos(SystemContext const& context, Vec2 const& worldPos)
{
	auto& placeableStorage = context.GetMapStorageConst<CPlaceable>();
	auto& transformStorage = context.GetArrayStorageConst<CTransform>();

	for (auto it = context.Iterate<CPlaceable, CTransform>(); it.IsValid(); ++it)
	{
		CPlaceable const& placeable = placeableStorage[it];
		CTransform const& transform = transformStorage[it];
		AABB2 towerBounds = AABB2(transform.m_pos,static_cast<float>(placeable.m_dims.x) * 0.5f, static_cast<float>(placeable.m_dims.y) * 0.5f);
		if (towerBounds.IsPointInside(worldPos))
		{
			return it.GetEntityID();
		}
	}
	return EntityID::Invalid;
}



//----------------------------------------------------------------------------------------------------------------------
// How much more likely a player is to mean this enemy than a normal one the same distance away
//
static float GetEnemyRarityWeight(CEnemy const& enemy)
{
	if (enemy.m_rarity == EnemyRarity::Boss || enemy.m_rarity == EnemyRarity::Rare)
	{
		return RARE_ENEMY_PICK_WEIGHT;
	}
	if (enemy.m_rarity == EnemyRarity::Magic)
	{
		return MAGIC_ENEMY_PICK_WEIGHT;
	}
	return 1.f;
}



//----------------------------------------------------------------------------------------------------------------------
// The enemy the mouse is most likely pointing at: the closest, relative to its size, with rare and magic enemies winning
// over normal ones nearby. Invalid if the mouse isn't on any.
//
static EntityID GetEnemyAtWorldPos(SystemContext const& context, Vec2 const& worldPos)
{
	auto& healthStorage = context.GetArrayStorageConst<CHealth>();
	auto& renderStorage = context.GetArrayStorageConst<CRender>();
	auto& enemyStorage = context.GetArrayStorageConst<CEnemy>();

	EntityID bestEnemy = EntityID::Invalid;
	float bestScore = FLT_MAX;
	for (auto it = context.Iterate<CEnemy, CHealth, CRender>(); it.IsValid(); ++it)
	{
		CRender const& render = renderStorage[it];
		if (!render.GetIsInCameraView())
		{
			continue;
		}

		CHealth const& health = healthStorage[it];
		if (health.GetHealthReachedZero())
		{
			continue;
		}

		float const pickRadius = MathUtils::Max(render.m_renderRadius, MIN_ENEMY_PICK_RADIUS);
		float const normalizedDistance = worldPos.GetDistanceTo(render.GetRenderPosition()) / pickRadius;
		if (normalizedDistance > 1.f)
		{
			continue;
		}

		CEnemy const& enemy = enemyStorage[it];
		float const score = normalizedDistance / GetEnemyRarityWeight(enemy);
		if (score < bestScore)
		{
			bestScore = score;
			bestEnemy = it.GetEntityID();
		}
	}
	return bestEnemy;
}



//----------------------------------------------------------------------------------------------------------------------
// Towers win over enemies walking past them
//
static EntityID GetInspectableAtWorldPos(SystemContext const& context, Vec2 const& worldPos)
{
	EntityID const tower = GetTowerAtWorldPos(context, worldPos);
	if (tower != EntityID::Invalid)
	{
		return tower;
	}
	return GetEnemyAtWorldPos(context, worldPos);
}



//----------------------------------------------------------------------------------------------------------------------
// False once a tower is sold or an enemy dies, so its card goes away
//
static bool IsStillInspectable(SystemContext const& context, EntityID entity)
{
	if (entity == EntityID::Invalid || !context.IsValid(entity))
	{
		return false;
	}
	if (context.GetComponentConst<CPlaceable>(entity))
	{
		return true;
	}
	CHealth const* health = context.GetComponentConst<CHealth>(entity);
	return health && !health->GetHealthReachedZero();
}



//----------------------------------------------------------------------------------------------------------------------
static void MultiplyGameSpeed(RunData& runData, float multiplier)
{
	runData.m_currentTimeDilation = MathUtils::Clamp(runData.m_currentTimeDilation * multiplier, StaticGameSettings::s_minTimeDilation, StaticGameSettings::s_maxTimeDilation);
}



//----------------------------------------------------------------------------------------------------------------------
// The game is paused while choosing
//
static void ToggleModifierChoice(RunData& runData, GameState& gameState)
{
	runData.m_wantsModifierChoice = !runData.m_wantsModifierChoice;
	if (runData.m_wantsModifierChoice != gameState.IsPaused())
	{
		gameState.TogglePaused();
	}
}



//----------------------------------------------------------------------------------------------------------------------
// The game is paused while it's open
//
static void OpenPauseMenu(SCUserInterface& userInterface, GameState& gameState)
{
	userInterface.m_isPauseMenuOpen = true;
	userInterface.m_isSettingsOpen = false;
	if (!gameState.IsPaused())
	{
		gameState.TogglePaused();
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Always unpauses, even if the game was already paused when it opened
//
static void ClosePauseMenu(SCUserInterface& userInterface, GameState& gameState)
{
	userInterface.m_isPauseMenuOpen = false;
	if (gameState.IsPaused())
	{
		gameState.TogglePaused();
	}
}



//----------------------------------------------------------------------------------------------------------------------
// The click that placed, swirled or topped a tower went down. It turns into painting if it's dragged, see UpdatePainting
//
static void StartPaintStroke(SCInputSystem& scInput, Vec2 const& clickWorldPos)
{
	scInput.m_isPlacementClickHeld = true;
	scInput.m_isPainting = false;
	scInput.m_placementClickWorldPos = clickWorldPos;
	scInput.m_lastPaintWorldPos = clickWorldPos;
	scInput.m_paintedBotLefts.clear();
	scInput.m_paintedSwirls.clear();
}



//----------------------------------------------------------------------------------------------------------------------
static void EndPaintStroke(SCInputSystem& scInput)
{
	scInput.m_isPlacementClickHeld = false;
	scInput.m_isPainting = false;
	scInput.m_paintedBotLefts.clear();
	scInput.m_paintedSwirls.clear();
}



//----------------------------------------------------------------------------------------------------------------------
// Picks a tower to place, or puts it back if it's already picked
//
static void ToggleSelectedTower(SCInputSystem& scInput, int towerIndex)
{
	if (scInput.m_toppingIndex != -1) // Or a stroke of the topping would go on with the tower
	{
		scInput.m_toppingIndex = -1;
		EndPaintStroke(scInput);
	}
	scInput.m_towerPlacementIndex = scInput.m_towerPlacementIndex == towerIndex ? -1 : towerIndex;
}



//----------------------------------------------------------------------------------------------------------------------
// The same for a topping to put on towers
//
static void ToggleSelectedTopping(SCInputSystem& scInput, int toppingIndex)
{
	EndPaintStroke(scInput);
	scInput.m_towerPlacementIndex = -1;
	scInput.m_toppingIndex = scInput.m_toppingIndex == toppingIndex ? -1 : toppingIndex;
}



//----------------------------------------------------------------------------------------------------------------------
// Puts back the picked tower or topping
//
static void ClearSelection(SCInputSystem& scInput)
{
	EndPaintStroke(scInput);
	scInput.m_towerPlacementIndex = -1;
	scInput.m_toppingIndex = -1;
}



//----------------------------------------------------------------------------------------------------------------------
// The placing click let go. Like a single click, the tower or topping stays picked only while Shift is held.
//
static void ReleasePlacementClick(SCInputSystem& scInput, bool isShiftDown)
{
	EndPaintStroke(scInput);
	if (!isShiftDown)
	{
		ClearSelection(scInput);
	}
}



//----------------------------------------------------------------------------------------------------------------------
static bool WasPaintedThisStroke(SCInputSystem const& scInput, IntVec2 const& botLeftTileCoords)
{
	std::vector<IntVec2> const& paintedBotLefts = scInput.m_paintedBotLefts;
	return std::find(paintedBotLefts.begin(), paintedBotLefts.end(), botLeftTileCoords) != paintedBotLefts.end();
}



//----------------------------------------------------------------------------------------------------------------------
static bool WasSwirledThisStroke(SCInputSystem const& scInput, EntityID tower)
{
	std::vector<EntityID> const& paintedSwirls = scInput.m_paintedSwirls;
	return std::find(paintedSwirls.begin(), paintedSwirls.end(), tower) != paintedSwirls.end();
}



//----------------------------------------------------------------------------------------------------------------------
// One dab of the brush: swirls the picked tower into the tower here, or places it if the spot is empty. Each spot and each
// tower is tried once per stroke, and only while there's gold for it. STowerSpawner still has the final say, quietly.
//
static void PaintTowerAt(Vec2 const& worldPos, SystemContext const& context)
{
	// Read Dependencies
	SCWorld const& world = context.GetSingletonConst<SCWorld>();
	RunData const& runData = *context.GetSingletonConst<SCRunData>().m_data;

	// Write Dependencies
	SCInputSystem& scInput = context.GetSingleton<SCInputSystem>();
	SCEntityFactory& factory = context.GetSingleton<SCEntityFactory>();

	int const placeableIndex = scInput.m_towerPlacementIndex;
	PlaceableTower const& tower = runData.m_placeableTowers[placeableIndex];

	EntityID const towerUnderBrush = world.GetTileOccupant(SCWorld::GetTileCoordsAtWorldPosClamped(worldPos));
	if (towerUnderBrush != EntityID::Invalid)
	{
		if (WasSwirledThisStroke(scInput, towerUnderBrush))
		{
			return;
		}

		// Don't swirl into towers this stroke just placed
		CPlaceable const* placeable = context.GetComponentConst<CPlaceable>(towerUnderBrush);
		if (!placeable || WasPaintedThisStroke(scInput, placeable->m_botLeftTile))
		{
			return;
		}

		if (!SInput::CanAffordSwirl(tower, runData))
		{
			return; // Tried again if the brush comes back once there's gold
		}

		TowerSwirlRequest request = MakePlayerSwirlRequest(placeableIndex, towerUnderBrush, worldPos, runData);
		request.m_isPainted = true;
		factory.m_towerSwirls.push_back(request);
		scInput.m_paintedSwirls.push_back(towerUnderBrush);
		return;
	}

	TowerPlacementRequest request = MakePlayerPlacementRequest(placeableIndex, worldPos, world, runData);
	if (WasPaintedThisStroke(scInput, request.m_botLeftTileCoords))
	{
		return;
	}
	if (!request.m_canAfford)
	{
		return; // Tried again if the brush comes back once there's gold
	}
	if (!world.DoTilesInRegionMatchQuery(request.m_botLeftTileCoords, request.m_topRightTileCoords, request.m_tileTagQuery))
	{
		return; // Taken, or can't be built on
	}

	request.m_isPainted = true;
	factory.m_towerPlacements.push_back(request);
	scInput.m_paintedBotLefts.push_back(request.m_botLeftTileCoords);
}



//----------------------------------------------------------------------------------------------------------------------
// STowerSpawner checks whether it can be done, and says why not unless it's painted
//
static void RequestTopping(SystemContext const& context, EntityID tower, Name topping, bool isPainted)
{
	// The tower spawner doesn't run while paused, so requests can pile up. The first topping for a tower wins, same as unpaused.
	SCEntityFactory& factory = context.GetSingleton<SCEntityFactory>();
	for (TowerToppingRequest const& request : factory.m_towerToppings)
	{
		if (request.m_towerEntityID == tower)
		{
			return;
		}
	}

	TowerToppingRequest request;
	request.m_towerEntityID = tower;
	request.m_topping = topping;
	request.m_isPainted = isPainted;
	factory.m_towerToppings.push_back(request);
}



//----------------------------------------------------------------------------------------------------------------------
// One dab of the topping brush: puts the picked topping on the tower here, and skips anything that can't take it
//
static void PaintToppingAt(Vec2 const& worldPos, ToppingDef const& toppingDef, SystemContext const& context)
{
	SCWorld const& world = context.GetSingletonConst<SCWorld>();
	EntityID const tower = world.GetTileOccupant(SCWorld::GetTileCoordsAtWorldPosClamped(worldPos));
	if (STowerSpawner::CanAddTopping(tower, toppingDef.m_name, context) == TowerToppingResult::Success)
	{
		RequestTopping(context, tower, toppingDef.m_name, true);
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Once the placing click has been dragged far enough, paints the picked tower or topping everywhere the mouse goes.
// Steps along the line from where the brush was last frame, so a fast drag doesn't leave gaps.
//
static void UpdatePainting(SystemContext const& context, bool isMouseOverUI)
{
	// Read Dependencies
	RunData const& runData = *context.GetSingletonConst<SCRunData>().m_data;

	// Write Dependencies
	SCInputSystem& scInput = context.GetSingleton<SCInputSystem>();
	InputSystem const& inputSystem = *scInput.GetInputSystem();

	if (!scInput.m_isPlacementClickHeld)
	{
		return;
	}
	ToppingDef const* toppingDef = runData.GetUnlockedTopping(scInput.m_toppingIndex);
	if (scInput.m_towerPlacementIndex == -1 && toppingDef == nullptr) // Canceled while held
	{
		EndPaintStroke(scInput);
		return;
	}
	if (!inputSystem.IsMouseButtonDown(0)) // The release was missed, eg. the window lost focus
	{
		ReleasePlacementClick(scInput, inputSystem.IsKeyDown(KeyCode::Shift));
		return;
	}

	Vec2 const mouseWorldPos = scInput.m_mouseWorldLocation;
	if (!scInput.m_isPainting)
	{
		bool const wasDragged = mouseWorldPos.GetDistanceTo(scInput.m_placementClickWorldPos) > PAINT_DRAG_DISTANCE;
		if (!wasDragged)
		{
			return;
		}
		scInput.m_isPainting = true;
	}

	// No painting under the UI, or along the line across it once the mouse comes back out
	if (isMouseOverUI)
	{
		scInput.m_lastPaintWorldPos = mouseWorldPos;
		return;
	}

	Vec2 const strokeStart = scInput.m_lastPaintWorldPos;
	Vec2 const strokeDelta = mouseWorldPos - strokeStart;
	int const numSteps = std::max(1, static_cast<int>(std::ceil(strokeDelta.GetLength() / PAINT_STEP_DISTANCE)));
	for (int step = 1; step <= numSteps; ++step)
	{
		float const t = static_cast<float>(step) / static_cast<float>(numSteps);
		Vec2 const brushPos = strokeStart + strokeDelta * t;
		if (toppingDef)
		{
			PaintToppingAt(brushPos, *toppingDef, context);
		}
		else
		{
			PaintTowerAt(brushPos, context);
		}
	}
	scInput.m_lastPaintWorldPos = mouseWorldPos;
}



//----------------------------------------------------------------------------------------------------------------------
// The tower's placeable, if it's a tower with a target priority, else null
//
static CPlaceable* GetTargetPriorityPlaceable(SystemContext const& context, EntityID tower)
{
	if (!context.IsValid(tower))
	{
		return nullptr;
	}
	CAbility const* ability = context.GetComponentConst<CAbility>(tower);
	if (ability == nullptr || !ability->UsesTargetPriority())
	{
		return nullptr;
	}
	return context.GetComponent<CPlaceable>(tower);
}



//----------------------------------------------------------------------------------------------------------------------
// The pinned tower's, or the one under the mouse if the pinned entity doesn't have one and the mouse isn't over the UI
//
static void CycleTargetPriority(SystemContext const& context, Vec2 const& mouseWorldPos, bool isMouseOverUI)
{
	SCInputSystem const& scInput = context.GetSingletonConst<SCInputSystem>();
	CPlaceable* placeable = GetTargetPriorityPlaceable(context, scInput.m_pinnedEntity);
	if (placeable == nullptr && !isMouseOverUI)
	{
		placeable = GetTargetPriorityPlaceable(context, GetTowerAtWorldPos(context, mouseWorldPos));
	}
	if (placeable == nullptr)
	{
		return;
	}
	placeable->m_targetPriority = TargetPriorityUtils::GetNext(placeable->m_targetPriority);
}



//----------------------------------------------------------------------------------------------------------------------
// Does what was clicked in the UI this frame, see SGameUI
//
static void HandleUIRequests(SystemContext const& context)
{
	// Write Dependencies
	SCInputSystem& scInput = context.GetSingleton<SCInputSystem>();
	RunData& runData = *context.GetSingleton<SCRunData>().m_data;
	SCGameState& scGameState = context.GetSingleton<SCGameState>();
	GameState& gameState = *scGameState.m_gameState;
	SCUserInterface& userInterface = context.GetSingleton<SCUserInterface>();
	UserInterfaceRequests const& requests = userInterface.m_requests;

	if (requests.m_towerIndex != -1)
	{
		ToggleSelectedTower(scInput, requests.m_towerIndex);
	}
	if (requests.m_toppingIndex != -1)
	{
		ToggleSelectedTopping(scInput, requests.m_toppingIndex);
	}
	if (requests.m_modifierChoice != -1)
	{
		scInput.m_modifierChoice = requests.m_modifierChoice;
	}
	if (requests.m_modifierReroll != -1)
	{
		scInput.m_modifierReroll = requests.m_modifierReroll;
	}
	if (requests.m_modifierBanish != -1)
	{
		scInput.m_modifierBanish = requests.m_modifierBanish;
	}
	if (requests.m_targetPriority.has_value())
	{
		CPlaceable* placeable = GetTargetPriorityPlaceable(context, scInput.m_pinnedEntity);
		if (placeable != nullptr)
		{
			placeable->m_targetPriority = *requests.m_targetPriority;
		}
	}
	if (requests.m_speedUp)
	{
		MultiplyGameSpeed(runData, 2.f);
	}
	if (requests.m_slowDown)
	{
		MultiplyGameSpeed(runData, 0.5f);
	}
	if (requests.m_toggleModifierChoice)
	{
		ToggleModifierChoice(runData, gameState);
	}
	if (requests.m_resume)
	{
		ClosePauseMenu(userInterface, gameState);
	}
	if (requests.m_save)
	{
		scGameState.m_requestedSaveFilepath = SaveGame::s_defaultFilepath;
	}
	if (requests.m_exitToMainMenu)
	{
		// Even with auto save off, so that leaving never loses anything. The state doesn't change until the next frame starts,
		// so this frame's save still happens.
		scGameState.m_requestedSaveFilepath = SaveGame::s_defaultFilepath;
		gameState.RequestStateChange("MainMenu", true);
	}
	if (requests.m_leaveFinishedMission)
	{
		NamedProperties missionOverProps;
		context.GetSingleton<SCEventSystem>().GetEventSystem()->FireEvent("MissionOver", missionOverProps);
	}
}



//----------------------------------------------------------------------------------------------------------------------
static void HandleModifierChoiceKeys(InputEvent const& event, KeyBindings const& keyBindings, SCInputSystem& scInput)
{
	if (scInput.m_modifierChoice != -1)
	{
		return; // Already picked this frame
	}

	if (event.WasKeyJustPressed(keyBindings.GetKey(GameAction::ModifierChoice0)))
	{
		scInput.m_modifierChoice = 0;
	}
	else if (event.WasKeyJustPressed(keyBindings.GetKey(GameAction::ModifierChoice1)))
	{
		scInput.m_modifierChoice = 1;
	}
	else if (event.WasKeyJustPressed(keyBindings.GetKey(GameAction::ModifierChoice2)))
	{
		scInput.m_modifierChoice = 2;
	}
}



//----------------------------------------------------------------------------------------------------------------------
static void HandleSelectionKeys(InputEvent const& event, KeyBindings const& keyBindings, RunData const& runData, SCInputSystem& scInput)
{
	// Tower Selection
	for (int towerIndex = 0; towerIndex < static_cast<int>(runData.m_placeableTowers.size()); ++towerIndex)
	{
		PlaceableTower const& towerInfo = runData.m_placeableTowers[towerIndex];
		if (towerInfo.m_towerName == Name::Invalid)
		{
			continue;
		}

		if (event.WasKeyJustPressed(keyBindings.GetKey(KeyBindings::GetTowerAction(towerIndex))))
		{
			ToggleSelectedTower(scInput, towerIndex);
			break;
		}
	}

	// Topping Selection
	for (int toppingIndex = 0; toppingIndex < runData.GetNumUnlockedToppings(); ++toppingIndex)
	{
		if (event.WasKeyJustPressed(keyBindings.GetKey(KeyBindings::GetToppingAction(toppingIndex))))
		{
			ToggleSelectedTopping(scInput, toppingIndex);
			break;
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Places the picked tower, swirls it onto the tower that was clicked, or puts the picked topping on that tower
//
static void HandlePlacementClick(SystemContext const& context, Vec2 const& mouseWorldLocation, ToppingDef const* selectedTopping)
{
	SCWorld const& world = context.GetSingletonConst<SCWorld>();
	RunData const& runData = *context.GetSingletonConst<SCRunData>().m_data;
	SCInputSystem& scInput = context.GetSingleton<SCInputSystem>();
	SCEntityFactory& factory = context.GetSingleton<SCEntityFactory>();

	// The tower or topping stays picked until the click is let go, in case it turns into painting, see UpdatePainting
	StartPaintStroke(scInput, mouseWorldLocation);
	EntityID const clickedTower = GetTowerAtWorldPos(context, mouseWorldLocation);
	if (selectedTopping)
	{
		if (clickedTower != EntityID::Invalid)
		{
			RequestTopping(context, clickedTower, selectedTopping->m_name, false);
		}
	}
	else if (clickedTower == EntityID::Invalid)
	{
		TowerPlacementRequest const request = MakePlayerPlacementRequest(scInput.m_towerPlacementIndex, mouseWorldLocation, world, runData);
		factory.m_towerPlacements.push_back(request);
		scInput.m_paintedBotLefts.push_back(request.m_botLeftTileCoords);
	}
	else
	{
		factory.m_towerSwirls.push_back(MakePlayerSwirlRequest(scInput.m_towerPlacementIndex, clickedTower, mouseWorldLocation, runData));
		scInput.m_paintedSwirls.push_back(clickedTower);
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Clicks and Escape, which place, cancel or pin something depending on what is picked. Returns false if the player opened
// the pause menu.
//
static bool HandleWorldInput(InputEvent const& event, SystemContext const& context, Vec2 const& mouseWorldLocation, bool isMouseOverUI)
{
	RunData const& runData = *context.GetSingletonConst<SCRunData>().m_data;
	SCInputSystem& scInput = context.GetSingleton<SCInputSystem>();

	// Tower Placement, or putting on a topping
	ToppingDef const* selectedTopping = runData.GetUnlockedTopping(scInput.m_toppingIndex);
	if (scInput.m_towerPlacementIndex != -1 || selectedTopping)
	{
		if (event.WasMouseButtonJustPressed(0) && !isMouseOverUI)
		{
			HandlePlacementClick(context, mouseWorldLocation, selectedTopping);
		}
		else if (event.WasMouseButtonJustReleased(0) && scInput.m_isPlacementClickHeld)
		{
			ReleasePlacementClick(scInput, event.IsKeyDown(KeyCode::Shift));
		}
		else if (event.WasMouseButtonJustPressed(1) || event.WasKeyJustPressed(KeyCode::Escape) || event.WasKeyJustReleased(KeyCode::Shift))
		{
			ClearSelection(scInput);
		}
		return true;
	}

	if (event.WasKeyJustPressed(KeyCode::Escape))
	{
		if (scInput.m_pinnedEntity == EntityID::Invalid)
		{
			SCUserInterface& userInterface = context.GetSingleton<SCUserInterface>();
			GameState& gameState = *context.GetSingleton<SCGameState>().m_gameState;

			OpenPauseMenu(userInterface, gameState);
			return false;
		}
		scInput.m_pinnedEntity = EntityID::Invalid; // Unpins first, like it cancels placing a tower
	}
	else if (event.WasMouseButtonJustPressed(0) && !isMouseOverUI)
	{
		scInput.m_pinnedEntity = GetInspectableAtWorldPos(context, mouseWorldLocation); // Clicking nothing unpins
	}
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
// Handles one key or button press/release. Called for each one in order, so on a slow frame where several happened, each
// sees the changes made by the ones before it. Returns false to ignore the rest, if the player opened the pause menu.
//
static bool HandleInputEvent(InputEvent const& event, SystemContext const& context)
{
	// Read Dependencies
	SCWaves const& waves = context.GetSingletonConst<SCWaves>();
	SCCamera const& camera = context.GetSingletonConst<SCCamera>();
	UIContext const& ui = context.GetSingletonConst<SCUserInterface>().m_ui;
	KeyBindings const& keyBindings = g_userSettings.m_keyBindings;

	// Write Dependencies
	SCInputSystem& scInput = context.GetSingleton<SCInputSystem>();
	SCEntityFactory& factory = context.GetSingleton<SCEntityFactory>();
	RunData& runData = *context.GetSingleton<SCRunData>().m_data;
	GameState& gameState = *context.GetSingleton<SCGameState>().m_gameState;

	// Save
	if (event.WasKeyJustPressed('S') && event.IsKeyDown(KeyCode::Ctrl))
	{
		context.GetSingleton<SCGameState>().m_requestedSaveFilepath = SaveGame::s_defaultFilepath;
		return true;
	}

	// Game speed up/slow down
	if (event.WasKeyJustPressed(keyBindings.GetKey(GameAction::SpeedUp)))
	{
		MultiplyGameSpeed(runData, 2.f);
	}
	else if (event.WasKeyJustPressed(keyBindings.GetKey(GameAction::SlowDown)))
	{
		MultiplyGameSpeed(runData, 0.5f);
	}

	bool const wantedModifierChoice = runData.m_wantsModifierChoice;
	bool const hasModifierChoices = runData.GetIntAttribute(AttributeNames::ModifierChoices) > 0;
	bool const canChooseModifier = hasModifierChoices && (runData.m_numActiveModifierChoices > 0 || runData.HasModifiersToOffer());
	if ((event.WasKeyJustPressed(keyBindings.GetKey(GameAction::ToggleModifiers)) && canChooseModifier) // Toggles mod selection, same as the button
		|| (runData.m_wantsModifierChoice && event.WasKeyJustPressed(KeyCode::Escape))) // Esc to cancel mod selection
	{
		ToggleModifierChoice(runData, gameState);
	}

	// Run Modifier input
	if (wantedModifierChoice)
	{
		HandleModifierChoiceKeys(event, keyBindings, scInput);
		return true; // Don't allow most input, to force player to choose an option.
	}

	// HUD Toggle
	if (event.WasKeyJustPressed(keyBindings.GetKey(GameAction::ToggleHud)))
	{
		SCRenderer& scRenderer = context.GetSingleton<SCRenderer>();
		scRenderer.m_isHudEnabled = !scRenderer.m_isHudEnabled;
	}

	if (SInput::IsGameOver(waves, runData))
	{
		return true; // Leaving the mission goes through the UI
	}

	HandleSelectionKeys(event, keyBindings, runData, scInput);

	// Where the mouse was for this event, which on a slow frame isn't where it is now
	Vec2 const mouseWorldLocation = camera.m_worldCamera.ScreenToWorldOrtho(event.GetMouseClientRelativePosition());
	bool const isMouseOverUI = ui.IsPointOverUI(event.GetMouseClientRelativePosition()); // Then it isn't pointing at the world behind it
	if (!HandleWorldInput(event, context, mouseWorldLocation, isMouseOverUI))
	{
		return false;
	}

	// Pause
	if (event.WasKeyJustPressed(keyBindings.GetKey(GameAction::Pause)))
	{
		gameState.TogglePaused();
	}

	// Sell
	if (event.WasKeyJustPressed(keyBindings.GetKey(GameAction::SellTower)) && !isMouseOverUI)
	{
		EntityID const tower = GetTowerAtWorldPos(context, mouseWorldLocation);
		if (tower != EntityID::Invalid)
		{
			factory.m_towerRemovals.push_back(TowerRemovalRequest{ tower, mouseWorldLocation, true });
		}
	}

	// Target priority
	if (event.WasKeyJustPressed(keyBindings.GetKey(GameAction::CycleTargetPriority)))
	{
		CycleTargetPriority(context, mouseWorldLocation, isMouseOverUI);
	}
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
// The mouse at that edge of the screen, the arrow key, or the bound key. Not with Ctrl, because Ctrl+S saves, etc.
//
static bool IsPanning(InputSystem const& inputSystem, bool isMouseAtEdge, KeyCode arrowKey, GameAction action)
{
	if (isMouseAtEdge || inputSystem.IsKeyDown(arrowKey))
	{
		return true;
	}
	return inputSystem.IsKeyDown(g_userSettings.m_keyBindings.GetKey(action)) && !inputSystem.IsKeyDown(KeyCode::Ctrl);
}



//----------------------------------------------------------------------------------------------------------------------
// Over the UI, the mouse has to be right at the edge of the screen to pan, so that using a button in the corner doesn't
// move the camera.
//
static void UpdateCameraInput(SCCamera& camera, InputSystem const& inputSystem, Vec2 const& relMousePos, bool isMouseOverUI)
{
	float const edgePanSize = isMouseOverUI ? 0.005f : 0.05f;
	camera.m_frameZoomDelta = isMouseOverUI ? 0 : inputSystem.GetMouseWheelChange();
	camera.m_framePanDirection = Vec2::ZeroVector;
	camera.m_relativeZoomFocusPoint = relMousePos;
	if (IsPanning(inputSystem, relMousePos.x < edgePanSize, KeyCode::Left, GameAction::PanLeft))
	{
		camera.m_framePanDirection.x = -1.f;
	}
	if (IsPanning(inputSystem, relMousePos.x > 1.f - edgePanSize, KeyCode::Right, GameAction::PanRight))
	{
		camera.m_framePanDirection.x = 1.f;
	}
	if (IsPanning(inputSystem, relMousePos.y < edgePanSize, KeyCode::Down, GameAction::PanDown))
	{
		camera.m_framePanDirection.y = -1.f;
	}
	if (IsPanning(inputSystem, relMousePos.y > 1.f - edgePanSize, KeyCode::Up, GameAction::PanUp))
	{
		camera.m_framePanDirection.y = 1.f;
	}
}



//----------------------------------------------------------------------------------------------------------------------
// What the mouse is over, and the preview of what a click would place or swirl there
//
static void UpdateHover(SystemContext const& context)
{
	SCWorld const& world = context.GetSingletonConst<SCWorld>();
	RunData const& runData = *context.GetSingletonConst<SCRunData>().m_data;
	SCInputSystem& scInput = context.GetSingleton<SCInputSystem>();

	scInput.m_towerUnderCursor = GetTowerAtWorldPos(context, scInput.m_mouseWorldLocation);
	scInput.m_inspectedEntity = EntityID::Invalid;
	if (scInput.m_towerPlacementIndex == -1)
	{
		if (scInput.m_toppingIndex == -1)
		{
			bool const isOverTower = scInput.m_towerUnderCursor != EntityID::Invalid;
			scInput.m_inspectedEntity = isOverTower ? scInput.m_towerUnderCursor : GetEnemyAtWorldPos(context, scInput.m_mouseWorldLocation);
		}
		return;
	}

	// Placement or swirl preview
	if (scInput.m_towerUnderCursor == EntityID::Invalid)
	{
		scInput.m_towerPlacementRequest = MakePlayerPlacementRequest(scInput.m_towerPlacementIndex, scInput.m_mouseWorldLocation, world, runData);
	}
	else // Swirl if possible
	{
		scInput.m_towerSwirlRequest = MakePlayerSwirlRequest(scInput.m_towerPlacementIndex, scInput.m_towerUnderCursor, scInput.m_mouseWorldLocation, runData);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SInput::Run(SystemContext const& context) const
{
	// Read Dependencies
	SCWindow const& scWindow = context.GetSingletonConst<SCWindow>();
	SCWorld const& world = context.GetSingletonConst<SCWorld>();
	SCWaves const& waves = context.GetSingletonConst<SCWaves>();
	SCUserInterface const& userInterface = context.GetSingletonConst<SCUserInterface>();
	SCRunData const& scRunData = context.GetSingletonConst<SCRunData>();
	RunData const& runData = *scRunData.m_data;

	// Write Dependencies
	SCCamera& camera = context.GetSingleton<SCCamera>();
	SCInputSystem& scInput = context.GetSingleton<SCInputSystem>();
	GameState const& gameState = *context.GetSingleton<SCGameState>().m_gameState;

	Window const& window = *scWindow.GetWindow();
	InputSystem const& inputSystem = *scInput.GetInputSystem();

	scInput.m_towerSwirlRequest = TowerSwirlRequest();
	scInput.m_towerPlacementRequest = TowerPlacementRequest();
	scInput.m_modifierChoice = -1;
	scInput.m_modifierReroll = -1;
	scInput.m_modifierBanish = -1;
	if (!IsStillInspectable(context, scInput.m_pinnedEntity))
	{
		scInput.m_pinnedEntity = EntityID::Invalid;
	}

	if (!window.HasFocus())
	{
		return;
	}

	// Everything in the pause menu goes through the UI, even its keys. Checked before handling the requests, so the Escape that
	// leaves it doesn't also open it again.
	bool const wasPauseMenuOpen = userInterface.m_isPauseMenuOpen;
	HandleUIRequests(context);
	if (wasPauseMenuOpen)
	{
		scInput.m_towerUnderCursor = EntityID::Invalid;
		scInput.m_inspectedEntity = EntityID::Invalid;
		return;
	}

	Vec2 const relMousePos = inputSystem.GetMouseClientRelativePosition();
	bool const isMouseOverUI = userInterface.m_ui.IsPointOverUI(relMousePos);
	UpdateCameraInput(camera, inputSystem, relMousePos, isMouseOverUI);

	// Update mouse position
	scInput.m_mouseViewportRelativePos = relMousePos;
	scInput.m_mouseWorldLocation = camera.m_worldCamera.ScreenToWorldOrtho(relMousePos);
	scInput.m_mouseTileCoords = world.GetTileCoordsAtWorldPosClamped(scInput.m_mouseWorldLocation);
	scInput.m_mouseIntersectionCoords = world.GetTileIntersectionCoordsAtWorldPos(scInput.m_mouseWorldLocation);

	for (InputEvent const& event : inputSystem.GetFrameEvents())
	{
		if (!HandleInputEvent(event, context))
		{
			return;
		}
	}

	if (runData.m_wantsModifierChoice)
	{
		scInput.m_towerUnderCursor = EntityID::Invalid; // Or its preview stays up behind the cards
		return;
	}

	if (IsGameOver(waves, runData))
	{
		ClearSelection(scInput);
		scInput.m_pinnedEntity = EntityID::Invalid;
		scInput.m_inspectedEntity = EntityID::Invalid;
		return;
	}

	if (!gameState.IsPaused())
	{
		gameState.m_clock->SetLocalTimeDilation(runData.m_currentTimeDilation);
	}

	UpdatePainting(context, isMouseOverUI);

	if (isMouseOverUI)
	{
		scInput.m_towerUnderCursor = EntityID::Invalid;
		scInput.m_inspectedEntity = EntityID::Invalid;
		return;
	}

	UpdateHover(context);
}



//----------------------------------------------------------------------------------------------------------------------
bool SInput::CanAffordTower(PlaceableTower const& tower, RunData const& runData)
{
	float gold = runData.GetFloatAttribute(AttributeNames::Gold, 0.f);
	float creditLimit = runData.GetFloatAttribute(AttributeNames::CreditLimit, 0.f);
	return gold + creditLimit >= tower.m_cost;
}



//----------------------------------------------------------------------------------------------------------------------
bool SInput::CanAffordSwirl(PlaceableTower const& tower, RunData const& runData)
{
	float gold = runData.GetFloatAttribute(AttributeNames::Gold, 0.f);
	float creditLimit = runData.GetFloatAttribute(AttributeNames::CreditLimit, 0.f);
	float swirlCost = StaticGameSettings::s_baseSwirlCost + tower.m_cost;
	return (gold + creditLimit) >= swirlCost;
}



//----------------------------------------------------------------------------------------------------------------------
bool SInput::CanAffordTopping(RunData const& runData)
{
	float const gold = runData.GetFloatAttribute(AttributeNames::Gold, 0.f);
	float const creditLimit = runData.GetFloatAttribute(AttributeNames::CreditLimit, 0.f);
	return gold + creditLimit >= StaticGameSettings::s_baseToppingCost;
}



//----------------------------------------------------------------------------------------------------------------------
TowerPlacementRequest SInput::MakeTowerPlacementRequest(Name towerEntityName, Name flavorName, Vec2 const& worldPos, SCWorld const& world, bool isGenerated /*= false*/, float cost /*= 0.f*/, bool canAfford /*= true*/)
{
	TowerPlacementRequest info;
	info.m_towerEntityName = towerEntityName;
	info.m_flavorName = flavorName; // Not all towers have flavors
	info.m_isGenerated = isGenerated;
	info.m_cost = cost;
	info.m_canAfford = canAfford;

	EntityDef const* def = EntityDef::GetEntityDef(towerEntityName);
	ASSERT_OR_DIE(def != nullptr, "MakeTowerPlacementRequest: Invalid tower name for placement");
	ASSERT_OR_DIE(def->m_placeable.has_value(), "MakeTowerPlacementRequest: Tower entity def does not have a CPlaceable component");

	CPlaceable const& placeable = def->m_placeable.value();
	ASSERT_OR_DIE(placeable.m_dims.x > 0 && placeable.m_dims.y > 0, "MakeTowerPlacementRequest: Tower entity def has invalid dimensions");

	Vec2 halfDims = Vec2(static_cast<float>(placeable.m_dims.x) * 0.5f, static_cast<float>(placeable.m_dims.y) * 0.5f);
	Vec2 botLeft = worldPos - halfDims;
	IntVec2 botLeftIntersection = world.GetTileIntersectionCoordsAtWorldPos(botLeft); // Bot left has to sit neatly at a tile intersection - easier to calculate than the center
	info.m_botLeftTileCoords = botLeftIntersection;
	info.m_topRightTileCoords = botLeftIntersection + placeable.m_dims - IntVec2::OneVector;
	info.m_dims = placeable.m_dims;
	info.m_tileTagQuery = placeable.m_tileTagQuery;
	info.m_worldPos = world.GetWorldPosAtTileIntersectionCoords(botLeftIntersection) + halfDims;

	return info;
}



//----------------------------------------------------------------------------------------------------------------------
TowerSwirlRequest SInput::MakeTowerSwirlRequest(EntityID towerEntityID, Name flavorName, Vec2 const& worldPos, float cost, bool canAfford)
{
	float totalCost = StaticGameSettings::s_baseSwirlCost + cost;

	TowerSwirlRequest request;
	request.m_towerEntityID = towerEntityID;
	request.m_flavor = flavorName;
	request.m_worldPos = worldPos;
	request.m_cost = totalCost;
	request.m_canAfford = canAfford;
	return request;
}