// Bradley Christensen - 2022-2026
#pragma once
#include "Ability.h"
#include "AbilityComponents.h"
#include "SoundEffectDef.h"



struct LaserAbilityDef;
struct CPlaceable;
struct EntityDebugContext;
struct SystemContext;
struct Vec2;
class VertexBuffer;



//----------------------------------------------------------------------------------------------------------------------
class LaserAbility : public Ability
{
public:

	LaserAbility() = default;
	explicit LaserAbility(LaserAbilityDef const& def);

	virtual void Update(SystemContext const& context, CAbility const& ability, Vec2 const& location, float timeDilation) override;
	virtual void Render(SystemContext const& context, CAbility const& ability, Vec2 const& location, AbilityRenderContext& renderContext) const override;
	virtual Ability* DeepCopy() const override;
	virtual void CopyTransientDataTo(Ability& other) const override;
	virtual void AddDebugVerts(VertexBuffer& out_vbo, SystemContext const& context, CAbility const& ability) const override;
	virtual void AddDebugVertsAtLocation(VertexBuffer& out_vbo, SystemContext const& context, CAbility const& ability, Vec2 const& location) const override;
	virtual void AppendDebugString(EntityDebugContext& debugContext) const override;
	virtual bool UsesTargetPriority() const override { return true; }
	virtual bool IsMultishotAtMax(CAbility const& ability) const override { return m_multishotComp.IsAtMaxAdditionalTargets(ability); }
	virtual bool IsChainCountAtMax(CAbility const& ability) const override { return m_chainComp.IsAtMaxChains(ability); }

	RolledOnHitComponent RollDamageAndEffects(CAbility const& ability, float deltaSeconds) const;

public:

	SoundEffectDef						m_loopSound;
	AbilityPrecisionTargetingComponent	m_targetingComp;
	AbilityCooldownComponent 			m_cooldownComp; // Cooldown is 0 for lasers, this is just a receptacle for attack speed modifiers
	AbilityCritComponent 				m_critComp;
	AbilityOnHitComponent				m_onHitComp;
	AbilityRenderComponent				m_renderComp;
	bool								m_usesFlavorTint = false; // See LaserAbilityDef
	AbilityChainComponent				m_chainComp;
	AbilityMultishotComponent			m_multishotComp;
};