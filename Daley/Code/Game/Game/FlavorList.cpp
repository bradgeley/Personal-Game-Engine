// Bradley Christensen - 2022-2026
#include "FlavorList.h"
#include "FlavorDef.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/Core/StringUtils.h"



//----------------------------------------------------------------------------------------------------------------------
bool FlavorList::Add(FlavorDef const& flavorDef)
{
	if (m_count >= static_cast<int>(m_defs.size()) || Has(flavorDef.m_name))
	{
		return false;
	}

	m_defs[m_count] = &flavorDef;
	++m_count;
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
bool FlavorList::Has(Name const& flavorName) const
{
	for (int i = 0; i < m_count; ++i)
	{
		FlavorDef const* flavorDef = m_defs[i];
		if (flavorDef->m_name == flavorName)
		{
			return true;
		}
	}
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
void FlavorList::Clear()
{
	m_count = 0;
	m_defs.fill(nullptr);
}



//----------------------------------------------------------------------------------------------------------------------
FlavorDef const* FlavorList::Get(int index) const
{
	if (index < 0 || index >= m_count)
	{
		return nullptr;
	}
	return m_defs[index];
}



//----------------------------------------------------------------------------------------------------------------------
Rgba8 FlavorList::GetTint() const
{
	if (m_count == 0)
	{
		return Rgba8::White;
	}

	std::array<Rgba8, StaticGameSettings::s_absoluteSwirlLimit> flavorTints = {};
	for (int i = 0; i < m_count; ++i)
	{
		FlavorDef const* flavorDef = m_defs[i];
		flavorTints[i] = flavorDef->m_tint;
	}

	if (m_count == 1)
	{
		return flavorTints[0];
	}
	return Rgba8::Blend(flavorTints.data(), m_count);
}



//----------------------------------------------------------------------------------------------------------------------
void FlavorList::Serialize(BinaryArchive& archive)
{
	std::array<Name, StaticGameSettings::s_absoluteSwirlLimit> flavorNames;
	flavorNames.fill(Name::Invalid);
	for (int i = 0; i < m_count; ++i)
	{
		FlavorDef const* flavorDef = m_defs[i];
		flavorNames[i] = flavorDef->m_name;
	}

	archive.Serialize(m_count, flavorNames);

	if (archive.IsWriting())
	{
		return;
	}

	int const numSaved = m_count;
	Clear();
	for (int i = 0; i < numSaved && i < static_cast<int>(flavorNames.size()); ++i)
	{
		FlavorDef const* flavorDef = FlavorDef::GetFlavorDef(flavorNames[i]);
		if (!flavorDef)
		{
			archive.SetError(StringUtils::StringF("Flavor def %s no longer exists", flavorNames[i].ToCStr()));
			return;
		}
		Add(*flavorDef);
	}
}
