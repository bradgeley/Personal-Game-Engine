// Bradley Christensen - 2022-2025
#include "SDebugInput.h"
#include "Engine/ECS/SystemContext.h"
#include "Chunk.h"
#include "CPlayerController.h"
#include "CMovement.h"
#include "CTransform.h"
#include "SCCamera.h"
#include "SCInputSystem.h"
#include "SCWorld.h"
#include "SCDebug.h"
#include "TileDef.h"
#include "Engine/Input/InputSystem.h"



//----------------------------------------------------------------------------------------------------------------------
void SDebugInput::Startup()
{
    AddWriteDependencies<SCCamera, CMovement>();
	AddReadDependencies<SCInputSystem, SCWorld, SCDebug, CTransform>();
}



//----------------------------------------------------------------------------------------------------------------------
void SDebugInput::Run(SystemContext const& context) const
{
	SCInputSystem const& scInput = context.GetSingletonConst<SCInputSystem>();
	InputSystem const& input = *scInput.GetInputSystem();
	SCCamera& camera = context.GetSingleton<SCCamera>();
	SCDebug const& debug = context.GetSingletonConst<SCDebug>();
	SCWorld const& world = context.GetSingletonConst<SCWorld>();
	auto& moveStorage = context.GetArrayStorage<CMovement>();
	auto& transformStorage = context.GetArrayStorageConst<CTransform>();

	// Max/Min Zoom Toggle
	if (input.WasKeyJustPressed('Z'))
	{
		if (camera.m_zoomAmount == camera.m_maxZoom)
		{
			camera.m_zoomAmount = camera.m_minZoom;
		}
		else
		{
			camera.m_zoomAmount = camera.m_maxZoom;
		}
	}

	// Debug Tile Placement
	if (input.IsKeyDown(KeyCode::Ctrl) && input.IsKeyDown('B'))
	{
		Chunk* chunk = world.GetActiveChunk(debug.m_debugMouseWorldCoords);
		TileDef const* tileDef = TileDef::GetTileDef(debug.m_debugPlacementTileID);
		if (tileDef)
		{
			Tile tile = TileDef::GetDefaultTile(debug.m_debugPlacementTileID);
			tile.m_staticLighting = 255;
			chunk->SetTile(debug.m_debugMouseWorldCoords.m_localTileCoords, tile);
		}
	}

	// Teleportation
	for (auto it = context.Iterate<CMovement, CTransform, CPlayerController>(); it.IsValid(); ++it)
	{
		CMovement& move = moveStorage[it];
		CTransform const& transform = transformStorage[it];

		if (input.IsKeyDown(KeyCode::Ctrl) && input.WasKeyJustPressed('T'))
		{
			Vec2 relMousePos = input.GetMouseClientRelativePosition();
			Vec2 worldMousePos = camera.m_camera.ScreenToWorldOrtho(relMousePos);
			move.m_frameMovement = worldMousePos - transform.m_pos;
			move.SetIsTeleporting(true);
		}
		else
		{
			move.SetIsTeleporting(false);
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SDebugInput::Shutdown() const
{

}
