// Bradley Christensen - 2022-2026
#include "BinaryArchive.h"
#include "ErrorUtils.h"
#include "StringUtils.h"
#include "Engine/ECS/EntityID.h"
#include "Engine/Math/IntVec2.h"
#include "Engine/Math/Vec2.h"
#include "Engine/Renderer/Rgba8.h"
#include <algorithm>



//----------------------------------------------------------------------------------------------------------------------
static constexpr uint32_t s_invalidNameTableIndex = UINT32_MAX;
static constexpr uint32_t s_invalidEntityID = UINT32_MAX; // Index bits are all 1, which is above any MAX_ENTITIES, so no real entity has this
static_assert(MAX_ENTITIES < ENTITY_INDEX_LIMIT, "The saved invalid EntityID could be a real entity.");



//----------------------------------------------------------------------------------------------------------------------
static void AppendUInt32(std::vector<uint8_t>& out_bytes, uint32_t value)
{
	uint8_t const* valueBytes = reinterpret_cast<uint8_t const*>(&value);
	out_bytes.insert(out_bytes.end(), valueBytes, valueBytes + sizeof(value));
}



//----------------------------------------------------------------------------------------------------------------------
BinaryArchive::BinaryArchive() : m_isWriting(true)
{
}



//----------------------------------------------------------------------------------------------------------------------
// The string table is read using the body's own functions, then dropped so the body starts where it did when written
//
BinaryArchive::BinaryArchive(std::vector<uint8_t> const& bytes) : m_isWriting(false), m_body(bytes)
{
	std::vector<std::string> nameStrings;
	SerializeValue(nameStrings);
	if (HasError())
	{
		return;
	}

	m_names.reserve(nameStrings.size());
	for (std::string const& nameString : nameStrings)
	{
		m_names.push_back(Name(nameString));
	}

	m_body.erase(m_body.begin(), m_body.begin() + m_position);
	m_position = 0;
}



//----------------------------------------------------------------------------------------------------------------------
void BinaryArchive::Clear()
{
	ASSERT_OR_DIE(m_isWriting, "BinaryArchive::Clear - Only for writing");

	m_error.clear();
	m_position = 0;
	m_names.clear();
	m_nameIndexToTableIndex.clear();
	m_sections.clear();
}



//----------------------------------------------------------------------------------------------------------------------
std::vector<uint8_t> BinaryArchive::GetBody() const
{
	size_t numBytes = m_isWriting ? m_position : m_body.size();
	return std::vector<uint8_t>(m_body.begin(), m_body.begin() + numBytes);
}



//----------------------------------------------------------------------------------------------------------------------
std::vector<uint8_t> BinaryArchive::GetBytes() const
{
	std::vector<uint8_t> bytes;
	AppendUInt32(bytes, static_cast<uint32_t>(m_names.size()));
	for (Name const& name : m_names)
	{
		std::string const& nameString = name.ToString();
		AppendUInt32(bytes, static_cast<uint32_t>(nameString.size()));
		bytes.insert(bytes.end(), nameString.begin(), nameString.end());
	}
	bytes.insert(bytes.end(), m_body.begin(), m_body.begin() + m_position);
	return bytes;
}



//----------------------------------------------------------------------------------------------------------------------
void BinaryArchive::SetError(std::string const& error)
{
	if (HasError())
	{
		return;
	}

	m_error = error.empty() ? "Unknown error" : error;
	if (!m_sections.empty() && m_sections.back().m_end == 0)
	{
		m_error = StringUtils::StringF("%s: %s", m_sections.back().m_name.c_str(), m_error.c_str());
	}
}



//----------------------------------------------------------------------------------------------------------------------
// Sections don't nest. m_end stays 0 while a section is open.
//
void BinaryArchive::BeginSection(char const* name)
{
	ASSERT_OR_DIE(m_sections.empty() || m_sections.back().m_end != 0 || HasError(), "BinaryArchive::BeginSection - The previous section was never ended");

	Name sectionName = Name(name);
	SerializeValue(sectionName);
	if (HasError())
	{
		return;
	}
	if (sectionName != Name(name))
	{
		SetError(StringUtils::StringF("Expected section %s but found %s", name, sectionName.ToCStr()));
		return;
	}

	// Filled in by EndSection when writing
	uint32_t sectionSize = 0;
	SerializeValue(sectionSize);
	if (HasError())
	{
		return;
	}

	BinaryArchiveSection section;
	section.m_name = name;
	section.m_begin = m_position;
	m_sections.push_back(section);

	if (IsReading() && sectionSize > m_body.size() - m_position)
	{
		SetError("Section is longer than the rest of the data");
	}
}



