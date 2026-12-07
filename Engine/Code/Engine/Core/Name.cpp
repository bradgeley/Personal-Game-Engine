// Bradley Christensen - 2022-2026
#include "Name.h"
#include "NameTable.h"
#include <shared_mutex>


#if defined(DEBUG_NAMES)
std::atomic<int> Name::s_readLockCount = 0;
std::atomic<int> Name::s_writeLockCount = 0;
#endif

//----------------------------------------------------------------------------------------------------------------------
Name Name::Invalid = Name((uint32_t) 0);



//----------------------------------------------------------------------------------------------------------------------
Name::Name() : m_nameIndex(GetInvalidNameIndex())
{
}



//----------------------------------------------------------------------------------------------------------------------
Name::Name(std::string_view string)
{
	NameTable& nameTable = NameTable::Get();

    {
        // Fast path: any number of threads can read the name table at once if the names already exist
        std::shared_lock<std::shared_mutex> readLock(nameTable.m_lookupTableMutex);

        #if defined(DEBUG_NAMES)
        s_readLockCount++;
        #endif

        auto const it = nameTable.m_lookupTable.find(string);
        if (it != nameTable.m_lookupTable.end())
        {
            m_nameIndex = static_cast<uint32_t>(it->second);
            return;
        }
    }

	// Slow path: Name needs to be added to the name table
    std::unique_lock<std::shared_mutex> writeLock(nameTable.m_lookupTableMutex);

    #if defined(DEBUG_NAMES)
    s_writeLockCount++;
    #endif

    auto const it = nameTable.m_lookupTable.find(string); // Re-check: another thread may have inserted it
    if (it != nameTable.m_lookupTable.end())
    {
        m_nameIndex = static_cast<uint32_t>(it->second);
        return;
    }

    // The lookup key must view the stored copy, not the caller's string, which may not outlive this call
    m_nameIndex = static_cast<uint32_t>(nameTable.m_nameTable.size());
    std::string const& storedString = nameTable.m_nameTable.emplace_back(string);
    nameTable.m_lookupTable.emplace(storedString, m_nameIndex);
}



//----------------------------------------------------------------------------------------------------------------------
Name::Name(std::string const& string) : Name(std::string_view(string))
{
}



//----------------------------------------------------------------------------------------------------------------------
Name::Name(const char* string) : Name(std::string_view(string))
{
}



//----------------------------------------------------------------------------------------------------------------------
Name::Name(Name const& other) : m_nameIndex(other.m_nameIndex)
{

}



//----------------------------------------------------------------------------------------------------------------------
bool Name::IsValid() const
{
    return m_nameIndex != GetInvalidNameIndex();
}



//----------------------------------------------------------------------------------------------------------------------
uint32_t Name::GetNameIndex() const
{
    return m_nameIndex;
}



//----------------------------------------------------------------------------------------------------------------------
std::string const& Name::ToString() const
{
    if (IsValid())
    {
        std::shared_lock<std::shared_mutex> readLock(NameTable::Get().m_lookupTableMutex);
        std::string const& result = NameTable::Get().m_nameTable[m_nameIndex];
        return result;
    }
    return GetInvalidNameString();
}



//----------------------------------------------------------------------------------------------------------------------
const char* Name::ToCStr() const
{
    if (IsValid())
    {
        std::shared_lock<std::shared_mutex> readLock(NameTable::Get().m_lookupTableMutex);
        std::string const& result = NameTable::Get().m_nameTable[m_nameIndex];
        return result.c_str();
    }
    return GetInvalidNameString().c_str();
}



//----------------------------------------------------------------------------------------------------------------------
bool Name::operator==(Name const& other) const
{
    return m_nameIndex == other.m_nameIndex;
}



//----------------------------------------------------------------------------------------------------------------------
bool Name::operator==(std::string_view other) const
{
	return StringUtils::CaseInsensitiveStringEquals()(ToString(), other);
}



//----------------------------------------------------------------------------------------------------------------------
bool Name::operator==(std::string const& other) const
{
	return *this == std::string_view(other);
}



//----------------------------------------------------------------------------------------------------------------------
bool Name::operator==(const char* other) const
{
	return *this == std::string_view(other);
}



//----------------------------------------------------------------------------------------------------------------------
bool Name::operator!=(Name const& other) const
{
    return m_nameIndex != other.m_nameIndex;
}



//----------------------------------------------------------------------------------------------------------------------
Name::Name(uint32_t index) : m_nameIndex(index)
{
}



//----------------------------------------------------------------------------------------------------------------------
std::string const& Name::GetInvalidNameString()
{
    static std::string s_invalidNameString = "Invalid Name";
    return s_invalidNameString;
}



//----------------------------------------------------------------------------------------------------------------------
uint32_t Name::GetInvalidNameIndex()
{
    static uint32_t s_invalidNameIndex = 0;
    return s_invalidNameIndex;
}
