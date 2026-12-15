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
        m_dirtyFlags |= static_cast<uint8_t>(TileDirtyFlag::Lighting);
    }
    else
    {
        m_dirtyFlags &= ~static_cast<uint8_t>(TileDirtyFlag::Lighting);
    }
}



//----------------------------------------------------------------------------------------------------------------------
void Tile::SetVertsDirty(bool dirty)
{
    if (dirty)
    {
        m_dirtyFlags |= static_cast<uint8_t>(TileDirtyFlag::Verts);
    }
    else
    {
        m_dirtyFlags &= ~static_cast<uint8_t>(TileDirtyFlag::Verts);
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
void Tile::SetIsCastle(bool isCastle)
{
    if (isCastle)
    {
        m_tags |= static_cast<uint8_t>(TileTag::IsCastle);
    }
    else
    {
        m_tags &= ~static_cast<uint8_t>(TileTag::IsCastle);
    }
}



//----------------------------------------------------------------------------------------------------------------------
bool Tile::operator==(Tile const& other) const
{
    // m_dirtyFlags is bookkeeping, not part of what the tile is, so it doesn't count as a difference
    return m_id == other.m_id
        && m_tags == other.m_tags
        && m_lightingValues == other.m_lightingValues
		&& m_staticLighting == other.m_staticLighting;
}
