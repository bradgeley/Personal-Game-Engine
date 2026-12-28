// Bradley Christensen - 2022-2026
#include "AbilityDef.h"
#include "AdjacentHitAbilityDef.h"
#include "AoEHitAbilityDef.h"
#include "AuraAbilityDef.h"
#include "LaserAbilityDef.h"
#include "LightningAbilityDef.h"
#include "PassiveAoEAbilityDef.h"
#include "ProjectileHitAbilityDef.h"
#include "SplitAbilityDef.h"
#include "SummonAbilityDef.h"
#include "Engine/Core/XmlUtils.h"
#include "Engine/Debug/DevConsoleUtils.h"



//----------------------------------------------------------------------------------------------------------------------
std::vector<AbilityDef*> AbilityDef::s_abilityDefs;



//----------------------------------------------------------------------------------------------------------------------
// Loads every def with that element name. T is the kind of ability that the element is for
//
template <typename T>
static void LoadAbilityDefs(XmlElement& root, char const* elementName, std::vector<AbilityDef*>& abilityDefs)
{
    XmlElement* elem = root.FirstChildElement(elementName);
    while (elem)
    {
        Name name = XmlUtils::ParseXmlAttribute(*elem, "name", Name::Invalid);
        if (AbilityDef::GetAbilityDefID(name) != -1)
        {
            DevConsoleUtils::LogError("Duplicate Ability Def: %s", name.ToCStr());
        }

        abilityDefs.push_back(new T(elem));
        elem = elem->NextSiblingElement(elementName);
    }
}



//----------------------------------------------------------------------------------------------------------------------
void AbilityDef::LoadFromXML(Name filepath)
{
    XmlDocument doc;
    doc.LoadFile(filepath.ToCStr());
    XmlElement* root = doc.RootElement();
    if (!root)
    {
        DevConsoleUtils::LogError("AbilityDef::LoadFromXml - Could not load file: %s", filepath.ToCStr());
        return;
    }

    LoadAbilityDefs<ProjectileHitAbilityDef>(*root, "ProjectileHitAbilityDef", s_abilityDefs);
    LoadAbilityDefs<AoEHitAbilityDef>(*root, "AoEHitAbilityDef", s_abilityDefs);
    LoadAbilityDefs<PassiveAoEAbilityDef>(*root, "PassiveAoEAbilityDef", s_abilityDefs);
    LoadAbilityDefs<AdjacentHitAbilityDef>(*root, "AdjacentHitAbilityDef", s_abilityDefs);
    LoadAbilityDefs<LaserAbilityDef>(*root, "LaserAbilityDef", s_abilityDefs);
    LoadAbilityDefs<LightningAbilityDef>(*root, "LightningAbilityDef", s_abilityDefs);

    // Enemies only
    LoadAbilityDefs<AuraAbilityDef>(*root, "AuraAbilityDef", s_abilityDefs);
    LoadAbilityDefs<SplitAbilityDef>(*root, "SplitAbilityDef", s_abilityDefs);
    LoadAbilityDefs<SummonAbilityDef>(*root, "SummonAbilityDef", s_abilityDefs);
}



//----------------------------------------------------------------------------------------------------------------------
void AbilityDef::Shutdown()
{
    for (AbilityDef* def : s_abilityDefs)
    {
        delete def;
    }
    s_abilityDefs.clear();
}



//----------------------------------------------------------------------------------------------------------------------
AbilityDef const* AbilityDef::GetAbilityDef(uint8_t id)
{
    size_t index = static_cast<size_t>(id);
    return (index < s_abilityDefs.size()) ? s_abilityDefs[index] : nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
AbilityDef const* AbilityDef::GetAbilityDef(Name name)
{
    for (size_t i = 0; i < s_abilityDefs.size(); i++)
    {
        AbilityDef const* def = s_abilityDefs[i];
        if (def->m_name == name)
        {
            return def;
        }
    }
    return nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
int AbilityDef::GetAbilityDefID(Name name)
{
    for (size_t i = 0; i < s_abilityDefs.size(); i++)
    {
        AbilityDef const* def = s_abilityDefs[i];
        if (def->m_name == name)
        {
            return static_cast<int>(i);
        }
    }
    return -1;
}



//----------------------------------------------------------------------------------------------------------------------
std::vector<AbilityDef*> const& AbilityDef::GetAllAbilityDefs()
{
	return s_abilityDefs;
}



//----------------------------------------------------------------------------------------------------------------------
AbilityDef::AbilityDef(void const* xmlElement)
{
    XmlElement const& elem = *reinterpret_cast<XmlElement const*>(xmlElement);
    m_name = XmlUtils::ParseXmlAttribute(elem, "name", m_name);

	if (XmlElement const* innateFlagsElem = elem.FirstChildElement("InnateFlags"))
	{
		m_innateFlags = AbilityFlags(innateFlagsElem);
	}
}