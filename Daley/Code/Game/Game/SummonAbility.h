// Bradley Christensen - 2022-2026
#pragma once
#include "Ability.h"
#include "AbilityComponents.h"



struct SummonAbilityDef;



//----------------------------------------------------------------------------------------------------------------------
// While its owner is alive, regularly spawns the small enemy of the owner's family (CEnemy::m_family) next to it
//
class SummonAbility : public Ability
{
public:

	explicit SummonAbility(SummonAbilityDef const& def);

	void Update(SystemContext const& context, CAbility const& ability, Vec2 const& location, float timeDilation) override;
	Ability* DeepCopy() const override;
	void SerializeRuntimeState(BinaryArchive& archive) override;
	void AppendDebugString(EntityDebugContext& debugContext) const override;

private:

	void Summon(SystemContext const& context, Vec2 const& location) const;

public:

	AbilityCooldownComponent m_cooldownComp;
};