//----------------------------------------------------------------------------------------------------------------------
void BinaryArchive::EndSection()
{
	if (HasError())
	{
		return;
	}
	ASSERT_OR_DIE(!m_sections.empty() && m_sections.back().m_end == 0, "BinaryArchive::EndSection - No section to end");

	BinaryArchiveSection& section = m_sections.back();
	uint8_t* savedSize = m_body.data() + section.m_begin - sizeof(uint32_t);
	if (m_isWriting)
	{
		uint32_t sectionSize = static_cast<uint32_t>(m_position - section.m_begin);
		memcpy(savedSize, &sectionSize, sizeof(sectionSize));
		section.m_end = m_position;
		return;
	}

	uint32_t sectionSize = 0;
	memcpy(&sectionSize, savedSize, sizeof(sectionSize));
	size_t numBytesRead = m_position - section.m_begin;
	if (numBytesRead != sectionSize)
	{
		SetError(StringUtils::StringF("Read %i bytes but %i were saved", static_cast<int>(numBytesRead), static_cast<int>(sectionSize)));
		return;
	}
	section.m_end = m_position;
}



//----------------------------------------------------------------------------------------------------------------------
bool BinaryArchive::IsAtEnd() const
{
	ASSERT_OR_DIE(IsReading(), "BinaryArchive::IsAtEnd - Only for reading");
	return m_position >= m_body.size();
}



//----------------------------------------------------------------------------------------------------------------------
bool BinaryArchive::PeekSectionName(Name& out_name)
{
	ASSERT_OR_DIE(IsReading(), "BinaryArchive::PeekSectionName - Only for reading");
	if (HasError() || IsAtEnd())
	{
		return false;
	}

	size_t const startPosition = m_position;
	SerializeValue(out_name);
	m_position = startPosition;
	return !HasError();
}



//----------------------------------------------------------------------------------------------------------------------
// Names that the writer adds later go after these, so the reader's table indices mean the same thing in both
//
void BinaryArchive::ShareNameTable(BinaryArchive const& reader)
{
	ASSERT_OR_DIE(IsWriting() && reader.IsReading(), "BinaryArchive::ShareNameTable - Call it on a writer, with a reader");
	ASSERT_OR_DIE(m_position == 0 && m_names.empty(), "BinaryArchive::ShareNameTable - Only before anything is written");

	for (Name const& name : reader.m_names)
	{
		uint32_t const tableIndex = static_cast<uint32_t>(m_names.size());
		m_names.push_back(name);
		if (!name.IsValid())
		{
			continue;
		}

		uint32_t const nameIndex = name.GetNameIndex();
		if (nameIndex >= m_nameIndexToTableIndex.size())
		{
			m_nameIndexToTableIndex.resize(nameIndex + 1, s_invalidNameTableIndex);
		}
		if (m_nameIndexToTableIndex[nameIndex] == s_invalidNameTableIndex)
		{
			m_nameIndexToTableIndex[nameIndex] = tableIndex;
		}
	}
}



//----------------------------------------------------------------------------------------------------------------------
void BinaryArchive::CopySection(BinaryArchive& reader)
{
	ASSERT_OR_DIE(IsWriting() && reader.IsReading(), "BinaryArchive::CopySection - Call it on a writer, with a reader");
	ASSERT_OR_DIE(m_names.size() >= reader.m_names.size(), "BinaryArchive::CopySection - Call ShareNameTable first");

	if (reader.HasError())
	{
		SetError(reader.GetError());
		return;
	}

	Name sectionName = Name::Invalid;
	if (!reader.PeekSectionName(sectionName))
	{
		SetError(reader.HasError() ? reader.GetError() : "No section left to copy");
		return;
	}

	reader.BeginSection(sectionName.ToCStr());
	if (reader.HasError())
	{
		SetError(reader.GetError());
		return;
	}

	uint32_t sectionSize = 0;
	memcpy(&sectionSize, reader.m_body.data() + reader.m_sections.back().m_begin - sizeof(uint32_t), sizeof(sectionSize));

	BeginSection(sectionName.ToCStr());
	SerializeBytes(reader.m_body.data() + reader.m_position, sectionSize);
	reader.m_position += sectionSize;
	reader.EndSection();
	EndSection();
}



