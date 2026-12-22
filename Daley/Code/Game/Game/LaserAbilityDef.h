// Bradley Christensen - 2022-2026
#pragma once
#include "AbilityComponentDefs.h"
#include "AbilityDef.h"
#include "SoundEffectDef.h"



//----------------------------------------------------------------------------------------------------------------------
struct LaserAbilityDef : public AbilityDef
{
public:

	explicit LaserAbilityDef(void const* xmlElement);
	virtual Ability* MakeAbilityInstance() const override;
	virtual AbilityDef* Copy() const override;

public:

	SoundEffectDef m_loopSound; // Plays while firing, shared by every laser with the same sound

	AbilityTargetingComponentDef	m_targetingDef;
	AbilityOnHitComponentDef		m_onHitDef;
	AbilityRenderComponentDef		m_renderDef;
	bool							m_usesFlavorTint = false; // Only takes the alpha from m_renderDef's tint, and the color from the tower's flavors
	AbilityChainComponentDef		m_chainDef;
	AbilityMultishotComponentDef	m_multishotDef;
};