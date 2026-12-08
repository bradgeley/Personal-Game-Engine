// Bradley Christensen - 2022-2026
#pragma once
#include <cstdint>



struct Name;



//----------------------------------------------------------------------------------------------------------------------
// Run-wide rules for how damage applies, one bit each so checking a rule is a single AND.
//
// RunData::m_damageRules is rebuilt only when run modifiers change (CapabilityRunModifier sets the bits). Systems that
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
