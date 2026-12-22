// Bradley Christensen - 2022-2026
#pragma once
#include "AttributeSet.h"
#include "Engine/Core/Name.h"
#include "Engine/Core/XmlUtils.h"
#include "Engine/ECS/EntityID.h"
#include <vector>



struct SystemContext;



//----------------------------------------------------------------------------------------------------------------------
struct EnemyAffixDef
{
public:

	explicit EnemyAffixDef(XmlElement const& affixElement);

	bool ApplyToEntity(EntityID id, SystemContext const& context) const;

	static void LoadFromXML();
	static void Shutdown();
	static EnemyAffixDef const* GetAffixDef(Name name);

	// Skips the affixes whose m_healthBarIconBit is in ignoredIconMask, so an enemy never rolls the same one twice.
	// Null if there are none left to roll. Give each affix on an enemy its own rollIndex.
	static EnemyAffixDef const* GetRandom(int seed, int rollIndex, bool rare, uint32_t ignoredIconMask);

private:

	bool CanRoll(bool rare, uint32_t ignoredIconMask) const;

	static std::vector<EnemyAffixDef*> s_affixDefs;

public:

	Name m_name = Name::Invalid;

	// Grants an ability by name (optional, Name::Invalid if this affix does not grant an ability)
	Name m_grantedAbilityName = Name::Invalid;

	float m_weight = 1.f;
	bool m_rare = false;

	uint8_t m_healthFlags = 0;

	uint32_t m_healthBarIconBit = 0; // The health bar icon with this affix's name. Every affix has one, so it also identifies the affix

	// Bonuses applied to the enemy that has this affix
	AbilityAttributes m_attributes;
};
