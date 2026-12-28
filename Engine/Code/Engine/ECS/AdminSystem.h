// Bradley Christensen - 2022-2026
#pragma once
#include "ComponentStorage.h"
#include "GroupIter.h"
#include "EntityID.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Core/Name.h"
#include "Engine/Multithreading/JobDependencies.h"
#include "SystemSubgraph.h"
#include <vector>
#include <unordered_map>
#include <typeindex>



class BinaryArchive;
class System;
class TaskSystem;
class SystemScheduler;
struct SystemContext;



//----------------------------------------------------------------------------------------------------------------------
// THE ecs
//
extern class AdminSystem* g_ecs;



//----------------------------------------------------------------------------------------------------------------------
struct AdminSystemConfig
{
	float	m_maxDeltaSeconds						= -1.f; // Anything <= 0 means no cap
	bool	m_enableMultithreading					= false;
	int		m_autoMultithreadingEntityThreshold		= 0;
	int		m_systemSplittingEntityThreshold		= 0;
};



//----------------------------------------------------------------------------------------------------------------------
class AdminSystem
{
	friend struct GroupIter;

public:

	AdminSystem();
	AdminSystem(AdminSystemConfig const& config);

//----------------------------------------------------------------------------------------------------------------------
// LIFECYCLE
//
public:

	void Startup();
	void Shutdown();
	
	void RunFrame(float deltaSeconds);
	void RunSystemSubgraph(SystemSubgraphID subgraphID, float deltaSeconds) const;

//----------------------------------------------------------------------------------------------------------------------
// REGISTERING COMPONENTS AND SYSTEMS (Register components/systems before calling AdminSystem::Startup())
//
public:

	void RegisterSystem(System* s, SystemSubgraphID subgraphID);

	template<typename T>
	void RegisterSystem(SystemSubgraphID subgraphID = 0);
	
	void SetSystemActive(Name systemName, bool isActive) const;
	SystemSubgraph& CreateOrGetSystemSubgraph(SystemSubgraphID subgraphID);

	template <typename CType>
	void RegisterResourceByType();
	
	template <typename CType>
	void RegisterComponentArray();
	
	template <typename CType>
	void RegisterComponentMap();

	template <typename CType>
	void RegisterComponentPool();

	template <typename CType>
	void RegisterTag();

	template <typename CType>
	void RegisterComponentSingleton();

	int GetNumRegisteredComponents() const; // Without singletons
	int GetNumRegisteredSingletons() const;

private:

	void RegisterComponentBit(std::type_index typeIndex);
	void RegisterSingletonBit(std::type_index typeIndex);

//----------------------------------------------------------------------------------------------------------------------
// CREATING/DESTROYING ENTITIES
//
public:

	EntityID CreateEntity(int searchBeginEntityID = 0);
	EntityID CreateEntityInPlace(int entityID);
	void DestroyAllEntities();
	bool DestroyEntity(EntityID entityID);

	// Saves or restores which entities exist and the generation of every slot, so every EntityID in the save means the same
	// thing after loading: live ones stay valid, and stale ones can't match an entity created later in the same slot.
	// Restoring destroys all existing entities first. Restored entities have no components, the caller adds them.
	//
	// Entities to leave out are saved as if they had just been destroyed. Only for writing.
	void SerializeEntities(BinaryArchive& archive, std::vector<EntityID> const& entitiesToLeaveOut = {});



//----------------------------------------------------------------------------------------------------------------------
// ADDING COMPONENTS
//
public:

	template <typename CType, typename...Args>
	CType* AddComponent(EntityID entityID, Args const& ...args);

	template <typename CType>
	CType* AddComponent(EntityID entityID, CType const& copy);

	template <typename CType, typename...Args>
	CType* AddComponentUnsafe(EntityID entityID, Args const& ...args);

	template <typename CType>
	CType* AddComponentUnsafe(EntityID entityID, CType const& copy);



//----------------------------------------------------------------------------------------------------------------------
// GETTING/TRACKING COMPONENTS
//
public:

