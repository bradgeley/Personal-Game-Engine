// Bradley Christensen - 2022-2026
#include "EnemyAffixDef.h"
#include "Ability.h"
#include "AbilityDef.h"
#include "CAbility.h"
#include "CHealth.h"
#include "CMovement.h"
#include "CommonNames.h"
#include "CTime.h"
#include "HealthBarShaderCPU.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Math/Noise.h"



//----------------------------------------------------------------------------------------------------------------------
static const char* s_affixDefsFilePath = "Data/Definitions/EnemyAffixDefs.xml";
std::vector<EnemyAffixDef*> EnemyAffixDef::s_affixDefs;



//----------------------------------------------------------------------------------------------------------------------
EnemyAffixDef::EnemyAffixDef(XmlElement const& affixElement)
{
	m_name = XmlUtils::ParseXmlAttribute(affixElement, "name", m_name);
	m_grantedAbilityName = XmlUtils::ParseXmlAttribute(affixElement, "ability", m_grantedAbilityName);
	m_weight = XmlUtils::ParseXmlAttribute(affixElement, "weight", m_weight);
	m_rare = XmlUtils::ParseXmlAttribute(affixElement, "rare", m_rare);
	m_healthBarIconBit = GetHealthBarIconBitForName(m_name);
	ASSERT_OR_DIE(m_healthBarIconBit != 0, StringUtils::StringF("Enemy affix \"%s\" needs a health bar icon with the same name", m_name.ToCStr()));

	if (XmlElement const* healthFlagsElement = affixElement.FirstChildElement("HealthFlags"))
	{
		m_healthFlags = 0;
		bool cannotBeProtected = XmlUtils::ParseXmlAttribute(*healthFlagsElement, "cannotBeProtected", false);
		if (cannotBeProtected)
		{
			m_healthFlags |= static_cast<uint8_t>(HealthFlags::CannotBeProtected);
		}
	}

	if (XmlElement const* attributeBonusesElement = affixElement.FirstChildElement("Attributes"))
	{
		m_attributes = AbilityAttributes(attributeBonusesElement);
	}
}



//----------------------------------------------------------------------------------------------------------------------
bool EnemyAffixDef::ApplyToEntity(EntityID id, SystemContext const& context) const
{
	float maxHealthMultiplier = m_attributes.GetValue(AttributeNames::MaxHealthMulti, 0.0f);
	float moveSpeedMultiplier = m_attributes.GetValue(AttributeNames::MoveSpeedMulti, 0.0f);
	float physResist = m_attributes.GetValue(AttributeNames::PhysicalResist, 0.0f);
	float burnResist = m_attributes.GetValue(AttributeNames::BurnResist, 0.0f);
	float poisonResist = m_attributes.GetValue(AttributeNames::PoisonResist, 0.0f);
	float slowResist = m_attributes.GetValue(AttributeNames::SlowResist, 0.0f);

	bool relevantToHealth = (m_healthFlags != 0 || m_healthBarIconBit != 0 || maxHealthMultiplier != 0.0f || physResist != 0.0f || burnResist != 0.0f || poisonResist != 0.0f);
	bool relevantToMovement = (moveSpeedMultiplier != 0.0f);
	bool relevantToTime = (slowResist != 0.0f);

	if (relevantToHealth)
	{
		CHealth* health = context.GetComponentUnsafe<CHealth>(id);
		if (health)
		{
			health->m_healthFlags |= m_healthFlags;
			health->m_affixIconMask |= m_healthBarIconBit;
			health->m_maxHealth *= (1.f + maxHealthMultiplier);
			health->m_currentHealth = health->m_maxHealth;
			health->m_physicalResist += physResist;
			health->m_burnResist += burnResist;
			health->m_poisonResist += poisonResist;
		}
	}

	if (relevantToMovement)
	{
		CMovement* movement = context.GetComponentUnsafe<CMovement>(id);
		if (movement)
		{
			movement->m_movementSpeedMultiplier *= (1.f + moveSpeedMultiplier);
		}
	}

	if (relevantToTime)
	{
		CTime* time = context.GetComponentUnsafe<CTime>(id);
		if (time)
		{
			time->m_slowResistance += slowResist;
		}
	}
	
	if (m_grantedAbilityName != Name::Invalid)
	{
		CAbility* abilityComponent = context.GetComponentUnsafe<CAbility>(id);
		if (!abilityComponent)
		{
			abilityComponent = context.AddComponentUnsafe<CAbility>(id);
		}
		ASSERT_OR_DIE(abilityComponent, StringUtils::StringF("EnemyAffixDef::ApplyToEntity - Entity %u does not have a CAbility component and could not be added.", id.GetIndex()));

		AbilityDef const* abilityDef = AbilityDef::GetAbilityDef(m_grantedAbilityName);
		ASSERT_OR_DIE(abilityDef, StringUtils::StringF("EnemyAffixDef::ApplyToEntity - affix \"%s\" grants ability \"%s\" but that ability does not exist.", m_name.ToCStr(), m_grantedAbilityName.ToCStr()));
		Ability* newAbility = abilityDef->MakeAbilityInstance();
		ASSERT_OR_DIE(newAbility, StringUtils::StringF("EnemyAffixDef::ApplyToEntity - affix \"%s\" grants ability \"%s\" but that ability failed to instantiate.", m_name.ToCStr(), m_grantedAbilityName.ToCStr()));
		newAbility->Initialize(context, id);
		abilityComponent->m_abilities.push_back(newAbility);
	}

	return true;
}



