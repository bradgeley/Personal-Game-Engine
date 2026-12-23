// Bradley Christensen - 2022-2026
#include "SCRunData.h"
#include "AttributeDef.h"
#include "CommonNames.h"
#include "GameCommon.h"
#include "TowerPlacementRequest.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/Math/Noise.h"
#include <algorithm>



//----------------------------------------------------------------------------------------------------------------------
void RunData::InitAttributes()
{
	// Add all the base values: Todo: make this data-driven (load from XML)

	// Most used attributes go first
	m_baseAttributes.SetValue(AttributeNames::Experience, 0.0);							// Persistent
	m_baseAttributes.SetValue(AttributeNames::ExpMulti, 0.0);							// Modifiable
	m_baseAttributes.SetValue(AttributeNames::Gold, StaticGameSettings::s_baseGold);	// State
	m_baseAttributes.SetValue(AttributeNames::GoldMulti, 0.0);							// Modifiable



	m_baseAttributes.SetValue(AttributeNames::Health, 0.0);								// State
	m_baseAttributes.SetValue(AttributeNames::SellsUsed, 0.0);							// State
	m_baseAttributes.SetValue(AttributeNames::RerollsUsed, 0.0);						// Persistent
	m_baseAttributes.SetValue(AttributeNames::BanishesUsed, 0.0);						// Persistent

	// Rest Modifiable
	m_baseAttributes.SetValue(AttributeNames::ModifierChoices, StaticGameSettings::s_baseModifierChoices);

	m_baseAttributes.SetValue(AttributeNames::MaxHealth, StaticGameSettings::s_basePlayerHealth);
	m_baseAttributes.SetValue(AttributeNames::HealthRegen, StaticGameSettings::s_basePlayerHealthRegen);
	m_baseAttributes.SetValue(AttributeNames::Income, StaticGameSettings::s_baseIncome);
	m_baseAttributes.SetValue(AttributeNames::IncomeInterval, StaticGameSettings::s_baseIncomeInterval);
	m_baseAttributes.SetValue(AttributeNames::FlavorLimit, StaticGameSettings::s_flavorLimit);
	m_baseAttributes.SetValue(AttributeNames::SwirlLimit, StaticGameSettings::s_baseSwirlLimit);
	m_baseAttributes.SetValue(AttributeNames::ToppingLimit, StaticGameSettings::s_baseToppingLimit);
	m_baseAttributes.SetValue(AttributeNames::SellLimit, StaticGameSettings::s_baseSellLimit);
	m_baseAttributes.SetValue(AttributeNames::SellRefundRatio, StaticGameSettings::s_baseSellRefundRatio);
	m_baseAttributes.SetValue(AttributeNames::CreditLimit, StaticGameSettings::s_baseCreditLimit);
	m_baseAttributes.SetValue(AttributeNames::SavingsInterestRate, StaticGameSettings::s_baseSavingsInterestRate);
	m_baseAttributes.SetValue(AttributeNames::DebtInterestRate, StaticGameSettings::s_baseDebtInterestRate);
	m_baseAttributes.SetValue(AttributeNames::TowerCostRamp, StaticGameSettings::s_baseTowerCostRamp);
	m_baseAttributes.SetValue(AttributeNames::RerollLimit, StaticGameSettings::s_baseModifierRerolls);
	m_baseAttributes.SetValue(AttributeNames::BanishLimit, StaticGameSettings::s_baseModifierBanishes);
	m_baseAttributes.SetValue(AttributeNames::BountyPerAffix, 0.0);
	m_baseAttributes.SetValue(AttributeNames::PhysicalPenetration, 0.0);
	m_baseAttributes.SetValue(AttributeNames::BurnPenetration, 0.0);
	m_baseAttributes.SetValue(AttributeNames::PoisonPenetration, 0.0);
	m_baseAttributes.SetValue(AttributeNames::BurnCleanseReduction, 0.0);
	m_baseAttributes.SetValue(AttributeNames::PoisonCleanseReduction, 0.0);
	m_baseAttributes.SetValue(AttributeNames::VulnerabilityCleanseReduction, 0.0);

	SetAllAttributesToBase();
}