	template<typename CType>
	bool HasComponent(EntityID entityID) const;

	template<typename CType>
	bool HasComponentUnsafe(EntityID entityIndex) const;

	template<typename CType>
	bool HasComponentUnsafe(int entityIndex) const;

	bool HasComponents(EntityID entityID, BitMask componentBitMask) const;
	bool HasComponentsUnsafe(int entityIndex, BitMask componentBitMask) const;

	bool IsValid(EntityID entityID) const;

	template <typename...CTypes>
	int Count() const;

	int NumEntities() const;



//----------------------------------------------------------------------------------------------------------------------
// GETTING COMPONENT STORAGE (use GetStorage/GetXXXStorage to pull RTTI out of system loops)
//
public:

	inline BitMask GetComponentBit(std::type_index type) const { return m_componentBitMasks.at(type); } // Singletons don't have one
	inline DependencyMask const& GetDependencyMask(std::type_index type) const { return m_dependencyMasks.at(type); } // Of a component or a singleton

	template <typename CType>
	CType* GetComponent(EntityID entityID) const;

	template <typename CType>
	CType* GetComponent(GroupIter const& it) const;

	// Only if you already know that the entity has the component, otherwise it's a crash
	template <typename CType>
	CType& GetComponentRef(EntityID entityID) const;

	template <typename CType>
	CType& GetComponentRef(GroupIter const& it) const;

	// Makes the component as if it was just added. The entity has to have it already, otherwise it's a crash
	template <typename CType, typename ...Args>
	void ReinitializeComponent(EntityID entityID, Args const& ...args) const;

	template <typename CType>
	CType* GetComponentUnsafe(EntityID entityID) const;

	template <typename CType>
	CType& GetSingleton() const;

	template <typename CType>
	TypedBaseStorage<CType>& GetStorage() const; // Any kind of storage. Slower to index than the ones below, since it's a virtual call.

	template <typename CType>
	ArrayStorage<CType>& GetArrayStorage() const;

	template <typename CType>
	MapStorage<CType>& GetMapStorage() const;

	template <typename CType>
	PoolStorage<CType>& GetPoolStorage() const;

	template <typename CType>
	TagStorage<CType>& GetTagStorage() const;

//----------------------------------------------------------------------------------------------------------------------
// REMOVING COMPONENTS
//
public:

	template <typename CType>
	void RemoveComponent(EntityID entityID);

	void RemoveComponent(EntityID entityID, BitMask componentBits);


//----------------------------------------------------------------------------------------------------------------------
// COMPONENT ITERATION
//
public:

	template <typename...CTypes>
	GroupIter IterateAll() const;

	template <typename...CTypes>
	GroupIter Iterate(SystemContext const& context) const;

	template <typename...CTypes>
	BitMask GetComponentBitMask() const;

	EntityID GetNextEntityWithGroup(BitMask groupMask, int startIndex, int endIndex) const;
	int GetNextEntityIndexWithGroup(BitMask groupMask, int startIndex, int endIndex) const;



//----------------------------------------------------------------------------------------------------------------------
// MISCELLANEOUS FUNCTIONS
//
public:

	System* GetSystemByName(Name name) const;
	System* GetSystemByGlobalPriority(int globalPriority) const;

	std::vector<SystemSubgraph> const& GetSystemSubgraphs() const;

	AdminSystemConfig const& GetConfig() const;
	bool IsMultithreadingActive() const;
	void SetMultithreadingActive(bool isActive);
	
	bool IsSystemSplittingActive() const;
	void SetSystemSplittingThreshold(int newThreshold);
	
	void SetAllMultithreadingSettings(bool multithreadingActive, int autoMultithreading, int systemSplitting);
	bool IsAutoMultithreadingActive() const;
	void SetAutoMultithreadingThreshold(int newThreshold);

	float GetRealTimeDeltaSeconds() const;
	float GetRealTimeSeconds() const;

private:

