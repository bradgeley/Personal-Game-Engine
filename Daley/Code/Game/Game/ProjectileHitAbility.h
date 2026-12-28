// Bradley Christensen - 2022-2026
#pragma once
#include "Ability.h"
#include "AbilityComponents.h"
#include "SoundEffectDef.h"
#include "Engine/Core/Name.h"



struct ProjectileHitAbilityDef;
class RandomNumberGenerator;



//----------------------------------------------------------------------------------------------------------------------
class ProjectileHitAbility : public Ability
{
public:

	explicit ProjectileHitAbility(ProjectileHitAbilityDef const& def);

	void Update(SystemContext const& context, CAbility const& ability, Vec2 const& location, float timeDilation) override;
	Ability* DeepCopy() const override;
	void CopyTransientDataTo(Ability& other) const override;
	void SerializeRuntimeState(BinaryArchive& archive) override;
	void AddDebugVerts(VertexBuffer& out_vbo, SystemContext const& context, CAbility const& ability) const override;
	void AddDebugVertsAtLocation(VertexBuffer& out_vbo, SystemContext const& context, CAbility const& ability, Vec2 const& location) const override;
	void AppendDebugString(EntityDebugContext& debugContext) const override;
	bool UsesTargetPriority() const override { return true; }
	int GetMultishotCount(CAbility const& ability) const override { return m_multishotComp.GetAdditionalTargets(ability); }
	int GetChainCount(CAbility const& ability) const override { return m_chainComp.GetMaxChains(ability); }

	RolledOnHitComponent RollDamageAndEffects(CAbility const& ability, RandomNumberGenerator& rng, DamageRules const& damageRules) const;

public:

	Name m_projectileDefName = Name::Invalid;
	float m_projSpeed = 1.f;
	SoundEffectDef m_shootSound;
	SoundEffectDef m_hitSound;

	AbilityCooldownComponent			m_cooldownComp;
	AbilityPrecisionTargetingComponent	m_targetingComp;
	AbilityCritComponent				m_critComp;
	AbilityChainComponent				m_chainComp;
	AbilityMultishotComponent			m_multishotComp;
	AbilityOnHitComponent				m_onHitComp;
};