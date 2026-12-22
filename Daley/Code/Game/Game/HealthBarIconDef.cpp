// Bradley Christensen - 2022-2026
#include "HealthBarIconDef.h"
#include "CHealth.h"
#include "CTime.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Core/XmlUtils.h"



//----------------------------------------------------------------------------------------------------------------------
static const char* s_iconDefsFilePath = "Data/Definitions/HealthBarIconDefs.xml";
std::array<HealthBarIconDef, s_healthBarIconCount> HealthBarIconDef::s_iconDefs;



//----------------------------------------------------------------------------------------------------------------------
void HealthBarIconDef::LoadFromXML()
{
	XmlDocument iconDefsDoc;
	iconDefsDoc.LoadFile(s_iconDefsFilePath);
	ASSERT_OR_DIE(iconDefsDoc.ErrorID() == tinyxml2::XML_SUCCESS, StringUtils::StringF("Failed to load HealthBarIconDefs XML file \"%s\". Error: %s", s_iconDefsFilePath, iconDefsDoc.ErrorName()));

	XmlElement const* iconElement = iconDefsDoc.RootElement()->FirstChildElement();
	while (iconElement)
	{
		Name const name = XmlUtils::ParseXmlAttribute(*iconElement, "name", Name::Invalid);
		uint32_t const iconBit = GetHealthBarIconBitForName(name);
		ASSERT_OR_DIE(iconBit != 0, StringUtils::StringF("HealthBarIconDefs - \"%s\" is not a health bar icon", name.ToCStr()));

		int iconIndex = 0;
		while ((iconBit >> iconIndex) != 1u)
		{
			++iconIndex;
		}

		HealthBarIconDef& iconDef = s_iconDefs[iconIndex];
		iconDef.m_displayName = XmlUtils::ParseXmlAttribute(*iconElement, "displayName", name.ToString());
		iconDef.m_desc = XmlUtils::ParseXmlAttribute(*iconElement, "desc", "");
		iconElement = iconElement->NextSiblingElement();
	}
}



//----------------------------------------------------------------------------------------------------------------------
void HealthBarIconDef::Shutdown()
{
	s_iconDefs = std::array<HealthBarIconDef, s_healthBarIconCount>();
}



//----------------------------------------------------------------------------------------------------------------------
HealthBarIconDef const& HealthBarIconDef::GetIconDef(int iconIndex)
{
	return s_iconDefs[iconIndex];
}



//----------------------------------------------------------------------------------------------------------------------
uint32_t GetHealthBarIconMask(CHealth const& health, CTime const& time)
{
	uint32_t iconMask = health.m_affixIconMask;
	if (health.GetIsProtected())
	{
		iconMask |= static_cast<uint32_t>(HealthBarIconBit::Protected);
	}
	if (time.IsHasted())
	{
		iconMask |= static_cast<uint32_t>(HealthBarIconBit::Hasted);
	}
	if (time.IsSlowed())
	{
		iconMask |= static_cast<uint32_t>(HealthBarIconBit::Slowed);
	}
	if (health.GetIsSuppressingBurn())
	{
		iconMask |= static_cast<uint32_t>(HealthBarIconBit::SuppressingBurn);
	}
	if (health.GetIsSuppressingPoison())
	{
		iconMask |= static_cast<uint32_t>(HealthBarIconBit::SuppressingPoison);
	}
	if (time.GetIsSlowImmuneThisFrame())
	{
		iconMask |= static_cast<uint32_t>(HealthBarIconBit::SlowImmune);
	}
	return iconMask;
}
