// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/Renderer/Rgba8.h"
#include <array>



//----------------------------------------------------------------------------------------------------------------------
extern class Application* g_app;



//----------------------------------------------------------------------------------------------------------------------
enum class FramePhase : int
{
    PrePhysics,
    Physics,
    PostPhysics,
    Render,
    PostRender,
};



//----------------------------------------------------------------------------------------------------------------------
enum class EDirection : int
{
    North,
    South,
    East,
    West,
    NorthEast,
    NorthWest,
    SouthEast,
    SouthWest,
};



//----------------------------------------------------------------------------------------------------------------------
enum class AbilityScalingType : uint8_t
{
	Attribute,			// Scales off of base attributes
	Flat,				// Value treated as flat amount
	RatioOfMaxHealth,	// Value == base * target max health
};



//----------------------------------------------------------------------------------------------------------------------
namespace StaticGameSettings
{
	// Rendering
	static Rgba8		   s_magicEnemyOutlineTint			= Rgba8(0, 0, 255, 255);
	static Rgba8		   s_rareEnemyOutlineTint			= Rgba8(255, 255, 0, 255);
	static constexpr float s_minHealthBarIconSize			= 0.25f; // Tiles. Icons are a third of the health bar's width, which scales with the enemy's size,
	static constexpr float s_maxHealthBarIconSize			= 0.6f;  // clamped to this range so huge enemies don't get huge icons (scale 1 = 0.25, scale 2 = 0.5)

    // Static
    static constexpr float s_burnDecayedValueAfterOneSecond	= 0.75f;
	static constexpr double s_slowStatusTimeDilation		= 0.5;
	static constexpr double s_hasteStatusTimeDilation		= 1.5;
	static constexpr double s_vulnerabilityExponent			= 0.5;
	static constexpr float s_burnSuppressionRatio			= 0.5f;	
	static constexpr float s_poisonSuppressionRatio			= 0.5f;	

	// Tower Settings
	static constexpr float s_baseCritMultiplier				= 1.f; // Bonus on top of 1x, so a base crit is 2x
	static constexpr float s_baseChainChance				= 1.f;
	static constexpr float s_baseChainDistance				= 10.f;
	static constexpr float s_baseChainPayloadMulti			= 0.8f;
	static constexpr int   s_maxChainTargets				= 5; // Absolute maximum
	static constexpr int   s_maxVolleyTargets				= 8; // Absolute maximum targets in 1 volley (1 + multishot)
	static constexpr float s_minTowerRetargetDelay			= 0.05f; // After a search finds no target, how long (tower time) before searching again.
	static constexpr float s_maxTowerRetargetDelay			= 0.15f; // Random in this range, so towers that fail on the same frame don't all search again together.
	static constexpr int   s_flavorLimit					= 4; // max flavors that can be unlocked in 1 run
	static constexpr int   s_baseSwirlLimit					= 1; // max flavors that can be put into 1 tower baseline
	static constexpr int   s_absoluteSwirlLimit				= 3; // max flavors that can ever be put into 1 tower
	static constexpr int   s_toppingUnlockLimit				= 3; // max toppings that can be unlocked in 1 run. Each one needs a GameAction for its key, see KeyBindings.h
	static constexpr int   s_baseToppingLimit				= 1; // max toppings that can be put on 1 tower baseline
	static constexpr int   s_absoluteToppingLimit			= 4; // max toppings that can ever be put on 1 tower

	// Player Settings
	static constexpr float s_basePlayerHealth				= 100.f;
	static constexpr float s_basePlayerHealthRegen			= 0.1f;

	// Experience
	static constexpr double s_baseLevelExpRequirement		= 100.0;
	static constexpr double s_expRequirementExponent		= 1.15;
	static constexpr int    s_maxLevel						= 100;

	// Economy
	static constexpr float s_baseGold						= 100.f;
	static constexpr float s_baseIncome						= 40.f;
	static constexpr float s_baseIncomePerLevel				= 0.5f;
	static constexpr float s_baseCreditLimit				= 0.f;
	static constexpr float s_baseSavingsInterestRate		= 0.005f;
	static constexpr float s_baseDebtInterestRate			= 0.5f;
	static constexpr float s_baseIncomeInterval				= 30.f;
	static constexpr float s_minIncomeInterval				= 15.f;
	static constexpr float s_baseSwirlCost					= 50.f;
	static constexpr float s_baseToppingCost				= 50.f;
	static constexpr int   s_baseSellLimit					= 5;
	static constexpr float s_baseSellRefundRatio			= 0.5f;
	static constexpr float s_baseTowerCostRamp				= 0.0f;
	static constexpr int   s_baseModifierChoices			= 1;
	static constexpr int   s_baseModifierRerolls			= 2;
	static constexpr int   s_baseModifierBanishes			= 2;

	// Tower Veterancy (see TowerVeterancy.h)
	static constexpr int   s_towerMaxLevel					= 5;

