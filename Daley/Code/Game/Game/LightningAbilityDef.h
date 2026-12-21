// Bradley Christensen - 2022-2026
#pragma once
#include "AbilityComponentDefs.h"
#include "AbilityDef.h"
#include "SoundEffectDef.h"



//----------------------------------------------------------------------------------------------------------------------
// Calls down lightning on its targets, then each bolt hops to random nearby enemies, one chain at a time
//
struct LightningAbilityDef : public AbilityDef
{
public:

	explicit LightningAbilityDef(void const* xmlElement);
	virtual Ability* MakeAbilityInstance() const override;
	virtual AbilityDef* Copy() const override;

public:

	SoundEffectDef m_strikeSound;	// Once per volley
	SoundEffectDef m_chainSound;	// Each time a bolt hops

	// <Lightning/>: how sporadic the chains are
	float m_chainIntervalMin = 0.15f;		// Seconds between a bolt's hops, random in this range
	float m_chainIntervalMax = 0.45f;
	float m_chainMinDistanceRatio = 0.3f;	// Hops prefer enemies at least this fraction of the chain distance away
	float m_boltDuration = 0.25f;			// How long each bolt segment stays on screen

	AbilityCooldownComponentDef		m_cooldownDef;
	AbilityTargetingComponentDef	m_targetingDef;
	AbilityCritComponentDef			m_critDef;
	AbilityChainComponentDef		m_chainDef;
	AbilityMultishotComponentDef	m_multishotDef;
	AbilityOnHitComponentDef		m_onHitDef;
};
