// Bradley Christensen - 2022-2026
#pragma once
#include "StringUtils.h"
#include <shared_mutex>
#include <unordered_map>
#include <deque>



//----------------------------------------------------------------------------------------------------------------------
// THE Name Table
//
extern class NameTable* g_nameTable;



//----------------------------------------------------------------------------------------------------------------------
// NameTable
//
// String set, case insensitive.
//
class NameTable
{
public:

	NameTable();
	static NameTable& Get();

	void Shutdown();

	void AppendDebugString(std::string& out) const;

protected:

	mutable std::shared_mutex m_lookupTableMutex;
	// Keys are views of the strings in m_nameTable, so a lookup never has to build a std::string and each name is
	// stored once. That's safe because a deque never moves its existing elements on push_back, and both are cleared
	// together in Shutdown.
	std::unordered_map<std::string_view, size_t, StringUtils::CaseInsensitiveStringHash, StringUtils::CaseInsensitiveStringEquals> m_lookupTable;
	std::deque<std::string> m_nameTable;

	friend struct Name;
};