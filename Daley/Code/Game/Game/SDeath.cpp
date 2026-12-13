// Bradley Christensen - 2022-2026
#include "SDeath.h"
#include "CAnimation.h"
#include "CCollision.h"
#include "CDeath.h"
#include "CHealth.h"
#include "CLifetime.h"
#include "SCTime.h"
#include "Engine/ECS/SystemContext.h"
#include <thread>



//----------------------------------------------------------------------------------------------------------------------
void SDeath::Startup()
{
	AddReadDependencies<CHealth, SCTime>();
	AddWriteDependencies<CAnimation, CCollision, CDeath, CLifetime>();

	m_systemSplittingNumJobs = std::thread::hardware_concurrency() - 1;
}



//----------------------------------------------------------------------------------------------------------------------
void SDeath::Run(SystemContext const& context) const
{
	// Read Dependencies
	auto& healthStorage = context.GetArrayStorageConst<CHealth>();
	SCTime const& time = context.GetSingletonConst<SCTime>();

	// Write Dependencies
	auto& deathStorage = context.GetArrayStorage<CDeath>();
	auto& lifetimeStorage = context.GetArrayStorage<CLifetime>();

	for (auto it = context.Iterate<CHealth, CDeath, CLifetime>(); it.IsValid(); ++it)
	{
		CHealth const& health = healthStorage[it];
		if (!health.GetHealthReachedZero())
		{
			continue;
		}

		// If health is 0 and GetIsDead is false, mark 'died this frame' - then next frame transition 'died this frame' to 'is dead'
		// This is so things can do logic on the frame the entity dies
		CDeath& death = deathStorage[it];
		if (!death.GetIsDead())
		{
			death.SetDiedThisFrame(true);
			death.SetIsDead(true);
			death.m_timeOfDeathSeconds = static_cast<float>(time.m_currentTimeSeconds);

			// Start death animation
			// Animation and collision are optional: look them up instead of indexing storage the iterator didn't check
			CAnimation* animation = context.GetComponent<CAnimation>(it.GetEntityID());
			if (animation)
			{
				PlayDeathAnimation(*animation, death);
			}

			// Set corpse lifetime
			CLifetime& lifetime = lifetimeStorage[it];
			if (lifetime.m_lifetime < 0.f)
			{
				lifetime.SetLifetime(death.m_corpseDurationSeconds);
			}

			// Disable collision
			if (CCollision* collision = context.GetComponent<CCollision>(it.GetEntityID()))
			{
				collision->SetCollisionEnabled(false);
			}
		}
		else
		{
			death.SetDiedThisFrame(false);
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void SDeath::PlayDeathAnimation(CAnimation& animation, CDeath const& death)
{
	if (!death.m_deathAnimationName.IsValid())
	{
		return;
	}

	PlayAnimationRequest request;
	request.m_animGroupName = death.m_deathAnimationName;
	request.m_priority = 100; // High priority so it overrides other animations
	request.m_animSpeedMultiplier = 1.f;
	request.m_startTimeSeconds = death.m_timeOfDeathSeconds;
	animation.PlayAnimation(request);
}
