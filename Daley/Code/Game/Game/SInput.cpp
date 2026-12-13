// Bradley Christensen - 2022-2026
#include "SInput.h"
#include "CommonNames.h"
#include "CPlaceable.h"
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
#include "SCWaves.h"
#include "SCWindow.h"
#include "SCWorld.h"
#include "UserSettings.h"
#include "Engine/Core/NamedProperties.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Events/EventSystem.h"
#include "Engine/Input/InputSystem.h"
#include "Engine/Math/Vec2.h"
#include "Engine/Time/Clock.h"
#include "Engine/Window/Window.h"



//----------------------------------------------------------------------------------------------------------------------




//----------------------------------------------------------------------------------------------------------------------
void SInput::Startup()
{
	AddWriteAllDependencies();

	SCRunData& scRunData = g_ecs->GetSingleton<SCRunData>();
	RunData& runData = *scRunData.m_data;

	SCGameState& game = g_ecs->GetSingleton<SCGameState>();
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
static bool IsGameOver(SCWaves const& waves, RunData const& runData)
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
// Handles one key or button press/release. Called for each one in order, so on a slow frame where several happened, each
// sees the changes made by the ones before it. Returns false if the player left the mission, to ignore the rest.
//
static bool HandleInputEvent(InputEvent const& event, bool wasPausedAtFrameStart, SystemContext const& context)
{
	// Read Dependencies
	SCWorld const& world = context.GetSingletonConst<SCWorld>();
	SCWaves const& waves = context.GetSingletonConst<SCWaves>();
	SCCamera const& camera = context.GetSingletonConst<SCCamera>();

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
	if (event.WasKeyJustPressed(KeyCode::Plus))
	{
		runData.m_currentTimeDilation *= 2.f;
		if (runData.m_currentTimeDilation > StaticGameSettings::s_maxTimeDilation)
		{
			runData.m_currentTimeDilation = StaticGameSettings::s_maxTimeDilation;
		}
	}
	else if (event.WasKeyJustPressed(KeyCode::Minus))
	{
		runData.m_currentTimeDilation *= 0.5f;
		if (runData.m_currentTimeDilation < StaticGameSettings::s_minTimeDilation)
		{
			runData.m_currentTimeDilation = StaticGameSettings::s_minTimeDilation;
		}
	}

	bool wantedModifierChoice = runData.m_wantsModifierChoice;
	if ((event.WasKeyJustPressed('M') && runData.GetIntAttribute(AttributeNames::ModifierChoices) > 0) // M to toggle mod selection
		|| (runData.m_wantsModifierChoice && event.WasKeyJustPressed(KeyCode::Escape))) // Esc to cancel mod selection
	{
		runData.m_wantsModifierChoice = !runData.m_wantsModifierChoice;
		if (runData.m_wantsModifierChoice && !gameState.IsPaused())
		{
			gameState.TogglePaused();
		}
		if (!runData.m_wantsModifierChoice && gameState.IsPaused())
		{
			gameState.TogglePaused();
		}
	}

	// Run Modifier input
	if (wantedModifierChoice)
	{
		if (scInput.m_modifierChoice != -1)
		{
			// Already picked this frame
		}
		else if (event.WasKeyJustPressed('1'))
		{
			scInput.m_modifierChoice = 0;
		}
		else if (event.WasKeyJustPressed('2'))
		{
			scInput.m_modifierChoice = 1;
		}
		else if (event.WasKeyJustPressed('3'))
		{
			scInput.m_modifierChoice = 2;
		}

		// Don't allow most input, to force player to choose an option.
		return true;
	}

	// HUD Toggle
	if (event.WasKeyJustPressed('H'))
	{
		SCRenderer& scRenderer = context.GetSingleton<SCRenderer>();
		scRenderer.m_isHudEnabled = !scRenderer.m_isHudEnabled;
	}

	if (IsGameOver(waves, runData))
	{
		if (event.WasKeyJustPressed(KeyCode::Space))
		{
			NamedProperties changeStateProps;
			context.GetSingleton<SCEventSystem>().GetEventSystem()->FireEvent("MissionOver", changeStateProps);
			return false;
		}
		return true;
	}

	// Tower Selection
	for (int towerIndex = 0; towerIndex < static_cast<int>(runData.m_placeableTowers.size()); ++towerIndex)
	{
		PlaceableTower const& towerInfo = runData.m_placeableTowers[towerIndex];
		if (towerInfo.m_towerName == Name::Invalid)
		{
			continue;
		}

		if (event.WasKeyJustPressed(towerInfo.m_hotkey))
		{
			if (scInput.m_towerPlacementIndex != towerIndex)
			{
				scInput.m_towerPlacementIndex = towerIndex;
			}
			else
			{
				scInput.m_towerPlacementIndex = -1;
			}
			break;
		}
	}

	// Where the mouse was for this event, which on a slow frame isn't where it is now
	Vec2 mouseWorldLocation = camera.m_worldCamera.ScreenToWorldOrtho(event.GetMouseClientRelativePosition());

	// Tower Placement
	if (scInput.m_towerPlacementIndex != -1)
	{
		if (event.WasMouseButtonJustPressed(0))
		{
			EntityID clickedTower = GetTowerAtWorldPos(context, mouseWorldLocation);
			if (clickedTower == EntityID::Invalid)
			{
				factory.m_towerPlacements.push_back(MakePlayerPlacementRequest(scInput.m_towerPlacementIndex, mouseWorldLocation, world, runData));
			}
			else
			{
				factory.m_towerSwirls.push_back(MakePlayerSwirlRequest(scInput.m_towerPlacementIndex, clickedTower, mouseWorldLocation, runData));
			}
			if (!event.IsKeyDown(KeyCode::Shift))
			{
				scInput.m_towerPlacementIndex = -1;
			}
		}
		else if (event.WasMouseButtonJustPressed(1) || event.WasKeyJustPressed(KeyCode::Escape) || event.WasKeyJustReleased(KeyCode::Shift))
		{
			scInput.m_towerPlacementIndex = -1;
		}
	}
	else if (event.WasKeyJustPressed(KeyCode::Escape))
	{
		if (!gameState.IsPaused())
		{
			gameState.TogglePaused();
		}
		else if (wasPausedAtFrameStart) // Otherwise pressing Escape twice during a hitch would quit before the pause is ever seen
		{
			// Pausing already saved, but this catches anything done while paused. The state doesn't change until the next frame
			// starts, so this frame's save still happens.
			if (g_userSettings.m_isAutoSaveOn)
			{
				context.GetSingleton<SCGameState>().m_requestedSaveFilepath = SaveGame::s_defaultFilepath;
			}
			gameState.RequestStateChange("MainMenu", true);
			return false;
		}
	}

	// Pause
	if (event.WasKeyJustPressed(KeyCode::Space))
	{
		gameState.TogglePaused();
	}

	// Sell
	if (event.WasKeyJustPressed('Z'))
	{
		EntityID tower = GetTowerAtWorldPos(context, mouseWorldLocation);
		if (tower != EntityID::Invalid)
		{
			factory.m_towerRemovals.push_back(TowerRemovalRequest{ tower, mouseWorldLocation, true });
		}
	}
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
void SInput::Run(SystemContext const& context) const
{
	// Read Dependencies
	SCWindow const& scWindow = context.GetSingletonConst<SCWindow>();
	SCWorld const& world = context.GetSingletonConst<SCWorld>();
	SCWaves const& waves = context.GetSingletonConst<SCWaves>();

	// Write Dependencies
	SCCamera& camera = context.GetSingleton<SCCamera>();
	SCInputSystem& scInput = context.GetSingleton<SCInputSystem>();
	SCRunData& scRunData = context.GetSingleton<SCRunData>();
	RunData& runData = *scRunData.m_data;
	SCGameState& game = context.GetSingleton<SCGameState>();
	GameState& gameState = *game.m_gameState;

	Window const& window = *scWindow.GetWindow();
	InputSystem const& inputSystem = *scInput.GetInputSystem();

	scInput.m_towerSwirlRequest = TowerSwirlRequest();
	scInput.m_towerPlacementRequest = TowerPlacementRequest();
	scInput.m_modifierChoice = -1;

	if (!window.HasFocus())
	{
		return;
	}

	// Update Camera Location
	camera.m_frameZoomDelta = inputSystem.GetMouseWheelChange();
	camera.m_framePanDirection = Vec2::ZeroVector;
	camera.m_relativeZoomFocusPoint = inputSystem.GetMouseClientRelativePosition();
	if (inputSystem.GetMouseClientRelativePosition().x < 0.05f || inputSystem.IsKeyDown(KeyCode::Left) || (inputSystem.IsKeyDown('A') && !inputSystem.IsKeyDown(KeyCode::Ctrl)))
	{
		camera.m_framePanDirection.x = -1.f;
	}
	if (inputSystem.GetMouseClientRelativePosition().x > 0.95f || inputSystem.IsKeyDown(KeyCode::Right) || (inputSystem.IsKeyDown('D') && !inputSystem.IsKeyDown(KeyCode::Ctrl)))
	{
		camera.m_framePanDirection.x = 1.f;
	}
	if (inputSystem.GetMouseClientRelativePosition().y < 0.05f || inputSystem.IsKeyDown(KeyCode::Down) || (inputSystem.IsKeyDown('S') && !inputSystem.IsKeyDown(KeyCode::Ctrl)))
	{
		camera.m_framePanDirection.y = -1.f;
	}
	if (inputSystem.GetMouseClientRelativePosition().y > 0.95f || inputSystem.IsKeyDown(KeyCode::Up) || (inputSystem.IsKeyDown('W') && !inputSystem.IsKeyDown(KeyCode::Ctrl)))
	{
		camera.m_framePanDirection.y = 1.f;
	}

	// Update mouse position
	Vec2 relMousePos = inputSystem.GetMouseClientRelativePosition();
	scInput.m_mouseViewportRelativePos = relMousePos;
	scInput.m_mouseWorldLocation = camera.m_worldCamera.ScreenToWorldOrtho(relMousePos);
	scInput.m_mouseTileCoords = world.GetTileCoordsAtWorldPosClamped(scInput.m_mouseWorldLocation);
	scInput.m_mouseIntersectionCoords = world.GetTileIntersectionCoordsAtWorldPos(scInput.m_mouseWorldLocation);

	bool wasPausedAtFrameStart = gameState.IsPaused();
	for (InputEvent const& event : inputSystem.GetFrameEvents())
	{
		if (!HandleInputEvent(event, wasPausedAtFrameStart, context))
		{
			return;
		}
	}

	if (runData.m_wantsModifierChoice)
	{
		return;
	}

	if (IsGameOver(waves, runData))
	{
		scInput.m_towerPlacementIndex = -1;
		return;
	}

	if (!gameState.IsPaused())
	{
		gameState.m_clock->SetLocalTimeDilation(runData.m_currentTimeDilation);
	}

	scInput.m_towerUnderCursor = GetTowerAtWorldPos(context, scInput.m_mouseWorldLocation);

	// Placement or swirl preview
	if (scInput.m_towerPlacementIndex != -1)
	{
		if (scInput.m_towerUnderCursor == EntityID::Invalid)
		{
			scInput.m_towerPlacementRequest = MakePlayerPlacementRequest(scInput.m_towerPlacementIndex, scInput.m_mouseWorldLocation, world, runData);
		}
		else // Swirl if possible
		{
			scInput.m_towerSwirlRequest = MakePlayerSwirlRequest(scInput.m_towerPlacementIndex, scInput.m_towerUnderCursor, scInput.m_mouseWorldLocation, runData);
		}
	}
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