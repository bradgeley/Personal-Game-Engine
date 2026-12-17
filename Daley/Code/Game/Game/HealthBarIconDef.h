// Bradley Christensen - 2022-2026
#pragma once
#include "HealthBarShaderCPU.h"
#include <array>
#include <cstdint>
#include <string>



struct CHealth;
struct CTime;



//----------------------------------------------------------------------------------------------------------------------
// What a health bar icon is called and what it means, for the inspection card. Indexed by the icon's bit index, which is
// also its frame in the HealthBarIcons sprite sheet.
//
struct HealthBarIconDef
{
public:

	static void LoadFromXML();
	static void Shutdown();
	static HealthBarIconDef const& GetIconDef(int iconIndex);

private:

	static std::array<HealthBarIconDef, s_healthBarIconCount> s_iconDefs;

public:

	std::string m_displayName;
	std::string m_desc;
};



//----------------------------------------------------------------------------------------------------------------------
// The icons drawn over an enemy right now: its affixes, plus states other enemies or towers put on it
//
uint32_t GetHealthBarIconMask(CHealth const& health, CTime const& time);
