// Bradley Christensen - 2022-2026
#pragma once
#include <cstdint>
#include <memory>
#include <unordered_map>
#include <vector>
#include "Config.h"
#include "EntityID.h"
#include "GroupIter.h"
#include "Engine/DataStructures/BitArray.h"



struct Component;



//----------------------------------------------------------------------------------------------------------------------
// Base Storage - Abstract base class for all storage types
//
class BaseStorage 
{
public:

	virtual ~BaseStorage() = default;

	virtual void Destroy(int index)											= 0;
	virtual void Clear()													= 0;
};



//----------------------------------------------------------------------------------------------------------------------
template<typename CType>
class TypedBaseStorage : public BaseStorage
{
public:

	virtual ~TypedBaseStorage() override = default;

	virtual CType*			Get(GroupIter const& it)						= 0;
	virtual CType const*	Get(GroupIter const& it) const					= 0;
	virtual CType*			Get(EntityID entityID)							= 0;
	virtual CType const*	Get(EntityID entityID) const					= 0;
	virtual CType*			Get(int entityIndex)							= 0;
	virtual CType const*	Get(int entityIndex) const						= 0;
	virtual CType*			Add(int entityIndex)							= 0;
	virtual CType*			Add(int entityIndex, CType const& copy)			= 0;

	// Not virtual on purpose for performance reasons - this is the most called function in the ECS
	inline CType& operator [](int id) { return *Get(id); }
	inline CType const& operator [](int id) const { return *Get(id); }
	inline CType& operator [](EntityID id) { return *Get(id.GetIndex()); }
	inline CType const& operator [](EntityID id) const { return *Get(id.GetIndex()); }
	inline CType& operator [](GroupIter const& it) { return *Get(it.m_currentIndex); }
	inline CType const& operator [](GroupIter const& it) const { return *Get(it.m_currentIndex); }
};



//----------------------------------------------------------------------------------------------------------------------
// Array Storage - useful for widely used components
//
template<typename CType>
class ArrayStorage : public TypedBaseStorage<CType>
{
public:

	ArrayStorage() = default;
	ArrayStorage(const ArrayStorage&) = delete;
	ArrayStorage& operator=(const ArrayStorage&) = delete;
	virtual ~ArrayStorage() override = default;

	virtual CType*			Get(GroupIter const& it)						override
	{
		return &m_data[it.m_currentIndex];
	}

	virtual CType const*	Get(GroupIter const& it)						const override
	{
		return &m_data[it.m_currentIndex];
	}

	virtual CType*			Get(EntityID entityID)							override
	{
		return &m_data[entityID.GetIndex()];
	}

	virtual CType const*	Get(EntityID entityID)							const override
	{
		return &m_data[entityID.GetIndex()];
	}

	virtual CType*			Get(int entityIndex)							override
	{
		return &m_data[entityIndex];
	}

	virtual CType const*	Get(int entityIndex)							const override
	{
		return &m_data[entityIndex];
	}

	virtual CType*			Add(int entityIndex)							override
	{
		CType& slot = m_data[entityIndex];
		slot = CType();
		return &slot;
	}

	virtual CType*			Add(int entityIndex, CType const& copy)			override
	{
		CType& slot = m_data[entityIndex];
		slot = copy;
		return &slot;
	}

	// Reset to a default value rather than calling ~CType() directly: the array element stays alive, so an explicit
	// destructor call means the next Add assigns into a destroyed object, and the array's own destructor destroys it again.
	virtual void			Destroy(int entityIndex)						override
	{
		m_data[entityIndex] = CType();
	}

	virtual void			Clear()											override
	{
		for (CType& component : m_data)
		{
			component = CType();
		}
	}

	inline CType& operator [](int id) { return m_data[id]; }
	inline CType const& operator [](int id) const { return m_data[id]; }
	inline CType& operator [](EntityID id) { return m_data[id.GetIndex()]; }
	inline CType const& operator [](EntityID id) const { return m_data[id.GetIndex()]; }
	inline CType& operator [](GroupIter const& it) { return m_data[it.m_currentIndex]; }
	inline CType const& operator [](GroupIter const& it) const { return m_data[it.m_currentIndex]; }

public:

	CType m_data[MAX_ENTITIES];
};