	void RecalculateGlobalPriorities();

//----------------------------------------------------------------------------------------------------------------------
// PRIVATE DATA
//
protected:

	AdminSystemConfig				m_config;

	std::vector<SystemSubgraph>		m_systemSubgraphs;
	SystemScheduler*				m_systemScheduler = nullptr;

	float m_runFrameTimeStamp = 0.f;
	float m_realTimeDeltaSeconds = 0.f;
	float m_realTimeSeconds = 0.f;

	BitArray<MAX_ENTITIES>			m_entities;
	BitMask							m_entityComposition[MAX_ENTITIES] = { 0 }; // Todo: if user needs more than 32 or 64 components, allow them to use a fixed size BitArray for entity composition, so the max component count would be uncapped
	uint16_t						m_entityGeneration[MAX_ENTITIES] = { 0 }; // Holds ENTITY_GENERATION_BITS (14) bits, masked on increment to match EntityID
	int								m_highWatermarkEntityID = 0; // highest entity ID ever allocated, speeds up system iteration by only searching up to this ID

	std::unordered_map<std::type_index, BaseStorage*>	m_componentStorage;
	std::unordered_map<BitMask, BaseStorage*>			m_componentStorageByBit; // Same storages keyed by component bit, for RemoveComponent(EntityID, BitMask). Not owning.
	std::unordered_map<std::type_index, BitMask>		m_componentBitMasks;
	std::unordered_map<std::type_index, DependencyMask>	m_dependencyMasks; // For both components and singletons, one bit each
	int													m_numSingletons = 0;
};



//----------------------------------------------------------------------------------------------------------------------
// TEMPLATE FUNCTION IMPLEMENTATIONS																				  //
//----------------------------------------------------------------------------------------------------------------------



//----------------------------------------------------------------------------------------------------------------------
template <typename T>
void AdminSystem::RegisterSystem(SystemSubgraphID subgraphID)
{
	System* s = new T();
	RegisterSystem(s, subgraphID);
}



//----------------------------------------------------------------------------------------------------------------------
template <typename CType>
void AdminSystem::RegisterResourceByType()
{
	static std::type_index typeIndex(typeid(CType));
	RegisterComponentBit(typeIndex);
}



//----------------------------------------------------------------------------------------------------------------------
template <typename CType>
void AdminSystem::RegisterComponentArray()
{
	static std::type_index typeIndex(typeid(CType));
	if (m_componentStorage.find(typeIndex) == m_componentStorage.end())
	{
		m_componentStorage.emplace(typeIndex, new ArrayStorage<CType>());
		RegisterComponentBit(typeIndex);
	}
}



//----------------------------------------------------------------------------------------------------------------------
template <typename CType>
void AdminSystem::RegisterComponentMap()
{
	static std::type_index typeIndex(typeid(CType));
	if (m_componentStorage.find(typeIndex) == m_componentStorage.end())
	{
		m_componentStorage.emplace(typeIndex, new MapStorage<CType>());
		RegisterComponentBit(typeIndex);
	}
}



//----------------------------------------------------------------------------------------------------------------------
template <typename CType>
void AdminSystem::RegisterComponentPool()
{
	static std::type_index typeIndex(typeid(CType));
	if (m_componentStorage.find(typeIndex) == m_componentStorage.end())
	{
		m_componentStorage.emplace(typeIndex, new PoolStorage<CType>());
		RegisterComponentBit(typeIndex);
	}
}



//----------------------------------------------------------------------------------------------------------------------
template <typename CType>
void AdminSystem::RegisterTag()
{
	static std::type_index typeIndex(typeid(CType));
	if (m_componentStorage.find(typeIndex) == m_componentStorage.end())
	{
		m_componentStorage.emplace(typeIndex, new TagStorage<CType>());
		RegisterComponentBit(typeIndex);
	}
}



//----------------------------------------------------------------------------------------------------------------------
template <typename CType>
void AdminSystem::RegisterComponentSingleton()
{
	static std::type_index typeIndex(typeid(CType));
	if (m_componentStorage.find(typeIndex) == m_componentStorage.end())
	{
		m_componentStorage.emplace(typeIndex, new SingletonStorage<CType>());
		RegisterSingletonBit(typeIndex);
	}
}



