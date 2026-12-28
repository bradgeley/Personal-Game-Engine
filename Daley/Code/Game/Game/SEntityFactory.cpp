// Bradley Christensen - 2022-2026
#include "SEntityFactory.h"
#include "EnemyAffixDef.h"
#include "EntityDef.h"
#include "CTransform.h"
#include "SCEntityFactory.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/Debug/DevConsoleUtils.h"
#include "Engine/ECS/SystemContext.h"
#include "Engine/Math/MathUtils.h"



//----------------------------------------------------------------------------------------------------------------------
void SEntityFactory::Startup()
{
    AddWriteAllDependencies();

    EntityDef::LoadFromXML();
}



//----------------------------------------------------------------------------------------------------------------------
void SEntityFactory::Shutdown() const
{
    EntityDef::Shutdown();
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
    for (SpawnInfo const& spawnInfo : factory.m_entitiesToSpawn)
    {
        EntityID id = SpawnEntity(context, spawnInfo);
        if (id == EntityID::Invalid)
        {
            continue;
		}
    }
    factory.m_entitiesToSpawn.clear();
}



//----------------------------------------------------------------------------------------------------------------------
EntityID SEntityFactory::CreateEntityFromDef(SystemContext const& context, EntityDef const* def)
{
    if (!context.HasFullECSAccess())
    {
        ERROR_AND_DIE("SEntityFactory::SpawnEntity - SystemContext does not have full ECS access, cannot spawn entity.");
    }

	ASSERT_OR_DIE(def != nullptr, "Null entity definition passed to SEntityFactory::CreateEntityFromDef");

    EntityID id = context.CreateEntity();
    if (id == EntityID::Invalid)
    {
        DevConsoleUtils::LogError("Max entities (%i) reached, cannot spawn entity from definition: %s", MAX_ENTITIES, def->m_name.ToCStr());
        return EntityID::Invalid;
    }

    // Add components that exist in the def
    if (def->m_ability.has_value())             context.AddComponentUnsafe<CAbility>(id, *def->m_ability);
    if (def->m_ai.has_value())                  context.AddComponentUnsafe<CAIController>(id, *def->m_ai);
    if (def->m_animation.has_value())           context.AddComponentUnsafe<CAnimation>(id, *def->m_animation);
    if (def->m_collision.has_value())           context.AddComponentUnsafe<CCollision>(id, *def->m_collision);
    if (def->m_puddle.has_value())              context.AddComponentUnsafe<CPuddle>(id, *def->m_puddle);
    if (def->m_death.has_value())               context.AddComponentUnsafe<CDeath>(id, *def->m_death);
    if (def->m_enemy.has_value())               context.AddComponentUnsafe<CEnemy>(id, *def->m_enemy);
    if (def->m_tower.has_value())               context.AddComponentUnsafe<CTower>(id, *def->m_tower);
    if (def->m_health.has_value())              context.AddComponentUnsafe<CHealth>(id, *def->m_health);
    if (def->m_lifetime.has_value())            context.AddComponentUnsafe<CLifetime>(id, *def->m_lifetime);
    if (def->m_movement.has_value())            context.AddComponentUnsafe<CMovement>(id, *def->m_movement);
    if (def->m_placeable.has_value())           context.AddComponentUnsafe<CPlaceable>(id, *def->m_placeable);
    if (def->m_proj.has_value())                context.AddComponentUnsafe<CProjectile>(id, *def->m_proj);
    if (def->m_render.has_value())              context.AddComponentUnsafe<CRender>(id, *def->m_render);
    if (def->m_tags.has_value())                context.AddComponentUnsafe<CTags>(id, *def->m_tags);
    if (def->m_time.has_value())                context.AddComponentUnsafe<CTime>(id, *def->m_time);
    if (def->m_transform.has_value())           context.AddComponentUnsafe<CTransform>(id, *def->m_transform);

    CEntityName* nameComponent = context.AddComponentUnsafe<CEntityName>(id);
    nameComponent->m_defName = def->m_name;

    // Magic and rare are rolled per spawn, see SpawnEntity
    if (def->IsBoss())
    {
        CEnemy* enemy = context.GetComponentUnsafe<CEnemy>(id);
        enemy->m_rarity = EnemyRarity::Boss;
    }

    return id;
}



//----------------------------------------------------------------------------------------------------------------------
// Returns how many it applied. That's less than m_numAffixes if there were no more the enemy could roll.
//
static int ApplyAffixes(SystemContext const& context, EntityID id, SpawnInfo const& spawnInfo)
{
    bool const isRare = spawnInfo.m_rarity == EnemyRarity::Rare;

    uint32_t appliedIconMask = 0;
    int numApplied = 0;
    for (int affixIndex = 0; affixIndex < spawnInfo.m_numAffixes; ++affixIndex)
    {
        bool const isForced = affixIndex == 0 && spawnInfo.m_forcedAffixName.IsValid();
        EnemyAffixDef const* affixDef = isForced ? EnemyAffixDef::GetAffixDef(spawnInfo.m_forcedAffixName) : EnemyAffixDef::GetRandom(spawnInfo.m_randomSeed, affixIndex, isRare, appliedIconMask);
        if (affixDef == nullptr)
        {
            break;
        }

        affixDef->ApplyToEntity(id, context);
        appliedIconMask |= affixDef->m_healthBarIconBit;
        ++numApplied;
    }
    return numApplied;
}



