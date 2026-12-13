// Bradley Christensen - 2022-2026
#include "TowerPlacementRequest.h"
#include "Engine/Core/BinaryArchive.h"



//----------------------------------------------------------------------------------------------------------------------
void TowerPlacementRequest::Serialize(BinaryArchive& archive)
{
	archive.Serialize(m_towerEntityName, m_flavorName, m_isGenerated);
	archive.Serialize(m_worldPos, m_botLeftTileCoords, m_topRightTileCoords, m_dims, m_tileTagQuery);
	archive.Serialize(m_placeableIndex, m_cost, m_canAfford);
}



//----------------------------------------------------------------------------------------------------------------------
void TowerSwirlRequest::Serialize(BinaryArchive& archive)
{
	archive.Serialize(m_towerEntityID, m_flavor, m_placeableIndex, m_cost, m_canAfford, m_worldPos);
}



//----------------------------------------------------------------------------------------------------------------------
void TowerRemovalRequest::Serialize(BinaryArchive& archive)
{
	archive.Serialize(m_towerEntityID, m_worldPos, m_isSell);
}
