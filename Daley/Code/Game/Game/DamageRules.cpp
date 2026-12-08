// Bradley Christensen - 2022-2026
#include "DamageRules.h"
#include "Engine/Core/Name.h"



//----------------------------------------------------------------------------------------------------------------------
DamageRuleFlags DamageRule::GetFromName(Name const& name)
{
	if (name == "VulnAffectsBurn")
	{
		return VulnAffectsBurn;
	}
	if (name == "VulnAffectsPoison")
	{
		return VulnAffectsPoison;
	}
	if (name == "BurnCanCrit")
	{
		return BurnCanCrit;
	}
	if (name == "PoisonCanCrit")
	{
		return PoisonCanCrit;
	}
	if (name == "VulnCanCrit")
	{
		return VulnCanCrit;
	}
	return None;
}