//----------------------------------------------------------------------------------------------------------------------
static float GetBaseResistForRarity(EnemyRarity rarity)
{
    switch (rarity)
    {
        case EnemyRarity::Magic:    return StaticGameSettings::s_magicEnemyBaseResist;
        case EnemyRarity::Rare:     return StaticGameSettings::s_rareEnemyBaseResist;
        case EnemyRarity::Boss:     return StaticGameSettings::s_bossEnemyBaseResist;
        default:                    return 0.f;
    }
}



//----------------------------------------------------------------------------------------------------------------------
// Call after the affixes are applied, since they add resistances too
//
static void AddBaseResistsAndClamp(CHealth& health, EnemyRarity rarity)
{
    float const baseResist = GetBaseResistForRarity(rarity);
    health.m_physicalResist = MathUtils::Min(health.m_physicalResist + baseResist, StaticGameSettings::s_maxEnemyResist);
    health.m_burnResist = MathUtils::Min(health.m_burnResist + baseResist, StaticGameSettings::s_maxEnemyResist);
    health.m_poisonResist = MathUtils::Min(health.m_poisonResist + baseResist, StaticGameSettings::s_maxEnemyResist);
}



//----------------------------------------------------------------------------------------------------------------------
// What a spawn changes on any entity, such as its place, size, color and health
//
static void ApplySpawnInfo(SystemContext const& context, EntityID id, SpawnInfo const& spawnInfo)
{
    if (CTransform* transform = context.GetComponentUnsafe<CTransform>(id))
    {
        transform->m_pos = spawnInfo.m_spawnPos;
        transform->m_orientation = spawnInfo.m_spawnOrientation;
    }

    if (spawnInfo.m_spawnScale != 1.f)
    {
        if (CCollision* collision = context.GetComponentUnsafe<CCollision>(id))
        {
            collision->m_radius *= spawnInfo.m_spawnScale;
        }
    }

    bool const hasBaseTintOverride = spawnInfo.m_baseTint.has_value();
    if (spawnInfo.m_spawnScale != 1.f || spawnInfo.m_outlineTint != Rgba8::TransparentWhite || hasBaseTintOverride)
    {
        if (CRender* render = context.GetComponentUnsafe<CRender>(id))
        {
            render->m_renderRadius *= spawnInfo.m_spawnScale;
            render->m_outlineTint = spawnInfo.m_outlineTint;
            render->m_baseOutlineTint = spawnInfo.m_outlineTint;
            if (hasBaseTintOverride)
            {
                render->m_baseTint = *spawnInfo.m_baseTint;
                render->m_tint = *spawnInfo.m_baseTint;
            }
        }
    }

    if (spawnInfo.m_spawnHealthMultiplier != 1.f)
    {
        if (CHealth* health = context.GetComponentUnsafe<CHealth>(id))
        {
            health->m_maxHealth *= spawnInfo.m_spawnHealthMultiplier;
            health->m_currentHealth *= spawnInfo.m_spawnHealthMultiplier;
        }
    }

    if (spawnInfo.m_spawnSpeedMultiplier != 1.f)
    {
        if (CMovement* movement = context.GetComponentUnsafe<CMovement>(id))
        {
            movement->m_movementSpeedMultiplier = spawnInfo.m_spawnSpeedMultiplier;
        }
    }

    if (spawnInfo.m_spawnExpMultiplier != 1.f)
    {
        if (CDeath* death = context.GetComponentUnsafe<CDeath>(id))
        {
            death->m_expReward *= spawnInfo.m_spawnExpMultiplier;
        }
    }
}



//----------------------------------------------------------------------------------------------------------------------
static void AddSpawnLifetime(SystemContext const& context, EntityID id, float lifetimeSeconds)
{
    CLifetime* lifetime = context.GetComponentUnsafe<CLifetime>(id);
    if (!lifetime)
    {
        lifetime = context.AddComponentUnsafe<CLifetime>(id);
    }

    lifetime->m_lifetime = lifetimeSeconds;
    lifetime->m_lifetimeRemaining = lifetimeSeconds;
}



//----------------------------------------------------------------------------------------------------------------------
static void AddSpawnTags(SystemContext const& context, EntityID id, SpawnInfo const& spawnInfo)
{
    CTags* tags = context.GetComponentUnsafe<CTags>(id);
    if (!tags)
    {
        tags = context.AddComponentUnsafe<CTags>(id);
    }

    for (int i = 0; i < spawnInfo.m_numSpawnTags; ++i)
    {
        Name tag = spawnInfo.m_spawnTags[i];
        if (tag == Name::Invalid)
        {
            break;
        }

        tags->AddTag(tag);
    }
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

    ApplySpawnInfo(context, id, spawnInfo);
    if (spawnInfo.m_spawnLifetime >= 0.f)
    {
        AddSpawnLifetime(context, id, spawnInfo.m_spawnLifetime);
    }
    if (spawnInfo.m_numSpawnTags > 0)
    {
        AddSpawnTags(context, id, spawnInfo);
    }

    CEnemy* enemy = context.GetComponentUnsafe<CEnemy>(id);
    if (enemy == nullptr)
    {
        return id;
    }

    // Bosses are never also magic or rare
    if (enemy->m_rarity != EnemyRarity::Boss)
    {
        enemy->m_rarity = spawnInfo.m_rarity;
    }
    enemy->m_leakDamageMultiplier = spawnInfo.m_leakDamageMultiplier;
    enemy->m_numAffixes = static_cast<uint8_t>(ApplyAffixes(context, id, spawnInfo));

    if (CHealth* health = context.GetComponentUnsafe<CHealth>(id))
    {
        AddBaseResistsAndClamp(*health, enemy->m_rarity);
    }

    return id;
}
