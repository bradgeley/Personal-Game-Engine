// Bradley Christensen - 2022-2026
#include "SystemContext.h"
#include "AdminSystem.h"
#include "System.h"



//----------------------------------------------------------------------------------------------------------------------
SystemContext::SystemContext(System* system, float deltaSeconds /*= 0.f*/) : m_system(system), m_deltaSeconds(deltaSeconds)
{

}



//----------------------------------------------------------------------------------------------------------------------
bool SystemContext::IsComponentAccessValid(std::type_index componentType, bool isWriteAccess) const
{
	BitMask componentBit = g_ecs->GetComponentBit(componentType);
	return IsComponentAccessValid(componentBit, isWriteAccess);
}



//----------------------------------------------------------------------------------------------------------------------
bool SystemContext::IsComponentAccessValid(BitMask componentBitMask, bool isWriteAccess) const
{
	// Every bit in the mask must be covered, not just one of them (matters when checking several component types at once)
	BitMask writeDeps = m_system->GetWriteDependencies();
	if (isWriteAccess)
	{
		return (writeDeps & componentBitMask) == componentBitMask;
	}
	else
	{
		BitMask readOrWriteDeps = writeDeps | m_system->GetReadDependencies();
		return (readOrWriteDeps & componentBitMask) == componentBitMask;
	}
}



//----------------------------------------------------------------------------------------------------------------------
bool SystemContext::HasFullECSAccess() const
{
    return m_system->GetWriteDependencies() == ~(BitMask) 0;
}



//----------------------------------------------------------------------------------------------------------------------
AdminSystem& SystemContext::GetAdminSystem() const
{
	return *g_ecs;
}



//----------------------------------------------------------------------------------------------------------------------
float SystemContext::GetRealTimeDeltaSeconds() const
{
	return g_ecs->GetRealTimeDeltaSeconds();
}



//----------------------------------------------------------------------------------------------------------------------
float SystemContext::GetRealTimeSeconds() const
{
	return g_ecs->GetRealTimeSeconds();
}



//----------------------------------------------------------------------------------------------------------------------
float SystemContext::GetTimeStepFraction(SystemSubgraphID subgraphID) const
{
    std::vector<SystemSubgraph> const& subgraphs = g_ecs->GetSystemSubgraphs();
    ASSERT_OR_DIE(subgraphID < subgraphs.size(), "SystemContext::GetTimeStepFraction - No such subgraph.");
    return subgraphs[subgraphID].GetTimeStepFraction();
}



//----------------------------------------------------------------------------------------------------------------------
EntityID SystemContext::CreateEntity(int searchBeginEntityID /*= 0*/) const
{
	ASSERT_OR_DIE(HasFullECSAccess(), "SystemContext::CreateEntity - System does not have full ECS access, cannot create entity.");
	return g_ecs->CreateEntity(searchBeginEntityID);
}



//----------------------------------------------------------------------------------------------------------------------
bool SystemContext::DestroyEntity(EntityID entityID) const
{
    ASSERT_OR_DIE(HasFullECSAccess(), "SystemContext::DestroyEntity - System does not have full ECS access, cannot destroy entity.");
    return g_ecs->DestroyEntity(entityID);
}



//----------------------------------------------------------------------------------------------------------------------
void SystemContext::RemoveComponent(EntityID entityID, BitMask componentBit) const
{
    ASSERT_OR_DIE(HasFullECSAccess(), "SystemContext::RemoveComponent - System does not have full ECS access, cannot remove component.");
    g_ecs->RemoveComponent(entityID, componentBit);
}



//----------------------------------------------------------------------------------------------------------------------
int SystemContext::NumEntities() const
{
	return g_ecs->NumEntities();
}



//----------------------------------------------------------------------------------------------------------------------
bool SystemContext::IsValid(EntityID entityID) const
{
	return g_ecs->IsValid(entityID);
}



//----------------------------------------------------------------------------------------------------------------------
bool SystemContext::HasComponents(EntityID entityID, BitMask componentBitMask) const
{
	return g_ecs->HasComponents(entityID, componentBitMask);
}



//----------------------------------------------------------------------------------------------------------------------
bool SystemContext::HasComponentsUnsafe(int entityIndex, BitMask componentBitMask) const
{
	return g_ecs->HasComponentsUnsafe(entityIndex, componentBitMask);
}