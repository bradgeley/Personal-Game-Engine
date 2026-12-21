// Bradley Christensen - 2022-2026
#pragma once
#include "GameCommon.h"
#include "Engine/Core/Name.h"
#include "Engine/Renderer/Rgba8.h"
#include <array>



class BinaryArchive;
struct FlavorDef;



//----------------------------------------------------------------------------------------------------------------------
// The flavors in a tower (CTower) or a projectile it shot (CProjectile, for the swirl look). The base flavor is first,
// then the swirls in the order they were added. Saved as flavor names.
//
struct FlavorList
{
public:

	bool Add(FlavorDef const& flavorDef); // False if it's already in the list, or the list is full
	bool Has(Name const& flavorName) const;
	void Clear();

	int GetCount() const { return m_count; }
	FlavorDef const* Get(int index) const; // Null past the end
	FlavorDef const* GetBase() const { return Get(0); }

	Rgba8 GetTint() const; // The flavor tints blended together, white if there are none

	void Serialize(BinaryArchive& archive);

private:

	int m_count = 0;
	std::array<FlavorDef const*, StaticGameSettings::s_absoluteSwirlLimit> m_defs = {};
};
