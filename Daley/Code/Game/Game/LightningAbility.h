// Bradley Christensen - 2022-2026
#pragma once
#include "Ability.h"
#include "AbilityComponents.h"
#include "SoundEffectDef.h"
#include <vector>



struct LightningAbilityDef;
class RandomNumberGenerator;



//----------------------------------------------------------------------------------------------------------------------
// One strike that is still hopping between enemies
//
struct LightningBolt
{
	static constexpr int s_maxHitTargets = 1 + StaticGameSettings::s_maxChainTargets;

	Vec2 m_pos = Vec2::ZeroVector;
	int m_chainsRemaining = 0;
	float m_timeUntilNextChain = 0.f;
	float m_payloadMulti = 1.f;				// Shrinks by the chain payload multi each hop
	RolledOnHitComponent m_rolledHit;		// Rolled once when the bolt strikes, so every hop shares the crit
	EntityID m_hitTargets[s_maxHitTargets];	// So a bolt never hits the same enemy twice
	int m_numHitTargets = 0;
};



//----------------------------------------------------------------------------------------------------------------------
// One jagged line on screen, from the sky to a target or from one target to the next
//
struct LightningSegment
{
	static constexpr int s_numKinks = 5;

	Vec2 m_start = Vec2::ZeroVector;
	Vec2 m_end = Vec2::ZeroVector;
	float m_secondsRemaining = 0.f;
	float m_kinkOffsets[s_numKinks] = {}; // Sideways offset of each kink along the line, -1 to 1
};



//----------------------------------------------------------------------------------------------------------------------
class LightningAbility : public Ability
{
public:

	LightningAbility() = default;
	explicit LightningAbility(LightningAbilityDef const& def);

	virtual void Update(SystemContext const& context, CAbility const& ability, Vec2 const& location, float timeDilation) override;
	virtual void Render(SystemContext const& context, CAbility const& ability, Vec2 const& location, AbilityRenderContext& renderContext) const override;
	virtual Ability* DeepCopy() const override;
	virtual void CopyTransientDataTo(Ability& other) const override;
	virtual void SerializeRuntimeState(BinaryArchive& archive) override;
	virtual void AddDebugVerts(VertexBuffer& out_vbo, SystemContext const& context, CAbility const& ability) const override;
	virtual void AddDebugVertsAtLocation(VertexBuffer& out_vbo, SystemContext const& context, CAbility const& ability, Vec2 const& location) const override;
	virtual void AppendDebugString(EntityDebugContext& debugContext) const override;
	virtual bool UsesTargetPriority() const override { return true; }
	virtual bool IsMultishotAtMax(CAbility const& ability) const override { return m_multishotComp.IsAtMaxAdditionalTargets(ability); }
	virtual bool IsChainCountAtMax(CAbility const& ability) const override { return m_chainComp.IsAtMaxChains(ability); }

	RolledOnHitComponent RollDamageAndEffects(CAbility const& ability, RandomNumberGenerator& rng, DamageRules const& damageRules) const;

private:

	void UpdateSegments(float deltaSeconds);
	void UpdateBolts(SystemContext const& context, CAbility const& ability, float deltaSeconds);
	void AddSegment(Vec2 const& start, Vec2 const& end, RandomNumberGenerator& rng);

public:

	SoundEffectDef m_strikeSound;
	SoundEffectDef m_chainSound;
	float m_chainIntervalMin = 0.15f;
	float m_chainIntervalMax = 0.45f;
	float m_chainMinDistanceRatio = 0.3f;
	float m_boltDuration = 0.25f;

	AbilityCooldownComponent			m_cooldownComp;
	AbilityPrecisionTargetingComponent	m_targetingComp;
	AbilityCritComponent				m_critComp;
	AbilityChainComponent				m_chainComp;
	AbilityMultishotComponent			m_multishotComp;
	AbilityOnHitComponent				m_onHitComp;

	// Not saved: a bolt only lives for a second or so
	std::vector<LightningBolt> m_bolts;
	std::vector<LightningSegment> m_segments;
};
