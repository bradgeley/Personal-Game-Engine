// Bradley Christensen - 2022-2026
#include "SplitAbilityDef.h"
#include "Ability.h"
#include "SplitAbility.h"
#include "Engine/Core/XmlUtils.h"



//----------------------------------------------------------------------------------------------------------------------
SplitAbilityDef::SplitAbilityDef(void const* xmlElement) : AbilityDef(xmlElement)
{
	XmlElement const& elem = *reinterpret_cast<XmlElement const*>(xmlElement);
	m_numSplits = XmlUtils::ParseXmlAttribute(elem, "numSplits", m_numSplits);
	m_healthRatio = XmlUtils::ParseXmlAttribute(elem, "healthRatio", m_healthRatio);
	m_sizeMultiplier = XmlUtils::ParseXmlAttribute(elem, "sizeMultiplier", m_sizeMultiplier);
	m_spacing = XmlUtils::ParseXmlAttribute(elem, "spacing", m_spacing);
}



//----------------------------------------------------------------------------------------------------------------------
Ability* SplitAbilityDef::MakeAbilityInstance() const
{
	return new SplitAbility(*this);
}



//----------------------------------------------------------------------------------------------------------------------
AbilityDef* SplitAbilityDef::Copy() const
{
	return new SplitAbilityDef(*this);
}
