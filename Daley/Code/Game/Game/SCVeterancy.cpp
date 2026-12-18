// Bradley Christensen - 2022-2026
#include "SCVeterancy.h"



//----------------------------------------------------------------------------------------------------------------------
void SCVeterancy::AddExperience(EntityID tower, float experience)
{
	if (tower == EntityID::Invalid || experience <= 0.f)
	{
		return;
	}

	ExperienceGrant grant;
	grant.m_tower = tower;
	grant.m_experience = experience;
	m_pendingGrants.push_back(grant);
}
