// Bradley Christensen - 2022-2026
#pragma once
#include "GameCommon.h"
#include "Engine/Core/Name.h"
#include <array>



class BinaryArchive;
struct ToppingDef;



//----------------------------------------------------------------------------------------------------------------------
// The toppings on a tower (CTower) or a projectile it shot (CProjectile, for the look). Always in z order, bottom first,
// whatever order they were added in. Saved as topping names.
//
struct ToppingList
{
public:

	bool Add(ToppingDef const& toppingDef); // False if it's already in the list, or the list is full
	bool Has(Name const& toppingName) const;
	void Clear();

	int GetCount() const { return m_count; }
	bool IsEmpty() const { return m_count == 0; }
	ToppingDef const* Get(int index) const; // Null past the end

	void Serialize(BinaryArchive& archive);

private:

	int m_count = 0;
	std::array<ToppingDef const*, StaticGameSettings::s_absoluteToppingLimit> m_defs = {};
};
