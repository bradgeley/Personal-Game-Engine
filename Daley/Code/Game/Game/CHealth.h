// Bradley Christensen - 2022-2026
#pragma once
#include "DamageRules.h"
#include <cstdint>



class BinaryArchive;
struct EntityDebugContext;
struct HitPayload;
struct TagQuery;



//----------------------------------------------------------------------------------------------------------------------
enum class HealthFlags : uint8_t
{
    // Statuses
	RegenSuppressed              = 1 << 0,
    CannotBeProtected            = 1 << 1,

    // State
	HealthReachedZero            = 1 << 2,

    // Single Frame Only
    IsProtectedThisFrame         = 1 << 3,
    IsSuppressingBurnThisFrame   = 1 << 4,
    IsSuppressingPoisonThisFrame = 1 << 5,
};



//----------------------------------------------------------------------------------------------------------------------
struct CHealth
{
public:

    CHealth() = default;
    explicit CHealth(void const* xmlElement);

    void TakeDamage(float damage);
    void TakeHealing(float healing);
    void TakePayload(HitPayload const& payload, DamageRules const& damageRules);

	float GetHealthFraction() const;
	float GetTotalBurnDamageRemaining() const;
    float GetBurnSaturation() const;
	float GetPoisonSaturation() const;
	float GetPoisonSaturationEstimate(float movementSpeed, float distanceToGoal) const;
	float GetVulnerabilitySaturation() const;

    bool MatchesTagQuery(TagQuery const& query) const;

    bool GetIsTargetable() const;
    bool GetIsImmune() const;
    bool GetRegenSuppressed() const;
    bool GetCannotBeProtected() const;
    bool GetHealthReachedZero() const;
	bool GetIsProtected() const;
	bool GetIsSuppressingBurn() const;
	bool GetIsSuppressingPoison() const;

    void SetImmunityDuration(float duration);
	void SetRegenSuppressed(bool regenSuppressed); // maybe replace with a int counter for multiple sources of suppress regen
	void SetCannotBeProtected(bool cannotBeProtected);
	void SetHealthReachedZero(bool reachedZero);
	void SetIsProtectedThisFrame(bool isProtected);
	void SetIsSuppressingBurnThisFrame(bool isSuppressingBurn);
	void SetIsSuppressingPoisonThisFrame(bool isSuppressingPoison);

    void Serialize(BinaryArchive& archive);

	void AppendDebugString(EntityDebugContext& context) const;

public:
    
	// Doubles: enemy health scales into the billions, where a float can only change in steps of 1000+, so per-frame
	// damage like poison and burn ticks would round away to nothing
	double m_maxHealth              = 100.0;
    float m_healthRegen             = 0.f;

	double m_currentHealth          = 100.0;
    float m_currentBurn             = 0.f;
    float m_currentPoison           = 0.f;
    float m_currentVulnerability    = 0.f;
	float m_physTakenMultiplier     = 1.f; // Calculated as 1 + (vulnerability^X / 100) where X is vuln exponent
    float m_immunityDurationLeft    = 0.f; // Remaining immunity
   
	float m_physicalResist          = 0.f;
	float m_burnResist              = 0.f;
	float m_poisonResist            = 0.f;

    uint8_t m_healthFlags           = 0;

	uint32_t m_affixIconMask        = 0; // HealthBarIconBits for this enemy's affixes, set when they're applied. Bits instead of tags, which are slow to check.

	// Damage taken so far this frame, for combat text. SAbility clears these before anything deals damage. Not saved.
	float m_physicalThisFrame       = 0.f;
	float m_poisonThisFrame         = 0.f;
	float m_burnThisFrame           = 0.f;
};
