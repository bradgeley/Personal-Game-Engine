// Bradley Christensen - 2022-2026
#include "CEnemy.h"
#include "Engine/Core/BinaryArchive.h"



//----------------------------------------------------------------------------------------------------------------------
void CEnemy::Serialize(BinaryArchive& archive)
{
	archive.Serialize(m_rarity);
	archive.Serialize(m_numAffixes);
}
