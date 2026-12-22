// Bradley Christensen - 2022-2026
#pragma once
#include "AttributeSet.h"
#include "AbilityFlags.h"
#include "Engine/Core/Name.h"
#include "Engine/Core/XmlUtils.h"
#include <string>
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
// Something a max level tower can be finished off with. Adds its attributes and flags to the tower, and can replace the
// tower's abilities with its own. See STowerSpawner::AddToppingToTower.
//
struct ToppingDef
{
public:

	explicit ToppingDef(XmlElement const* toppingDefXmlElement);

	static void LoadFromXML();
	static void Shutdown();
	static ToppingDef const* GetToppingDef(Name name);
	static std::vector<ToppingDef> const& GetAllToppingDefs();

private:

	static std::vector<ToppingDef> s_toppingDefs;

public:

	Name m_name = "Unnamed ToppingDef";
	int m_zOrder = -1; // Its place in ToppingDefs.xml. Lower ones are drawn below higher ones
	Name m_ability = Name::Invalid; // Replaces the tower's abilities for good. Invalid leaves them alone
	AbilityAttributes m_attributes;
	AbilityFlags m_abilityFlags;

	// Display Data
	Name m_displayName			= "Unnamed ToppingDef";
	Name m_spriteSheetName		= Name::Invalid;
	Name m_towerAnimName		= Name::Invalid; // Drawn over the tower
	Name m_projectileAnimName	= Name::Invalid; // Drawn over the projectiles it shoots
	std::string m_desc;
};
