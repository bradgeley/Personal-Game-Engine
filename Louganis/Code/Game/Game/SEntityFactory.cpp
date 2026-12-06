// Bradley Christensen - 2022-2025
#include "SEntityFactory.h"
#include "Engine/ECS/SystemContext.h"
#include "EntityDef.h"
#include "CTransform.h"
#include "SCEntityFactory.h"
#include "Engine/Debug/DevConsoleUtils.h"
#include "Engine/Core/ErrorUtils.h"



//----------------------------------------------------------------------------------------------------------------------
void SEntityFactory::Startup()
{
    AddWriteAllDependencies();

    EntityDef::LoadFromXML();
}



//----------------------------------------------------------------------------------------------------------------------
void SEntityFactory::Run(SystemContext const& context) const
{
    SCEntityFactory& factory = context.GetSingleton<SCEntityFactory>();

    // Destroy first
    for (auto& entToDestroy : factory.m_entitiesToDestroy)
    {
        context.DestroyEntity(entToDestroy);
    }
    factory.m_entitiesToDestroy.clear();

    // Spawn second
    for (SpawnInfo& spawnInfo : factory.m_entitiesToSpawn)
    {
        EntityID id = CreateEntityFromDef(context, spawnInfo.m_def);
        if (id == EntityID::Invalid)
        {
            continue;
		}

        CTransform* transform = context.GetComponent<CTransform>(id);
        if (transform)
        {
            transform->m_pos = spawnInfo.m_spawnPos;
            transform->m_orientation = spawnInfo.m_spawnOrientation;
        }
    }
    factory.m_entitiesToSpawn.clear();
}



//----------------------------------------------------------------------------------------------------------------------
void SEntityFactory::Shutdown() const
{

}



//----------------------------------------------------------------------------------------------------------------------
EntityID SEntityFactory::CreateEntityFromDef(SystemContext const& context, EntityDef const* def)
{
    if (!context.HasFullECSAccess())
    {
        ERROR_AND_DIE("SEntityFactory::CreateEntityFromDef - SystemContext does not have full ECS access, cannot spawn entity.");
    }

	ASSERT_OR_DIE(def != nullptr, "Null entity definition passed to SEntityFactory::CreateEntityFromDef");

    EntityID id = context.CreateEntity();
    if (id == EntityID::Invalid)
    {
        DevConsoleUtils::LogError("Max entities (%i) reached, cannot spawn entity from definition: %s", MAX_ENTITIES, def->m_name.ToCStr());
        return EntityID::Invalid;
    }

    // Add components that exist in the def
    if (def->m_transform.has_value())           context.AddComponentUnsafe<CTransform>(id);
    if (def->m_time.has_value())                context.AddComponentUnsafe<CTime>(id);
    if (def->m_ai.has_value())                  context.AddComponentUnsafe<CAIController>(id);
	if (def->m_ability.has_value())             context.AddComponentUnsafe<CAbility>(id, *def->m_ability);
	if (def->m_animation.has_value())           context.AddComponentUnsafe<CAnimation>(id, *def->m_animation);
	if (def->m_collision.has_value())           context.AddComponentUnsafe<CCollision>(id, *def->m_collision);
	if (def->m_playerController.has_value())    context.AddComponentUnsafe<CPlayerController>(id, *def->m_playerController);
    if (def->m_movement.has_value())            context.AddComponentUnsafe<CMovement>(id, *def->m_movement);
    if (def->m_render.has_value())              context.AddComponentUnsafe<CRender>(id, *def->m_render);
	if (def->m_lifetime.has_value())            context.AddComponentUnsafe<CLifetime>(id, *def->m_lifetime);
	if (def->m_health.has_value())              context.AddComponentUnsafe<CHealth>(id, *def->m_health);
	if (def->m_death.has_value())               context.AddComponentUnsafe<CDeath>(id, *def->m_death);

    return id;
}



//----------------------------------------------------------------------------------------------------------------------
EntityID SEntityFactory::SpawnEntity(SystemContext const& context, SpawnInfo const& spawnInfo)
{
    if (!context.HasFullECSAccess())
    {
        ERROR_AND_DIE("SEntityFactory::SpawnEntity - SystemContext does not have full ECS access, cannot spawn entity.");
    }

    EntityID id = SEntityFactory::CreateEntityFromDef(context, spawnInfo.m_def);
    if (id == EntityID::Invalid)
    {
        return EntityID::Invalid;
    }

    if (CTransform* transform = context.GetComponentUnsafe<CTransform>(id))
    {
        transform->m_pos = spawnInfo.m_spawnPos;
        transform->m_orientation = spawnInfo.m_spawnOrientation;
    }

    if (CCollision* collision = context.GetComponentUnsafe<CCollision>(id))
    {
        collision->m_radius *= spawnInfo.m_spawnScale;
		collision->m_offset *= spawnInfo.m_spawnScale;
    }

    if (CRender* render = context.GetComponentUnsafe<CRender>(id))
    {
        render->m_renderRadius *= spawnInfo.m_spawnScale;
		render->m_tint = spawnInfo.m_spawnTint;
    }

    CLifetime* lifetime = context.GetComponentUnsafe<CLifetime>(id);
    if (!lifetime && spawnInfo.m_spawnLifetime >= 0.f)
    {
        lifetime = context.AddComponentUnsafe<CLifetime>(id);
    }

    if (lifetime)
    {
		lifetime->m_lifetime = spawnInfo.m_spawnLifetime;
        lifetime->m_lifetimeRemaining = spawnInfo.m_spawnLifetime;
	}

    return id;
}
