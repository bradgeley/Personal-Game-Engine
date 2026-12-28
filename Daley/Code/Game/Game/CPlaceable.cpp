// Bradley Christensen - 2022-2026
#include "CPlaceable.h"
#include "Tile.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/Core/XmlUtils.h"



//----------------------------------------------------------------------------------------------------------------------
CPlaceable::CPlaceable(void const* xmlElement)
{
    XmlElement const& elem = *reinterpret_cast<XmlElement const*>(xmlElement);

	m_dims = XmlUtils::ParseXmlAttribute(elem, "dims", IntVec2::OneVector);
	bool canPlaceOnPathTiles = XmlUtils::ParseXmlAttribute(elem, "onPath", false);
	bool canPlaceOnSolidTiles = XmlUtils::ParseXmlAttribute(elem, "onSolid", false);

	if (!canPlaceOnPathTiles)
	{
		m_tileTagQuery.m_doesNotHaveAnyTags |= static_cast<uint8_t>(TileTag::IsPath);
	}
	if (!canPlaceOnSolidTiles)
	{
		m_tileTagQuery.m_doesNotHaveAnyTags |= static_cast<uint8_t>(TileTag::Solid);
	}

	m_tileTagQuery.m_doesNotHaveAnyTags |= static_cast<uint8_t>(TileTag::IsGoal); // No tower can be placed on a goal tile
	m_tileTagQuery.m_doesNotHaveAnyTags |= static_cast<uint8_t>(TileTag::Occupied); // No tower can be placed on an occupied tile
	m_tileTagQuery.m_doesNotHaveAnyTags |= static_cast<uint8_t>(TileTag::BlocksTowers); // No tower can be placed on a tile that blocks towers
}



//----------------------------------------------------------------------------------------------------------------------
// Dimensions and tag query never change, so they come from the def
//
void CPlaceable::Serialize(BinaryArchive& archive)
{
    archive.Serialize(m_costOfPurchase, m_botLeftTile);
    archive.Serialize(m_targetPriority);
    archive.Serialize(m_isFlavorHidden);
}
