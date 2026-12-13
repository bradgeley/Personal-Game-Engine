// Bradley Christensen - 2022-2026
#include "RunDef.h"
#include "BiomeDef.h"
#include "MapGeneratorDef.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"



//----------------------------------------------------------------------------------------------------------------------
static const char* s_runDefsFilePath = "Data/Definitions/RunDefs.xml";
std::vector<RunDef> RunDef::s_runDefs;



//----------------------------------------------------------------------------------------------------------------------
RunDef::RunDef(XmlElement const& runDefElement)
{
	m_name = XmlUtils::ParseXmlAttribute(runDefElement, "name", m_name);

	bool isEndless = XmlUtils::ParseXmlAttribute(runDefElement, "endless", false);
	m_mode = isEndless ? GameMode::Endless : GameMode::Journey;

	for (XmlElement const* biomeElement = runDefElement.FirstChildElement("Biome"); biomeElement; biomeElement = biomeElement->NextSiblingElement("Biome"))
	{
		Name biomeName = XmlUtils::ParseXmlAttribute(*biomeElement, "name", Name::Invalid);
		ASSERT_OR_DIE(BiomeDef::GetBiomeDef(biomeName) != nullptr, StringUtils::StringF("RunDef %s uses unknown biome: %s", m_name.ToCStr(), biomeName.ToCStr()));

		for (XmlElement const* mapElement = biomeElement->FirstChildElement("Map"); mapElement; mapElement = mapElement->NextSiblingElement("Map"))
		{
			Name mapName = XmlUtils::ParseXmlAttribute(*mapElement, "name", Name::Invalid);
			ASSERT_OR_DIE(MapGeneratorDef::GetMapGeneratorDef(mapName) != nullptr, StringUtils::StringF("RunDef %s uses unknown map: %s", m_name.ToCStr(), mapName.ToCStr()));

			m_missions.push_back({ biomeName, mapName });
		}
	}

	ASSERT_OR_DIE(!m_missions.empty(), StringUtils::StringF("RunDef %s has no maps", m_name.ToCStr()));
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
