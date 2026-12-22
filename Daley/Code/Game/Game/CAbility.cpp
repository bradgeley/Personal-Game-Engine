// Bradley Christensen - 2022-2026
#include "CAbility.h"
#include "Ability.h"
#include "AbilityDef.h"
#include "CTower.h"
#include "FlavorDef.h"
#include "RunModifierDef.h"
#include "SCRunData.h"
#include "ToppingDef.h"
#include "EntityDebugContext.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Core/XmlUtils.h"
#include "Engine/Debug/DevConsoleUtils.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Math/MathUtils.h"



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
	, m_globalFlags(copyFrom.m_globalFlags)
	, m_attributes(copyFrom.m_attributes)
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
	, m_globalFlags(std::move(moveFrom.m_globalFlags))
	, m_attributes(std::move(moveFrom.m_attributes))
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

	// Only towers rebuild from flavors and run modifiers. Enemy abilities keep the attributes they spawned with
	CTower const* tower = context.GetComponent<CTower>(entityID);
	if (!tower)
	{
		m_needsAttributeRebuild = false;
		return;
	}

	RebuildAttributes(*tower, *context.GetSingletonConst<SCRunData>().m_data);
}



//----------------------------------------------------------------------------------------------------------------------
void CAbility::RebuildAttributes(CTower const& tower, RunData const& runData)
{
	m_attributes.Clear();

	for (int flavorIndex = 0; flavorIndex < tower.m_flavors.GetCount(); ++flavorIndex)
	{
		FlavorDef const* flavorDef = tower.m_flavors.Get(flavorIndex);
		m_attributes += flavorDef->m_attributes;
	}

	for (int toppingIndex = 0; toppingIndex < tower.m_toppings.GetCount(); ++toppingIndex)
	{
		ToppingDef const* toppingDef = tower.m_toppings.Get(toppingIndex);
		m_attributes += toppingDef->m_attributes;
	}

	for (auto const* modifier : runData.m_activeRunModifiers)
	{
		modifier->ApplyToAbility(*this, tower);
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



//----------------------------------------------------------------------------------------------------------------------
void CAbility::Serialize(BinaryArchive& archive, CTower const* tower, RunData const& runData)
{
	bool hasAttributes = m_attributes.m_count > 0;
	bool needsAttributeRebuild = m_needsAttributeRebuild;
	uint32_t numAbilities = static_cast<uint32_t>(m_abilities.size());
	archive.Serialize(m_globalFlags.m_flags, hasAttributes, needsAttributeRebuild, numAbilities);

	if (archive.IsWriting())
	{
		for (Ability* ability : m_abilities)
		{
			Name abilityDefName = ability->m_abilityDef->m_name;
			archive.Serialize(abilityDefName);
			ability->SerializeRuntimeState(archive);
		}
		return;
	}

	for (Ability* ability : m_abilities)
	{
		delete ability;
	}
	m_abilities.clear();
	m_attributes.Clear();

	// Before the abilities are added, since rebuilding wakes them
	if (hasAttributes && tower != nullptr)
	{
		RebuildAttributes(*tower, runData);
	}
	m_needsAttributeRebuild = needsAttributeRebuild;

	for (uint32_t i = 0; i < numAbilities && !archive.HasError(); ++i)
	{
		Name abilityDefName = Name::Invalid;
		archive.Serialize(abilityDefName);
		AbilityDef const* abilityDef = AbilityDef::GetAbilityDef(abilityDefName);
		if (!abilityDef)
		{
			archive.SetError(StringUtils::StringF("Ability def %s no longer exists", abilityDefName.ToCStr()));
			return;
		}

		Ability* ability = abilityDef->MakeAbilityInstance();
		m_abilities.push_back(ability);
		ability->SerializeRuntimeState(archive);
	}
}



//----------------------------------------------------------------------------------------------------------------------
bool CAbility::UsesTargetPriority() const
{
	for (Ability const* ability : m_abilities)
	{
		if (ability != nullptr && ability->UsesTargetPriority())
		{
			return true;
		}
	}
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
int CAbility::GetMultishotCount() const
{
	int multishotCount = -1;
	for (Ability const* ability : m_abilities)
	{
		if (ability != nullptr)
		{
			multishotCount = MathUtils::Max(multishotCount, ability->GetMultishotCount(*this));
		}
	}
	return multishotCount;
}



//----------------------------------------------------------------------------------------------------------------------
int CAbility::GetChainCount() const
{
	int chainCount = -1;
	for (Ability const* ability : m_abilities)
	{
		if (ability != nullptr)
		{
			chainCount = MathUtils::Max(chainCount, ability->GetChainCount(*this));
		}
	}
	return chainCount;
}