//----------------------------------------------------------------------------------------------------------------------
void EnemyAffixDef::LoadFromXML()
{
	if (s_affixDefs.empty())
	{
		XmlDocument affixDefinitionsDoc;
		affixDefinitionsDoc.LoadFile(s_affixDefsFilePath);
		ASSERT_OR_DIE(affixDefinitionsDoc.ErrorID() == tinyxml2::XML_SUCCESS, StringUtils::StringF("Failed to load AffixDefs XML file \"%s\". Error: %s", s_affixDefsFilePath, affixDefinitionsDoc.ErrorName()));

		XmlElement const* affixElement = affixDefinitionsDoc.RootElement()->FirstChildElement();
		while (affixElement)
		{
			EnemyAffixDef* affixDef = new EnemyAffixDef(*affixElement);
			s_affixDefs.push_back(affixDef);
			affixElement = affixElement->NextSiblingElement();
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void EnemyAffixDef::Shutdown()
{
	for (EnemyAffixDef* affixDef : s_affixDefs)
	{
		delete affixDef;
	}
	s_affixDefs.clear();
}



//----------------------------------------------------------------------------------------------------------------------
EnemyAffixDef const* EnemyAffixDef::GetAffixDef(Name name)
{
	for (EnemyAffixDef const* affixDef : s_affixDefs)
	{
		if (affixDef->m_name == name)
		{
			return affixDef;
		}
	}
	return nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
bool EnemyAffixDef::CanRoll(bool rare, uint32_t ignoredIconMask) const
{
	if (m_weight <= 0.f || (m_healthBarIconBit & ignoredIconMask) != 0)
	{
		return false;
	}
	return rare || !m_rare;
}



//----------------------------------------------------------------------------------------------------------------------
EnemyAffixDef const* EnemyAffixDef::GetRandom(int seed, int rollIndex, bool rare, uint32_t ignoredIconMask)
{
	float totalWeight = 0.f;
	for (EnemyAffixDef const* affixDef : s_affixDefs)
	{
		if (affixDef->CanRoll(rare, ignoredIconMask))
		{
			totalWeight += affixDef->m_weight;
		}
	}

	float const roll = Noise::GetNoiseZeroToOne1D(rollIndex, seed) * totalWeight;

	EnemyAffixDef const* lastRollable = nullptr;
	float runningWeight = 0.f;
	for (EnemyAffixDef const* affixDef : s_affixDefs)
	{
		if (!affixDef->CanRoll(rare, ignoredIconMask))
		{
			continue;
		}
		lastRollable = affixDef;
		runningWeight += affixDef->m_weight;
		if (roll < runningWeight)
		{
			return affixDef;
		}
	}

	return lastRollable; // The roll can be exactly the total weight. Null if nothing could be rolled
}