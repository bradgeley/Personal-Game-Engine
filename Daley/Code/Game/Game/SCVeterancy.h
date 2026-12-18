// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/ECS/EntityID.h"
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
struct ExperienceGrant
{
	EntityID	m_tower = EntityID::Invalid;
	float		m_experience = 0.f;
};



//----------------------------------------------------------------------------------------------------------------------
// SCVeterancy
//
// Exp towers earned this frame from attacking, queued by their abilities.
// SVeterancy adds it to the towers and clears it, keeping its capacity. See TowerVeterancy.h.
//
class SCVeterancy
{
public:

	void AddExperience(EntityID tower, float experience);

public:

	std::vector<ExperienceGrant> m_pendingGrants;
};