	// Difficulty Settings
	static constexpr float s_maxEnemyResist					= 0.9f; // Resistances from rarity and affixes add together, up to this
	static constexpr int   s_endlessMagicAffixWaveInterval	= 100;	// In endless, magic enemies get 1 more affix every this many waves
	static constexpr int   s_endlessRareAffixWaveInterval	= 50;	// The same for rare enemies
	static constexpr float s_endlessEntityMultiplierIncreasePerWave = 1.1f;
	static constexpr float s_endlessHealthMultiplierIncreasePerWave = 0.3f; // Journey uses 0.15 (LevelWaveGenModifiers). Compared to that, and before the dip below, health is 1.6x by wave 10, 1.9x by wave 50, then levels off near 2x
	static constexpr float s_endlessHealthDip				= 0.15f; // Enemies have this much less health in waves 10 to 20, fading in from wave 5 and out by wave 30

	// Magic/Rare Enemy Settings
	static constexpr float s_baseMagicEnemyChance			= 0.05f;
	static constexpr float s_magicEnemyChanceIncreasePerWave= 0.0025f;
	static constexpr float s_magicEnemyHealthMultiplier		= 1.5f;
	static constexpr float s_magicEnemySizeMultiplier		= 1.1f;
	static constexpr float s_magicEnemySpeedMultiplier		= 0.9f;
	static constexpr float s_magicEnemyExpMultiplier		= 3.f;
	static constexpr int   s_magicEnemyBaseNumAffixes		= 1;
	static constexpr float s_magicEnemyBaseResist			= 0.1f; // To physical, burn and poison

	static constexpr float s_baseRareEnemyChance			= 0.01f;
	static constexpr float s_rareEnemyChanceIncreasePerWave	= 0.001f;
	static constexpr float s_rareEnemyHealthMultiplier		= 5.f;
	static constexpr float s_rareEnemySizeMultiplier		= 1.25f;
	static constexpr float s_rareEnemySpeedMultiplier		= 0.75f;
	static constexpr float s_rareEnemyExpMultiplier			= 5.f;
	static constexpr int   s_rareEnemyBaseNumAffixes		= 2;
	static constexpr float s_rareEnemyBaseResist			= 0.2f; // To physical, burn and poison

	// Boss Settings
	static constexpr float s_bossEnemyBaseResist			= 0.3f; // To physical, burn and poison

	// Enemy Affixes
	static constexpr float s_healingAuraPercentHealthPerSec	= 0.01f;

	// Campaign
	static constexpr int   s_numWavesInFirstMission			= 10;
	static constexpr int   s_numWavesIncreasePerMission		= 2;
	static constexpr float s_enemyHealthIncreasePerMission	= 0.1f;

	static constexpr float s_maxTowerAttacksPerSecond		= 10.f;
	static constexpr float s_minTowerAttackCooldown			= 1.f / s_maxTowerAttacksPerSecond;

	static constexpr float s_minTimeDilation				= 0.125f / 16.f;
	static constexpr float s_maxTimeDilation				= 32.f;

	// Combat Text. Sizes are fractions of the camera height, so it looks the same at any zoom
	static constexpr float s_combatTextInterval				= 0.625f; // Real seconds between numbers of the same type in the same cell
	static constexpr float s_combatTextLifetime				= 1.5f;
	static constexpr float s_combatTextFadeOutSeconds		= 0.75f;
	static constexpr float s_combatTextForgetSeconds		= 2.f;	 // Damage that didn't make it onto the screen is dropped this long after the cell was last hit
	static constexpr int   s_maxCombatTexts					= 60;	 // On screen at once
	static constexpr float s_combatTextMinCellSize			= 0.1f;
	static constexpr float s_combatTextCameraMargin			= 2.f;	 // World units. Enemies can be partly on screen when their center is not
	static constexpr float s_combatTextHeight				= 0.024f;
	static constexpr float s_combatTextMaxSizeMultiplier	= 1.5f;	 // For the biggest numbers
	static constexpr float s_combatTextRowHeight			= 0.034f; // Each damage type has its own row
	static constexpr float s_combatTextRiseSpeed			= 0.0225f;

	// Camera
	static constexpr float s_minCameraHeight				= 10.f;
	static constexpr float s_maxCameraHeight				= 1000.f;
	static constexpr float s_cameraZoomRatioPerStep			= 0.1f;
	static constexpr float s_baseCameraHeightInTiles		= 100.f;
	static constexpr float s_cameraHeightRatioPanSpeed		= 0.5f; // If camera is 10 tiles high, pan speed is 5 tiles per second if this value is 0.5. That way panning gets faster the more zoomed out you are.

    // Derived
    extern float s_burnDecayK;
	extern float s_oneOverBurnDecayK;
	extern double s_maximumExperience;
	std::array<double, s_maxLevel>& GetExpLookupTable();
};