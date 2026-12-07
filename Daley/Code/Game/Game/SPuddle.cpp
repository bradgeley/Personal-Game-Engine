// Bradley Christensen - 2022-2026
#include "SPuddle.h"
#include "CCollision.h"
#include "CTransform.h"
#include "CPuddle.h"
#include "HitPayload.h"
#include "SCAreaDamage.h"
#include "SCWorld.h"
#include "Engine/ECS/SystemContext.h"



//----------------------------------------------------------------------------------------------------------------------
void SPuddle::Startup()
{
    AddReadDependencies<CCollision, CPuddle, CTransform, SCWorld>();
	AddWriteDependencies<SCAreaDamage>();

	m_runWhilePaused = false;
}



//----------------------------------------------------------------------------------------------------------------------
void SPuddle::Run(SystemContext const& context) const
{
	// Read Dependencies
	SCWorld const& world = context.GetSingletonConst<SCWorld>();
	auto const& puddleStorage = context.GetArrayStorageConst<CPuddle>();
	auto const& transformStorage = context.GetArrayStorageConst<CTransform>();
	auto const& collisionStorage = context.GetArrayStorageConst<CCollision>();

	// Write Dependencies
	auto& areaDamage = context.GetSingleton<SCAreaDamage>();

	for (auto it = context.Iterate<CCollision, CPuddle, CTransform>(); it.IsValid(); ++it)
	{
		CPuddle const& puddle = puddleStorage[it];

		if (!puddle.m_payloadPerSecond.IsRelevantToHealth() && !puddle.m_payloadPerSecond.IsRelevantToTime())
		{
			continue;
		}

		CTransform const& transform = transformStorage[it];
		CCollision const& collision = collisionStorage[it];

		// SAreaDamage applies it later this frame
		HitPayload framePayload = puddle.GetWhileOverlappingPayload(context.m_deltaSeconds);
		areaDamage.AddCircle(world, transform.m_pos, collision.m_radius, framePayload);
	}
}