//----------------------------------------------------------------------------------------------------------------------
// Map Storage - useful for sparsely used components
//
template<typename CType>
class MapStorage : public TypedBaseStorage<CType>
{
public:

	MapStorage() = default;
	MapStorage(const MapStorage&) = delete;
	MapStorage& operator=(const MapStorage&) = delete;
	virtual ~MapStorage() override = default;

	virtual CType*			Get(int entityIndex)							override
	{
		auto result = m_data.find(entityIndex);
		if (result != m_data.end())
		{
			return &(result->second);
		}
		return nullptr;
	}
	
	virtual CType const*	Get(int entityIndex)							const override
	{
		auto result = m_data.find(entityIndex);
		if (result != m_data.end())
		{
			return &(result->second);
		}
		return nullptr;
	}

	virtual CType*			Get(EntityID entityID)							override
	{
		auto result = m_data.find(entityID.GetIndex());
		if (result != m_data.end())
		{
			return &(result->second);
		}
		return nullptr;
	}

	virtual CType const*	Get(EntityID entityID)							const override
	{
		auto result = m_data.find(entityID.GetIndex());
		if (result != m_data.end())
		{
			return &(result->second);
		}
		return nullptr;
	}

	virtual CType*			Get(GroupIter const& it)						override
	{
		auto result = m_data.find(it.m_currentIndex);
		if (result != m_data.end())
		{
			return &(result->second);
		}
		return nullptr;
	}

	virtual CType const*	Get(GroupIter const& it)						const override
	{
		auto result = m_data.find(it.m_currentIndex);
		if (result != m_data.end())
		{
			return &(result->second);
		}
		return nullptr;
	}
	
	// insert_or_assign so Add always stores the new value (emplace silently keeps a stale existing entry), matching ArrayStorage
	virtual CType*			Add(int entityIndex)							override
	{
		return &m_data.insert_or_assign(entityIndex, CType()).first->second;
	}

	virtual CType*			Add(int entityIndex, CType const& copy)			override
	{
		return &m_data.insert_or_assign(entityIndex, copy).first->second;
	}
	
	virtual void			Destroy(int entityIndex)						override
	{
		auto result = m_data.find(entityIndex);
		if (result != m_data.end())
		{
			m_data.erase(result);
		}
	}
	
	virtual void			Clear()											override
	{
		m_data.clear();
	}

	inline CType& operator [](int id) { return m_data[id]; }
	inline CType const& operator [](int id) const { return m_data.at(id); }
	inline CType& operator [](EntityID id) { return m_data[id.GetIndex()]; }
	inline CType const& operator [](EntityID id) const { return m_data.at(id.GetIndex()); }
	inline CType& operator [](GroupIter const& it) { return m_data[it.m_currentIndex]; }
	inline CType const& operator [](GroupIter const& it) const { return m_data.at(it.m_currentIndex); }

public:
	
	std::unordered_map<int, CType> m_data;
};



//----------------------------------------------------------------------------------------------------------------------
// Pool Storage - useful for components that only some entities have but that are added and removed often (projectiles)
//
// Components live in fixed-size chunks that are never moved or freed, and destroyed slots are reused, so:
// - Add and Destroy stop allocating once the pool has grown to fit the most components alive at once
// - A component's address stays valid until it is destroyed, like ArrayStorage (a growing vector would move them)
// Memory is a slot index per entity (4 bytes x MAX_ENTITIES) plus one slot per component at peak, instead of one slot
// for every possible entity like ArrayStorage. Nothing walks the slots in order (the ECS iterates entity indices), so
// holes left by destroyed components don't matter.
//
// Same threading rules as MapStorage: only add or destroy from a system with write access to the component.
//
template<typename CType, uint32_t ChunkSize = 1024>
class PoolStorage : public TypedBaseStorage<CType>
{
public:

	static_assert(ChunkSize > 0 && (ChunkSize & (ChunkSize - 1)) == 0, "PoolStorage ChunkSize must be a power of two");
	static constexpr uint32_t INVALID_SLOT = UINT32_MAX;

	PoolStorage() : m_slotOfEntity(MAX_ENTITIES, INVALID_SLOT) {}
	PoolStorage(const PoolStorage&) = delete;
	PoolStorage& operator=(const PoolStorage&) = delete;
	virtual ~PoolStorage() override = default;

