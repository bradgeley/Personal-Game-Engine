// Bradley Christensen - 2022-2026
#include "SCollisionHash.h"
#include "CollisionChannel.h"
#include "CCollision.h"
#include "CEnemy.h"
#include "CMovement.h"
#include "CTransform.h"
#include "SCWorld.h"
#include "SCCollision.h"
#include "WorldSettings.h"
#include "Engine/Core/ErrorUtils.h"
#include "Engine/ECS/SystemContext.h"
#include <algorithm>
#include <unordered_set>
#include <thread>



//----------------------------------------------------------------------------------------------------------------------
void ValidateEnemyBuckets(SystemContext const& context);



//----------------------------------------------------------------------------------------------------------------------
void SCollisionHash::Startup()
{
    AddReadDependencies<CEnemy, CMovement, CTransform, SCWorld>();
	AddWriteDependencies<CCollision, SCCollision>();

    m_runWhilePaused = false;
    m_systemSplittingNumJobs = std::thread::hardware_concurrency() - 1;
}



//----------------------------------------------------------------------------------------------------------------------
void SCollisionHash::Run(SystemContext const& context) const
{
    // Read dependencies
    auto const& moveStorage = context.GetArrayStorageConst<CMovement>();
    auto const& transStorage = context.GetArrayStorageConst<CTransform>();
    SCWorld const& world = context.GetSingletonConst<SCWorld>();

    // Write Dependencies
    auto& collStorage = context.GetArrayStorage<CCollision>();

    BitMask movementBitMask = context.GetComponentBitMask<CMovement>();

    for (auto it = context.Iterate<CCollision, CTransform>(); it.IsValid(); ++it)
    {
        CCollision& collision = collStorage[it];
        if (!collision.IsCollisionEnabled())
        {
            continue;
        }

		bool hasBeenHashed = collision.m_spatialPartitionTileIndex != -1;
        if (hasBeenHashed && context.HasComponentsUnsafe(it.m_currentIndex, movementBitMask))
        {
            CMovement const& move = moveStorage[it];
            if (!move.GetMovedThisFrame())
            {
                // Early out for stationary things that have already been hashed
                continue;
            }
        }

        CTransform const& transform = transStorage[it];
        collision.m_spatialPartitionTileIndex = world.GetTileIndexAtWorldPos(transform.m_pos);
    }
}



//----------------------------------------------------------------------------------------------------------------------
void SCollisionHash::PostRun(SystemContext const& context) const
{
    BuildEnemyBuckets(context.GetAdminSystem());
}



//----------------------------------------------------------------------------------------------------------------------
// Which layer an enemy is in besides All. All means none.
//
static EnemyLayer GetRarityLayer(EnemyRarity rarity)
{
    switch (rarity)
    {
        case EnemyRarity::Boss:     return EnemyLayer::Boss;
        case EnemyRarity::Rare:     return EnemyLayer::Rare;
        case EnemyRarity::Magic:    return EnemyLayer::Magic;
        default:                    return EnemyLayer::All;
    }
}



//----------------------------------------------------------------------------------------------------------------------
// Fill tiles with no enemies with the next tile's index, so that our query algorithm works
// The query algorithm relies on the fact that m_bucketIndices[tileIndex] and m_bucketIndices[tileIndex+1] 
// will have a range of 0 if there are no enemies in the tile, so they need to match.
//
static void FillBucketIndices(EnemyLayerBuckets& buckets, ArrayStorage<CCollision> const& collStorage)
{
    int sortedIndex = 0;
    int const numEnemies = static_cast<int>(buckets.m_sortedEnemies.size());

    for (int tileIndex = 0; tileIndex < StaticWorldSettings::s_numTilesInWorld; ++tileIndex)
    {
        while (sortedIndex < numEnemies)
        {
            CCollision const& collision = collStorage[buckets.m_sortedEnemies[sortedIndex]];

            if (collision.m_spatialPartitionTileIndex >= tileIndex)
            {
                break;
            }

            ++sortedIndex;
        }

        buckets.m_bucketIndices[tileIndex] = sortedIndex;
    }
}



