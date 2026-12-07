// Bradley Christensen - 2022-2026
#include "NameTable.h"
#include "Name.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/StringUtils.h"
#include <shared_mutex>



//----------------------------------------------------------------------------------------------------------------------
// THE Name Table
//
NameTable* g_nameTable = nullptr;



//----------------------------------------------------------------------------------------------------------------------
NameTable::NameTable()
{
	std::string const& invalidName = m_nameTable.emplace_back(Name::GetInvalidNameString());
	m_lookupTable.emplace(invalidName, Name::GetInvalidNameIndex()); // Key views the stored copy
}



//----------------------------------------------------------------------------------------------------------------------
NameTable& NameTable::Get()
{
	static NameTable* s_instance = [] { g_nameTable = new NameTable(); return g_nameTable; }();
	(void) s_instance;
	GUARANTEE_OR_DIE(g_nameTable, "NameTable::Get() called after Shutdown?");
	return *g_nameTable;
}



//----------------------------------------------------------------------------------------------------------------------
void NameTable::Shutdown()
{
	NameTable* nameTable = nullptr;
	{
		std::unique_lock<std::shared_mutex> writeLock(m_lookupTableMutex);

		nameTable = g_nameTable;
		m_nameTable.clear();
		m_lookupTable.clear();
		g_nameTable = nullptr;
	}

	if (nameTable)
	{
		delete nameTable;
	}
}



//----------------------------------------------------------------------------------------------------------------------
void NameTable::AppendDebugString(std::string& out) const
{
	std::shared_lock<std::shared_mutex> readLock(m_lookupTableMutex);

	for (size_t i = 0; i < m_nameTable.size(); ++i)
	{
		out += StringUtils::StringF("%zu -> %s\n", i, m_nameTable[i].c_str());
	}
	out += StringUtils::StringF("Total Names: %zu\n", m_nameTable.size());
}
