// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/Core/Name.h"



//----------------------------------------------------------------------------------------------------------------------
namespace CommonNames
{
	inline Name const Tower = Name("Tower");
	inline Name const Tower2x2 = Name("Tower2x2");
	inline Name const Boss = Name("Boss");
	inline Name const Enemy = Name("Enemy");
	inline Name const Small = Name("Small");
	inline Name const Medium = Name("Medium");
	inline Name const Large = Name("Large");
	inline Name const Obstacle = Name("Obstacle");
	inline Name const Death = Name("Death");
}



//----------------------------------------------------------------------------------------------------------------------
namespace EventNames
{
	inline Name const StartWaves = Name("StartWaves");
}



//----------------------------------------------------------------------------------------------------------------------
namespace WindowNames
{
	inline Name const PreviousMode = Name("PreviousMode");
	inline Name const Window = Name("Window");
	inline Name const Mode = Name("Mode");
	inline Name const HasFocus = Name("HasFocus");
	inline Name const Char = Name("Char");
	inline Name const Key = Name("Key");
	inline Name const MouseButton = Name("MouseButton");
	inline Name const WheelChange = Name("WheelChange");
}



//----------------------------------------------------------------------------------------------------------------------
namespace AttributeNames
{
	// Shared
	inline Name const MaxHealthMulti = Name("MaxHealthMulti");

	// Base Payload Values
	inline Name const Physical = Name("Physical");
	inline Name const Burn = Name("Burn");
	inline Name const Poison = Name("Poison");
	inline Name const Vulnerability = Name("Vulnerability");
	inline Name const Slow = Name("Slow");
	inline Name const Haste = Name("Haste");

	// Base Ability Values
	inline Name const CritChance = Name("CritChance");
	inline Name const ChainCount = Name("ChainCount");
	inline Name const ChainChance = Name("ChainChance");
	inline Name const Multishot = Name("Multishot");

	// Ability Multipliers
	inline Name const PhysicalMulti = Name("PhysicalMulti");
	inline Name const BurnMulti = Name("BurnMulti");
	inline Name const PoisonMulti = Name("PoisonMulti");
	inline Name const VulnerabilityMulti = Name("VulnerabilityMulti");
	inline Name const SlowMulti = Name("SlowMulti");
	inline Name const HasteMulti = Name("HasteMulti");
	inline Name const AttackSpeedMulti = Name("AttackSpeedMulti");
	inline Name const RangeMulti = Name("RangeMulti");
	inline Name const AreaOfEffectMulti = Name("AreaOfEffectMulti");
	inline Name const AreaDamageMulti = Name("AreaDamageMulti");
	inline Name const ProjSpeedMulti = Name("ProjSpeedMulti");
	inline Name const CritMulti = Name("CritMulti");
	inline Name const ChainDistanceMulti = Name("ChainDistanceMulti");

	// Enemy Base Values
	inline Name const PhysicalResist = Name("PhysicalResist");
	inline Name const BurnResist = Name("BurnResist");
	inline Name const PoisonResist = Name("PoisonResist");
	inline Name const VulnerabilityResist = Name("VulnerabilityResist");
	inline Name const SlowResist = Name("SlowResist");

	// Enemy Multipliers
	inline Name const MoveSpeedMulti = Name("MoveSpeedMulti");

	// Meta - Persistent State
	inline Name const Experience = Name("Experience");
	inline Name const ModifierChoices = Name("ModifierChoices");
	inline Name const RerollsUsed = Name("RerollsUsed");
	inline Name const BanishesUsed = Name("BanishesUsed");

	// Meta - Transient State
	inline Name const Gold = Name("Gold");
	inline Name const Health = Name("Health");
	inline Name const SellsUsed = Name("SellsUsed");

	// Meta - Base Values
	inline Name const MaxHealth = Name("MaxHealth");
	inline Name const HealthRegen = Name("HealthRegen");
	inline Name const Income = Name("Income");
	inline Name const IncomeInterval = Name("IncomeInterval");
	inline Name const FlavorLimit = Name("FlavorLimit");
	inline Name const SwirlLimit = Name("SwirlLimit");
	inline Name const ToppingLimit = Name("ToppingLimit");
	inline Name const SellLimit = Name("SellLimit");
	inline Name const SellRefundRatio = Name("SellRefundRatio");
	inline Name const CreditLimit = Name("CreditLimit");
	inline Name const SavingsInterestRate = Name("SavingsInterestRate");
	inline Name const DebtInterestRate = Name("DebtInterestRate");
	inline Name const TowerCostRamp = Name("TowerCostRamp");
	inline Name const RerollLimit = Name("RerollLimit");
	inline Name const BanishLimit = Name("BanishLimit");
	inline Name const BountyPerAffix = Name("BountyPerAffix");

	// Meta - Affix Counters (see DamageRules)
	inline Name const PhysicalPenetration = Name("PhysicalPenetration");
	inline Name const BurnPenetration = Name("BurnPenetration");
	inline Name const PoisonPenetration = Name("PoisonPenetration");
	inline Name const BurnCleanseReduction = Name("BurnCleanseReduction");
	inline Name const PoisonCleanseReduction = Name("PoisonCleanseReduction");
	inline Name const VulnerabilityCleanseReduction = Name("VulnerabilityCleanseReduction");

	// Meta - Multipliers
	inline Name const ExpMulti = Name("ExpMulti");
	inline Name const GoldMulti = Name("GoldMulti");
}