	virtual CType*			Get(int entityIndex)							override
	{
		uint32_t slot = m_slotOfEntity[entityIndex];
		return slot == INVALID_SLOT ? nullptr : &GetSlot(slot);
	}

	virtual CType const*	Get(int entityIndex)							const override
	{
		uint32_t slot = m_slotOfEntity[entityIndex];
		return slot == INVALID_SLOT ? nullptr : &GetSlot(slot);
	}

	virtual CType*			Get(EntityID entityID)							override { return Get((int) entityID.GetIndex()); }
	virtual CType const*	Get(EntityID entityID)							const override { return Get((int) entityID.GetIndex()); }
	virtual CType*			Get(GroupIter const& it)						override { return Get(it.m_currentIndex); }
	virtual CType const*	Get(GroupIter const& it)						const override { return Get(it.m_currentIndex); }

	virtual CType*			Add(int entityIndex)							override
	{
		return Add(entityIndex, CType());
	}

	// Overwrites the existing component if the entity already has one, matching ArrayStorage and MapStorage
	virtual CType*			Add(int entityIndex, CType const& copy)			override
	{
		uint32_t& slot = m_slotOfEntity[entityIndex];
		if (slot == INVALID_SLOT)
		{
			if (m_freeSlots.empty())
			{
				AddChunk();
			}
			slot = m_freeSlots.back();
			m_freeSlots.pop_back();
		}

		CType& component = GetSlot(slot);
		component = copy;
		return &component;
	}

	// Resets the slot to a default value (the chunk keeps the object alive) and frees it for the next Add
	virtual void			Destroy(int entityIndex)						override
	{
		uint32_t& slot = m_slotOfEntity[entityIndex];
		if (slot == INVALID_SLOT)
		{
			return;
		}

		GetSlot(slot) = CType();
		m_freeSlots.push_back(slot); // Never allocates: capacity was reserved for every slot in AddChunk
		slot = INVALID_SLOT;
	}

	// Keeps the chunks, so refilling after a Clear (e.g. a restart) doesn't allocate either
	virtual void			Clear()											override
	{
		for (uint32_t& slot : m_slotOfEntity)
		{
			if (slot != INVALID_SLOT)
			{
				GetSlot(slot) = CType();
				slot = INVALID_SLOT;
			}
		}

		m_freeSlots.clear();
		PushFreeSlots(0, GetCapacity());
	}

	uint32_t GetCapacity() const		{ return (uint32_t) m_chunks.size() * ChunkSize; }
	uint32_t GetNumComponents() const	{ return GetCapacity() - (uint32_t) m_freeSlots.size(); }

	// Not virtual and no null check, for iteration loops. The entity must have the component.
	inline CType& operator [](int id) { return GetSlot(m_slotOfEntity[id]); }
	inline CType const& operator [](int id) const { return GetSlot(m_slotOfEntity[id]); }
	inline CType& operator [](EntityID id) { return GetSlot(m_slotOfEntity[id.GetIndex()]); }
	inline CType const& operator [](EntityID id) const { return GetSlot(m_slotOfEntity[id.GetIndex()]); }
	inline CType& operator [](GroupIter const& it) { return GetSlot(m_slotOfEntity[it.m_currentIndex]); }
	inline CType const& operator [](GroupIter const& it) const { return GetSlot(m_slotOfEntity[it.m_currentIndex]); }

private:

	inline CType& GetSlot(uint32_t slot) { return m_chunks[slot / ChunkSize][slot % ChunkSize]; }
	inline CType const& GetSlot(uint32_t slot) const { return m_chunks[slot / ChunkSize][slot % ChunkSize]; }

	void AddChunk()
	{
		uint32_t firstNewSlot = GetCapacity();
		m_chunks.push_back(std::make_unique<CType[]>(ChunkSize));
		m_freeSlots.reserve(GetCapacity());
		PushFreeSlots(firstNewSlot, GetCapacity());
	}

	// Pushed highest first, so the lowest free slot is handed out first
	void PushFreeSlots(uint32_t beginSlot, uint32_t endSlot)
	{
		for (uint32_t slot = endSlot; slot > beginSlot; --slot)
		{
			m_freeSlots.push_back(slot - 1);
		}
	}

private:

