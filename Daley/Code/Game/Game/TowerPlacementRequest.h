// Bradley Christensen - 2022-2026
#pragma once
#include "CommonNames.h"
#include "GameCommon.h"
#include "Engine/ECS/EntityID.h"
#include "Engine/Core/Name.h"
#include "Engine/Core/TagQuery.h"
#include "Engine/Math/IntVec2.h"
#include "Engine/Math/Vec2.h"

class BinaryArchive;



//----------------------------------------------------------------------------------------------------------------------
struct TowerPlacementRequest
{
	void Serialize(BinaryArchive& archive);

	Name m_towerEntityName = CommonNames::Tower2x2; // Only type of tower for now
	Name m_flavorName = Name::Invalid;
	bool m_isGenerated = false;

	// Placement Info
	Vec2 m_worldPos = Vec2::ZeroVector;
	IntVec2 m_botLeftTileCoords = IntVec2::ZeroVector;
	IntVec2 m_topRightTileCoords = IntVec2::ZeroVector;
	IntVec2 m_dims = IntVec2::OneVector;
	TagQuery m_tileTagQuery;

	// Cost info
	int m_placeableIndex = -1; // Index into RunData::m_placeableTowers, -1 if not placed by the player
	float m_cost = 0.f;
	bool m_canAfford = true;

	bool m_isPainted = false; // Placed by dragging the brush, so failing is quiet (no floating text). Not saved
};



//----------------------------------------------------------------------------------------------------------------------
struct TowerSwirlRequest
{
	void Serialize(BinaryArchive& archive);

	EntityID m_towerEntityID	= EntityID::Invalid;
	Name m_flavor				= Name::Invalid;
	int m_placeableIndex		= -1; // Index into RunData::m_placeableTowers, -1 if not placed by the player
	float m_cost				= StaticGameSettings::s_baseSwirlCost;
	bool m_canAfford			= true;
	Vec2 m_worldPos				= Vec2::ZeroVector;
	bool m_isPainted			= false; // Swirled by dragging the brush, so failing is quiet (no floating text). Not saved
};



//----------------------------------------------------------------------------------------------------------------------
struct TowerToppingRequest
{
	EntityID m_towerEntityID	= EntityID::Invalid;
	Name m_topping				= Name::Invalid;
	bool m_isPainted			= false; // Added by dragging the brush, so failing is quiet (no floating text)
};



//----------------------------------------------------------------------------------------------------------------------
struct TowerRemovalRequest
{
	void Serialize(BinaryArchive& archive);

	EntityID m_towerEntityID = EntityID::Invalid;
	Vec2 m_worldPos = Vec2::ZeroVector;
	bool m_isSell = false;
};