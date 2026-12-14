// Bradley Christensen - 2022-2026
#pragma once
#include "SCRunData.h"
#include "Engine/Core/Name.h"
#include "Engine/Core/XmlUtils.h"
#include <vector>



//----------------------------------------------------------------------------------------------------------------------
// A biome a run can visit, and the maps it can have there
//
struct RunBiomeDef
{
	Name m_biomeName = Name::Invalid;
	std::vector<Name> m_mapNames; // Not counting the boss map
};



//----------------------------------------------------------------------------------------------------------------------
// What a run's missions are picked from, loaded from RunDefs.xml
//
struct RunDef
{
public:

	explicit RunDef(XmlElement const& runDefElement);

	// The same seed always gives the same missions
	std::vector<MissionGenData> GenerateMissions(uint32_t seed) const;

	// Load after BiomeDef and MapGeneratorDef, since the names used here are checked against them
	static void LoadFromXML();
	static void Shutdown();
	static RunDef const* GetRunDef(Name name);

private:

	static std::vector<RunDef> s_runDefs;

public:

	Name m_name = Name::Invalid;
	GameMode m_mode = GameMode::Journey;
	int m_numBiomes = 0;				// How many biomes to pick at random. 0 plays all of them, in order.
	int m_mapsPerBiome = 0;				// Same for the maps in each biome, not counting the boss map
	Name m_bossMapName = Name::Invalid;	// Always the last map of each biome, unless it's Invalid
	std::vector<RunBiomeDef> m_biomes;
};
