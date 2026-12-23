// Bradley Christensen - 2022-2026
#pragma once
#include "FlavorList.h"
#include "ToppingList.h"



class BinaryArchive;



//----------------------------------------------------------------------------------------------------------------------
// On flavored towers only (not walls or enemies). An entity def with a <Tower/> element gets one.
//
struct CTower
{
public:

	void Serialize(BinaryArchive& archive);

	static Rgba8 GetFlavorTint(CTower const* tower); // White if there is no tower, like for enemy abilities

public:

	FlavorList m_flavors;

	// Veterancy: earned by attacking, see TowerVeterancy.h. Reset when the tower is swirled
	float m_experience = 0.f;
	int m_veterancyLevel = 1;

	// Put on at max level, from the ones unlocked this run. A tower with a topping is finished, so it can't be swirled any more
	ToppingList m_toppings;
};
