// Bradley Christensen - 2022-2026
#pragma once
#include "Ability.h"
#include "AbilityComponents.h"
#include "SoundEffectDef.h"



struct PassiveAoEAbilityDef;
struct CAbility;
struct CPlaceable;
struct EntityDebugContext;
struct SystemContext;
struct Vec2;



//----------------------------------------------------------------------------------------------------------------------
class PassiveAoEAbility : public Ability
{
public:

	explicit PassiveAoEAbility(PassiveAoEAbilityDef const& def);

	void Update(SystemContext const& context, CAbility const& ability, Vec2 const& location, float timeDilation) override;
	void Render(SystemContext const& context, CAbility const& ability, Vec2 const& location, AbilityRenderContext& renderContext) const override;
	Ability* DeepCopy() const override;
	void CopyTransientDataTo(Ability& other) const override;
	void AddDebugVerts(VertexBuffer& out_vbo, SystemContext const& context, CAbility const& ability) const override;
	void AddDebugVertsAtLocation(VertexBuffer& out_vbo, SystemContext const& context, CAbility const& ability, Vec2 const& location) const override;
	void AppendDebugString(EntityDebugContext& debugContext) const override;

	virtual HitPayload GetDotPayload(float deltaSeconds) const;

public:

	SoundEffectDef					m_loopSound;
	AbilityAoETargetingComponent	m_targetingComp;
	AbilityPuddleComponent			m_puddleComp;
};