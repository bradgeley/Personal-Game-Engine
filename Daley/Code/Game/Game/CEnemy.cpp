// Bradley Christensen - 2022-2026
#include "CEnemy.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/Core/XmlUtils.h"



//----------------------------------------------------------------------------------------------------------------------
CEnemy::CEnemy(void const* xmlElement)
{
	XmlElement const& elem = *reinterpret_cast<XmlElement const*>(xmlElement);
	m_family = XmlUtils::ParseXmlAttribute(elem, "family", m_family);
}



//----------------------------------------------------------------------------------------------------------------------
void CEnemy::Serialize(BinaryArchive& archive)
{
	archive.Serialize(m_rarity);
	archive.Serialize(m_numAffixes);
	archive.Serialize(m_leakDamageMultiplier);
}
