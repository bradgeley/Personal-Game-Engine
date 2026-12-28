// Bradley Christensen - 2022-2026
#pragma once
#include "Ability.h"
#include "AbilityComponents.h"
#include "SoundEffectDef.h"



struct AoEHitAbilityDef;
struct CPlaceable;
struct EntityDebugContext;
struct SystemContext;
struct Vec2;
class RandomNumberGenerator;



//----------------------------------------------------------------------------------------------------------------------
class AoEHitAbility : public Ability
{
public:

	explicit AoEHitAbility(AoEHitAbilityDef const& def);

	void Update(SystemContext const& context, CAbility const& ability, Vec2 const& location, float timeDilation) override;
	void Render(SystemContext const& context, CAbility const& ability, Vec2 const& location, AbilityRenderContext& renderContext) const override;
	Ability* DeepCopy() const override;
	void CopyTransientDataTo(Ability& other) const override;
	void SerializeRuntimeState(BinaryArchive& archive) override;
	void AddDebugVerts(VertexBuffer& out_vbo, SystemContext const& context, CAbility const& ability) const override;
	void AddDebugVertsAtLocation(VertexBuffer& out_vbo, SystemContext const& context, CAbility const& ability, Vec2 const& location) const override;
	void AppendDebugString(EntityDebugContext& debugContext) const override;

	RolledOnHitComponent RollDamageAndEffects(CAbility const& ability, RandomNumberGenerator& rng, DamageRules const& damageRules) const;

public:

	SoundEffectDef					m_hitSound;
	AbilityCooldownComponent		m_cooldownComp;
	AbilityAoETargetingComponent	m_targetingComp;
	AbilityCritComponent			m_critComp;
	AbilitySplashComponent			m_splashComp;
	AbilityPuddleComponent			m_puddleComp;
};