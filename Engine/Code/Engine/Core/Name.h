// Bradley Christensen - 2022-2026
#pragma once
#include "Game/Framework/EngineBuildPreferences.h"
#include <string>
#include <string_view>
#include <cstdint>

#if defined(DEBUG_NAMES)
#include <atomic>
#endif



//----------------------------------------------------------------------------------------------------------------------
// Name
//
// Index into the name string array
//
struct Name
{
public:

	Name();
	Name(std::string_view string);
	Name(std::string const& string);	// These two forward to the string_view version. They exist so that implicit
	Name(const char* string);			// conversions like Name name = "Literal" still work (only one conversion is allowed).
	Name(Name const& other) = default;

	bool IsValid() const;
	uint32_t GetNameIndex() const;
	std::string const& ToString() const;
	const char* ToCStr() const;

	bool operator==(Name const& other) const;
	bool operator==(std::string_view other) const;
	bool operator==(std::string const& other) const;	// Without these, name == "Literal" would be ambiguous between
	bool operator==(const char* other) const;			// the string_view and Name overloads.
	bool operator!=(Name const& other) const;

protected:

	Name(uint32_t index);

public:

	static Name Invalid;
	static std::string const& GetInvalidNameString();
	static uint32_t GetInvalidNameIndex();

	#if defined(DEBUG_NAMES)
	static std::atomic<int> s_readLockCount;
	static std::atomic<int> s_writeLockCount;
	#endif

protected:

	uint32_t m_nameIndex = 0;
};



//----------------------------------------------------------------------------------------------------------------------
namespace std
{
	template <>
	struct hash<Name>
	{
		size_t operator()(Name const& name) const noexcept
		{
			return static_cast<size_t>(std::hash<uint32_t>()(name.GetNameIndex()));
		}
	};
}