//----------------------------------------------------------------------------------------------------------------------
void SCollisionHash::BuildEnemyBuckets(AdminSystem& ecs)
{
    SCCollision& scCollision = ecs.GetSingleton<SCCollision>();

    // Read Dependencies
    auto const& collStorage = ecs.GetArrayStorage<CCollision>();
    auto const& enemyStorage = ecs.GetArrayStorage<CEnemy>();

    // Only the All layer reserves room for every entity, the rarity layers are small and grow as needed
    scCollision.GetLayer(EnemyLayer::All).m_sortedEnemies.reserve(MAX_ENTITIES);
    for (EnemyLayerBuckets& layer : scCollision.m_layers)
    {
        layer.m_sortedEnemies.clear();
        layer.m_bucketIndices.resize(StaticWorldSettings::s_numTilesInWorld);
    }

    // Create sorted entity list
    scCollision.m_activeEnemyBuckets.reserve(StaticWorldSettings::s_numTilesInWorld);
    scCollision.m_enemySortBuckets.resize(StaticWorldSettings::s_numTilesInWorld);

    auto& sortBuckets = scCollision.m_enemySortBuckets;
    auto& activeBuckets = scCollision.m_activeEnemyBuckets;
    EnemyLayerBuckets& allEnemies = scCollision.GetLayer(EnemyLayer::All);

    // Clear previous frame buckets
    for (int tileIndex : activeBuckets)
    {
        sortBuckets[tileIndex].clear();
    }
    scCollision.m_activeEnemyBuckets.clear();

    // Build buckets
    for (auto it = ecs.IterateAll<CEnemy, CCollision>(); it.IsValid(); ++it)
    {
        CCollision const& collision = collStorage[it];

        if (!collision.IsCollisionEnabled())
        {
            continue;
        }

        int tileIndex = collision.m_spatialPartitionTileIndex;

        if (tileIndex == -1)
        {
            continue;
        }

        auto& bucket = sortBuckets[tileIndex];
        if (bucket.empty())
        {
            activeBuckets.push_back(tileIndex);
        }

        bucket.push_back(it.GetEntityID());
    }

    std::sort(activeBuckets.begin(), activeBuckets.end());

    for (int tileIndex : activeBuckets)
    {
        auto& bucket = sortBuckets[tileIndex];

        if (bucket.empty())
        {
            continue;
        }

        allEnemies.m_sortedEnemies.insert(allEnemies.m_sortedEnemies.end(), bucket.begin(), bucket.end());
    }

    FillBucketIndices(allEnemies, collStorage);

    // The rarity layers are copied out of the All layer in order, so they're already sorted by tile
    for (EntityID entityID : allEnemies.m_sortedEnemies)
    {
        CEnemy const& enemy = enemyStorage[entityID];
        EnemyLayer layer = GetRarityLayer(enemy.m_rarity);
        if (layer == EnemyLayer::All)
        {
            continue;
        }
        EnemyLayerBuckets& rarityLayer = scCollision.GetLayer(layer);
        rarityLayer.m_sortedEnemies.push_back(entityID);
    }

    int const numLayers = static_cast<int>(EnemyLayer::Count);
    for (int layerIndex = static_cast<int>(EnemyLayer::All) + 1; layerIndex < numLayers; ++layerIndex)
    {
        EnemyLayerBuckets& rarityLayer = scCollision.m_layers[layerIndex];

        // Usually there are none of these, and queries check for an empty layer before using its bucket indices
        if (rarityLayer.m_sortedEnemies.empty())
        {
            continue;
        }
        FillBucketIndices(rarityLayer, collStorage);
    }
}