//----------------------------------------------------------------------------------------------------------------------
void RunData::Shutdown()
{
	m_runModifierPool.Shutdown();
	for (RunModifier* activeModifier : m_activeRunModifiers)
	{
		delete activeModifier;
	}
	m_activeRunModifiers.clear();
}



//----------------------------------------------------------------------------------------------------------------------
ExperienceLevelData RunData::GetLevelData(double experience)
{
	auto const& expLookupTable = StaticGameSettings::GetExpLookupTable();

	auto it = std::upper_bound(expLookupTable.begin(), expLookupTable.end(), experience);

	ASSERT_OR_DIE(it != expLookupTable.begin(), "Experience is less than the first element in the exp lookup table, which is invalid");

	if (it == expLookupTable.end())
	{
		ExperienceLevelData levelData;
		levelData.m_experience = experience;
		levelData.m_isMaxLevel = true;
		levelData.m_level = StaticGameSettings::s_maxLevel;
		levelData.m_percentIntoLevel = 1.f;
		levelData.m_experienceIntoLevel = 0;
		levelData.m_experienceNeededForNextLevel = 0;
		levelData.m_totalExperienceForNextLevel = 0;
		return levelData;
	}

	double expRequiredForCurrentLevel = *(it - 1);
	double expRequiredForNextLevel = *it;

	ExperienceLevelData levelData;
	levelData.m_experience = experience;
	levelData.m_isMaxLevel = false;
	levelData.m_level = static_cast<int>(std::distance(expLookupTable.begin(), it));
	levelData.m_experienceIntoLevel = experience - expRequiredForCurrentLevel;
	levelData.m_experienceNeededForNextLevel = expRequiredForNextLevel - experience;
	levelData.m_totalExperienceForNextLevel = expRequiredForNextLevel - expRequiredForCurrentLevel;
	levelData.m_percentIntoLevel = static_cast<float>(static_cast<double>(levelData.m_experienceIntoLevel) / static_cast<double>(levelData.m_totalExperienceForNextLevel));
	return levelData;
}



//----------------------------------------------------------------------------------------------------------------------
ExperienceLevelData RunData::GetCurrentLevelData() const
{
	double experience = m_attributes.GetValue(AttributeNames::Experience, 0.0);
	return GetLevelData(experience);
}



//----------------------------------------------------------------------------------------------------------------------
int RunData::GetCurrentLevel() const
{
	auto const& expLookupTable = StaticGameSettings::GetExpLookupTable();

	double experience = m_attributes.GetValue(AttributeNames::Experience, 0.0);
	auto it = std::upper_bound(expLookupTable.begin(), expLookupTable.end(), experience);
	if (it == expLookupTable.end())
	{
		return StaticGameSettings::s_maxLevel;
	}

	int level = static_cast<int>(std::distance(expLookupTable.begin(), it));
	return level;
}



//----------------------------------------------------------------------------------------------------------------------
bool RunData::IsBossMission() const
{
	size_t missionIndex = static_cast<size_t>(m_missionIndex);
	size_t nextMissionIndex = missionIndex + 1;
	if (nextMissionIndex >= m_missionGenData.size())
	{
		return true;
	}
	return m_missionGenData[nextMissionIndex].m_biomeName != m_missionGenData[missionIndex].m_biomeName;
}



//----------------------------------------------------------------------------------------------------------------------
// Penetration and cleanse reduction are fractions, kept between 0 and 1 so a resist or cleanse never flips sign
//
static float GetDamageRuleFraction(RunAttributes const& attributes, Name const& attribute)
{
	return MathUtils::Clamp(attributes.GetValue(attribute, 0.f), 0.f, 1.f);
}



