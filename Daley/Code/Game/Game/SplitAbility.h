// Bradley Christensen - 2022-2026
#pragma once
#include "Ability.h"



struct SplitAbilityDef;



//----------------------------------------------------------------------------------------------------------------------
// When its owner dies, spawns smaller, weaker normal enemies of the same type. Enemies that reach the goal are destroyed
// without dying, so they don't split.
//
class SplitAbility : public Ability
{
public:

	explicit SplitAbility(SplitAbilityDef const& def);

	virtual void Update(SystemContext const& context, CAbility const& ability, Vec2 const& location, float timeDilation) override;
	virtual Ability* DeepCopy() const override;
	virtual void SerializeRuntimeState(BinaryArchive& archive) override;

private:

	void Split(SystemContext const& context, Vec2 const& location) const;

public:

	bool m_hasSplit = false;
};