	std::vector<uint32_t>					m_slotOfEntity;	// Entity index -> slot, or INVALID_SLOT
	std::vector<std::unique_ptr<CType[]>>	m_chunks;		// Never shrinks, and chunks never move
	std::vector<uint32_t>					m_freeSlots;	// Stack of unused slots
};



//----------------------------------------------------------------------------------------------------------------------
// Singleton Storage - useful for global data
//
template<typename CType>
class SingletonStorage : public TypedBaseStorage<CType>
{
public:

	SingletonStorage() = default;
	SingletonStorage(const SingletonStorage&) = delete;
	SingletonStorage& operator=(const SingletonStorage&) = delete;
	virtual ~SingletonStorage() override = default;

	virtual CType*			Get(int)								override
	{
		return &m_data;
	}
	
	virtual CType const*	Get(int)								const override
	{
		return &m_data;
	}

	virtual CType*			Get(EntityID)							override
	{
		return &m_data;
	}

	virtual CType const*	Get(EntityID)							const override
	{
		return &m_data;
	}

	virtual CType*			Get(GroupIter const&)					override
	{
		return &m_data;
	}

	virtual CType const*	Get(GroupIter const&)					const override
	{
		return &m_data;
	}
	
	virtual CType*			Add(int)								override
	{
		// not relevant to singleton
		return nullptr;
	}
	
	virtual CType*			Add(int, CType const&)					override
	{
		// not relevant to singleton
		return nullptr;
	}
	
	virtual void			Destroy(int)							override
	{
		// not relevant to singleton
	}
	
	virtual void			Clear()									override
	{
		// not relevant to singleton
	}
	
	inline CType& operator [](int) { return m_data; }
	inline CType const& operator [](int) const { return m_data; }
	inline CType& operator [](EntityID id) { return m_data; }
	inline CType const& operator [](EntityID id) const { return m_data; }
	inline CType& operator [](GroupIter const&) { return m_data; }
	inline CType const& operator [](GroupIter const&) const { return m_data; }

public:

	CType m_data;
};



//----------------------------------------------------------------------------------------------------------------------
// Tag Storage - useful for boolean flags/tags
//
template<typename CType>
class TagStorage : public TypedBaseStorage<CType>
{
public:

	TagStorage() : m_tags(false) {}
	TagStorage(const TagStorage&) = delete;
	TagStorage& operator=(const TagStorage&) = delete;
	virtual ~TagStorage() override = default;

	virtual CType*			Get(int entityIndex)					override
	{
		return (CType*) m_tags.Get(entityIndex);
	}
	
	virtual CType const*	Get(int entityIndex)					const override
	{
		return (CType const*) m_tags.Get(entityIndex);
	}

	virtual CType*			Get(EntityID entityID)					override
	{
		return (CType*) m_tags.Get(entityID.GetIndex());
	}

	virtual CType const*	Get(EntityID entityID)					const override
	{
		return (CType const*) m_tags.Get(entityID.GetIndex());
	}

	virtual CType*			Get(GroupIter const& it)				override
	{
		return (CType*) m_tags.Get(it.m_currentIndex);
	}

	virtual CType const*	Get(GroupIter const& it)				const override
	{
		return (CType const*) m_tags.Get(it.m_currentIndex);
	}
	
	virtual CType*			Add(int entityIndex)					override
	{
		m_tags.Set(entityIndex);
		return nullptr;
	}
	
	virtual CType*			Add(int entityIndex, CType const&)		override
	{
		m_tags.Set(entityIndex);
		return nullptr;
	}
	
	virtual void			Destroy(int entityIndex)						override
	{
		m_tags.Unset(entityIndex);
	}
	
	virtual void			Clear()									override
	{
		m_tags.SetAll(false);
	}

	inline bool operator[](int id) { return m_tags.Get(id); }
	inline bool operator[](int id) const { return m_tags.Get(id); }
	inline bool operator[](EntityID id) { return m_tags.Get(id.GetIndex()); }
	inline bool operator[](EntityID id) const { return m_tags.Get(id.GetIndex()); }
	inline bool operator[](GroupIter const& it) { return m_tags.Get(it.m_currentIndex); }
	inline bool operator[](GroupIter const& it) const { return m_tags.Get(it.m_currentIndex); }

public:
	
	BitArray<MAX_ENTITIES> m_tags;
};