//----------------------------------------------------------------------------------------------------------------------
void RunData::RecalculateModifiedAttributes()
{
	ResetModifiableAttributes();
	m_damageRules = DamageRules();
	m_unlockedToppings.fill(nullptr);
	for (RunModifier* mod : m_activeRunModifiers)
	{
		mod->ApplyToRunData(*this);
	}
	for (RunModifier* mod : m_activeRunModifiers)
	{
		mod->ApplyOverridesToRunData(*this);
	}
	PostModifiersApplied();

	m_damageRules.m_physicalPenetration = GetDamageRuleFraction(m_attributes, AttributeNames::PhysicalPenetration);
	m_damageRules.m_burnPenetration = GetDamageRuleFraction(m_attributes, AttributeNames::BurnPenetration);
	m_damageRules.m_poisonPenetration = GetDamageRuleFraction(m_attributes, AttributeNames::PoisonPenetration);
	m_damageRules.m_burnCleanseReduction = GetDamageRuleFraction(m_attributes, AttributeNames::BurnCleanseReduction);
	m_damageRules.m_poisonCleanseReduction = GetDamageRuleFraction(m_attributes, AttributeNames::PoisonCleanseReduction);
	m_damageRules.m_vulnerabilityCleanseReduction = GetDamageRuleFraction(m_attributes, AttributeNames::VulnerabilityCleanseReduction);

	m_needsModifierRecalculation = false;
}