//----------------------------------------------------------------------------------------------------------------------
template <typename CType, typename...Args>
CType* AdminSystem::AddComponent(EntityID entityID, Args const& ...args)
{
	if (!IsValid(entityID))
	{
		return nullptr;
	}

	int entityIndex = entityID.GetIndex();
	static std::type_index typeIndex(typeid(CType));
	BitMask& componentBitMask = m_componentBitMasks.at(typeIndex);
	TypedBaseStorage<CType>* typedStorage = static_cast<TypedBaseStorage<CType>*>(m_componentStorage.at(typeIndex));

	if (HasComponentUnsafe<CType>(entityIndex))
	{
		return typedStorage->Get(entityIndex);
	}

	m_entityComposition[entityIndex] |= (componentBitMask);
	return typedStorage->Add(entityIndex, CType(args...));
}



//----------------------------------------------------------------------------------------------------------------------
template <typename CType>
CType* AdminSystem::AddComponent(EntityID entityID, CType const& copy)
{
	if (!IsValid(entityID))
	{
		return nullptr;
	}

	int entityIndex = entityID.GetIndex();
	static std::type_index typeIndex(typeid(CType));
	BitMask& componentBitMask = m_componentBitMasks.at(typeIndex);
	TypedBaseStorage<CType>* typedStorage = static_cast<TypedBaseStorage<CType>*>(m_componentStorage.at(typeIndex));

	if (HasComponentUnsafe<CType>(entityIndex))
	{
		return typedStorage->Get(entityIndex);
	}

	m_entityComposition[entityIndex] |= (componentBitMask);

	return typedStorage->Add(entityIndex, copy);
}



//----------------------------------------------------------------------------------------------------------------------
template<typename CType, typename ...Args>
inline CType* AdminSystem::AddComponentUnsafe(EntityID entityID, Args const & ...args)
{
	int entityIndex = entityID.GetIndex();
	static std::type_index typeIndex(typeid(CType));
	BitMask& componentBitMask = m_componentBitMasks.at(typeIndex);
	TypedBaseStorage<CType>* typedStorage = static_cast<TypedBaseStorage<CType>*>(m_componentStorage.at(typeIndex));

	if (HasComponentUnsafe<CType>(entityIndex))
	{
		return typedStorage->Get(entityIndex);
	}

	m_entityComposition[entityIndex] |= (componentBitMask);
	return typedStorage->Add(entityIndex, CType(args...));
}



//----------------------------------------------------------------------------------------------------------------------
template<typename CType>
inline CType* AdminSystem::AddComponentUnsafe(EntityID entityID, CType const& copy)
{
	int entityIndex = entityID.GetIndex();
	static std::type_index typeIndex(typeid(CType));
	BitMask& componentBitMask = m_componentBitMasks.at(typeIndex);
	TypedBaseStorage<CType>* typedStorage = static_cast<TypedBaseStorage<CType>*>(m_componentStorage.at(typeIndex));

	if (HasComponentUnsafe<CType>(entityIndex))
	{
		return typedStorage->Get(entityIndex);
	}

	m_entityComposition[entityIndex] |= (componentBitMask);

	return typedStorage->Add(entityIndex, copy);
}



//----------------------------------------------------------------------------------------------------------------------
// Slow (RTTI + work that can be pulled out of iterator loops).
// Use GetXXXStorage + operator[GroupIter] for maximum performance
//
template <typename CType>
CType* AdminSystem::GetComponent(EntityID entityID) const
{
	if (!IsValid(entityID))
	{
		return nullptr;
	}

	int entityIndex = entityID.GetIndex();
	if (!HasComponentUnsafe<CType>(entityIndex))
	{
		return nullptr;
	}

	static std::type_index typeIndex(typeid(CType));
	TypedBaseStorage<CType>* typedStorage = static_cast<TypedBaseStorage<CType>*>(m_componentStorage.at(typeIndex));
	return typedStorage->Get(entityIndex);
}



