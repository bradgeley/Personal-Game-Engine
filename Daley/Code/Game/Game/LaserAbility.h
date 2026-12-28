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

	explicit LaserAbility(LaserAbilityDef const& def);

	void Update(SystemContext const& context, CAbility const& ability, Vec2 const& location, float timeDilation) override;
	void Render(SystemContext const& context, CAbility const& ability, Vec2 const& location, AbilityRenderContext& renderContext) const override;
	Ability* DeepCopy() const override;
	void CopyTransientDataTo(Ability& other) const override;
	void AddDebugVerts(VertexBuffer& out_vbo, SystemContext const& context, CAbility const& ability) const override;
	void AddDebugVertsAtLocation(VertexBuffer& out_vbo, SystemContext const& context, CAbility const& ability, Vec2 const& location) const override;
	void AppendDebugString(EntityDebugContext& debugContext) const override;
	bool UsesTargetPriority() const override { return true; }
	int GetMultishotCount(CAbility const& ability) const override { return m_multishotComp.GetAdditionalTargets(ability); }
	int GetChainCount(CAbility const& ability) const override { return m_chainComp.GetMaxChains(ability); }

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