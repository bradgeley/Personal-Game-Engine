// Bradley Christensen - 2022-2026
#include "SAIController.h"
#include "CAIController.h"
#include "CMovement.h"
#include "CTransform.h"
#include "SCWorld.h"
#include "SCFlowField.h"
#include "SCTime.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Math/Noise.h"
#include "Engine/Time/Time.h"
#include <thread>



//----------------------------------------------------------------------------------------------------------------------
void SAIController::Startup()
{
    AddReadDependencies<CTransform, CAIController, SCFlowField, SCTime>();
    AddWriteDependencies<CMovement>();

	m_runWhilePaused = false;
    m_systemSplittingNumJobs = std::thread::hardware_concurrency() - 1;
}



//----------------------------------------------------------------------------------------------------------------------
void SAIController::Run(SystemContext const& context) const
{
	// Read Dependencies
    auto& transStorage = context.GetArrayStorageConst<CTransform>();
	auto& aiStorage = context.GetArrayStorageConst<CAIController>();
    SCFlowField const& scFlow = context.GetSingletonConst<SCFlowField>();
    SCTime const& scTime = context.GetSingletonConst<SCTime>();
    float gameTimeSeconds = static_cast<float>(scTime.m_currentTimeSeconds); // Game time, so the wiggle follows game speed and pausing

    // Write Dependencies
    auto& moveStorage = context.GetArrayStorage<CMovement>();

    for (auto it = context.Iterate<CTransform, CMovement, CAIController>(); it.IsValid(); ++it)
    {
        CTransform const& transform = transStorage[it];
		CAIController const& ai = aiStorage[it];
        CMovement& movement = moveStorage[it];

		Vec2 lastFrameMoveDir = movement.m_frameMoveDir;
        IntVec2 worldCoords = SCWorld::GetTileCoordsAtWorldPos(transform.m_pos);
		Vec2 flowDirection = scFlow.m_toGoalFlowField.GetFlowAtTileCoords(worldCoords);

        float angleOffset = 0.f;

        if (ai.GetIsMovementWiggly())
        {
            constexpr float maxDegreesOffset = 25.f;
            constexpr float wigglinessScale = 15.f;
            constexpr unsigned int wigglinessOctaves = 3;
            angleOffset = maxDegreesOffset * Noise::GetPerlinNoise1D(gameTimeSeconds, wigglinessScale, wigglinessOctaves, 0.5f, 2.f, true, it.m_currentIndex);

            flowDirection.Rotate(angleOffset);
        }

        if (lastFrameMoveDir.IsNearlyZero())
        {
			lastFrameMoveDir = flowDirection;
        }
		
		float rotationSpeed = movement.m_rotationSpeedDegPerSec; // Rotation speed in degrees per second PER 1 unit/second of movement speed. This normalizes rotation speed where its higher the faster the entity is
        float movementSpeed = movement.m_movementSpeed * movement.m_movementSpeedMultiplier;
		movement.m_frameMoveDir = lastFrameMoveDir.GetRotatedTowards(flowDirection, rotationSpeed * movementSpeed * context.m_deltaSeconds); // Apply movement speed multi to rotation speed
    }
}