//----------------------------------------------------------------------------------------------------------------------
template<typename CType>
inline CType* AdminSystem::GetComponent(GroupIter const& it) const
{
	return GetComponent<CType>(it.GetEntityID());
}



//----------------------------------------------------------------------------------------------------------------------
template <typename CType>
CType& AdminSystem::GetComponentRef(EntityID entityID) const
{
	CType* component = GetComponent<CType>(entityID);
	ASSERT_OR_DIE(component != nullptr, "AdminSystem::GetComponentRef - The entity doesn't have this component.");
	return *component;
}



//----------------------------------------------------------------------------------------------------------------------
template <typename CType>
CType& AdminSystem::GetComponentRef(GroupIter const& it) const
{
	return GetComponentRef<CType>(it.GetEntityID());
}



//----------------------------------------------------------------------------------------------------------------------
template <typename CType, typename ...Args>
void AdminSystem::ReinitializeComponent(EntityID entityID, Args const& ...args) const
{
	CType& component = GetComponentRef<CType>(entityID);
	component = CType(args...);
}



//----------------------------------------------------------------------------------------------------------------------
template<typename CType>
inline CType* AdminSystem::GetComponentUnsafe(EntityID entityID) const
{
	int entityIndex = entityID.GetIndex();
	if (!HasComponentUnsafe<CType>(entityIndex))
	{
		return nullptr;
	}

	static std::type_index typeIndex(typeid(CType));
	TypedBaseStorage<CType>* typedStorage = static_cast<TypedBaseStorage<CType>*>(m_componentStorage.at(typeIndex));
	return typedStorage->Get(entityIndex);
}



//----------------------------------------------------------------------------------------------------------------------
template <typename CType>
CType& AdminSystem::GetSingleton() const
{
	static std::type_index typeIndex(typeid(CType));
	TypedBaseStorage<CType>* typedStorage = static_cast<TypedBaseStorage<CType>*>(m_componentStorage.at(typeIndex));
	return *typedStorage->Get(0);
}



//----------------------------------------------------------------------------------------------------------------------
template <typename CType>
TypedBaseStorage<CType>& AdminSystem::GetStorage() const
{
	static std::type_index typeIndex(typeid(CType));
	TypedBaseStorage<CType>* typedStorage = static_cast<TypedBaseStorage<CType>*>(m_componentStorage.at(typeIndex));
	return *typedStorage;
}



//----------------------------------------------------------------------------------------------------------------------
template <typename CType>
ArrayStorage<CType>& AdminSystem::GetArrayStorage() const
{
	static std::type_index typeIndex(typeid(CType));
	ArrayStorage<CType>* typedStorage = static_cast<ArrayStorage<CType>*>(m_componentStorage.at(typeIndex));
	return *typedStorage;
}



//----------------------------------------------------------------------------------------------------------------------
template <typename CType>
MapStorage<CType>& AdminSystem::GetMapStorage() const
{
	static std::type_index typeIndex(typeid(CType));
	MapStorage<CType>* typedStorage = static_cast<MapStorage<CType>*>(m_componentStorage.at(typeIndex));
	return *typedStorage;
}



//----------------------------------------------------------------------------------------------------------------------
template <typename CType>
PoolStorage<CType>& AdminSystem::GetPoolStorage() const
{
	static std::type_index typeIndex(typeid(CType));
	PoolStorage<CType>* typedStorage = static_cast<PoolStorage<CType>*>(m_componentStorage.at(typeIndex));
	return *typedStorage;
}



//----------------------------------------------------------------------------------------------------------------------
template <typename CType>
TagStorage<CType>& AdminSystem::GetTagStorage() const
{
	static std::type_index typeIndex(typeid(CType));
	TagStorage<CType>* typedStorage = static_cast<TagStorage<CType>*>(m_componentStorage.at(typeIndex));
	return *typedStorage;
}



