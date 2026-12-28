// Bradley Christensen - 2022-2026
#include "RunModifierDef.h"
#include "AttributeDef.h"
#include "AttributeSet.h"
#include "CAbility.h"
#include "CommonNames.h"
#include "CTower.h"
#include "FlavorDef.h"
#include "SCRunData.h"
#include "ToppingDef.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Core/ErrorUtils.h"



//----------------------------------------------------------------------------------------------------------------------
RunModifierDisplayData::RunModifierDisplayData(XmlElement const& element)
{
	m_displayName = XmlUtils::ParseXmlAttribute(element, "displayName", m_displayName);
	m_spriteSheet = XmlUtils::ParseXmlAttribute(element, "spriteSheet", m_spriteSheet);
	m_anim = XmlUtils::ParseXmlAttribute(element, "anim", m_anim);
	m_tint = XmlUtils::ParseXmlAttribute(element, "tint", m_tint);
}



//----------------------------------------------------------------------------------------------------------------------
RunModifierDef::RunModifierDef(XmlElement const& modElement)
{
	m_name = XmlUtils::ParseXmlAttribute(modElement, "name", m_name);
	m_levelRequirement = XmlUtils::ParseXmlAttribute(modElement, "levelRequirement", m_levelRequirement);
	m_weight = XmlUtils::ParseXmlAttribute(modElement, "weight", m_weight);
	m_maxLevel = XmlUtils::ParseXmlAttribute(modElement, "maxLevel", m_maxLevel);

	XmlElement const* displayDataElement = modElement.FirstChildElement("DisplayData");
	if (displayDataElement != nullptr)
	{
		m_displayData = RunModifierDisplayData(*displayDataElement);

		displayDataElement = displayDataElement->NextSiblingElement("DisplayData");
		if (displayDataElement != nullptr)
		{
			m_secondaryDisplayData = RunModifierDisplayData(*displayDataElement);
		}
	}

	ASSERT_OR_DIE(modElement.Parent() != nullptr, "RunModifierDef XML element has no parent element.");
	ASSERT_OR_DIE(modElement.Parent()->ToElement() != nullptr, "RunModifierDef XML element's parent is not a valid XML element.");
	ASSERT_OR_DIE(Name(modElement.Parent()->ToElement()->Name()) == Name("RunModifierPool"), "RunModifierDef XML element is not a RunModifierPool.");
	XmlElement const& poolElement = *modElement.Parent()->ToElement();

	std::string poolRequirementsString = XmlUtils::ParseXmlAttribute(poolElement, "requirements", "");
	Strings poolRequirementStrings = StringUtils::SplitStringOnDelimiter(poolRequirementsString, ',');

	std::string modRequirementsString = XmlUtils::ParseXmlAttribute(modElement, "requirements", "");
	Strings modRequirementStrings = StringUtils::SplitStringOnDelimiter(modRequirementsString, ',');

	Strings combinedRequirements = poolRequirementStrings;
	combinedRequirements.insert(combinedRequirements.end(), modRequirementStrings.begin(), modRequirementStrings.end());

	ASSERT_OR_DIE(combinedRequirements.size() <= s_maxRequirements, StringUtils::StringF("RunModifierDef \"%s\" has too many requirements. Max is %d", m_name.ToString().c_str(), s_maxRequirements));

	m_requirements.fill(Name::Invalid);
	for (size_t i = 0; i < combinedRequirements.size() && i < s_maxRequirements; ++i)
	{
		m_requirements[i] = Name(combinedRequirements[i]);
	}
}



//----------------------------------------------------------------------------------------------------------------------
RunModifierDef const* RunModifierDef::MakeFromXml(XmlElement const& modElement)
{
	Name modTypeName = Name(modElement.Name());

	if (modTypeName == "FlavorUnlockRunModifier")
	{
		return new FlavorUnlockRunModifierDef(modElement);
	}
	else if (modTypeName == "ToppingUnlockRunModifier")
	{
		return new ToppingUnlockRunModifierDef(modElement);
	}
	else if (modTypeName == "FlavorAbilityRunModifier")
	{
		return new FlavorAbilityRunModifierDef(modElement);
	}
	else if (modTypeName == "MetaRunModifier")
	{
		return new MetaRunModifierDef(modElement);
	}
	else if (modTypeName == "CapabilityRunModifier")
	{
		return new CapabilityRunModifierDef(modElement);
	}

	ERROR_AND_DIE(StringUtils::StringF("Unknown RunModifierDef type: %s", modElement.Name()));
}



