// Bradley Christensen - 2022-2026
#pragma once
#include "DamageRules.h"
#include "GameCommon.h"
#include "RunModifierPool.h"
#include "Engine/Core/Name.h"
#include <array>
#include <vector>



class BinaryArchive;
struct ToppingDef;
struct TowerPlacementRequest;
struct TowerSwirlRequest;



constexpr int MAX_MODIFIER_CHOICES = 3;



//----------------------------------------------------------------------------------------------------------------------
enum class GameMode
{
	Endless,
	Journey
};



//----------------------------------------------------------------------------------------------------------------------
struct PlaceableTower
{
	void Serialize(BinaryArchive& archive);

	Name  m_towerName = Name::Invalid;
	Name  m_flavorName = Name::Invalid;
	float m_baseCost = 0.f;
	float m_cost = 0.f;
};



//----------------------------------------------------------------------------------------------------------------------
struct MissionGenData
{
	void Serialize(BinaryArchive& archive);

	Name m_biomeName = Name::Invalid;
	Name m_mapName = Name::Invalid;
};



//----------------------------------------------------------------------------------------------------------------------
struct ExperienceLevelData
{
	bool m_isMaxLevel = false;
	int m_level = 0;
	float m_percentIntoLevel = 0.f;
	double m_experience = 0;
	double m_experienceIntoLevel = 0;
	double m_experienceNeededForNextLevel = 0;
	double m_totalExperienceForNextLevel = 0;
};



//----------------------------------------------------------------------------------------------------------------------
struct RunData
{
public:

	void InitAttributes();
	void Shutdown();
	void SerializeSummary(BinaryArchive& archive); // The start of Serialize, for reading what kind of run a save is without loading it
	void Serialize(BinaryArchive& archive); // Load the modifier pool first, active modifiers and choices are looked up in it
	void SerializeBanishes(BinaryArchive& archive);

	static ExperienceLevelData GetLevelData(double experience);
	ExperienceLevelData GetCurrentLevelData() const;
	int GetCurrentLevel() const;
	bool IsBossMission() const; // The last mission in each biome is its boss

	void RecalculateModifiedAttributes();
	void PostModifiersApplied();
	void SetAllAttributesToBase();
	void AddMissingAttributes(); // For loading saves from before some attributes were added to the game
	bool CanOfferModifier(RunModifierDef const& runModifierDef) const;
	bool HasModifiersToOffer() const;
	void GenerateModifierChoices();
	int GetRerollsLeft() const;
	bool CanRerollModifierChoice(int choiceIndex) const; // Needs a reroll left and another modifier that isn't showing
	void RerollModifierChoice(int choiceIndex); // Swaps one card for a different modifier and spends a reroll
	int GetBanishesLeft() const;
	bool CanBanishModifierChoice(int choiceIndex) const; // Needs a banish left and another modifier that isn't showing
	void BanishModifierChoice(int choiceIndex); // Like a reroll, but the modifier isn't offered again for the rest of the run
	bool IsModifierBanished(RunModifierDef const& runModifierDef) const;
	bool HasReplacementForChoice(int choiceIndex) const;
	RunModifierDef const* RollReplacementModifier(int choiceIndex) const; // Null if there's nothing to replace it with
	void GetReplacementCandidates(std::vector<RunModifierDef const*>& out_candidates, float& out_combinedWeight) const;
	void UnlockTopping(ToppingDef const& toppingDef); // Does nothing if it's already unlocked, or every slot is taken
	int GetNumUnlockedToppings() const;
	ToppingDef const* GetUnlockedTopping(int toppingIndex) const; // Null if the slot is empty
	void ResetModifiableAttributes();
	void ResetStateAttributes();
	void PrepareForMissionStart();
	void OnTowerPlacementSuccess(TowerPlacementRequest const& request);
	void OnSwirlSuccess(TowerSwirlRequest const& request);

	float GetHealth() const;
	double GetAttribute(Name attribute, double defaultValue = 0.0, bool errorIfNotFound = false) const;
	float GetFloatAttribute(Name attribute, float defaultValue = 0.f, bool errorIfNotFound = false) const;
	int GetIntAttribute(Name attribute, int defaultValue = 0, bool errorIfNotFound = false) const;

	void AddGold(float gold);
	void AddSells(int sells);
	void ApplyPlayerDamage(float damage);
	void ApplyPlayerHealthRegen(float deltaSeconds);
	void ApplyPlayerIncome();
	float GetSellRefund(float costOfPurchase, bool isGhost) const;
	float ApplySell(float costOfPurchase, bool isGhost);

public:

	// Current Mission Data
	int			m_missionIndex = 0;

	// Static Run Data
	RunModifierPool m_runModifierPool;

	// Generated Run Data
	uint32_t	m_seed = 0; // Mission seed = seed + missionIndex
	GameMode    m_mode = GameMode::Journey;
	std::vector<MissionGenData> m_missionGenData; // Picked by the RunDef

	// Attributes
	RunAttributes m_attributes;
	RunAttributes m_baseAttributes; // Unchanged for the duration of the run
	DamageRules m_damageRules; // Rebuilt with the attributes whenever run modifiers change, not saved
	std::array<ToppingDef const*, StaticGameSettings::s_toppingUnlockLimit> m_unlockedToppings = {}; // Same. In the order they were unlocked, empty slots last

	// Persistent Data (carries over from mission to mission)
	int			m_numModifierChoicesCompleted	= 0;
	std::vector<RunModifier*> m_activeRunModifiers;
	std::vector<RunModifierDef const*> m_banishedModifiers; // Not offered again. Ones that are already active stay active
	std::array<PlaceableTower, StaticGameSettings::s_flavorLimit + 1> m_placeableTowers = { "Wall1x1", Name::Invalid, 5.f, 5.f }; // +1 is for walls, bc they are not a flavor. Start with wall unlocked always.
	
	// Resettable Data (resets at the start of each mission)
	float		m_incomeIntervalSecondsRemaining	= StaticGameSettings::s_baseIncomeInterval;
	int			m_numActiveModifierChoices			= 0;
	std::array<RunModifierDef const*, MAX_MODIFIER_CHOICES> m_modifierChoices = {};

	// Persistent State (carries over from mission to mission)
	float m_currentTimeDilation = 1.f;

	// Transient State
	bool m_wantsModifierChoice = true;
	bool m_needsModifierRecalculation = true;
	bool m_godMode = false; // Debug: enemies reaching the goal don't hurt. Here, not in SCDebug, so it lasts the whole run
};



//----------------------------------------------------------------------------------------------------------------------
struct SCRunData
{
	// Damage systems read this once per run and pass it to CHealth::TakePayload
	DamageRules const& GetDamageRules() const;

	RunData* m_data = nullptr; // Pointer to the current run, which is held in the RunState.
};