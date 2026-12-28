// Bradley Christensen - 2022-2026
#pragma once
#include "Ability.h"
#include "AbilityComponents.h"



struct AdjacentHitAbilityDef; 
struct CPlaceable;
struct EntityDebugContext;
struct SystemContext;
struct Vec2;
class VertexBuffer;




//----------------------------------------------------------------------------------------------------------------------
class AdjacentHitAbility : public Ability
{
public:

	explicit AdjacentHitAbility(AdjacentHitAbilityDef const& def);

	void Update(SystemContext const& context, CAbility const& ability, Vec2 const& location, float timeDilation) override;
	Ability* DeepCopy() const override;
	void CopyTransientDataTo(Ability& other) const override;
	void SerializeRuntimeState(BinaryArchive& archive) override;
	void AddDebugVerts(VertexBuffer& out_vbo, SystemContext const& context, CAbility const& ability) const override;
	void AddDebugVertsAtLocation(VertexBuffer& out_vbo, SystemContext const& context, CAbility const& ability, Vec2 const& location) const override;
	void AppendDebugString(EntityDebugContext& debugContext) const override;

public:

	AbilityCooldownComponent			m_cooldownComp;
	AbilityAdjacentTargetingComponent	m_targetingComp;
	AbilityScalingComponent				m_scaling;
};