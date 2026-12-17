// Bradley Christensen - 2022-2026
#pragma once
#include "AbilityComponentDefs.h"
#include "AbilityDef.h"
#include "SoundEffectDef.h"



//----------------------------------------------------------------------------------------------------------------------
struct PassiveAoEAbilityDef : public AbilityDef
{
public:

	explicit PassiveAoEAbilityDef(void const* xmlElement);
	virtual Ability* MakeAbilityInstance() const override;
	virtual AbilityDef* Copy() const override;

public:

	SoundEffectDef m_loopSound; // Plays while anything is in range, shared by every tower with the same sound
	AbilityTargetingComponentDef	m_targetingDef;
	AbilityPuddleComponentDef		m_puddleDef;
};