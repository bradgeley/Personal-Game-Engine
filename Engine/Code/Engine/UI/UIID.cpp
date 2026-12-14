// Bradley Christensen - 2022-2026
#include "UIID.h"



// FNV-1a hash
static constexpr uint32_t FNV_OFFSET = 2166136261u;
static constexpr uint32_t FNV_PRIME = 16777619u;



//----------------------------------------------------------------------------------------------------------------------
// Never returns 0, that's the invalid ID
//
static uint32_t AddIndexToHash(uint32_t hash, int index)
{
	uint32_t const unsignedIndex = static_cast<uint32_t>(index);
	for (int shift = 0; shift < 32; shift += 8)
	{
		hash = (hash ^ ((unsignedIndex >> shift) & 0xFF)) * FNV_PRIME;
	}
	return hash != 0 ? hash : 1;
}



//----------------------------------------------------------------------------------------------------------------------
UIID::UIID(char const* name, int index /*= 0*/) : m_hash(FNV_OFFSET)
{
	for (char const* character = name; *character != '\0'; ++character)
	{
		m_hash = (m_hash ^ static_cast<uint8_t>(*character)) * FNV_PRIME;
	}
	m_hash = AddIndexToHash(m_hash, index);
}



//----------------------------------------------------------------------------------------------------------------------
UIID UIID::GetChild(int index) const
{
	UIID child;
	child.m_hash = AddIndexToHash(m_hash, index);
	return child;
}



//----------------------------------------------------------------------------------------------------------------------
bool UIID::IsValid() const
{
	return m_hash != 0;
}



//----------------------------------------------------------------------------------------------------------------------
bool UIID::operator==(UIID const& other) const
{
	return m_hash == other.m_hash;
}



//----------------------------------------------------------------------------------------------------------------------
bool UIID::operator!=(UIID const& other) const
{
	return m_hash != other.m_hash;
}
