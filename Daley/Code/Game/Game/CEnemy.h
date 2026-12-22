// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/Core/Name.h"
#include <cstdint>

class BinaryArchive;



//----------------------------------------------------------------------------------------------------------------------
// Set when the enemy spawns: bosses are Boss, others can roll magic or rare. Bosses are never also magic or rare.
// Saved, so keep the values in order and add new ones at the end.
//
enum class EnemyRarity : uint8_t
{
	Normal,
	Magic,
	Rare,
	Boss,

	Count,
};



//----------------------------------------------------------------------------------------------------------------------
// On every enemy, and only on enemies. An entity def with an <Enemy/> element gets one.
//
struct CEnemy
{
public:

	CEnemy() = default;
	explicit CEnemy(void const* xmlElement);

	void Serialize(BinaryArchive& archive);

public:

	EnemyRarity m_rarity = EnemyRarity::Normal;
	uint8_t m_numAffixes = 0; // Set in SpawnEntity. Bounty Hunter pays BountyPerAffix gold for each one

	Name m_family = Name::Invalid; // The tag shared by every size of this enemy, eg. ant. From the def, not saved

	float m_leakDamageMultiplier = 1.f; // Multiplies the damage it does to the player if it reaches the goal
};
