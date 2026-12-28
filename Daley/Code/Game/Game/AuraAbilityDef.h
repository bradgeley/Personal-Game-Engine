// Bradley Christensen - 2022-2026
#pragma once
#include "AbilityComponentDefs.h"
#include "AbilityDef.h"



//----------------------------------------------------------------------------------------------------------------------
enum class AuraType : uint8_t
{
	Invalid,
	Protection,
	Haste,
	Slow,
	BurnSuppression,
	PoisonSuppression,
	Healing,
	SlowImmunity,
};



//----------------------------------------------------------------------------------------------------------------------
struct AuraAbilityDef : public AbilityDef
{
public:

	explicit AuraAbilityDef(void const* xmlElement);
	Ability* MakeAbilityInstance() const override;
	AbilityDef* Copy() const override;

public:

	AuraType m_auraType = AuraType::Invalid;
	AbilityTargetingComponentDef	m_targetingDef;
	AbilityRenderComponentDef		m_renderDef;
};