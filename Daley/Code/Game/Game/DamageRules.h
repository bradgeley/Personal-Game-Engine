// Bradley Christensen - 2022-2026
#pragma once
#include <cstdint>



struct Name;



//----------------------------------------------------------------------------------------------------------------------
// Run-wide rules for how damage applies, one bit each so checking a rule is a single AND.
//
// RunData::m_damageRules (a DamageRules, below) is rebuilt only when run modifiers change (CapabilityRunModifier sets the bits). Systems that
// deal damage read it once per run and pass it to CHealth::TakePayload, so no hit ever looks it up.
//
using DamageRuleFlags = uint32_t;

namespace DamageRule
{
	constexpr DamageRuleFlags None				= 0;
	constexpr DamageRuleFlags VulnAffectsBurn	= 1u << 0; // Vulnerability multiplies burn as well as physical
	constexpr DamageRuleFlags VulnAffectsPoison	= 1u << 1; // Vulnerability multiplies poison as well as physical
	constexpr DamageRuleFlags BurnCanCrit		= 1u << 2; // Crits multiply burn as well as physical
	constexpr DamageRuleFlags PoisonCanCrit		= 1u << 3; // Crits multiply poison as well as physical
	constexpr DamageRuleFlags VulnCanCrit		= 1u << 4; // Crits multiply vulnerability as well as physical

	// Returns None for an unknown name
	DamageRuleFlags GetFromName(Name const& name);
}



//----------------------------------------------------------------------------------------------------------------------
// The rule bits plus the run-wide numbers that change how hits land, from the affix counter run modifiers.
// Filled by RunData::RecalculateModifiedAttributes from the run attributes. Not saved: loading recalculates it.
//
struct DamageRules
{
	DamageRuleFlags m_flags = DamageRule::None;

	// 0 to 1: how much of the enemy's resistance hits ignore. Resist becomes resist * (1 - penetration)
	float m_physicalPenetration = 0.f;
	float m_burnPenetration = 0.f;
	float m_poisonPenetration = 0.f;

	// 0 to 1: how much less burn, poison or vulnerability enemies clear with their cleanse abilities (eg. HealBurn)
	float m_burnCleanseReduction = 0.f;
	float m_poisonCleanseReduction = 0.f;
	float m_vulnerabilityCleanseReduction = 0.f;
};
