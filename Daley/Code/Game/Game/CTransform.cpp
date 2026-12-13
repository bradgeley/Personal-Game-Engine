// Bradley Christensen - 2022-2026
#include "CTransform.h"
#include "Engine/Core/BinaryArchive.h"



//----------------------------------------------------------------------------------------------------------------------
void CTransform::Serialize(BinaryArchive& archive)
{
    archive.Serialize(m_pos, m_orientation);
}
