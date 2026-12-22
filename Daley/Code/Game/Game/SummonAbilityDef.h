// Bradley Christensen - 2022-2026
#pragma once
#include "AbilityComponentDefs.h"
#include "AbilityDef.h"



//----------------------------------------------------------------------------------------------------------------------
struct SummonAbilityDef : public AbilityDef
{
public:

	explicit SummonAbilityDef(void const* xmlElement);
	virtual Ability* MakeAbilityInstance() const override;
	virtual AbilityDef* Copy() const override;

public:

	AbilityCooldownComponentDef m_cooldownDef;
	float m_spacing = 0.75f; // How far from the summoner each enemy starts, as a fraction of the summoner's radius
};
