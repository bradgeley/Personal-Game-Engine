// Bradley Christensen - 2022-2026
#include "ToppingDef.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"



//----------------------------------------------------------------------------------------------------------------------
static const char* s_toppingDefsFilePath = "Data/Definitions/ToppingDefs.xml";
std::vector<ToppingDef> ToppingDef::s_toppingDefs;



//----------------------------------------------------------------------------------------------------------------------
ToppingDef::ToppingDef(XmlElement const* toppingDefXmlElement)
{
	m_name = XmlUtils::ParseXmlAttribute(*toppingDefXmlElement, "name", m_name);
	m_ability = XmlUtils::ParseXmlAttribute(*toppingDefXmlElement, "ability", m_ability);

	if (XmlElement const* attributesElement = toppingDefXmlElement->FirstChildElement("Attributes"))
	{
		m_attributes = AbilityAttributes(attributesElement);
	}

	if (XmlElement const* flagsElement = toppingDefXmlElement->FirstChildElement("AbilityFlags"))
	{
		m_abilityFlags = AbilityFlags(flagsElement);
	}

	if (XmlElement const* displayDataElement = toppingDefXmlElement->FirstChildElement("DisplayData"))
	{
		m_displayName = XmlUtils::ParseXmlAttribute(*displayDataElement, "displayName", m_displayName);
		m_spriteSheetName = XmlUtils::ParseXmlAttribute(*displayDataElement, "spriteSheet", m_spriteSheetName);
		m_towerAnimName = XmlUtils::ParseXmlAttribute(*displayDataElement, "towerAnim", m_towerAnimName);
		m_projectileAnimName = XmlUtils::ParseXmlAttribute(*displayDataElement, "projectileAnim", m_projectileAnimName);
		m_desc = XmlUtils::ParseXmlAttribute(*displayDataElement, "desc", m_desc);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void ToppingDef::LoadFromXML()
{
	if (!s_toppingDefs.empty())
	{
		return;
	}

	XmlDocument toppingDefsDoc;
	toppingDefsDoc.LoadFile(s_toppingDefsFilePath);
	XmlElement const* rootElement = toppingDefsDoc.RootElement();
	ASSERT_OR_DIE(rootElement != nullptr, StringUtils::StringF("Failed to load ToppingDef XML file \"%s\"", s_toppingDefsFilePath));

	XmlElement const* toppingDefElement = rootElement->FirstChildElement();
	while (toppingDefElement)
	{
		ToppingDef toppingDef(toppingDefElement);
		toppingDef.m_zOrder = static_cast<int>(s_toppingDefs.size());
		s_toppingDefs.push_back(toppingDef);
		toppingDefElement = toppingDefElement->NextSiblingElement();
	}
}



//----------------------------------------------------------------------------------------------------------------------
void ToppingDef::Shutdown()
{
	s_toppingDefs.clear();
}



//----------------------------------------------------------------------------------------------------------------------
ToppingDef const* ToppingDef::GetToppingDef(Name name)
{
	for (ToppingDef const& toppingDef : s_toppingDefs)
	{
		if (toppingDef.m_name == name)
		{
			return &toppingDef;
		}
	}
	return nullptr;
}



//----------------------------------------------------------------------------------------------------------------------
std::vector<ToppingDef> const& ToppingDef::GetAllToppingDefs()
{
	return s_toppingDefs;
}