//----------------------------------------------------------------------------------------------------------------------
void BinaryArchive::ReadBytes(void* data, size_t numBytes)
{
	if (HasError() || numBytes == 0)
	{
		return;
	}

	if (numBytes > m_body.size() - m_position)
	{
		SetError("Reached the end of the data too early");
		return;
	}
	memcpy(data, m_body.data() + m_position, numBytes);
	m_position += numBytes;
}



//----------------------------------------------------------------------------------------------------------------------
void BinaryArchive::GrowBody(size_t numBytesNeeded)
{
	constexpr size_t minBodySize = 64 * 1024;
	m_body.resize(std::max({ numBytesNeeded, m_body.size() * 2, minBodySize }));
}



//----------------------------------------------------------------------------------------------------------------------
// Never read straight into a bool: any byte other than 0 or 1 is undefined behavior
//
void BinaryArchive::SerializeValue(bool& value)
{
	uint8_t byte = value ? 1 : 0;
	SerializeValue(byte);
	value = (byte != 0);
}



//----------------------------------------------------------------------------------------------------------------------
void BinaryArchive::SerializeValue(std::string& value)
{
	uint32_t length = static_cast<uint32_t>(value.size());
	SerializeValue(length);
	if (HasError())
	{
		return;
	}

	if (IsReading())
	{
		if (length > m_body.size() - m_position)
		{
			SetError("String is longer than the rest of the data");
			return;
		}
		value.resize(length);
	}
	SerializeBytes(value.data(), length);
}



//----------------------------------------------------------------------------------------------------------------------
uint32_t BinaryArchive::GetNameTableIndex(Name const& name)
{
	if (!name.IsValid())
	{
		return s_invalidNameTableIndex;
	}

	uint32_t nameIndex = name.GetNameIndex();
	if (nameIndex >= m_nameIndexToTableIndex.size())
	{
		m_nameIndexToTableIndex.resize(nameIndex + 1, s_invalidNameTableIndex);
	}
	if (m_nameIndexToTableIndex[nameIndex] == s_invalidNameTableIndex)
	{
		m_nameIndexToTableIndex[nameIndex] = static_cast<uint32_t>(m_names.size());
		m_names.push_back(name);
	}
	return m_nameIndexToTableIndex[nameIndex];
}



//----------------------------------------------------------------------------------------------------------------------
void BinaryArchive::SerializeValue(Name& value)
{
	uint32_t tableIndex = m_isWriting ? GetNameTableIndex(value) : s_invalidNameTableIndex;

	SerializeValue(tableIndex);
	if (m_isWriting || HasError())
	{
		return;
	}

	if (tableIndex == s_invalidNameTableIndex)
	{
		value = Name::Invalid;
		return;
	}
	if (tableIndex >= m_names.size())
	{
		SetError("Name is missing from the string table");
		return;
	}
	value = m_names[tableIndex];
}



//----------------------------------------------------------------------------------------------------------------------
void BinaryArchive::SerializeValue(EntityID& value)
{
	uint32_t rawData = (value == EntityID::Invalid) ? s_invalidEntityID : value.GetRawData();
	SerializeValue(rawData);
	if (m_isWriting || HasError())
	{
		return;
	}
	value = (rawData == s_invalidEntityID) ? EntityID::Invalid : EntityID(rawData);
}



//----------------------------------------------------------------------------------------------------------------------
void BinaryArchive::SerializeValue(Vec2& value)
{
	Serialize(value.x, value.y);
}



//----------------------------------------------------------------------------------------------------------------------
void BinaryArchive::SerializeValue(IntVec2& value)
{
	Serialize(value.x, value.y);
}



//----------------------------------------------------------------------------------------------------------------------
void BinaryArchive::SerializeValue(Rgba8& value)
{
	Serialize(value.r, value.g, value.b, value.a);
}
