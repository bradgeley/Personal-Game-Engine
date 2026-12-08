// Bradley Christensen - 2022-2026
#include "CAbility.h"
#include "Ability.h"
#include "AbilityDef.h"
#include "CTags.h"
#include "FlavorDef.h"
#include "RunModifierDef.h"
#include "SCRunData.h"
#include "EntityDebugContext.h"
#include "Engine/Core/XmlUtils.h"
#include "Engine/Debug/DevConsoleUtils.h"
#include "Engine/ECS/SystemContext.h"



//----------------------------------------------------------------------------------------------------------------------
CAbility::~CAbility()
{
	for (Ability* ability : m_abilities)
	{
		delete ability;
	}
	m_abilities.clear();
}



//----------------------------------------------------------------------------------------------------------------------
CAbility::CAbility(void const* xmlElement)
{
    XmlElement const& elem = *reinterpret_cast<XmlElement const*>(xmlElement);

	XmlElement const* abilityElem = elem.FirstChildElement("Ability");
	while (abilityElem != nullptr)
	{
		Name abilityDefName = XmlUtils::ParseXmlAttribute(*abilityElem, "name", Name::Invalid);
		AbilityDef const* abilityDef = AbilityDef::GetAbilityDef(abilityDefName);
		if (abilityDef)
		{
			Ability* ability = abilityDef->MakeAbilityInstance();
			m_abilities.push_back(ability);
		}
		else
		{
			DevConsoleUtils::LogError("CAbility constructor - Invalid ability def name: %s", abilityDefName.ToCStr());
		}

		abilityElem = abilityElem->NextSiblingElement("Ability");
	}
}



//----------------------------------------------------------------------------------------------------------------------
CAbility::CAbility(CAbility const& copyFrom)
	: m_needsAttributeRebuild(copyFrom.m_needsAttributeRebuild)
	, m_attributes(copyFrom.m_attributes)
	, m_globalFlags(copyFrom.m_globalFlags)
{
	m_abilities.reserve(copyFrom.m_abilities.size());
	for (Ability const* ability : copyFrom.m_abilities)
	{
		if (ability)
		{
			Ability* copy = ability->DeepCopy();
			copy->Wake(); // The copy may be somewhere else, with things in range
			m_abilities.push_back(copy);
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
CAbility::CAbility(CAbility&& moveFrom) noexcept
	: m_needsAttributeRebuild(moveFrom.m_needsAttributeRebuild)
	, m_attributes(std::move(moveFrom.m_attributes))
	, m_globalFlags(std::move(moveFrom.m_globalFlags))
	, m_abilities(std::move(moveFrom.m_abilities))
{
	moveFrom.m_abilities.clear();
}



//----------------------------------------------------------------------------------------------------------------------
void CAbility::RebuildAttributes(SystemContext const& context, EntityID entityID)
{
	if (!context.IsValid(entityID))
	{
		return;
	}

	CTags const* tags = context.GetComponent<CTags>(entityID);
	if (!tags)
	{
		DevConsoleUtils::LogError("CAbility::RebuildAttributes - Entity %i does not have a CTags component, cannot rebuild attributes.", entityID.GetIndex());
		return;
	}

	auto const& flavorDefs = FlavorDef::GetAllFlavorDefs();
	RunData const& runData = *context.GetSingletonConst<SCRunData>().m_data;

	m_attributes.Clear();

	for (auto const& flavorDef : flavorDefs)
	{
		if (tags->HasTag(flavorDef.m_name))
		{
			m_attributes += flavorDef.m_attributes;
		}
	}

	for (auto const* modifier : runData.m_activeRunModifiers)
	{
		modifier->ApplyToAbility(*this, *tags);
	}

	// Range may have changed, so sleeping abilities need to check again whether anything is in range
	for (Ability* ability : m_abilities)
	{
		ability->Wake();
	}

	m_needsAttributeRebuild = false;
}



//----------------------------------------------------------------------------------------------------------------------
void CAbility::AppendDebugString(EntityDebugContext& debugContext) const
{
	m_attributes.AppendDebugString(debugContext);
	m_globalFlags.AppendDebugString(debugContext);

	for (auto& ability : m_abilities)
	{
		ability->AppendDebugString(debugContext);
		if (m_abilities.size() > 1)
		{
			debugContext.m_debugString += "-----------------------------------\n";
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
CAbility& CAbility::operator=(CAbility const& copyFrom)
{
	if (this != &copyFrom)
	{
		CAbility temp(copyFrom);
		*this = std::move(temp);
	}
	return *this;
}



//----------------------------------------------------------------------------------------------------------------------
CAbility& CAbility::operator=(CAbility&& moveFrom) noexcept
{
	if (this != &moveFrom)
	{
		for (Ability* ability : m_abilities)
		{
			delete ability;
		}

		m_needsAttributeRebuild = moveFrom.m_needsAttributeRebuild;
		m_attributes = std::move(moveFrom.m_attributes);
		m_globalFlags = std::move(moveFrom.m_globalFlags);
		m_abilities = std::move(moveFrom.m_abilities);

		moveFrom.m_abilities.clear();
	}
	return *this;
}
