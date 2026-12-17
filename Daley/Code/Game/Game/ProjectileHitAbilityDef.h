// Bradley Christensen - 2022-2026
#pragma once
#include "AbilityComponentDefs.h"
#include "AbilityDef.h"
#include "SoundEffectDef.h"
#include "Engine/Core/Name.h"



//----------------------------------------------------------------------------------------------------------------------
struct ProjectileHitAbilityDef : public AbilityDef
{
public:

	explicit ProjectileHitAbilityDef(void const* xmlElement);
	virtual Ability* MakeAbilityInstance() const override;
	virtual AbilityDef* Copy() const override;

public:

	Name m_projectileDefName = Name::Invalid;
	float m_projSpeed = 1.f;
	SoundEffectDef m_shootSound; // Once per volley
	SoundEffectDef m_hitSound; // Carried by each projectile, played where it lands
	AbilityCooldownComponentDef		m_cooldownDef;
	AbilityTargetingComponentDef	m_targetingDef;
	AbilityCritComponentDef			m_critDef;
	AbilityChainComponentDef		m_chainDef;
	AbilityMultishotComponentDef	m_multishotDef;
	AbilityOnHitComponentDef		m_onHitDef;
};