// Bradley Christensen - 2022-2025
#include "SInput.h"
#include "Engine/ECS/SystemContext.h"
#include "SCCamera.h"
#include "SCInputSystem.h"
#include "CPlayerController.h"
#include "CMovement.h"
#include "Engine/Input/InputSystem.h"
#include "Engine/Math/MathUtils.h"



//----------------------------------------------------------------------------------------------------------------------
void SInput::Startup()
{
    AddWriteDependencies<SCCamera, CMovement>();
    AddReadDependencies<SCInputSystem>();
}



//----------------------------------------------------------------------------------------------------------------------
void SInput::Run(SystemContext const& context) const
{
	SCInputSystem const& scInput = context.GetSingletonConst<SCInputSystem>();
	InputSystem const& input = *scInput.GetInputSystem();
    auto& moveStorage = context.GetArrayStorage<CMovement>();
	SCCamera& camera = context.GetSingleton<SCCamera>();

    // Camera input
    int wheelChange = input.GetMouseWheelChange();
    if (wheelChange != 0)
    {
        float zoomMulti = 1.f + static_cast<float>(-1 * wheelChange) * camera.m_zoomMultiplier;
        camera.m_zoomAmount *= zoomMulti;
        camera.m_zoomAmount = MathUtils::Clamp(camera.m_zoomAmount, camera.m_minZoom, camera.m_maxZoom);
    }

    // Player input
    for (auto it = context.Iterate<CMovement, CPlayerController>(); it.IsValid(); ++it)
    {
        CMovement& move = moveStorage[it];

        move.m_frameMoveDir = Vec2::ZeroVector;
        if (input.IsKeyDown('W'))
        {
            move.m_frameMoveDir += Vec2(0.f, 1.f);
        }
        if (input.IsKeyDown('A'))
        {
            move.m_frameMoveDir += Vec2(-1.f, 0.f);
        }
        if (input.IsKeyDown('S'))
        {
            move.m_frameMoveDir += Vec2(0.f, -1.f);
        }
        if (input.IsKeyDown('D'))
        {
            move.m_frameMoveDir += Vec2(1.f, 0.f);
        }
        move.m_frameMoveDir.Normalize();

        if (input.IsKeyDown(KeyCode::Shift))
        {
            move.SetIsSprinting(true);
        }
        else
        {
            move.SetIsSprinting(false);
        }
    }
}
