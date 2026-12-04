// Bradley Christensen - 2022-2026
#pragma once
#include <cstddef>
#include <cstdint>
#include <functional>
#include "Config.h"



//----------------------------------------------------------------------------------------------------------------------
constexpr int ENTITY_INDEX_BITS = 18;
constexpr int ENTITY_INDEX_LIMIT = (1 << ENTITY_INDEX_BITS) - 1;
constexpr int ENTITY_INDEX_MASK = ENTITY_INDEX_LIMIT;
constexpr int ENTITY_GENERATION_BITS = 32 - ENTITY_INDEX_BITS;
constexpr int ENTITY_GENERATION_LIMIT = (1 << ENTITY_GENERATION_BITS) - 1;
constexpr int ENTITY_GENERATION_MASK = ENTITY_GENERATION_LIMIT; // This mask is for truncating higher generation values, not for isolating the generation bits.
static_assert(MAX_ENTITIES <= ENTITY_INDEX_LIMIT, "MAX_ENTITIES is too high to fit in EntityID index bits.");
static_assert(ENTITY_INDEX_BITS >= 16 && ENTITY_INDEX_BITS <= 31, "ENTITY_INDEX_BITS must be between 16 and 31.");
static_assert(ENTITY_GENERATION_BITS <= 16 && ENTITY_GENERATION_BITS > 0, "ENTITY_GENERATION_BITS must be between 1 and 16.");



//----------------------------------------------------------------------------------------------------------------------
// EntityID
//
struct EntityID
{
public:

	EntityID() = default;
	explicit EntityID(uint32_t index) : m_generationAndId(index) {}
	explicit EntityID(uint32_t index, uint32_t generation) : m_generationAndId(generation << ENTITY_INDEX_BITS | (index & ENTITY_INDEX_MASK)) {};

	inline uint32_t GetIndex() const		{ return m_generationAndId & ENTITY_INDEX_MASK; }
	inline uint32_t GetGeneration() const	{ return m_generationAndId >> ENTITY_INDEX_BITS; }
	inline uint32_t GetRawData() const		{ return m_generationAndId; }

	bool operator==(EntityID const& other) const { return m_generationAndId == other.m_generationAndId; }
	bool operator!=(EntityID const& other) const { return m_generationAndId != other.m_generationAndId; }
	bool operator<(const EntityID& other) const { return m_generationAndId < other.m_generationAndId; }

public:

	static EntityID Singleton;
	static EntityID Invalid;

private:

	// Generation is the top ENTITY_GENERATION_BITS (14), index is the bottom ENTITY_INDEX_BITS (18)
	uint32_t m_generationAndId = MAX_ENTITIES;
};



//----------------------------------------------------------------------------------------------------------------------
namespace std
{
    template<>
    struct hash<EntityID>
    {
        size_t operator()(const EntityID& id) const noexcept
        {
			return std::hash<uint32_t>{}(id.GetRawData());
        }
    };
}
