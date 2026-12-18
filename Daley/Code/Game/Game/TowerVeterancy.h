// Bradley Christensen - 2022-2026
#pragma once



struct CAbility;



//----------------------------------------------------------------------------------------------------------------------
// Tower Veterancy
//
// Towers earn exp each time they attack, and level up to StaticGameSettings::s_towerMaxLevel. A tower can only be
// swirled at max level, and swirling resets it to level 1. Exp and level live on CAbility, and SCVeterancy queues up
// the exp earned each frame.
//
// Every tower earns about s_experiencePerSecond while attacking at its base attack speed, however it attacks: an attack
// gives its base cooldown's worth of exp, and towers that attack every frame (lasers, passive AoE) earn it over time.
// So attack speed, and haste, speed up leveling. Multishot, chains and splash don't.
//
namespace TowerVeterancy
{
	// Once per attack, for abilities with a cooldown
	float GetAttackExperience(CAbility const& ability, float baseCooldownSeconds);

	// Every frame the ability is attacking, for abilities without a cooldown. deltaSeconds includes time dilation.
	float GetExperienceOverTime(CAbility const& ability, float deltaSeconds);

	// Total exp needed to reach the level, from level 1
	float GetExperienceForLevel(int level);
	int GetLevelForExperience(float experience);
	bool IsMaxLevel(int level);
}
