// Bradley Christensen - 2022-2026
#include "CEntityName.h"
#include "Engine/Core/BinaryArchive.h"



//----------------------------------------------------------------------------------------------------------------------
void CEntityName::Serialize(BinaryArchive& archive)
{
    archive.Serialize(m_defName);
}
