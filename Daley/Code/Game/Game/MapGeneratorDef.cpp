// Bradley Christensen - 2022-2026
#include "MapGeneratorDef.h"
#include "BiomeDef.h"
#include "MapGeneratorComponentDef.h"
#include "TileSelectorComponentDef.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Math/Noise.h"



//----------------------------------------------------------------------------------------------------------------------
static const char* s_mapGeneratorDefsFilePath = "Data/Definitions/MapGeneratorDefs.xml";
std::vector<MapGeneratorDef> MapGeneratorDef::s_mapGeneratorDefs;



//----------------------------------------------------------------------------------------------------------------------
MapGeneratorDef::MapGeneratorDef(XmlElement const* mapGeneratorDefXmlElement)
{
	m_name = XmlUtils::ParseXmlAttribute(*mapGeneratorDefXmlElement, "name", m_name);

	XmlElement const* mapGeneratorComponentDefElement = mapGeneratorDefXmlElement->FirstChildElement();
	while (mapGeneratorComponentDefElement)
	{
		MapGeneratorComponentDef const* mapGeneratorComponentDef = MapGeneratorComponentDef::MakeFromXmlElement(mapGeneratorComponentDefElement);
		if (mapGeneratorComponentDef)
		{
			m_mapGeneratorComponentDefs.emplace_back(const_cast<MapGeneratorComponentDef*>(mapGeneratorComponentDef));
		}
		else
		{
			TileSelectorComponentDef const* tileSelectorComponentDef = TileSelectorComponentDef::MakeFromXmlElement(mapGeneratorComponentDefElement);
			if (tileSelectorComponentDef)
			{
				m_tileSelectorComponentDefs.emplace_back(const_cast<TileSelectorComponentDef*>(tileSelectorComponentDef));
			}
			else
			{
				ERROR_AND_DIE(StringUtils::StringF("Failed to create MapGeneratorComponentDef from XML element <%s> in MapGeneratorDef: %s", mapGeneratorComponentDefElement->Name(), m_name.ToCStr()));
			}
		}
		mapGeneratorComponentDefElement = mapGeneratorComponentDefElement->NextSiblingElement();
	}
}



//----------------------------------------------------------------------------------------------------------------------
MapGeneratorDef::~MapGeneratorDef()
{
	for (size_t i = 0; i < m_mapGeneratorComponentDefs.size(); ++i)
	{
		delete m_mapGeneratorComponentDefs[i];
	}
	m_mapGeneratorComponentDefs.clear();

	for (size_t i = 0; i < m_tileSelectorComponentDefs.size(); ++i)
	{
		delete m_tileSelectorComponentDefs[i];
	}
	m_tileSelectorComponentDefs.clear();
}



//----------------------------------------------------------------------------------------------------------------------
MapGeneratorDef::MapGeneratorDef(MapGeneratorDef&& other) noexcept :
	m_name(other.m_name),
	m_mapGeneratorComponentDefs(std::move(other.m_mapGeneratorComponentDefs)),
	m_tileSelectorComponentDefs(std::move(other.m_tileSelectorComponentDefs))
{
	other.m_mapGeneratorComponentDefs.clear();
	other.m_tileSelectorComponentDefs.clear();
}



//----------------------------------------------------------------------------------------------------------------------
MapGeneratorDef& MapGeneratorDef::operator=(MapGeneratorDef&& other) noexcept
{
	if (this != &other)
	{
		// Free what we own first, then take other's (tile selectors were previously left behind)
		for (size_t i = 0; i < m_mapGeneratorComponentDefs.size(); ++i)
		{
			delete m_mapGeneratorComponentDefs[i];
		}
		for (size_t i = 0; i < m_tileSelectorComponentDefs.size(); ++i)
		{
			delete m_tileSelectorComponentDefs[i];
		}

		m_name = other.m_name;
		m_mapGeneratorComponentDefs = std::move(other.m_mapGeneratorComponentDefs);
		m_tileSelectorComponentDefs = std::move(other.m_tileSelectorComponentDefs);
		other.m_mapGeneratorComponentDefs.clear();
		other.m_tileSelectorComponentDefs.clear();
	}
	return *this;
}



//----------------------------------------------------------------------------------------------------------------------
void MapGeneratorDef::LoadFromXML()
{
	if (s_mapGeneratorDefs.empty())
	{
		XmlDocument mapGeneratorDefinitionsDoc;
		mapGeneratorDefinitionsDoc.LoadFile(s_mapGeneratorDefsFilePath);
		ASSERT_OR_DIE(mapGeneratorDefinitionsDoc.RootElement() != nullptr, StringUtils::StringF("Failed to load MapGeneratorDef XML file \"%s\"", s_mapGeneratorDefsFilePath));
		XmlElement const* mapGeneratorDefElement = mapGeneratorDefinitionsDoc.RootElement()->FirstChildElement();

		while (mapGeneratorDefElement)
		{
			s_mapGeneratorDefs.emplace_back(mapGeneratorDefElement);
			mapGeneratorDefElement = mapGeneratorDefElement->NextSiblingElement();
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void MapGeneratorDef::Shutdown()
{
	s_mapGeneratorDefs.clear();
}	



//----------------------------------------------------------------------------------------------------------------------
MapGeneratorDef const* MapGeneratorDef::GetMapGeneratorDef(Name name)
{
	for (size_t i = 0; i < s_mapGeneratorDefs.size(); i++)
	{
		MapGeneratorDef const* def = &s_mapGeneratorDefs[i];
		if (def->m_name == name)
		{
			return def;
		}
	}
	return nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
MapGeneratorDef const* MapGeneratorDef::GetRandom(int seed)
{
	if (s_mapGeneratorDefs.empty())
	{
		return nullptr;
	}

	int randomInt = Noise::GetRandomIntInRange(0, static_cast<int>(s_mapGeneratorDefs.size()) - 1, 0, seed);

	return &s_mapGeneratorDefs[randomInt];
}
