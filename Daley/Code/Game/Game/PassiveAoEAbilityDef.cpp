// Bradley Christensen - 2022-2026
#include "PassiveAoEAbilityDef.h"
#include "Ability.h"
#include "PassiveAoEAbility.h"
#include "Engine/Core/XmlUtils.h"



//----------------------------------------------------------------------------------------------------------------------
PassiveAoEAbilityDef::PassiveAoEAbilityDef(void const* xmlElement) : AbilityDef(xmlElement)
{
    XmlElement const& elem = *reinterpret_cast<XmlElement const*>(xmlElement);
    m_loopSound = SoundEffectDef(xmlElement, "loopSound");

    if (XmlElement const* targetingElem = elem.FirstChildElement("Targeting"))
    {
        m_targetingDef = AbilityTargetingComponentDef(targetingElem);
	}
    if (XmlElement const* puddleElem = elem.FirstChildElement("Puddle"))
    {
        m_puddleDef = AbilityPuddleComponentDef(puddleElem);
	}
}



//----------------------------------------------------------------------------------------------------------------------
Ability* PassiveAoEAbilityDef::MakeAbilityInstance() const
{
    PassiveAoEAbility* ability = new PassiveAoEAbility(*this);
	return ability;
}



//----------------------------------------------------------------------------------------------------------------------
AbilityDef* PassiveAoEAbilityDef::Copy() const
{
    return new PassiveAoEAbilityDef(*this);
}