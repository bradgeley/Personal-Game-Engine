// Bradley Christensen - 2022-2026
#include "TowerVeterancy.h"
#include "CAbility.h"
#include "CommonNames.h"
#include "GameCommon.h"
#include "Engine/Math/MathUtils.h"
#include <array>



//----------------------------------------------------------------------------------------------------------------------
// Total exp to reach each level, from level 1. Placeholder values, tune after play.
//
static constexpr std::array<float, StaticGameSettings::s_towerMaxLevel> s_experienceForLevel = { 0.f, 30.f, 80.f, 150.f, 240.f };
static constexpr float s_experiencePerSecond = 1.f;



//----------------------------------------------------------------------------------------------------------------------
// Towers with more than one ability (e.g. swirled ones) split the exp between them, so they level at the same rate
//
static float GetExperiencePerSecondPerAbility(CAbility const& ability)
{
	int numAbilities = MathUtils::Max(static_cast<int>(ability.m_abilities.size()), 1);
	return s_experiencePerSecond / static_cast<float>(numAbilities);
}



//----------------------------------------------------------------------------------------------------------------------
float TowerVeterancy::GetAttackExperience(CAbility const& ability, float baseCooldownSeconds)
{
	return baseCooldownSeconds * GetExperiencePerSecondPerAbility(ability);
}



//----------------------------------------------------------------------------------------------------------------------
float TowerVeterancy::GetExperienceOverTime(CAbility const& ability, float deltaSeconds)
{
	// Same as attack speed shortening a cooldown
	float attackSpeed = 1.f + ability.m_attributes.GetValue(AttributeNames::AttackSpeedMulti, 0.f);
	return deltaSeconds * attackSpeed * GetExperiencePerSecondPerAbility(ability);
}



//----------------------------------------------------------------------------------------------------------------------
float TowerVeterancy::GetExperienceForLevel(int level)
{
	int levelIndex = MathUtils::Clamp(level, 1, StaticGameSettings::s_towerMaxLevel) - 1;
	return s_experienceForLevel[levelIndex];
}



//----------------------------------------------------------------------------------------------------------------------
int TowerVeterancy::GetLevelForExperience(float experience)
{
	int level = 1;
	while (level < StaticGameSettings::s_towerMaxLevel && experience >= GetExperienceForLevel(level + 1))
	{
		++level;
	}
	return level;
}



//----------------------------------------------------------------------------------------------------------------------
bool TowerVeterancy::IsMaxLevel(int level)
{
	return level >= StaticGameSettings::s_towerMaxLevel;
}
