// Bradley Christensen - 2022-2026
#include "Tile.h"



//----------------------------------------------------------------------------------------------------------------------
Tile::Tile(uint8_t tileID, uint8_t lighting, uint8_t flags) :
    m_id(tileID),
    m_tags(flags),
    m_lightingValues(lighting)
{

}



//----------------------------------------------------------------------------------------------------------------------
void Tile::SetIsVisible(bool isVisible)
{
    if (isVisible)
    {
        m_tags |= static_cast<uint8_t>(TileTag::Visible);
    }
    else
    {
        m_tags &= ~static_cast<uint8_t>(TileTag::Visible);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void Tile::SetIsSolid(bool isSolid)
{
    if (isSolid)
    {
        m_tags |= static_cast<uint8_t>(TileTag::Solid);
    }
    else
    {
        m_tags &= ~static_cast<uint8_t>(TileTag::Solid);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void Tile::SetIsOccupied(bool isOccupied)
{
    if (isOccupied)
    {
        m_tags |= static_cast<uint8_t>(TileTag::Occupied);
    }
    else
    {
        m_tags &= ~static_cast<uint8_t>(TileTag::Occupied);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void Tile::SetIsGoal(bool isGoal)
{
    if (isGoal)
    {
        m_tags |= static_cast<uint8_t>(TileTag::IsGoal);
    }
    else
    {
        m_tags &= ~static_cast<uint8_t>(TileTag::IsGoal);
    }
}



//----------------------------------------------------------------------------------------------------------------------
void Tile::SetIsPath(bool isPath)
{
    if (isPath)
    {
        m_tags |= static_cast<uint8_t>(TileTag::IsPath);
    }
    else
    {
        m_tags &= ~static_cast<uint8_t>(TileTag::IsPath);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void Tile::SetLightingDirty(bool dirty)
{
    if (dirty)
    {
        m_tags |= static_cast<uint8_t>(TileTag::Lighting_Dirty);
    }
    else
    {
        m_tags &= ~static_cast<uint8_t>(TileTag::Lighting_Dirty);
    }
}



//----------------------------------------------------------------------------------------------------------------------
void Tile::SetVertsDirty(bool dirty)
{
    if (dirty)
    {
        m_tags |= static_cast<uint8_t>(TileTag::Verts_Dirty);
    }
    else
    {
        m_tags &= ~static_cast<uint8_t>(TileTag::Verts_Dirty);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void Tile::SetBlocksTowers(bool blocksTowers)
{
	if (blocksTowers)
	{
		m_tags |= static_cast<uint8_t>(TileTag::BlocksTowers);
	}
    else
    {
        m_tags &= ~static_cast<uint8_t>(TileTag::BlocksTowers);
    }
}



//----------------------------------------------------------------------------------------------------------------------
bool Tile::operator==(Tile const& other) const
{
    // The dirty flags are bookkeeping, not part of what the tile is, so they don't count as a difference
    constexpr TileTags dirtyMask = static_cast<TileTags>(TileTag::Lighting_Dirty) | static_cast<TileTags>(TileTag::Verts_Dirty);
    return m_id == other.m_id
        && (m_tags & ~dirtyMask) == (other.m_tags & ~dirtyMask)
        && m_lightingValues == other.m_lightingValues
		&& m_staticLighting == other.m_staticLighting;
}
