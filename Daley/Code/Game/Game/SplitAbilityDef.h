// Bradley Christensen - 2022-2026
#pragma once
#include "AbilityDef.h"



//----------------------------------------------------------------------------------------------------------------------
struct SplitAbilityDef : public AbilityDef
{
public:

	explicit SplitAbilityDef(void const* xmlElement);
	virtual Ability* MakeAbilityInstance() const override;
	virtual AbilityDef* Copy() const override;

public:

	int m_numSplits = 4;
	float m_healthRatio = 0.25f;	// Each copy's max health, as a fraction of the original's
	float m_sizeMultiplier = 0.6f;	// Relative to a normal enemy of this type
	float m_spacing = 0.75f;		// How far from the original each copy starts, as a fraction of the original's radius
};