//----------------------------------------------------------------------------------------------------------------------
static void ValidateSortedEnemies(SystemContext const& context, EnemyLayer layer, std::vector<EntityID> const& sortedEnemies)
{
    auto const& collStorage = context.GetArrayStorageConst<CCollision>();

    // Track duplicates
    std::unordered_set<EntityID> seen;
    seen.reserve(sortedEnemies.size());

    int lastTile = -1;
    for (EntityID const id : sortedEnemies)
    {
        CCollision const& collision = collStorage[id];

        // Validate entity properties
        ASSERT_OR_DIE(collision.IsCollisionEnabled(), "Collision is not enabled for entity");
        CEnemy const* enemy = context.GetComponentConst<CEnemy>(id);
        ASSERT_OR_DIE(enemy != nullptr, "Entity is not an enemy");
        bool isInRightLayer = layer == EnemyLayer::All || GetRarityLayer(enemy->m_rarity) == layer;
        ASSERT_OR_DIE(isInRightLayer, "Entity is in the wrong rarity layer");

        int tile = collision.m_spatialPartitionTileIndex;

        ASSERT_OR_DIE(tile >= 0, "Tile index is negative");
        ASSERT_OR_DIE(tile < StaticWorldSettings::s_numTilesInWorld, "Tile index is out of range");

        // Validate sorting
        ASSERT_OR_DIE(tile >= lastTile, "Tiles are not sorted");
        lastTile = tile;

        // Validate duplicates
        auto [it, inserted] = seen.insert(id);
        ASSERT_OR_DIE(inserted, "Duplicate entity found");
    }
}



//----------------------------------------------------------------------------------------------------------------------
static void ValidateEnemyLayer(SystemContext const& context, EnemyLayer layer)
{
    auto const& scCollision = context.GetSingletonConst<SCCollision>();
    auto const& collStorage = context.GetArrayStorageConst<CCollision>();
    int numTiles = StaticWorldSettings::s_numTilesInWorld;

    EnemyLayerBuckets const& buckets = scCollision.GetLayer(layer);
    auto const& sortedEnemies = buckets.m_sortedEnemies;
    auto const& bucketIndices = buckets.m_bucketIndices;
    int const numEnemies = static_cast<int>(sortedEnemies.size());

    // An empty rarity layer's bucket indices aren't filled in, see EnemyLayerBuckets::m_bucketIndices
    if (layer != EnemyLayer::All && sortedEnemies.empty())
    {
        return;
    }

    ValidateSortedEnemies(context, layer, sortedEnemies);

    // Validate bucket indices
    for (int tile = 0; tile < numTiles; ++tile)
    {
        int index = bucketIndices[tile];

        ASSERT_OR_DIE(index >= 0, "Bucket index is negative");
        ASSERT_OR_DIE(index <= numEnemies, "Bucket index is out of range");

        if (index < numEnemies)
        {
            CCollision const& collision = collStorage[sortedEnemies[index]];

            // The first entity at this index belongs to this tile, or to a later one if this tile's bucket is empty
            ASSERT_OR_DIE(collision.m_spatialPartitionTileIndex >= tile, "First entity at this index belongs to an earlier tile");
        }
    }

    // Validate that bucket indices point to the first entity of each tile. They are sorted by tile, so that's wherever the
    // tile isn't the same as the previous entity's.
    int previousTile = -1;
    for (int i = 0; i < numEnemies; ++i)
    {
        int tile = collStorage[sortedEnemies[i]].m_spatialPartitionTileIndex;
        if (tile != previousTile)
        {
            ASSERT_OR_DIE(bucketIndices[tile] == i, "Bucket index does not point to the first entity of the tile");
        }
        previousTile = tile;
    }
}


//----------------------------------------------------------------------------------------------------------------------
void ValidateEnemyBuckets(SystemContext const& context)
{
    for (int layerIndex = 0; layerIndex < static_cast<int>(EnemyLayer::Count); ++layerIndex)
    {
        ValidateEnemyLayer(context, static_cast<EnemyLayer>(layerIndex));
    }
}
