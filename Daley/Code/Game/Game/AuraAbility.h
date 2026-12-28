// Bradley Christensen - 2022-2026
#pragma once
#include "Ability.h"
#include "AbilityComponents.h"



struct AuraAbilityDef;
struct EntityDebugContext;
struct SystemContext;
struct Vec2;



//----------------------------------------------------------------------------------------------------------------------
class AuraAbility : public Ability
{
public:

	explicit AuraAbility(AuraAbilityDef const& def);

	void Update(SystemContext const& context, CAbility const& ability, Vec2 const& location, float timeDilation) override;
	void Render(SystemContext const& context, CAbility const& ability, Vec2 const& location, AbilityRenderContext& renderContext) const override;
	Ability* DeepCopy() const override;
	void CopyTransientDataTo(Ability& other) const override;
	void AddDebugVerts(VertexBuffer& out_vbo, SystemContext const& context, CAbility const& ability) const override;
	void AddDebugVertsAtLocation(VertexBuffer& out_vbo, SystemContext const& context, CAbility const& ability, Vec2 const& location) const override;
	void AppendDebugString(EntityDebugContext& debugContext) const override;

	AuraAbilityDef const* GetDef() const;

public:

	AbilityAoETargetingComponent	m_targetingComp;
	AbilityRenderComponent			m_renderComp;
};