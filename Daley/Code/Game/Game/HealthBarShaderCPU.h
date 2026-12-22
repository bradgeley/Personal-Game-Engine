// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/Core/Name.h"
#include "Engine/Math/Vec2.h"
#include <array>
#include <cstdint>



//----------------------------------------------------------------------------------------------------------------------
// This list must match the order and count of the icons in the HealthBarIcons sprite sheet
//
constexpr int s_healthBarIconCount = 25;

enum class HealthBarIconBit : uint32_t
{
	Bulky = 1 << 0,
	Speedy = 1 << 1,
	Armored = 1 << 2,
	ColdBlooded = 1 << 3,
	IronStomach = 1 << 4,

	Protective = 1 << 5,
	Protected = 1 << 6,
	Hasty = 1 << 7,
	Hasted = 1 << 8,
	Slowing = 1 << 9,
	Slowed = 1 << 10,
	Fireman = 1 << 11,
	SuppressingBurn = 1 << 12,
	Doctor = 1 << 13,
	SuppressingPoison = 1 << 14,
	Healer = 1 << 15,
	BeingHealed = 1 << 16,

	HealBurn = 1 << 17,
	HealPoison = 1 << 18,
	HealVulnerability = 1 << 19,

	SlowImmunityAura = 1 << 20,
	SlowImmune = 1 << 21,
	Splitter = 1 << 22,
	Summoner = 1 << 23,
	Resistant = 1 << 24,
};

// Not an icon: the top bit of the icon mask tells the shader to draw only the icons, not the bar (eg. at full health).
// Must match HIDE_BAR_FLAG in HealthBarShader.hlsl.
constexpr uint32_t s_healthBarHideBarFlag = 1u << 31;
static_assert(s_healthBarIconCount < 31, "Health bar icon bits would overlap the hide bar flag");



//----------------------------------------------------------------------------------------------------------------------
// The icon bit whose name matches (e.g. an enemy affix named "Bulky" -> HealthBarIconBit::Bulky), or 0 if none does.
// Slow (compares names), so look it up once at load time, not per frame.
//
inline uint32_t GetHealthBarIconBitForName(Name const& name)
{
	static std::array<Name, s_healthBarIconCount> const s_iconNames =
	{
		"Bulky",
		"Speedy",
		"Armored",
		"ColdBlooded",
		"IronStomach",

		"Protective",
		"Protected",
		"Hasty",
		"Hasted",
		"Slowing",
		"Slowed",
		"Fireman",
		"SuppressingBurn",
		"Doctor",
		"SuppressingPoison",
		"Healer",
		"BeingHealed",

		"HealBurn",
		"HealPoison",
		"HealVulnerability",

		"SlowImmunityAura",
		"SlowImmune",
		"Splitter",
		"Summoner",
		"Resistant",
	};

	for (int iconIndex = 0; iconIndex < s_healthBarIconCount; ++iconIndex)
	{
		if (s_iconNames[iconIndex] == name)
		{
			return 1u << iconIndex;
		}
	}
	return 0;
}



//----------------------------------------------------------------------------------------------------------------------
struct alignas(16) HealthBarInstance
{
	//------------------------------------------------------
	Vec2		m_position;			// POSITION			(8 bytes)
	Vec2		m_dimensions;		// DIMENSIONS		(8 bytes)
	//------------------------------------------------------
	float		m_healthFraction;	// HEALTHFRACTION	(4 byte)
	float		m_fireFraction;		// FIREFRACTION		(4 byte)
	float		m_poisonFraction;	// POISONFRACTION	(4 byte)	
	uint32_t 	m_iconMask;			// ICONMASK			(4 bytes)
	//------------------------------------------------------
};



//----------------------------------------------------------------------------------------------------------------------
struct HealthBarRenderConstants
{
	static int GetSlot() { return 6; }

	//------------------------------------------------------
	float	m_backgroundTint[4];	// BACKGROUNDTINT	(16 bytes)
	float	m_healthTint[4];		// HEALTHTINT		(16 bytes)
	//------------------------------------------------------
	float	m_fireTint[4];			// FIRETINT			(16 bytes)
	float	m_poisonTint[4];		// POISONTINT		(16 bytes)
	//------------------------------------------------------
	float	m_minIconSize;			// MINICONSIZE		(4 bytes)
	float	m_maxIconSize;			// MAXICONSIZE		(4 bytes)
	float	m_padding[2];			// PADDING			(8 bytes)
	//------------------------------------------------------
};