//----------------------------------------------------------------------------------------------------------------------
bool IsActiveModRequirementMet(Name requirement, std::vector<RunModifier*> const& activeModifiers)
{
	if (requirement == Name::Invalid)
	{
		return true;
	}
	for (RunModifier const* activeModifier : activeModifiers)
	{
		if (activeModifier->m_def.m_name == requirement)
		{
			return true;
		}
	}
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool RunModifierDef::AreRequirementsMet(RunData const& runData) const
{
	int level = runData.GetCurrentLevel();
	if (m_levelRequirement > level)
	{
		return false;
	}

	for (Name requirement : m_requirements)
	{
		if (requirement == Name::Invalid)
		{
			continue;
		}
		if (!IsActiveModRequirementMet(requirement, runData.m_activeRunModifiers))
		{
			return false;
		}
	}

	return true;
}



//----------------------------------------------------------------------------------------------------------------------
ToppingDef const* RunModifierDef::GetUnlockedTopping() const
{
	return nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
RunModifier::RunModifier(RunModifierDef const& def) : m_def(def)
{

}



//----------------------------------------------------------------------------------------------------------------------
void RunModifier::ApplyToAbility(CAbility&, CTower const&) const
{
	// Empty Base
}



//----------------------------------------------------------------------------------------------------------------------
void RunModifier::ApplyToRunData(RunData&) const
{
	// Empty Base
}



//----------------------------------------------------------------------------------------------------------------------
void RunModifier::ApplyOverridesToRunData(RunData&) const
{
	// Empty Base
}




//----------------------------------------------------------------------------------------------------------------------
// For modifiers that don't change with their level
//
void RunModifier::GetCurrentDescription(std::string& outStr) const
{
	m_def.GetDescription(outStr);
}



//----------------------------------------------------------------------------------------------------------------------
// One line per attribute, e.g. "Burn: +15%"
//
template <int MaxAttributes>
static void AppendAttributes(std::string& outStr, AttributeSet<MaxAttributes> const& attributes)
{
	for (int i = 0; i < attributes.m_count; ++i)
	{
		if (attributes.m_values[i] == 0.0)
		{
			continue;
		}

		Name const& key = attributes.m_keys[i];
		AttributeDef const* attributeDef = AttributeDef::GetAttributeDef(key);
		char const* displayName = attributeDef ? attributeDef->m_displayInfo.m_displayName.ToCStr() : key.ToCStr();
		outStr += StringUtils::StringF("%s: %s\n", displayName, AttributeUtils::FormatAttribute(key, attributes.m_values[i]).c_str());
	}
}



//----------------------------------------------------------------------------------------------------------------------
FlavorUnlockRunModifierDef::FlavorUnlockRunModifierDef(XmlElement const& modElement) : RunModifierDef(modElement)
{
	m_flavorName = XmlUtils::ParseXmlAttribute(modElement, "name", Name::Invalid);
	m_baseCost = XmlUtils::ParseXmlAttribute(modElement, "baseCost", m_baseCost);
}



//----------------------------------------------------------------------------------------------------------------------
RunModifier* FlavorUnlockRunModifierDef::MakeModifierInstance() const
{
	return new FlavorUnlockRunModifier(*this);
}



//----------------------------------------------------------------------------------------------------------------------
void FlavorUnlockRunModifierDef::GetDescription(std::string& outStr) const
{
	outStr += StringUtils::StringF("Gold Cost: %.2f\n", m_baseCost);

	FlavorDef const* flavorDef = FlavorDef::GetFlavorDef(m_flavorName);
	if (flavorDef)
	{
		outStr += StringUtils::StringF("%s\n", flavorDef->m_desc.c_str());
	}
}



//----------------------------------------------------------------------------------------------------------------------
bool FlavorUnlockRunModifierDef::AreRequirementsMet(RunData const& runData) const
{
	if (!RunModifierDef::AreRequirementsMet(runData))
	{
		return false;
	}

	int numStartingTowers = 1; // Wall1x1
	int numFlavors = 0;
	for (PlaceableTower const& placeableTower : runData.m_placeableTowers)
	{
		if (placeableTower.m_towerName != Name::Invalid)
		{
			numFlavors++;
		}
	}

	int maxFlavors = static_cast<int>(runData.GetAttribute(AttributeNames::FlavorLimit, 0.f));
	int maxNumPlaceables = (maxFlavors + numStartingTowers);
	if (numFlavors >= maxNumPlaceables)
	{
		return false;
	}

	return true;
}



//----------------------------------------------------------------------------------------------------------------------
FlavorUnlockRunModifier::FlavorUnlockRunModifier(FlavorUnlockRunModifierDef const& def) : RunModifier(def)
{

}



//----------------------------------------------------------------------------------------------------------------------
void FlavorUnlockRunModifier::Apply(SystemContext const& context) const
{
	RunData& runData = *context.GetSingleton<SCRunData>().m_data;
	ApplyToRunData(runData);
}



//----------------------------------------------------------------------------------------------------------------------
void FlavorUnlockRunModifier::ApplyToRunData(RunData& runData) const
{
	FlavorUnlockRunModifierDef const& def = GetDef();

	for (int placeableIndex = 0; placeableIndex < static_cast<int>(runData.m_placeableTowers.size()); ++placeableIndex)
	{
		PlaceableTower& placeableTower = runData.m_placeableTowers[placeableIndex];

		if (placeableTower.m_towerName == Name::Invalid)
		{
			// Reached an invalid slot before finding the tower, so we cannot already place this tower, add.
			placeableTower.m_towerName = CommonNames::Tower2x2;
			placeableTower.m_flavorName = def.m_flavorName;
			placeableTower.m_baseCost = def.m_baseCost;
			placeableTower.m_cost = def.m_baseCost;
			return;
		}
		else if (placeableTower.m_flavorName == def.m_flavorName && placeableTower.m_towerName == CommonNames::Tower2x2)
		{
			// Already can place this tower
			return;
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void FlavorUnlockRunModifier::GetDescription(std::string& outStr) const
{
	outStr += StringUtils::StringF("Tower Name: %s\nGold Cost: %.2f\n", GetDef().m_flavorName.ToCStr(), GetDef().m_baseCost);
}



//----------------------------------------------------------------------------------------------------------------------
FlavorUnlockRunModifierDef const& FlavorUnlockRunModifier::GetDef() const
{
	return static_cast<FlavorUnlockRunModifierDef const&>(m_def);
}



//----------------------------------------------------------------------------------------------------------------------
ToppingUnlockRunModifierDef::ToppingUnlockRunModifierDef(XmlElement const& modElement) : RunModifierDef(modElement)
{
	ASSERT_OR_DIE(GetUnlockedTopping() != nullptr, StringUtils::StringF("ToppingUnlockRunModifier \"%s\" isn't the name of a topping", m_name.ToCStr()));
}



//----------------------------------------------------------------------------------------------------------------------
RunModifier* ToppingUnlockRunModifierDef::MakeModifierInstance() const
{
	return new ToppingUnlockRunModifier(*this);
}



//----------------------------------------------------------------------------------------------------------------------
void ToppingUnlockRunModifierDef::GetDescription(std::string& outStr) const
{
	outStr += StringUtils::StringF("Gold Cost: %.2f\n%s\n", StaticGameSettings::s_baseToppingCost, GetUnlockedTopping()->m_desc.c_str());
}



//----------------------------------------------------------------------------------------------------------------------
bool ToppingUnlockRunModifierDef::AreRequirementsMet(RunData const& runData) const
{
	return RunModifierDef::AreRequirementsMet(runData) && runData.GetNumUnlockedToppings() < StaticGameSettings::s_toppingUnlockLimit;
}



//----------------------------------------------------------------------------------------------------------------------
ToppingDef const* ToppingUnlockRunModifierDef::GetUnlockedTopping() const
{
	return ToppingDef::GetToppingDef(m_name);
}



//----------------------------------------------------------------------------------------------------------------------
ToppingUnlockRunModifier::ToppingUnlockRunModifier(ToppingUnlockRunModifierDef const& def) : RunModifier(def)
{

}



//----------------------------------------------------------------------------------------------------------------------
void ToppingUnlockRunModifier::Apply(SystemContext const& context) const
{
	RunData& runData = *context.GetSingleton<SCRunData>().m_data;
	ApplyToRunData(runData);
}



//----------------------------------------------------------------------------------------------------------------------
void ToppingUnlockRunModifier::ApplyToRunData(RunData& runData) const
{
	runData.UnlockTopping(*m_def.GetUnlockedTopping());
}



//----------------------------------------------------------------------------------------------------------------------
void ToppingUnlockRunModifier::GetDescription(std::string& outStr) const
{
	m_def.GetDescription(outStr);
}



//----------------------------------------------------------------------------------------------------------------------
FlavorAbilityRunModifierDef::FlavorAbilityRunModifierDef(XmlElement const& modElement) : RunModifierDef(modElement)
{
	if (XmlElement const* baseAttributesElem = modElement.FirstChildElement("Attributes"))
	{
		m_modifiers = AbilityAttributes(baseAttributesElem);
	}

	if (XmlElement const* perLevelAttributesElem = modElement.FirstChildElement("AttributesPerLevel"))
	{
		m_modifiersPerLevel = AbilityAttributes(perLevelAttributesElem);
	}

	std::string payloadTypesString = XmlUtils::ParseXmlAttribute(modElement, "type", "");
	Strings payloadTypeStrings = StringUtils::SplitStringOnDelimiter(payloadTypesString, ',');

	std::string flavorRequirementsString = XmlUtils::ParseXmlAttribute(modElement, "flavorRequirement", "");
	Strings flavorRequirementStrings = StringUtils::SplitStringOnDelimiter(flavorRequirementsString, ',');

	ASSERT_OR_DIE(flavorRequirementStrings.size() <= s_maxRequirements, StringUtils::StringF("RunModifierDef \"%s\" has too many flavor requirements. Max is %d", m_name.ToString().c_str(), s_maxRequirements));

	m_flavorRequirements.fill(Name::Invalid);
	for (size_t i = 0; i < flavorRequirementStrings.size() && i < s_maxRequirements; ++i)
	{
		m_flavorRequirements[i] = Name(flavorRequirementStrings[i]);
	}

	int const flavorCount = XmlUtils::ParseXmlAttribute(modElement, "flavorCount", 0);
	if (flavorCount > 0)
	{
		m_minFlavors = flavorCount;
		m_maxFlavors = flavorCount;
	}
	m_minFlavors = XmlUtils::ParseXmlAttribute(modElement, "minFlavors", m_minFlavors);
	m_maxFlavors = XmlUtils::ParseXmlAttribute(modElement, "maxFlavors", m_maxFlavors);
	ASSERT_OR_DIE(m_minFlavors <= m_maxFlavors, StringUtils::StringF("RunModifierDef \"%s\" has minFlavors above maxFlavors", m_name.ToCStr()));
}



//----------------------------------------------------------------------------------------------------------------------
bool FlavorAbilityRunModifierDef::AppliesTo(CTower const& tower) const
{
	int const numFlavors = tower.m_flavors.GetCount();
	if (numFlavors < m_minFlavors || numFlavors > m_maxFlavors)
	{
		return false;
	}

	for (Name const& flavor : m_flavorRequirements)
	{
		if (flavor.IsValid() && !tower.m_flavors.Has(flavor))
		{
			return false;
		}
	}
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
void FlavorAbilityRunModifierDef::AppendCondition(std::string& outStr) const
{
	bool const hasMin = m_minFlavors > 1;
	bool const hasMax = m_maxFlavors < StaticGameSettings::s_absoluteSwirlLimit;
	if (m_minFlavors == m_maxFlavors)
	{
		if (m_minFlavors == 1)
		{
			outStr += "Towers with 1 flavor:\n";
		}
		else
		{
			outStr += StringUtils::StringF("Towers with exactly %d flavors:\n", m_minFlavors);
		}
	}
	else if (hasMin && hasMax)
	{
		outStr += StringUtils::StringF("Towers with %d to %d flavors:\n", m_minFlavors, m_maxFlavors);
	}
	else if (hasMin)
	{
		outStr += StringUtils::StringF("Towers with %d+ flavors:\n", m_minFlavors);
	}
	else if (hasMax)
	{
		outStr += StringUtils::StringF("Towers with up to %d flavors:\n", m_maxFlavors);
	}
}



//----------------------------------------------------------------------------------------------------------------------
RunModifier* FlavorAbilityRunModifierDef::MakeModifierInstance() const
{
	return new FlavorAbilityRunModifier(*this);
}



//----------------------------------------------------------------------------------------------------------------------
void FlavorAbilityRunModifierDef::GetDescription(std::string& outStr) const
{
	AppendCondition(outStr);
	AppendAttributes(outStr, m_modifiers);

	if (m_maxLevel > 1)
	{
		outStr += StringUtils::StringF("Max Level: %d\n", m_maxLevel);
	}
}



//----------------------------------------------------------------------------------------------------------------------
FlavorAbilityRunModifier::FlavorAbilityRunModifier(FlavorAbilityRunModifierDef const& def) : RunModifier(def)
{

}



//----------------------------------------------------------------------------------------------------------------------
AbilityAttributes FlavorAbilityRunModifier::GetValue() const
{
	FlavorAbilityRunModifierDef const& def = GetDef();
	return def.m_modifiers + (def.m_modifiersPerLevel * static_cast<float>(m_level - 1));
}



//----------------------------------------------------------------------------------------------------------------------
// Only towers get flavor modifiers, enemies (which also have CAbility) keep their own attributes
//
void FlavorAbilityRunModifier::Apply(SystemContext const& context) const
{
	auto& abilityStorage = context.GetMapStorage<CAbility>();
	auto const& towerStorage = context.GetArrayStorageConst<CTower>();
	FlavorAbilityRunModifierDef const& def = GetDef();

	for (auto it = context.Iterate<CAbility, CTower>(); it.IsValid(); it.Next())
	{
		CTower const& tower = towerStorage[it];
		if (!def.AppliesTo(tower))
		{
			continue;
		}

		CAbility& abilityComponent = abilityStorage[it];
		abilityComponent.m_needsAttributeRebuild = true;
	}
}



//----------------------------------------------------------------------------------------------------------------------
void FlavorAbilityRunModifier::ApplyToAbility(CAbility& ability, CTower const& tower) const
{
	if (!GetDef().AppliesTo(tower))
	{
		return;
	}

	ability.m_attributes += GetValue();
}



//----------------------------------------------------------------------------------------------------------------------
void FlavorAbilityRunModifier::GetDescription(std::string& outStr) const
{
	GetDef().AppendCondition(outStr);

	AbilityAttributes const& perLevel = GetDef().m_modifiersPerLevel;
	AbilityAttributes const currentValues = GetValue();
	AbilityAttributes const nextValues = GetDef().m_modifiers + (perLevel * static_cast<float>(m_level));

	// Only the attributes that scale per level can change, so they are the only ones worth showing
	for (int i = 0; i < perLevel.m_count; ++i)
	{
		if (perLevel.m_values[i] == 0.f)
		{
			continue;
		}

		Name const& key = perLevel.m_keys[i];

		AttributeDef const* def = AttributeDef::GetAttributeDef(key);
		char const* displayName = def ? def->m_displayInfo.m_displayName.ToCStr() : key.ToCStr();

		std::string const currentFormatted = AttributeUtils::FormatAttribute(key, currentValues.GetValue(key, 0.0));
		std::string const nextFormatted = AttributeUtils::FormatAttribute(key, nextValues.GetValue(key, 0.0));

		outStr += StringUtils::StringF("%s: %s -> %s\n", displayName, currentFormatted.c_str(), nextFormatted.c_str());
	}
}



//----------------------------------------------------------------------------------------------------------------------
void FlavorAbilityRunModifier::GetCurrentDescription(std::string& outStr) const
{
	GetDef().AppendCondition(outStr);
	AppendAttributes(outStr, GetValue());
}



//----------------------------------------------------------------------------------------------------------------------
FlavorAbilityRunModifierDef const& FlavorAbilityRunModifier::GetDef() const
{
	return static_cast<FlavorAbilityRunModifierDef const&>(m_def);
}



//----------------------------------------------------------------------------------------------------------------------
CapabilityRunModifierDef::CapabilityRunModifierDef(XmlElement const& modElement) : RunModifierDef(modElement)
{
	Name ruleName = XmlUtils::ParseXmlAttribute(modElement, "type", Name::Invalid);
	m_damageRule = DamageRule::GetFromName(ruleName);
	ASSERT_OR_DIE(m_damageRule != DamageRule::None, StringUtils::StringF("CapabilityRunModifier \"%s\" has unknown type \"%s\"", m_name.ToCStr(), ruleName.ToCStr()));

	m_description = XmlUtils::ParseXmlAttribute(modElement, "desc", m_description);
}



//----------------------------------------------------------------------------------------------------------------------
RunModifier* CapabilityRunModifierDef::MakeModifierInstance() const
{
	return new CapabilityRunModifier(*this);
}



//----------------------------------------------------------------------------------------------------------------------
void CapabilityRunModifierDef::GetDescription(std::string& outStr) const
{
	outStr += m_description;
	outStr += "\n";
}



//----------------------------------------------------------------------------------------------------------------------
CapabilityRunModifier::CapabilityRunModifier(CapabilityRunModifierDef const& def) : RunModifier(def)
{

}



//----------------------------------------------------------------------------------------------------------------------
void CapabilityRunModifier::Apply(SystemContext const& context) const
{
	RunData& runData = *context.GetSingleton<SCRunData>().m_data;
	runData.m_needsModifierRecalculation = true;
}



//----------------------------------------------------------------------------------------------------------------------
void CapabilityRunModifier::ApplyToRunData(RunData& runData) const
{
	runData.m_damageRules.m_flags |= GetDef().m_damageRule;
}



//----------------------------------------------------------------------------------------------------------------------
void CapabilityRunModifier::GetDescription(std::string& outStr) const
{
	GetDef().GetDescription(outStr);
}



//----------------------------------------------------------------------------------------------------------------------
CapabilityRunModifierDef const& CapabilityRunModifier::GetDef() const
{
	return static_cast<CapabilityRunModifierDef const&>(m_def);
}



//----------------------------------------------------------------------------------------------------------------------
MetaRunModifierDef::MetaRunModifierDef(XmlElement const& modElement) : RunModifierDef(modElement)
{
	m_description = XmlUtils::ParseXmlAttribute(modElement, "desc", m_description);

	if (XmlElement const* baseAttributesElem = modElement.FirstChildElement("Attributes"))
	{
		m_modifiers = RunAttributes(baseAttributesElem);
	}

	if (XmlElement const* perLevelAttributesElem = modElement.FirstChildElement("AttributesPerLevel"))
	{
		m_modifiersPerLevel = RunAttributes(perLevelAttributesElem);
	}

	if (XmlElement const* overridesElem = modElement.FirstChildElement("AttributeOverrides"))
	{
		m_overrides = RunAttributes(overridesElem);
	}
}



//----------------------------------------------------------------------------------------------------------------------
// The downside of a kiss-curse modifier, eg. "Income: set to 0"
//
static void AppendOverrides(std::string& outStr, RunAttributes const& overrides)
{
	for (int i = 0; i < overrides.m_count; ++i)
	{
		Name const& key = overrides.m_keys[i];
		AttributeDef const* attributeDef = AttributeDef::GetAttributeDef(key);
		char const* displayName = attributeDef ? attributeDef->m_displayInfo.m_displayName.ToCStr() : key.ToCStr();
		outStr += StringUtils::StringF("%s: set to %s\n", displayName, AttributeUtils::FormatAttribute(key, overrides.m_values[i]).c_str());
	}
}



//----------------------------------------------------------------------------------------------------------------------
RunModifier* MetaRunModifierDef::MakeModifierInstance() const
{
	return new MetaRunModifier(*this);
}


//----------------------------------------------------------------------------------------------------------------------
void MetaRunModifierDef::GetDescription(std::string& outStr) const
{
	if (!m_description.empty())
	{
		outStr += m_description + "\n";
		return;
	}

	for (int i = 0; i < m_modifiers.m_count; ++i)
	{
		Name const& key = m_modifiers.m_keys[i];
		double const baseValue = m_modifiers.m_values[i];
		double const perLevelValue = m_modifiersPerLevel.GetValue(key, 0.0);

		if (baseValue == 0.0 && perLevelValue == 0.0)
		{
			continue;
		}

		AttributeDef const* attributeDef = AttributeDef::GetAttributeDef(key);
		Name displayName = attributeDef ? attributeDef->m_displayInfo.m_displayName : key;

		std::string const baseFormatted = AttributeUtils::FormatAttribute(key, baseValue);
		outStr += StringUtils::StringF("%s: %s\n", displayName.ToCStr(), baseFormatted.c_str());

		if (m_maxLevel > 1 && perLevelValue != 0.0)
		{
			std::string const perLevelFormatted = AttributeUtils::FormatAttribute(key, perLevelValue);
			outStr += StringUtils::StringF("Per Level: %s\n", perLevelFormatted.c_str());
		}
	}
	AppendOverrides(outStr, m_overrides);

	if (m_maxLevel > 1)
	{
		outStr += StringUtils::StringF("Max Level: %d\n", m_maxLevel);
	}
}



//----------------------------------------------------------------------------------------------------------------------
MetaRunModifier::MetaRunModifier(MetaRunModifierDef const& def) : RunModifier(def)
{
	
}



//----------------------------------------------------------------------------------------------------------------------
RunAttributes MetaRunModifier::GetValue() const
{
	MetaRunModifierDef const& def = GetDef();
	return def.m_modifiers + (def.m_modifiersPerLevel * static_cast<float>(m_level - 1));
}



//----------------------------------------------------------------------------------------------------------------------
void MetaRunModifier::Apply(SystemContext const& context) const
{
	SCRunData const& scRunData = context.GetSingleton<SCRunData>();
	RunData& runData = *scRunData.m_data;

	runData.m_needsModifierRecalculation = true;
}



//----------------------------------------------------------------------------------------------------------------------
void MetaRunModifier::ApplyToRunData(RunData& runData) const
{
	runData.m_attributes += GetValue();
}



//----------------------------------------------------------------------------------------------------------------------
void MetaRunModifier::ApplyOverridesToRunData(RunData& runData) const
{
	RunAttributes const& overrides = GetDef().m_overrides;
	for (int i = 0; i < overrides.m_count; ++i)
	{
		runData.m_attributes.SetValue(overrides.m_keys[i], overrides.m_values[i]);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void MetaRunModifier::GetDescription(std::string& outStr) const
{
	MetaRunModifierDef const& def = GetDef();
	RunAttributes const currentValues = GetValue();

	if (def.m_maxLevel > 1)
	{
		RunAttributes const& perLevel = def.m_modifiersPerLevel;
		RunAttributes const nextValues = def.m_modifiers + (perLevel * static_cast<float>(m_level));

		// Only the attributes that scale per level can change, so they are the only ones worth showing
		for (int i = 0; i < perLevel.m_count; ++i)
		{
			if (perLevel.m_values[i] == 0.f)
			{
				continue;
			}

			Name const& key = perLevel.m_keys[i];

			AttributeDef const* attributeDef = AttributeDef::GetAttributeDef(key);
			char const* displayName = attributeDef ? attributeDef->m_displayInfo.m_displayName.ToCStr() : key.ToCStr();

			std::string const currentFormatted = AttributeUtils::FormatAttribute(key, currentValues.GetValue(key, 0.0));
			std::string const nextFormatted = AttributeUtils::FormatAttribute(key, nextValues.GetValue(key, 0.0));

			outStr += StringUtils::StringF("%s: %s -> %s\n", displayName, currentFormatted.c_str(), nextFormatted.c_str());
		}

		AppendOverrides(outStr, def.m_overrides);
		outStr += StringUtils::StringF("Level: %d/%d\n", m_level, def.m_maxLevel);
	}
	else
	{
		AppendAttributes(outStr, currentValues);
		AppendOverrides(outStr, def.m_overrides);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void MetaRunModifier::GetCurrentDescription(std::string& outStr) const
{
	if (!GetDef().m_description.empty())
	{
		outStr += GetDef().m_description + "\n";
		return;
	}
	AppendAttributes(outStr, GetValue());
	AppendOverrides(outStr, GetDef().m_overrides);
}



//----------------------------------------------------------------------------------------------------------------------
MetaRunModifierDef const& MetaRunModifier::GetDef() const
{
	return static_cast<MetaRunModifierDef const&>(m_def);
}