//----------------------------------------------------------------------------------------------------------------------
template <typename CType>
void AdminSystem::RemoveComponent(EntityID entityID)
{
	if (!IsValid(entityID))
	{
		return;
	}
	static std::type_index typeIndex(typeid(CType));
	int entityIndex = entityID.GetIndex();
	BitMask& entityComp = m_entityComposition[entityIndex];
	BitMask& componentBitMask = m_componentBitMasks[typeIndex];
	entityComp &= (~componentBitMask);

	// Also clear the stored data, otherwise tags still read as set and map entries linger with stale values
	auto storageIt = m_componentStorage.find(typeIndex);
	if (storageIt != m_componentStorage.end())
	{
		storageIt->second->Destroy(entityIndex);
	}
}



//----------------------------------------------------------------------------------------------------------------------
template <typename...CTypes>
GroupIter AdminSystem::IterateAll() const
{
	GroupIter result;

	result.m_groupMask = GetComponentBitMask<CTypes...>();

	result.m_currentIndex = GetNextEntityIndexWithGroup(result.m_groupMask, 0, m_highWatermarkEntityID);

	if (m_highWatermarkEntityID < result.m_endIndex)
	{
		result.m_endIndex =	m_highWatermarkEntityID;
	}

	return result;
}



//----------------------------------------------------------------------------------------------------------------------
template <typename...CTypes>
GroupIter AdminSystem::Iterate(SystemContext const& context) const
{
	GroupIter result(context);

	if (m_highWatermarkEntityID < result.m_endIndex)
	{
		result.m_endIndex = m_highWatermarkEntityID;
	}

	result.m_groupMask = GetComponentBitMask<CTypes...>();

	result.m_currentIndex = GetNextEntityIndexWithGroup(result.m_groupMask, result.m_currentIndex, result.m_endIndex);
	return result;
}



//----------------------------------------------------------------------------------------------------------------------
template <typename...CTypes>
BitMask AdminSystem::GetComponentBitMask() const
{
	BitMask result = 0;

	// Binary fold expression expands to:
	// 
	// result |= m_componentBitMasks.at(type_index(typeid(CType1)))
	//        |= m_componentBitMasks.at(type_index(typeid(CType2))); 
	//        |= m_componentBitMasks.at(type_index(typeid(CType3)));

	(result |= ... |= m_componentBitMasks.at(std::type_index(typeid(CTypes))));
	return result;
}



//----------------------------------------------------------------------------------------------------------------------
template<typename CType>
inline bool AdminSystem::HasComponent(EntityID entityID) const
{
	if (!IsValid(entityID))
	{
		return false;
	}
	static std::type_index typeIndex(typeid(CType));
	BitMask bitMask = GetComponentBit(typeIndex);
	return HasComponents(entityID, bitMask);
}



//----------------------------------------------------------------------------------------------------------------------
template<typename CType>
inline bool AdminSystem::HasComponentUnsafe(EntityID entityID) const
{
	static std::type_index typeIndex(typeid(CType));
	BitMask bitMask = GetComponentBit(typeIndex);
	return HasComponentsUnsafe(entityID.GetIndex(), bitMask);
}



//----------------------------------------------------------------------------------------------------------------------
template<typename CType>
inline bool AdminSystem::HasComponentUnsafe(int entityIndex) const
{
	static std::type_index typeIndex(typeid(CType));
	BitMask bitMask = GetComponentBit(typeIndex);
	return HasComponentsUnsafe(entityIndex, bitMask);
}



//----------------------------------------------------------------------------------------------------------------------
template <typename...CTypes>
int AdminSystem::Count() const
{
	BitMask groupMask = GetComponentBitMask<CTypes...>();

	int result = 0;
	for (int i = 0; i <= m_highWatermarkEntityID; i++)
	{
		if (m_entities.Get(i))
		{
			BitMask const& entityComp = m_entityComposition[i];
			if ((entityComp & groupMask) == groupMask)
			{
				result++;
			}
		}
	}
	return result;
}