//----------------------------------------------------------------------------------------------------------------------
// Fixes up attributes after modifiers are applied
//
void RunData::PostModifiersApplied()
{
	// Modifiers can lower the income interval, don't let it go below the minimum
	float incomeInterval = m_attributes.GetValue(AttributeNames::IncomeInterval, StaticGameSettings::s_baseIncomeInterval);
	if (incomeInterval < StaticGameSettings::s_minIncomeInterval)
	{
		m_attributes.SetValue(AttributeNames::IncomeInterval, StaticGameSettings::s_minIncomeInterval);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void RunData::SetAllAttributesToBase()
{
	for (int i = 0; i < m_baseAttributes.m_count; ++i)
	{
		Name attrName = m_baseAttributes.m_keys[i];
		m_attributes.SetValue(attrName, m_baseAttributes.GetValue(attrName, 0.0));
	}

	// Special case base values
	float maxHealth = m_baseAttributes.GetValue(AttributeNames::MaxHealth, 0.f);
	m_attributes.SetValue(AttributeNames::Health, maxHealth);
}



//----------------------------------------------------------------------------------------------------------------------
void RunData::AddMissingAttributes()
{
	RunData defaults;
	defaults.InitAttributes();

	RunAttributes const& defaultAttributes = defaults.m_baseAttributes;
	for (int i = 0; i < defaultAttributes.m_count; ++i)
	{
		Name const attrName = defaultAttributes.m_keys[i];
		auto const keysBegin = m_baseAttributes.m_keys.begin();
		auto const keysEnd = keysBegin + m_baseAttributes.m_count;
		if (std::find(keysBegin, keysEnd, attrName) == keysEnd)
		{
			double const defaultValue = defaultAttributes.m_values[i];
			m_baseAttributes.SetValue(attrName, defaultValue);
			m_attributes.SetValue(attrName, defaultValue);
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Not if it was banished, requires a higher level, or is already active and at (or somehow past) max level
//
bool RunData::CanOfferModifier(RunModifierDef const& runModifierDef) const
{
	if (IsModifierBanished(runModifierDef))
	{
		return false;
	}

	if (!runModifierDef.AreRequirementsMet(*this))
	{
		return false;
	}

	for (RunModifier const* activeModifier : m_activeRunModifiers)
	{
		if (&activeModifier->m_def == &runModifierDef && activeModifier->m_level >= runModifierDef.m_maxLevel)
		{
			return false;
		}
	}
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
bool RunData::HasModifiersToOffer() const
{
	for (RunModifierDef const* runModifierDef : m_runModifierPool.m_runModifierDefs)
	{
		if (CanOfferModifier(*runModifierDef))
		{
			return true;
		}
	}
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
// Weighted random pick, randomZeroToOne from Noise so runs stay deterministic. -1 if there's nothing to pick.
//
static int PickWeightedModifier(std::vector<RunModifierDef const*> const& modifiers, float combinedWeight, float randomZeroToOne)
{
	float randomValue = MathUtils::RangeMapClamped(randomZeroToOne, 0.f, 1.f, 0.f, combinedWeight);
	int numModifiers = static_cast<int>(modifiers.size());
	for (int modIndex = 0; modIndex < numModifiers; ++modIndex)
	{
		RunModifierDef const* runModifierDef = modifiers[modIndex];
		randomValue -= runModifierDef->m_weight;

		// Float rounding (combinedWeight is a running sum, minus picked weights) can leave randomValue a hair above 0
		// after the last modifier, so the last one always takes the roll
		bool isLastModifier = (modIndex == numModifiers - 1);
		if (randomValue <= 0.f || isLastModifier)
		{
			return modIndex;
		}
	}
	return -1;
}



//----------------------------------------------------------------------------------------------------------------------
void RunData::GenerateModifierChoices()
{
	std::vector<RunModifierDef const*> const& allRunModifiers = m_runModifierPool.m_runModifierDefs;

	std::vector<RunModifierDef const*> filteredModifiers;

	for (RunModifierDef const*& modifierChoice : m_modifierChoices)
	{
		modifierChoice = nullptr;
	}

	float combinedWeight = 0.f;
	for (RunModifierDef const* runModifierDef : allRunModifiers)
	{
		if (CanOfferModifier(*runModifierDef))
		{
			filteredModifiers.push_back(runModifierDef);
			combinedWeight += runModifierDef->m_weight;
		}
	}

	m_numActiveModifierChoices = 0;
	for (int choiceIndex = 0; choiceIndex < MAX_MODIFIER_CHOICES; ++choiceIndex)
	{
		float randomValue = Noise::GetNoiseZeroToOne1D(choiceIndex, m_seed + m_numModifierChoicesCompleted);
		int pickedIndex = PickWeightedModifier(filteredModifiers, combinedWeight, randomValue);
		if (pickedIndex < 0)
		{
			break;
		}

		RunModifierDef const* runModifierDef = filteredModifiers[pickedIndex];
		m_modifierChoices[choiceIndex] = runModifierDef;
		m_numActiveModifierChoices++;
		filteredModifiers[pickedIndex] = filteredModifiers.back();
		filteredModifiers.pop_back();
		combinedWeight -= runModifierDef->m_weight;
	}

	if (m_numActiveModifierChoices == 0)
	{
		// For now, just remove any extra choices after all options are exhausted
		m_attributes.SetValue(AttributeNames::ModifierChoices, 0);
	}
}



//----------------------------------------------------------------------------------------------------------------------
int RunData::GetRerollsLeft() const
{
	return MathUtils::Max(GetIntAttribute(AttributeNames::RerollLimit, 0) - GetIntAttribute(AttributeNames::RerollsUsed, 0), 0);
}



//----------------------------------------------------------------------------------------------------------------------
// Modifiers that could be offered and aren't already one of the cards
//
void RunData::GetReplacementCandidates(std::vector<RunModifierDef const*>& out_candidates, float& out_combinedWeight) const
{
	out_combinedWeight = 0.f;
	for (RunModifierDef const* runModifierDef : m_runModifierPool.m_runModifierDefs)
	{
		if (!CanOfferModifier(*runModifierDef))
		{
			continue;
		}
		if (std::find(m_modifierChoices.begin(), m_modifierChoices.end(), runModifierDef) != m_modifierChoices.end())
		{
			continue;
		}
		out_candidates.push_back(runModifierDef);
		out_combinedWeight += runModifierDef->m_weight;
	}
}



//----------------------------------------------------------------------------------------------------------------------
bool RunData::HasReplacementForChoice(int choiceIndex) const
{
	if (choiceIndex < 0 || choiceIndex >= MAX_MODIFIER_CHOICES || m_modifierChoices[choiceIndex] == nullptr)
	{
		return false;
	}

	std::vector<RunModifierDef const*> candidates;
	float combinedWeight = 0.f;
	GetReplacementCandidates(candidates, combinedWeight);
	return !candidates.empty();
}



//----------------------------------------------------------------------------------------------------------------------
RunModifierDef const* RunData::RollReplacementModifier(int choiceIndex) const
{
	std::vector<RunModifierDef const*> candidates;
	float combinedWeight = 0.f;
	GetReplacementCandidates(candidates, combinedWeight);

	// A different roll for every card replaced this run, so replacing the same card twice can give different results
	int const numReplaced = GetIntAttribute(AttributeNames::RerollsUsed, 0) + GetIntAttribute(AttributeNames::BanishesUsed, 0);
	float const randomValue = Noise::GetNoiseZeroToOne1D(choiceIndex, m_seed + m_numModifierChoicesCompleted + 1000 * (numReplaced + 1));
	int const pickedIndex = PickWeightedModifier(candidates, combinedWeight, randomValue);
	return pickedIndex >= 0 ? candidates[pickedIndex] : nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
bool RunData::CanRerollModifierChoice(int choiceIndex) const
{
	return GetRerollsLeft() > 0 && HasReplacementForChoice(choiceIndex);
}



//----------------------------------------------------------------------------------------------------------------------
void RunData::RerollModifierChoice(int choiceIndex)
{
	if (!CanRerollModifierChoice(choiceIndex))
	{
		return;
	}

	m_modifierChoices[choiceIndex] = RollReplacementModifier(choiceIndex);
	m_attributes.AddValue(AttributeNames::RerollsUsed, 1.f);
}



//----------------------------------------------------------------------------------------------------------------------
int RunData::GetBanishesLeft() const
{
	return MathUtils::Max(GetIntAttribute(AttributeNames::BanishLimit, 0) - GetIntAttribute(AttributeNames::BanishesUsed, 0), 0);
}



//----------------------------------------------------------------------------------------------------------------------
bool RunData::IsModifierBanished(RunModifierDef const& runModifierDef) const
{
	return std::find(m_banishedModifiers.begin(), m_banishedModifiers.end(), &runModifierDef) != m_banishedModifiers.end();
}



//----------------------------------------------------------------------------------------------------------------------
bool RunData::CanBanishModifierChoice(int choiceIndex) const
{
	return GetBanishesLeft() > 0 && HasReplacementForChoice(choiceIndex);
}



//----------------------------------------------------------------------------------------------------------------------
void RunData::BanishModifierChoice(int choiceIndex)
{
	if (!CanBanishModifierChoice(choiceIndex))
	{
		return;
	}

	RunModifierDef const* replacement = RollReplacementModifier(choiceIndex);
	m_banishedModifiers.push_back(m_modifierChoices[choiceIndex]);
	m_modifierChoices[choiceIndex] = replacement;
	m_attributes.AddValue(AttributeNames::BanishesUsed, 1.f);
}



//----------------------------------------------------------------------------------------------------------------------
void RunData::UnlockTopping(ToppingDef const& toppingDef)
{
	for (ToppingDef const*& unlockedTopping : m_unlockedToppings)
	{
		if (unlockedTopping == &toppingDef)
		{
			return;
		}
		if (unlockedTopping == nullptr)
		{
			unlockedTopping = &toppingDef;
			return;
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
int RunData::GetNumUnlockedToppings() const
{
	auto const firstEmptySlot = std::find(m_unlockedToppings.begin(), m_unlockedToppings.end(), static_cast<ToppingDef const*>(nullptr));
	return static_cast<int>(std::distance(m_unlockedToppings.begin(), firstEmptySlot));
}



//----------------------------------------------------------------------------------------------------------------------
ToppingDef const* RunData::GetUnlockedTopping(int toppingIndex) const
{
	if (toppingIndex < 0 || toppingIndex >= static_cast<int>(m_unlockedToppings.size()))
	{
		return nullptr;
	}
	return m_unlockedToppings[toppingIndex];
}



//----------------------------------------------------------------------------------------------------------------------
void RunData::ResetModifiableAttributes()
{
	for (int i = 0; i < m_attributes.m_count; ++i)
	{
		Name attrName = m_attributes.m_keys[i];
		AttributeDef const* def = AttributeDef::GetAttributeDef(attrName);
		if (def && !def->GetIsState() && !def->GetIsPersistent())
		{
			double baseValue = m_baseAttributes.GetValue(attrName, 0.0);
			m_attributes.SetValue(attrName, baseValue);
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
// State attributes (state="true" in AttributeDefs.xml: gold, health, sells used) only last for one mission
//
void RunData::ResetStateAttributes()
{
	for (int i = 0; i < m_attributes.m_count; ++i)
	{
		Name attrName = m_attributes.m_keys[i];
		AttributeDef const* def = AttributeDef::GetAttributeDef(attrName);
		if (def && def->GetIsState())
		{
			double baseValue = m_baseAttributes.GetValue(attrName, 0.0);
			m_attributes.SetValue(attrName, baseValue);
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void RunData::PrepareForMissionStart()
{
	ResetStateAttributes();

	// Starting gold gets the gold multiplier, and health starts full
	float gold = m_attributes.GetValue(AttributeNames::Gold, 0.f);
	float goldMulti = m_attributes.GetValue(AttributeNames::GoldMulti, 0.f);
	gold *= (1.f + goldMulti);
	float maxHealth = m_attributes.GetValue(AttributeNames::MaxHealth, 0.f);
	float incomeInterval = m_attributes.GetValue(AttributeNames::IncomeInterval, 0.f);

	m_attributes.SetValue(AttributeNames::Gold, gold);
	m_attributes.SetValue(AttributeNames::Health, maxHealth);

	m_incomeIntervalSecondsRemaining = incomeInterval;

	m_numActiveModifierChoices = 0;
	m_modifierChoices.fill(nullptr);

	m_needsModifierRecalculation = true;
	m_wantsModifierChoice = true;

	for (PlaceableTower& tower : m_placeableTowers)
	{
		tower.m_cost = tower.m_baseCost;
	}
}



//----------------------------------------------------------------------------------------------------------------------
void RunData::OnTowerPlacementSuccess(TowerPlacementRequest const& request)
{
	m_attributes.AddValue(AttributeNames::Gold, -request.m_cost);

	float costRampValue = m_attributes.GetValue(AttributeNames::TowerCostRamp, 0.f);

	for (PlaceableTower& tower : m_placeableTowers)
	{
		if (tower.m_towerName == request.m_towerEntityName && tower.m_flavorName == request.m_flavorName)
		{
			tower.m_cost *= (1.f + costRampValue);
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void RunData::OnSwirlSuccess(TowerSwirlRequest const& request)
{
	m_attributes.AddValue(AttributeNames::Gold, -request.m_cost);
	
	float costRampValue = m_attributes.GetValue(AttributeNames::TowerCostRamp, 0.f);

	for (PlaceableTower& tower : m_placeableTowers)
	{
		if (tower.m_flavorName == request.m_flavor)
		{
			tower.m_cost *= (1.f + costRampValue);
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
float RunData::GetHealth() const
{
	return m_attributes.GetValue(AttributeNames::Health, 0.f);
}



//----------------------------------------------------------------------------------------------------------------------
double RunData::GetAttribute(Name attribute, double defaultValue, bool errorIfNotFound) const
{
	return m_attributes.GetValue(attribute, defaultValue, errorIfNotFound);
}



//----------------------------------------------------------------------------------------------------------------------
float RunData::GetFloatAttribute(Name attribute, float defaultValue, bool errorIfNotFound) const
{
	return m_attributes.GetValue(attribute, defaultValue, errorIfNotFound);
}



//----------------------------------------------------------------------------------------------------------------------
int RunData::GetIntAttribute(Name attribute, int defaultValue, bool errorIfNotFound) const
{
	return m_attributes.GetValue(attribute, defaultValue, errorIfNotFound);
}



//----------------------------------------------------------------------------------------------------------------------
void RunData::AddGold(float gold)
{
	float goldGainMulti = m_attributes.GetValue(AttributeNames::GoldMulti, 0.f);
	m_attributes.AddValue(AttributeNames::Gold, gold * (1.f + goldGainMulti));
}



//----------------------------------------------------------------------------------------------------------------------
void RunData::AddSells(int sells)
{
	// Grants sells by un-using them. SellLimit can't take it: it's rebuilt from base + modifiers on recalculation.
	m_attributes.AddValue(AttributeNames::SellsUsed, static_cast<float>(-sells));
}



//----------------------------------------------------------------------------------------------------------------------
void RunData::ApplyPlayerDamage(float damage)
{
	m_attributes.AddValue(AttributeNames::Health, -damage);
}



//----------------------------------------------------------------------------------------------------------------------
void RunData::ApplyPlayerHealthRegen(float deltaSeconds)
{
	float health = m_attributes.GetValue(AttributeNames::Health, 0.f);
	if (health <= 0.f)
	{
		return;
	}

	float healthRegen = m_attributes.GetValue(AttributeNames::HealthRegen, 0.f);
	float maxHealth = m_attributes.GetValue(AttributeNames::MaxHealth, 0.f);

	health += healthRegen * deltaSeconds;
	if (health > maxHealth)
	{
		health = maxHealth;
	}

	m_attributes.SetValue(AttributeNames::Health, health);
}



//----------------------------------------------------------------------------------------------------------------------
void RunData::ApplyPlayerIncome()
{
	int level = GetCurrentLevel();

	while (m_incomeIntervalSecondsRemaining <= 0.f)
	{
		float income = m_attributes.GetValue(AttributeNames::Income, StaticGameSettings::s_baseIncome);
		float incomeIncrease = level * StaticGameSettings::s_baseIncomePerLevel;

		float totalIncome = income + incomeIncrease;
		float gold = m_attributes.GetValue(AttributeNames::Gold, 0.f);
		float goldMulti = m_attributes.GetValue(AttributeNames::GoldMulti, 0.f);

		gold += totalIncome * (1.f + goldMulti);

		if (gold > 0.f)
		{
			float savingsInterestRate = m_attributes.GetValue(AttributeNames::SavingsInterestRate, StaticGameSettings::s_baseSavingsInterestRate);
			gold += gold * savingsInterestRate;
		}
		else if (gold < 0.f)
		{
			float debtInterestRate = m_attributes.GetValue(AttributeNames::DebtInterestRate, StaticGameSettings::s_baseDebtInterestRate);
			gold += gold * debtInterestRate;
		}

		m_attributes.SetValue(AttributeNames::Gold, gold);

		float incomeInterval = m_attributes.GetValue(AttributeNames::IncomeInterval, StaticGameSettings::s_baseIncomeInterval);
		ASSERT_OR_DIE(incomeInterval > 0.f, StringUtils::StringF("RunData::ApplyPlayerIncome - IncomeInterval must be positive (is %.3f), or this loop never ends", incomeInterval));
		m_incomeIntervalSecondsRemaining += incomeInterval;
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Ghost towers sell for everything they cost
//
float RunData::GetSellRefund(float costOfPurchase, bool isGhost) const
{
	if (isGhost)
	{
		return costOfPurchase;
	}
	return costOfPurchase * m_attributes.GetValue(AttributeNames::SellRefundRatio, 0.f);
}



//----------------------------------------------------------------------------------------------------------------------
float RunData::ApplySell(float costOfPurchase, bool isGhost)
{
	float refund = GetSellRefund(costOfPurchase, isGhost);
	m_attributes.AddValue(AttributeNames::Gold, refund);
	return refund;
}



//----------------------------------------------------------------------------------------------------------------------
void PlaceableTower::Serialize(BinaryArchive& archive)
{
	char unusedHotkey = 0; // Now in UserSettings. Still saved so that the save format didn't have to change
	archive.Serialize(m_towerName, m_flavorName, unusedHotkey, m_baseCost, m_cost);
}



//----------------------------------------------------------------------------------------------------------------------
void MissionGenData::Serialize(BinaryArchive& archive)
{
	archive.Serialize(m_biomeName, m_mapName);
}



//----------------------------------------------------------------------------------------------------------------------
static RunModifierDef const* FindSavedRunModifierDef(BinaryArchive& archive, RunModifierPool const& pool, Name modifierName)
{
	RunModifierDef const* modifierDef = pool.GetRunModifierDef(modifierName);
	if (!modifierDef)
	{
		archive.SetError(StringUtils::StringF("Run modifier %s no longer exists", modifierName.ToCStr()));
	}
	return modifierDef;
}



//----------------------------------------------------------------------------------------------------------------------
void RunData::SerializeSummary(BinaryArchive& archive)
{
	archive.Serialize(m_missionIndex, m_seed, m_mode);
}



//----------------------------------------------------------------------------------------------------------------------
void RunData::Serialize(BinaryArchive& archive)
{
	SerializeSummary(archive);
	archive.Serialize(m_missionGenData);
	archive.Serialize(m_attributes, m_baseAttributes);
	std::array<uint8_t, StaticGameSettings::s_flavorLimit + 1> unusedKeyBindings = {}; // Same as PlaceableTower's hotkey
	archive.Serialize(m_numModifierChoicesCompleted, m_placeableTowers, unusedKeyBindings);
	archive.Serialize(m_incomeIntervalSecondsRemaining, m_numActiveModifierChoices, m_currentTimeDilation);
	archive.Serialize(m_wantsModifierChoice, m_needsModifierRecalculation);
	if (archive.IsReading())
	{
		m_needsModifierRecalculation = true; // m_damageRules and m_unlockedToppings aren't saved
	}

	// Active modifiers are saved as name and level. Don't call Apply when loading them, what it changed is already saved.
	uint32_t numActiveModifiers = static_cast<uint32_t>(m_activeRunModifiers.size());
	archive.Serialize(numActiveModifiers);
	if (archive.IsWriting())
	{
		for (RunModifier* modifier : m_activeRunModifiers)
		{
			Name modifierName = modifier->m_def.m_name;
			archive.Serialize(modifierName, modifier->m_level);
		}
	}
	else
	{
		for (RunModifier* modifier : m_activeRunModifiers)
		{
			delete modifier;
		}
		m_activeRunModifiers.clear();

		for (uint32_t i = 0; i < numActiveModifiers && !archive.HasError(); ++i)
		{
			Name modifierName = Name::Invalid;
			int level = 1;
			archive.Serialize(modifierName, level);
			if (RunModifierDef const* modifierDef = FindSavedRunModifierDef(archive, m_runModifierPool, modifierName))
			{
				RunModifier* modifier = modifierDef->MakeModifierInstance();
				modifier->m_level = level;
				m_activeRunModifiers.push_back(modifier);
			}
		}
	}

	for (RunModifierDef const*& modifierChoice : m_modifierChoices)
	{
		Name modifierName = modifierChoice ? modifierChoice->m_name : Name::Invalid;
		archive.Serialize(modifierName);
		if (archive.IsReading())
		{
			modifierChoice = modifierName.IsValid() ? FindSavedRunModifierDef(archive, m_runModifierPool, modifierName) : nullptr;
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Saved as names, in a section of their own
//
void RunData::SerializeBanishes(BinaryArchive& archive)
{
	std::vector<Name> banishedNames;
	for (RunModifierDef const* banishedModifier : m_banishedModifiers)
	{
		banishedNames.push_back(banishedModifier->m_name);
	}

	archive.Serialize(banishedNames);

	if (archive.IsWriting())
	{
		return;
	}

	m_banishedModifiers.clear();
	for (Name const& banishedName : banishedNames)
	{
		// One that's no longer in the game can't be offered anyway
		if (RunModifierDef const* banishedModifier = m_runModifierPool.GetRunModifierDef(banishedName))
		{
			m_banishedModifiers.push_back(banishedModifier);
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
DamageRules const& SCRunData::GetDamageRules() const
{
	static DamageRules const s_noDamageRules;
	if (m_data == nullptr)
	{
		return s_noDamageRules;
	}
	return m_data->m_damageRules;
}
