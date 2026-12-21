// Bradley Christensen - 2022-2026
#include "AttributeSet.h"
#include "AttributeDef.h"
#include "EntityDebugContext.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Core/XmlUtils.h"
#include <algorithm>



//----------------------------------------------------------------------------------------------------------------------
AttributeSet::AttributeSet()
{

}



//----------------------------------------------------------------------------------------------------------------------
AttributeSet::AttributeSet(void const* xmlElement)
{
	XmlElement const& elem = *reinterpret_cast<XmlElement const*>(xmlElement);

	for (XmlAttribute const* xmlAttr = elem.FirstAttribute(); xmlAttr != nullptr; xmlAttr = xmlAttr->Next())
	{
		Name const attrName(xmlAttr->Name());

		AttributeDef const* def = AttributeDef::GetAttributeDef(attrName); // Validate that the attribute exists
		ASSERT_OR_DIE(def != nullptr, StringUtils::StringF("AttributeSet - unknown attribute \"%s\" in XML", xmlAttr->Name()).c_str());

		AddValue(attrName, xmlAttr->FloatValue());
	}
}



//----------------------------------------------------------------------------------------------------------------------
void AttributeSet::Clear()
{
	std::fill(m_keys.begin(), m_keys.end(), Name::Invalid);
	std::fill(m_values.begin(), m_values.end(), 0.f);
	m_count = 0;
}



//----------------------------------------------------------------------------------------------------------------------
void AttributeSet::AppendDebugString(EntityDebugContext& debugContext) const
{
	if (m_count == 0)
	{
		return;
	}

	debugContext.m_debugString += StringUtils::StringF("---Ability Attributes---\n");

	for (int i = 0; i < m_count; ++i)
	{
		if (AttributeDef const* def = AttributeDef::GetAttributeDef(m_keys[i]))
		{
			std::string formattedValue = FormatAttribute(m_keys[i], m_values[i]);
			std::string attributeString = StringUtils::StringF("%s: %s\n", def->m_displayInfo.m_displayName.ToCStr(), formattedValue.c_str());
			debugContext.m_debugString += attributeString;
			continue;
		}

		debugContext.m_debugString += StringUtils::StringF("Invalid attribute: %s (%f)\n", m_keys[i].ToCStr(), m_values[i]);
	}
}



//----------------------------------------------------------------------------------------------------------------------
void AttributeSet::operator+=(AttributeSet const& other)
{
	for (int i = 0; i < other.m_count; ++i)
	{
		AddValue(other.m_keys[i], other.m_values[i]);
	}
}



//----------------------------------------------------------------------------------------------------------------------
AttributeSet AttributeSet::operator+(AttributeSet const& other) const
{
	AttributeSet result = *this;
	result += other;
	return result;
}



//----------------------------------------------------------------------------------------------------------------------
AttributeSet AttributeSet::operator*(double value) const
{
	AttributeSet result = *this;
	for (int i = 0; i < result.m_count; ++i)
	{
		result.m_values[i] *= value;
	}
	return result;
}



//----------------------------------------------------------------------------------------------------------------------
// Up to 2 decimals, without trailing zeros, e.g. "100" or "7.5"
//
static std::string FormatDecimal(char const* format, double value)
{
	std::string text = StringUtils::StringF(format, value);
	text.erase(text.find_last_not_of('0') + 1);
	if (text.back() == '.')
	{
		text.pop_back();
	}
	return text;
}



//----------------------------------------------------------------------------------------------------------------------
std::string AttributeSet::FormatAttribute(Name attr, double value)
{
	AttributeDef const* def = AttributeDef::GetAttributeDef(attr);
	if (!def)
	{
		return StringUtils::StringF("Invalid attribute: %s (%f)", attr.ToCStr(), value);
	}

	switch (def->m_displayInfo.m_displayType)
	{
		case AttributeDisplayType::Integer:
			return StringUtils::StringF("%.0f", value);

		case AttributeDisplayType::IntegerSigned:
			return StringUtils::StringF("%+.0f", value);

		case AttributeDisplayType::Decimal:
			return FormatDecimal("%.2f", value);

		case AttributeDisplayType::DecimalSigned:
			return FormatDecimal("%+.2f", value);

		case AttributeDisplayType::Percent:
			return FormatDecimal("%.1f", value * 100.0) + "%"; // One decimal for small rates like 0.1% interest

		case AttributeDisplayType::PercentSigned:
			return FormatDecimal("%+.1f", value * 100.0) + "%";

		case AttributeDisplayType::Seconds:
			return StringUtils::StringF("%.1fs", value);

		default:
			return "Invalid display type";
	}
}



//----------------------------------------------------------------------------------------------------------------------
void AttributeSet::Error(const char* message, Name attribute) const
{
	std::string errorMessage = StringUtils::StringF("%s: %s", message, attribute.ToCStr());
	ERROR_AND_DIE(errorMessage.c_str());
}



//----------------------------------------------------------------------------------------------------------------------
void AttributeSet::Serialize(BinaryArchive& archive)
{
    archive.Serialize(m_count);
    if (m_count > s_maxAttributes)
    {
        archive.SetError(StringUtils::StringF("Attribute set has %i attributes, the max is %i", static_cast<int>(m_count), s_maxAttributes));
        m_count = 0;
        return;
    }

    for (int i = 0; i < m_count; ++i)
    {
        archive.Serialize(m_keys[i], m_values[i]);
    }
}
