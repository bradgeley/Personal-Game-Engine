// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/Core/Name.h"
#include "Engine/Math/IntVec2.h"
#include "Engine/Math/Vec2.h"
#include "Engine/Renderer/Rgba8.h"
#include <array>
#include <cstdint>
#include <cstring>
#include <optional>
#include <string>
#include <type_traits>
#include <vector>

struct EntityID;



//----------------------------------------------------------------------------------------------------------------------
// Types whose bytes in memory are exactly what gets saved, so they can be copied as they are. Not bool: see SerializeValue.
//
template <typename T>
constexpr bool IsSavedAsIs = (std::is_arithmetic_v<T> && !std::is_same_v<T, bool>) || std::is_enum_v<T>
	|| std::is_same_v<T, Vec2> || std::is_same_v<T, IntVec2> || std::is_same_v<T, Rgba8>;

// How many bytes one takes up in the archive, or 0 if that depends on the value
template <typename T>
constexpr size_t FixedSavedSize = IsSavedAsIs<T> ? sizeof(T) : (std::is_same_v<T, Name> ? sizeof(uint32_t) : 0);

template <typename T, size_t Size>
constexpr size_t FixedSavedSize<std::array<T, Size>> = Size * FixedSavedSize<T>;

static_assert(sizeof(Vec2) == 2 * sizeof(float) && sizeof(IntVec2) == 2 * sizeof(int) && sizeof(Rgba8) == 4 * sizeof(uint8_t), "Padding would be saved.");



//----------------------------------------------------------------------------------------------------------------------
// Where a section landed in the archive's body, for error messages and for finding which section two archives differ in
//
struct BinaryArchiveSection
{
	std::string m_name;
	size_t m_begin = 0;
	size_t m_end = 0;
};



//----------------------------------------------------------------------------------------------------------------------
// BinaryArchive
//
// Writes values to a byte buffer, or reads them back, through the same function. A type describes its fields once:
//
// void Foo::Serialize(BinaryArchive& archive)
// {
//     archive.Serialize(m_bar, m_baz);
// }
//
// so what gets written and what gets read can't drift apart.
//
// - Names are stored as indices into a string table, since a Name's own index is different every time the game runs.
// - EntityID::Invalid is stored as a fixed value, since it depends on MAX_ENTITIES, which depends on the build config.
// - Nothing is padded, and the same values always give the same bytes.
//
// Reading past the end, or anything else going wrong, sets the error and leaves the remaining values alone. Reads after
// an error do nothing, so callers can read everything first and check HasError once at the end.
//
class BinaryArchive
{
public:

	BinaryArchive();												// For writing
	explicit BinaryArchive(std::vector<uint8_t> const& bytes);		// For reading, from what GetBytes returned

	bool IsWriting() const { return m_isWriting; }
	bool IsReading() const { return !m_isWriting; }

	void Clear(); // For writing. Starts over but keeps the memory, which is faster than a new archive if they're big.
	std::vector<uint8_t> GetBytes() const; // String table followed by everything that was serialized

	// Only the first error is kept, later ones are usually caused by it
	void SetError(std::string const& error);
	bool HasError() const { return !m_error.empty(); }
	std::string const& GetError() const { return m_error; }

	// Reading fails if the names don't match, or if the section isn't read to exactly its end
	void BeginSection(char const* name);
	void EndSection();
	std::vector<BinaryArchiveSection> const& GetSections() const { return m_sections; }
	std::vector<uint8_t> GetBody() const; // Everything that was serialized, without the string table

	// For rewriting an archive section by section, e.g. to upgrade an old save. The writer calls ShareNameTable first,
	// while it's still empty, so names in copied bytes still point at the right strings. Then for each section, either
	// CopySection, or BeginSection on both and read the old way and write the new way.
	bool IsAtEnd() const; // Reading only
	bool PeekSectionName(Name& out_name); // Reading only. The name of the next section, without moving past it. False at the end.
	void ShareNameTable(BinaryArchive const& reader); // Writing only
	void CopySection(BinaryArchive& reader); // Writing only. Copies the reader's next section as it is.

	template <typename... Types>
	void Serialize(Types&... values);

private:

	void SerializeBytes(void* data, size_t numBytes);
	void ReadBytes(void* data, size_t numBytes);
	void GrowBody(size_t numBytesNeeded);
	uint32_t GetNameTableIndex(Name const& name); // Adds it if it's new

	// These don't check that there's room
	template <typename T>
	void WriteFixedSizeValue(T const& value);
	template <typename T, size_t Size>
	void WriteFixedSizeValue(std::array<T, Size> const& value);

