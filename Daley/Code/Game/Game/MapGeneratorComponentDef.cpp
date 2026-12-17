// Bradley Christensen - 2022-2026
#include "MapGeneratorComponentDef.h"
#include "MapGeneratorComponent.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"



//----------------------------------------------------------------------------------------------------------------------
MapGeneratorComponentDef::MapGeneratorComponentDef(XmlElement const* xmlElement)
{
	m_runOrder = XmlUtils::ParseXmlAttribute(*xmlElement, "runOrder", m_runOrder);
}



//----------------------------------------------------------------------------------------------------------------------
MapGeneratorComponentDef const* MapGeneratorComponentDef::MakeFromXmlElement(XmlElement const* xmlElement)
{	
	MapGeneratorComponentDef const* result = nullptr;

	Name xmlElementName = xmlElement->Name();

	// Discrete Generators
	if (xmlElementName == "TileGenerator")
	{
		result = new TileGeneratorComponentDef(xmlElement);
	}

	if (xmlElementName == "EntityGenerator")
	{
		result = new EntityGeneratorComponentDef(xmlElement);
	}

	// Goal Gens
	if (xmlElementName == "RectGoal")
	{
		result = new RectGoalGeneratorComponentDef(xmlElement);
	}

	if (xmlElementName == "DiscGoal")
	{
		result = new DiscGoalGeneratorComponentDef(xmlElement);
	}

	if (xmlElementName == "Castle")
	{
		result = new CastleGeneratorComponentDef(xmlElement);
	}

	if (xmlElementName == "PathBastions")
	{
		result = new PathBastionsGeneratorComponentDef(xmlElement);
	}

	// Path Gens
	if (xmlElementName == "PerlinWormPath")
	{
		result = new PerlinWormPathGeneratorComponentDef(xmlElement);
	}

	return result;
}



//----------------------------------------------------------------------------------------------------------------------
TileGeneratorComponentDef::TileGeneratorComponentDef(XmlElement const* xmlElement) : MapGeneratorComponentDef(xmlElement)
{
	m_tileSelectorName = XmlUtils::ParseXmlAttribute(*xmlElement, "selector", m_tileSelectorName);
	m_tileName = XmlUtils::ParseXmlAttribute(*xmlElement, "tile", m_tileName);
}



//----------------------------------------------------------------------------------------------------------------------
MapGeneratorComponent* TileGeneratorComponentDef::MakeComponentInstance() const
{
	return new TileGeneratorComponent(*this);
}



//----------------------------------------------------------------------------------------------------------------------
EntityGeneratorComponentDef::EntityGeneratorComponentDef(XmlElement const* xmlElement) : MapGeneratorComponentDef(xmlElement)
{
	m_tileSelectorName = XmlUtils::ParseXmlAttribute(*xmlElement, "selector", m_tileSelectorName);
	m_entityName = XmlUtils::ParseXmlAttribute(*xmlElement, "entity", m_entityName);
}



//----------------------------------------------------------------------------------------------------------------------
MapGeneratorComponent* EntityGeneratorComponentDef::MakeComponentInstance() const
{
	return new EntityGeneratorComponent(*this);
}



//----------------------------------------------------------------------------------------------------------------------
DiscGoalGeneratorComponentDef::DiscGoalGeneratorComponentDef(XmlElement const* xmlElement) : MapGeneratorComponentDef(xmlElement)
{
	m_alignment = XmlUtils::ParseXmlAttribute(*xmlElement, "alignment", m_alignment);
	m_radius = XmlUtils::ParseXmlAttribute(*xmlElement, "radius", m_radius);
}



//----------------------------------------------------------------------------------------------------------------------
MapGeneratorComponent* DiscGoalGeneratorComponentDef::MakeComponentInstance() const
{
	return new DiscGoalGeneratorComponent(*this);
}



//----------------------------------------------------------------------------------------------------------------------
RectGoalGeneratorComponentDef::RectGoalGeneratorComponentDef(XmlElement const* xmlElement) : MapGeneratorComponentDef(xmlElement)
{
	m_alignment = XmlUtils::ParseXmlAttribute(*xmlElement, "alignment", m_alignment);
	m_dims = XmlUtils::ParseXmlAttribute(*xmlElement, "dims", m_dims);
}



//----------------------------------------------------------------------------------------------------------------------
MapGeneratorComponent* RectGoalGeneratorComponentDef::MakeComponentInstance() const
{
	return new RectGoalGeneratorComponent(*this);
}



