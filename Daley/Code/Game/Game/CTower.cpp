// Bradley Christensen - 2022-2026
#include "CTower.h"
#include "Engine/Core/BinaryArchive.h"



//----------------------------------------------------------------------------------------------------------------------
void CTower::Serialize(BinaryArchive& archive)
{
	archive.Serialize(m_flavors);
	archive.Serialize(m_experience, m_veterancyLevel);
	archive.Serialize(m_toppings);
}



//----------------------------------------------------------------------------------------------------------------------
Rgba8 CTower::GetFlavorTint(CTower const* tower)
{
	if (tower == nullptr)
	{
		return Rgba8::White;
	}
	return tower->m_flavors.GetTint();
}
