// Bradley Christensen - 2022-2026
#include "ToppingList.h"
#include "ToppingDef.h"
#include "Engine/Core/BinaryArchive.h"
#include "Engine/Core/StringUtils.h"



//----------------------------------------------------------------------------------------------------------------------
bool ToppingList::Add(ToppingDef const& toppingDef)
{
	if (m_count >= static_cast<int>(m_defs.size()) || Has(toppingDef.m_name))
	{
		return false;
	}

	// Move the ones that go above it up a place
	int insertIndex = m_count;
	while (insertIndex > 0)
	{
		ToppingDef const* defBelow = m_defs[insertIndex - 1];
		if (defBelow->m_zOrder < toppingDef.m_zOrder)
		{
			break;
		}
		m_defs[insertIndex] = defBelow;
		--insertIndex;
	}

	m_defs[insertIndex] = &toppingDef;
	++m_count;
	return true;
}



//----------------------------------------------------------------------------------------------------------------------
bool ToppingList::Has(Name const& toppingName) const
{
	for (int i = 0; i < m_count; ++i)
	{
		ToppingDef const* toppingDef = m_defs[i];
		if (toppingDef->m_name == toppingName)
		{
			return true;
		}
	}
	return false;
}



//----------------------------------------------------------------------------------------------------------------------
void ToppingList::Clear()
{
	m_count = 0;
	m_defs.fill(nullptr);
}



//----------------------------------------------------------------------------------------------------------------------
ToppingDef const* ToppingList::Get(int index) const
{
	if (index < 0 || index >= m_count)
	{
		return nullptr;
	}
	return m_defs[index];
}



//----------------------------------------------------------------------------------------------------------------------
void ToppingList::Serialize(BinaryArchive& archive)
{
	std::array<Name, StaticGameSettings::s_absoluteToppingLimit> toppingNames;
	toppingNames.fill(Name::Invalid);
	for (int i = 0; i < m_count; ++i)
	{
		ToppingDef const* toppingDef = m_defs[i];
		toppingNames[i] = toppingDef->m_name;
	}

	archive.Serialize(m_count, toppingNames);

	if (archive.IsWriting())
	{
		return;
	}

	int const numSaved = m_count;
	Clear();
	for (int i = 0; i < numSaved && i < static_cast<int>(toppingNames.size()); ++i)
	{
		ToppingDef const* toppingDef = ToppingDef::GetToppingDef(toppingNames[i]);
		if (!toppingDef)
		{
			archive.SetError(StringUtils::StringF("Topping def %s no longer exists", toppingNames[i].ToCStr()));
			return;
		}
		Add(*toppingDef);
	}
}
