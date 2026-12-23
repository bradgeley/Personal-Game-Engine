// Bradley Christensen - 2022-2025
#pragma once
#include "TowerPlacementRequest.h"
#include "Engine/Math/IntVec2.h"
#include "Engine/Math/Vec2.h"
#include <vector>



class InputSystem;



//----------------------------------------------------------------------------------------------------------------------
class SCInputSystem
{
public:

	InputSystem const* GetInputSystem() const		{ return m_inputSystem; }
	InputSystem* GetInputSystem()					{ return m_inputSystem; }
	void SetInputSystem(InputSystem* inputSystem)	{ m_inputSystem = inputSystem; }

public:

	Vec2 m_mouseWorldLocation = Vec2::ZeroVector;				// Updated by SInput
	Vec2 m_mouseViewportRelativePos = Vec2::ZeroVector;			// Updated by SInput
	IntVec2 m_mouseTileCoords = IntVec2::ZeroVector;			// Updated by SInput
	IntVec2 m_mouseIntersectionCoords = IntVec2::ZeroVector;	// Updated by SInput

	EntityID m_towerUnderCursor = EntityID::Invalid;			// Updated by SInput
	EntityID m_inspectedEntity = EntityID::Invalid;			// The tower under the mouse, or else the enemy most likely meant. Updated by SInput
	EntityID m_pinnedEntity = EntityID::Invalid;			// Clicked on, so its card stays up while the mouse is elsewhere. Updated by SInput

	int m_towerPlacementIndex = -1;	// Index into SCEntityFactory::m_towerPlacements
	int m_toppingIndex = -1;		// The topping picked to put on towers. Index into RunData::m_unlockedToppings. Never at the same time as a tower
	TowerPlacementRequest m_towerPlacementRequest;
	TowerSwirlRequest m_towerSwirlRequest;

	// Painting: dragging the placing click keeps placing the picked tower or topping under the mouse. Updated by SInput
	bool m_isPlacementClickHeld = false;			// The click that placed, swirled or topped a tower is still down
	bool m_isPainting = false;						// Dragged far enough to start painting
	Vec2 m_placementClickWorldPos = Vec2::ZeroVector;
	Vec2 m_lastPaintWorldPos = Vec2::ZeroVector;	// Where the brush was last frame, so a fast drag fills in the spots between
	std::vector<IntVec2> m_paintedBotLefts;			// Placements tried this stroke, so each spot is tried once
	std::vector<EntityID> m_paintedSwirls;			// Towers swirled this stroke, so each is tried once

	int m_modifierChoice = -1; // Picked this frame while the modifier choice screen was open, -1 if none. Updated by SInput
	int m_modifierReroll = -1; // Card whose Reroll button was clicked this frame, -1 if none. Updated by SInput
	int m_modifierBanish = -1; // Same for its Banish button

private:

	InputSystem* m_inputSystem = nullptr;
};