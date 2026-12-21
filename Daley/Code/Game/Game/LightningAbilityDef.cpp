// Bradley Christensen - 2022-2026
#include "LightningAbilityDef.h"
#include "Ability.h"
#include "LightningAbility.h"
#include "Engine/Core/XmlUtils.h"



//----------------------------------------------------------------------------------------------------------------------
LightningAbilityDef::LightningAbilityDef(void const* xmlElement) : AbilityDef(xmlElement)
{
	XmlElement const& elem = *reinterpret_cast<XmlElement const*>(xmlElement);
	m_strikeSound = SoundEffectDef(xmlElement, "strikeSound");
	m_chainSound = SoundEffectDef(xmlElement, "chainSound");

	if (XmlElement const* lightningElem = elem.FirstChildElement("Lightning"))
	{
		m_chainIntervalMin = XmlUtils::ParseXmlAttribute(*lightningElem, "chainIntervalMin", m_chainIntervalMin);
		m_chainIntervalMax = XmlUtils::ParseXmlAttribute(*lightningElem, "chainIntervalMax", m_chainIntervalMax);
		m_chainMinDistanceRatio = XmlUtils::ParseXmlAttribute(*lightningElem, "chainMinDistanceRatio", m_chainMinDistanceRatio);
		m_boltDuration = XmlUtils::ParseXmlAttribute(*lightningElem, "boltDuration", m_boltDuration);
	}
	if (XmlElement const* cooldownElem = elem.FirstChildElement("Cooldown"))
	{
		m_cooldownDef = AbilityCooldownComponentDef(cooldownElem);
	}
	if (XmlElement const* targetingElem = elem.FirstChildElement("Targeting"))
	{
		m_targetingDef = AbilityTargetingComponentDef(targetingElem);
	}
	if (XmlElement const* critElem = elem.FirstChildElement("Crit"))
	{
		m_critDef = AbilityCritComponentDef(critElem);
	}
	if (XmlElement const* onHitElem = elem.FirstChildElement("OnHit"))
	{
		m_onHitDef = AbilityOnHitComponentDef(onHitElem);
	}
	if (XmlElement const* chainElem = elem.FirstChildElement("Chain"))
	{
		m_chainDef = AbilityChainComponentDef(chainElem);
	}
	if (XmlElement const* multishotElem = elem.FirstChildElement("Multishot"))
	{
		m_multishotDef = AbilityMultishotComponentDef(multishotElem);
	}
}



//----------------------------------------------------------------------------------------------------------------------
Ability* LightningAbilityDef::MakeAbilityInstance() const
{
	LightningAbility* ability = new LightningAbility(*this);
	return ability;
}



//----------------------------------------------------------------------------------------------------------------------
AbilityDef* LightningAbilityDef::Copy() const
{
	return new LightningAbilityDef(*this);
}