	void SerializeValue(bool& value);
	void SerializeValue(char& value)			{ SerializeBytes(&value, sizeof(value)); }
	void SerializeValue(uint8_t& value)			{ SerializeBytes(&value, sizeof(value)); }
	void SerializeValue(uint16_t& value)		{ SerializeBytes(&value, sizeof(value)); }
	void SerializeValue(int32_t& value)			{ SerializeBytes(&value, sizeof(value)); }
	void SerializeValue(uint32_t& value)		{ SerializeBytes(&value, sizeof(value)); }
	void SerializeValue(uint64_t& value)		{ SerializeBytes(&value, sizeof(value)); }
	void SerializeValue(float& value)			{ SerializeBytes(&value, sizeof(value)); }
	void SerializeValue(double& value)			{ SerializeBytes(&value, sizeof(value)); }
	void SerializeValue(std::string& value);
	void SerializeValue(Name& value);
	void SerializeValue(EntityID& value);
	void SerializeValue(Vec2& value);
	void SerializeValue(IntVec2& value);
	void SerializeValue(Rgba8& value);

	template <typename T>
	void SerializeValue(T& value); // Enums, and anything with a Serialize(BinaryArchive&) function

	template <typename T>
	void SerializeValue(std::optional<T>& value);

	template <typename T>
	void SerializeValue(std::vector<T>& value);

	template <typename T, size_t Size>
	void SerializeValue(std::array<T, Size>& value);

private:

	bool m_isWriting = true;
	std::string m_error;

	std::vector<uint8_t> m_body; // When writing, this has spare room past m_position, so most writes are only a copy
	size_t m_position = 0; // Where the next value is read from or written to

	std::vector<Name> m_names;
	std::vector<uint32_t> m_nameIndexToTableIndex; // Writing only. Indexed by Name::GetNameIndex.

	std::vector<BinaryArchiveSection> m_sections;
};



//----------------------------------------------------------------------------------------------------------------------
// In the header so it can be inlined: a save calls this hundreds of thousands of times, mostly for 4 bytes
//
inline void BinaryArchive::SerializeBytes(void* data, size_t numBytes)
{
	if (!m_isWriting)
	{
		ReadBytes(data, numBytes);
		return;
	}
	if (HasError() || numBytes == 0)
	{
		return;
	}

	if (numBytes > m_body.size() - m_position)
	{
		GrowBody(m_position + numBytes);
	}
	memcpy(m_body.data() + m_position, data, numBytes);
	m_position += numBytes;
}



//----------------------------------------------------------------------------------------------------------------------
template <typename... Types>
void BinaryArchive::Serialize(Types&... values)
{
	if constexpr (((FixedSavedSize<Types> > 0) && ...))
	{
		// Checks for room once for all of them. Most components are nothing but these.
		constexpr size_t numBytes = (FixedSavedSize<Types> + ...);
		if (m_isWriting && !HasError())
		{
			if (numBytes > m_body.size() - m_position)
			{
				GrowBody(m_position + numBytes);
			}
			(WriteFixedSizeValue(values), ...);
			return;
		}
	}
	(SerializeValue(values), ...);
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T>
void BinaryArchive::WriteFixedSizeValue(T const& value)
{
	if constexpr (std::is_same_v<T, Name>)
	{
		uint32_t tableIndex = GetNameTableIndex(value);
		memcpy(m_body.data() + m_position, &tableIndex, sizeof(tableIndex));
	}
	else
	{
		memcpy(m_body.data() + m_position, &value, sizeof(value));
	}
	m_position += FixedSavedSize<T>;
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, size_t Size>
void BinaryArchive::WriteFixedSizeValue(std::array<T, Size> const& value)
{
	for (T const& element : value)
	{
		WriteFixedSizeValue(element);
	}
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T>
void BinaryArchive::SerializeValue(T& value)
{
	if constexpr (std::is_enum_v<T>)
	{
		using UnderlyingType = std::underlying_type_t<T>;
		UnderlyingType underlyingValue = static_cast<UnderlyingType>(value);
		SerializeValue(underlyingValue);
		value = static_cast<T>(underlyingValue);
	}
	else
	{
		value.Serialize(*this);
	}
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T>
void BinaryArchive::SerializeValue(std::optional<T>& value)
{
	bool hasValue = value.has_value();
	SerializeValue(hasValue);
	if (HasError())
	{
		return;
	}

	if (!hasValue)
	{
		value.reset();
		return;
	}

	if (!value.has_value())
	{
		value.emplace();
	}
	SerializeValue(*value);
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T>
void BinaryArchive::SerializeValue(std::vector<T>& value)
{
	uint32_t count = static_cast<uint32_t>(value.size());
	SerializeValue(count);
	if (HasError())
	{
		return;
	}

	if (IsReading())
	{
		// Every element takes at least a byte, so a bigger count than that is corrupt and shouldn't be allocated
		if (count > m_body.size() - m_position)
		{
			SetError("Array is longer than the rest of the data");
			return;
		}
		value.clear();
		value.resize(count);
	}

	if constexpr (IsSavedAsIs<T>)
	{
		SerializeBytes(value.data(), value.size() * sizeof(T));
	}
	else
	{
		for (T& element : value)
		{
			SerializeValue(element);
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
template <typename T, size_t Size>
void BinaryArchive::SerializeValue(std::array<T, Size>& value)
{
	for (T& element : value)
	{
		SerializeValue(element);
	}
}
