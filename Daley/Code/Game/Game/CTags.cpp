// Bradley Christensen - 2022-2026
#include "CTags.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/Math/MathUtils.h"
#include "FlavorDef.h"
#include "Engine/Core/StringUtils.h"
#include "Engine/Core/XmlUtils.h"
#include "Engine/Debug/DevConsoleUtils.h"



//----------------------------------------------------------------------------------------------------------------------
CTags::CTags(void const* xmlElement)
{
	XmlElement const& elem = *reinterpret_cast<XmlElement const*>(xmlElement);

	XmlAttribute const* attribute = elem.FindAttribute("tags");
	if (attribute)
	{
		std::string csv = attribute->Value();
		Strings tags = StringUtils::SplitStringOnDelimiter(csv, ',');

		for (std::string& tag : tags)
		{
			AddTag(Name(tag));
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
bool CTags::AddTag(Name const& tag)
{
	if (HasTag(tag))
	{
		return true;
	}

	int emptyIndex = FindTag(Name::Invalid);
	if (emptyIndex == -1)
	{
		DevConsoleUtils::LogError("Cannot add tag '%s': no available slot for new tag", tag.ToCStr());
		return false;
	}

	m_tags[emptyIndex] = tag;
	m_tagCount++;
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
bool CTags::RemoveTag(Name const& tag)
{
	for (int i = 0; i < m_tagCount; ++i)
	{
		if (m_tags[i] == tag)
		{
			// Move the last tag into this slot, to maintain a contiguous array of tags, and clear the old last slot
			m_tags[i] = m_tags[m_tagCount - 1];
			m_tags[m_tagCount - 1] = Name::Invalid;

			m_tagCount--;
			return true;
		}
	}
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
bool CTags::HasTag(Name const& tag) const
{
	for (int i = 0; i < m_tagCount; ++i)
	{
		if (m_tags[i] == tag)
		{
			return true;
		}
	}
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
int CTags::FindTag(Name const& tag) const
{
	if (tag == Name::Invalid && m_tagCount < CTags::s_maxTags)
	{
		return m_tagCount;
	}

	for (int i = 0; i < m_tagCount; ++i)
	{
		if (m_tags[i] == tag)
		{
			return i;
		}
	}
	return -1;
}



//----------------------------------------------------------------------------------------------------------------------
int CTags::GetNumFlavorTags() const
{
	auto const& allFlavorDefs = FlavorDef::GetAllFlavorDefs();

	int result = 0;
	for (auto const& flavorDef : allFlavorDefs)
	{
		if (HasTag(flavorDef.m_name))
		{
			result++;
		}
	}
	return result;
}



//----------------------------------------------------------------------------------------------------------------------
std::array<FlavorDef const*, StaticGameSettings::s_absoluteSwirlLimit> CTags::GetFlavorDefs() const
{
	std::array<FlavorDef const*, StaticGameSettings::s_absoluteSwirlLimit> result;
	result.fill(nullptr);

	int resultIndex = 0;
	for (int i = 0; i < m_tagCount && resultIndex < static_cast<int>(result.size()); ++i)
	{
		FlavorDef const* flavorDef = FlavorDef::GetFlavorDef(m_tags[i]);
		if (flavorDef != nullptr)
		{
			result[resultIndex] = flavorDef;
			resultIndex++;
		}
	}

	return result;
}



//----------------------------------------------------------------------------------------------------------------------
Rgba8 CTags::GetFlavorTint() const
{
	auto const& ownerFlavors = GetFlavorDefs();
	if (ownerFlavors.empty())
	{
		return Rgba8::White;
	}

	int numFlavors = MathUtils::Min(GetNumFlavorTags(), StaticGameSettings::s_absoluteSwirlLimit); // flavorTints below holds s_absoluteSwirlLimit
	if (numFlavors == 0)
	{
		return Rgba8::White;
	}

	Rgba8 ownerColor = Rgba8::White;
	if (numFlavors > 1)
	{
		Rgba8 flavorTints[StaticGameSettings::s_absoluteSwirlLimit] = {};
		for (int flavorIndex = 0; flavorIndex < numFlavors; ++flavorIndex)
		{
			if (ownerFlavors[flavorIndex])
			{
				flavorTints[flavorIndex] = ownerFlavors[flavorIndex]->m_tint;
			}
		}

		ownerColor = Rgba8::Blend(flavorTints, numFlavors);
	}
	else
	{
		ownerColor = ownerFlavors[0]->m_tint;
	}

	return ownerColor;
}



//----------------------------------------------------------------------------------------------------------------------
void CTags::AppendDebugString(std::string& out) const
{
	bool hasTag = false;
	for (int i = 0; i < m_tagCount; ++i)
	{
		if (m_tags[i] != Name::Invalid)
		{
			if (!hasTag)
			{
				out += "Tags: ";
				hasTag = true;
			}
			out += m_tags[i].ToCStr();
			out += " ";
		}
	}
	if (hasTag)
	{
		out += "\n";
	}
}



//----------------------------------------------------------------------------------------------------------------------
void CTags::Serialize(BinaryArchive& archive)
{
    archive.Serialize(m_tagCount, m_tags);
}
