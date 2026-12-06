// Bradley Christensen - 2022-2025
#include "SMovement.h"
#include "Engine/ECS/SystemContext.h"
#include "CMovement.h"
#include "CTransform.h"
#include "CDeath.h"
#include "CTime.h"



//----------------------------------------------------------------------------------------------------------------------
void SMovement::Startup()
{
    AddWriteDependencies<CMovement, CTransform>();
    AddReadDependencies<CTime, CDeath>();
}



//----------------------------------------------------------------------------------------------------------------------
void SMovement::Run(SystemContext const& context) const
{
    auto& moveStorage = context.GetArrayStorage<CMovement>();
    auto& deathStorage = context.GetArrayStorageConst<CDeath>();
    auto& transformStorage = context.GetArrayStorage<CTransform>();
    auto& timeStorage = context.GetArrayStorageConst<CTime>();

	BitMask deathBitMask = context.GetComponentBitMask<CDeath>();

    for (auto it = context.Iterate<CMovement, CTransform, CTime>(); it.IsValid(); ++it)
    {
        CMovement& move = moveStorage[it];
        if (context.HasComponentsUnsafe(it.m_currentIndex, deathBitMask))
        {
            CDeath const& death = deathStorage[it];
            if (death.GetIsDead())
            {
                move.m_frameMoveDir = Vec2::ZeroVector;
                move.m_frameMovement = Vec2::ZeroVector;
                move.SetIsTeleporting(false);
                continue;
            }
        }

		CTransform& transform = transformStorage[it];

        if (move.GetIsTeleporting())
        {
            transform.m_pos += move.m_frameMovement;
            move.m_frameMovement = Vec2::ZeroVector;
            continue;
        }

        CTime const& time = timeStorage[it];
        move.m_frameMovement = move.m_frameMoveDir * move.m_movementSpeed * move.m_movementSpeedMultiplier * time.m_clock.GetDeltaSecondsF();
        if (move.GetIsSprinting())
        {
            move.m_frameMovement *= move.m_sprintMoveSpeedMultiplier;
        }

        if (!move.m_frameMoveDir.IsZero())
        {
            transform.m_orientation = move.m_frameMoveDir.GetAngleDegrees();
        }
    }
}