//----------------------------------------------------------------------------------------------------------------------
CastleGeneratorComponentDef::CastleGeneratorComponentDef(XmlElement const* xmlElement) : MapGeneratorComponentDef(xmlElement)
{
	m_baseMinDims = XmlUtils::ParseXmlAttribute(*xmlElement, "baseMinDims", m_baseMinDims);
	m_baseMaxDims = XmlUtils::ParseXmlAttribute(*xmlElement, "baseMaxDims", m_baseMaxDims);
	m_goalPadding = XmlUtils::ParseXmlAttribute(*xmlElement, "goalPadding", m_goalPadding);
	m_offshootCountRange = XmlUtils::ParseXmlAttribute(*xmlElement, "offshootCountRange", m_offshootCountRange);
	m_offshootDepthRange = XmlUtils::ParseXmlAttribute(*xmlElement, "offshootDepthRange", m_offshootDepthRange);
	m_offshootWidthRange = XmlUtils::ParseXmlAttribute(*xmlElement, "offshootWidthRange", m_offshootWidthRange);
	m_edgeMargin = XmlUtils::ParseXmlAttribute(*xmlElement, "edgeMargin", m_edgeMargin);
	m_numBastions = XmlUtils::ParseXmlAttribute(*xmlElement, "numBastions", m_numBastions);
	m_courtyardIsPath = XmlUtils::ParseXmlAttribute(*xmlElement, "courtyardIsPath", m_courtyardIsPath);
	m_wallEntity = XmlUtils::ParseXmlAttribute(*xmlElement, "wallEntity", m_wallEntity);
	int seedOffsetAsInt = XmlUtils::ParseXmlAttribute(*xmlElement, "seedOffset", 0);
	ASSERT_OR_DIE(seedOffsetAsInt >= 0, "seedOffset must be non-negative");
	m_seedOffset = static_cast<uint32_t>(seedOffsetAsInt);

	ASSERT_OR_DIE(m_baseMinDims.x > 0 && m_baseMinDims.y > 0, "Castle baseMinDims must be positive");
	ASSERT_OR_DIE(m_baseMinDims.x <= m_baseMaxDims.x && m_baseMinDims.y <= m_baseMaxDims.y, "Castle baseMinDims must be <= baseMaxDims");
	ASSERT_OR_DIE(m_offshootCountRange.x >= 0 && m_offshootCountRange.x <= m_offshootCountRange.y, "Castle offshootCountRange must be non-negative and min <= max");
	ASSERT_OR_DIE(m_offshootDepthRange.x > 0 && m_offshootDepthRange.x <= m_offshootDepthRange.y, "Castle offshootDepthRange must be positive and min <= max");
	ASSERT_OR_DIE(m_offshootWidthRange.x > 0 && m_offshootWidthRange.x <= m_offshootWidthRange.y, "Castle offshootWidthRange must be positive and min <= max");
	ASSERT_OR_DIE(m_edgeMargin >= 4, "Castle edgeMargin must be at least 4, so walls and bastions stay on screen");
}



//----------------------------------------------------------------------------------------------------------------------
MapGeneratorComponent* CastleGeneratorComponentDef::MakeComponentInstance() const
{
	return new CastleGeneratorComponent(*this);
}



//----------------------------------------------------------------------------------------------------------------------
PathBastionsGeneratorComponentDef::PathBastionsGeneratorComponentDef(XmlElement const* xmlElement) : MapGeneratorComponentDef(xmlElement)
{
	m_countRange = XmlUtils::ParseXmlAttribute(*xmlElement, "countRange", m_countRange);
	m_minSpacing = XmlUtils::ParseXmlAttribute(*xmlElement, "minSpacing", m_minSpacing);
	m_wallEntity = XmlUtils::ParseXmlAttribute(*xmlElement, "wallEntity", m_wallEntity);
	int seedOffsetAsInt = XmlUtils::ParseXmlAttribute(*xmlElement, "seedOffset", 0);
	ASSERT_OR_DIE(seedOffsetAsInt >= 0, "seedOffset must be non-negative");
	m_seedOffset = static_cast<uint32_t>(seedOffsetAsInt);

	ASSERT_OR_DIE(m_countRange.x >= 0 && m_countRange.x <= m_countRange.y, "PathBastions countRange must be non-negative and min <= max");
	ASSERT_OR_DIE(m_minSpacing >= 0, "PathBastions minSpacing must be non-negative");
}



//----------------------------------------------------------------------------------------------------------------------
MapGeneratorComponent* PathBastionsGeneratorComponentDef::MakeComponentInstance() const
{
	return new PathBastionsGeneratorComponent(*this);
}



//----------------------------------------------------------------------------------------------------------------------
PerlinWormPathGeneratorComponentDef::PerlinWormPathGeneratorComponentDef(XmlElement const* xmlElement) : MapGeneratorComponentDef(xmlElement)
{
	m_startPos = XmlUtils::ParseXmlAttribute(*xmlElement, "startPos", m_startPos);
	m_startDir = XmlUtils::ParseXmlAttribute(*xmlElement, "startDir", m_startDir);
	m_thicknessRange = XmlUtils::ParseXmlAttribute(*xmlElement, "thicknessRange", m_thicknessRange);
	m_thicknessNoiseScale = XmlUtils::ParseXmlAttribute(*xmlElement, "thicknessNoiseScale", m_thicknessNoiseScale);
	m_thicknessGrowth = XmlUtils::ParseXmlAttribute(*xmlElement, "thicknessGrowth", m_thicknessGrowth);
	m_splitChance = XmlUtils::ParseXmlAttribute(*xmlElement, "splitChance", m_splitChance);
	m_splitAngleDeg = XmlUtils::ParseXmlAttribute(*xmlElement, "splitAngleDeg", m_splitAngleDeg);
	m_maxSplits = XmlUtils::ParseXmlAttribute(*xmlElement, "maxSplits", m_maxSplits);
	int seedOffsetAsInt = XmlUtils::ParseXmlAttribute(*xmlElement, "seedOffset", 0);
	ASSERT_OR_DIE(seedOffsetAsInt >= 0, "seedOffset must be non-negative");
	m_seedOffset = static_cast<uint32_t>(seedOffsetAsInt);
}



//----------------------------------------------------------------------------------------------------------------------
MapGeneratorComponent* PerlinWormPathGeneratorComponentDef::MakeComponentInstance() const
{
	return new PerlinWormPathGeneratorComponent(*this);
}