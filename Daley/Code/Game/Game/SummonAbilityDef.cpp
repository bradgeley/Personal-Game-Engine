// Bradley Christensen - 2022-2026
#include "SummonAbilityDef.h"
#include "Ability.h"
#include "SummonAbility.h"
#include "Engine/Core/XmlUtils.h"



//----------------------------------------------------------------------------------------------------------------------
SummonAbilityDef::SummonAbilityDef(void const* xmlElement) : AbilityDef(xmlElement)
{
	XmlElement const& elem = *reinterpret_cast<XmlElement const*>(xmlElement);
	m_spacing = XmlUtils::ParseXmlAttribute(elem, "spacing", m_spacing);

	if (XmlElement const* cooldownElem = elem.FirstChildElement("Cooldown"))
	{
		m_cooldownDef = AbilityCooldownComponentDef(cooldownElem);
	}
}



//----------------------------------------------------------------------------------------------------------------------
Ability* SummonAbilityDef::MakeAbilityInstance() const
{
	return new SummonAbility(*this);
}



//----------------------------------------------------------------------------------------------------------------------
AbilityDef* SummonAbilityDef::Copy() const
{
	return new SummonAbilityDef(*this);
}
