// Bradley Christensen - 2022-2026
#include "RunDef.h"
#include "BiomeDef.h"
#include "MapGeneratorDef.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Math/RandomNumberGenerator.h"
#include <utility>



//----------------------------------------------------------------------------------------------------------------------
static const char* s_runDefsFilePath = "Data/Definitions/RunDefs.xml";
std::vector<RunDef> RunDef::s_runDefs;



//----------------------------------------------------------------------------------------------------------------------
static Name ParseMapName(XmlElement const& element, char const* attributeName, Name runDefName)
{
	Name mapName = XmlUtils::ParseXmlAttribute(element, attributeName, Name::Invalid);
	ASSERT_OR_DIE(MapGeneratorDef::GetMapGeneratorDef(mapName) != nullptr, StringUtils::StringF("RunDef %s uses unknown map: %s", runDefName.ToCStr(), mapName.ToCStr()));
	return mapName;
}



//----------------------------------------------------------------------------------------------------------------------
// Returns count different items from the pool, in random order. A count of 0 returns the whole pool in its own order.
template <typename T>
static std::vector<T> PickRandom(std::vector<T> pool, int count, RandomNumberGenerator& rng)
{
	if (count <= 0)
	{
		return pool;
	}

	int lastIndex = static_cast<int>(pool.size()) - 1;
	for (int i = 0; i < count; ++i)
	{
		std::swap(pool[i], pool[rng.GetRandomIntInRange(i, lastIndex)]);
	}
	pool.resize(count);
	return pool;
}



//----------------------------------------------------------------------------------------------------------------------
RunDef::RunDef(XmlElement const& runDefElement)
{
	m_name = XmlUtils::ParseXmlAttribute(runDefElement, "name", m_name);
	m_numBiomes = XmlUtils::ParseXmlAttribute(runDefElement, "numBiomes", m_numBiomes);
	m_mapsPerBiome = XmlUtils::ParseXmlAttribute(runDefElement, "mapsPerBiome", m_mapsPerBiome);

	bool isEndless = XmlUtils::ParseXmlAttribute(runDefElement, "endless", false);
	m_mode = isEndless ? GameMode::Endless : GameMode::Journey;

	if (runDefElement.Attribute("bossMap"))
	{
		m_bossMapName = ParseMapName(runDefElement, "bossMap", m_name);
	}

	for (XmlElement const* biomeElement = runDefElement.FirstChildElement("Biome"); biomeElement; biomeElement = biomeElement->NextSiblingElement("Biome"))
	{
		RunBiomeDef biome;
		biome.m_biomeName = XmlUtils::ParseXmlAttribute(*biomeElement, "name", Name::Invalid);
		ASSERT_OR_DIE(BiomeDef::GetBiomeDef(biome.m_biomeName) != nullptr, StringUtils::StringF("RunDef %s uses unknown biome: %s", m_name.ToCStr(), biome.m_biomeName.ToCStr()));

		for (XmlElement const* mapElement = biomeElement->FirstChildElement("Map"); mapElement; mapElement = mapElement->NextSiblingElement("Map"))
		{
			biome.m_mapNames.push_back(ParseMapName(*mapElement, "name", m_name));
		}

		int numMaps = static_cast<int>(biome.m_mapNames.size());
		ASSERT_OR_DIE(numMaps > 0 && numMaps >= m_mapsPerBiome, StringUtils::StringF("RunDef %s needs more maps in biome %s, it has %i", m_name.ToCStr(), biome.m_biomeName.ToCStr(), numMaps));
		m_biomes.push_back(biome);
	}

	int numBiomes = static_cast<int>(m_biomes.size());
	ASSERT_OR_DIE(numBiomes > 0 && numBiomes >= m_numBiomes, StringUtils::StringF("RunDef %s needs more biomes, it has %i", m_name.ToCStr(), numBiomes));
}



//----------------------------------------------------------------------------------------------------------------------
std::vector<MissionGenData> RunDef::GenerateMissions(uint32_t seed) const
{
	std::vector<MissionGenData> missions;
	RandomNumberGenerator rng(static_cast<size_t>(seed));

	for (RunBiomeDef const& biome : PickRandom(m_biomes, m_numBiomes, rng))
	{
		for (Name mapName : PickRandom(biome.m_mapNames, m_mapsPerBiome, rng))
		{
			missions.push_back({ biome.m_biomeName, mapName });
		}

		if (m_bossMapName != Name::Invalid)
		{
			missions.push_back({ biome.m_biomeName, m_bossMapName });
		}
	}

	return missions;
}



//----------------------------------------------------------------------------------------------------------------------
void RunDef::LoadFromXML()
{
	if (!s_runDefs.empty())
	{
		return;
	}

	XmlDocument runDefsDoc;
	runDefsDoc.LoadFile(s_runDefsFilePath);
	ASSERT_OR_DIE(runDefsDoc.RootElement() != nullptr, StringUtils::StringF("Failed to load RunDef XML file \"%s\"", s_runDefsFilePath));

	for (XmlElement const* runDefElement = runDefsDoc.RootElement()->FirstChildElement("RunDef"); runDefElement; runDefElement = runDefElement->NextSiblingElement("RunDef"))
	{
		s_runDefs.emplace_back(*runDefElement);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void RunDef::Shutdown()
{
	s_runDefs.clear();
}



//----------------------------------------------------------------------------------------------------------------------
RunDef const* RunDef::GetRunDef(Name name)
{
	for (RunDef const& runDef : s_runDefs)
	{
		if (runDef.m_name == name)
		{
			return &runDef;
		}
	}
	return nullptr;
}
