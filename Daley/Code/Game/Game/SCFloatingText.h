// Bradley Christensen - 2022-2026
#pragma once
#include "FloatingTextInstance.h"
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
struct SCFloatingText
{
	std::vector<FloatingTextInstance> m_floatingTextInstances;
	std::vector<FloatingTextInstance> m_combatTextInstances; // Damage numbers, from SCombatText. Drawn under the others
};