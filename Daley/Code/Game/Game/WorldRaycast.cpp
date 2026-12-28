// Bradley Christensen - 2022-2026
#include "WorldRaycast.h"
#include "SCWorld.h"
#include "Engine/Math/GeometryUtils.h"
#include "Engine/Math/MathUtils.h"
#include "Engine/Renderer/Renderer.h"
#include "Engine/Renderer/VertexBuffer.h"
#include "Engine/Renderer/VertexUtils.h"
#include "Engine/Renderer/Vertex_PCU.h"
#include <cfloat>



//----------------------------------------------------------------------------------------------------------------------
Vec2 GetWalkableLocationNear(SCWorld const& world, Vec2 const& start, Vec2 const& direction, float distance)
{
    WorldRaycast raycast(start, direction, distance);
    raycast.m_allowedTiles = SCWorld::GetWalkableTileTagQuery();

    WorldRaycastResult const result = Raycast(world, raycast);
    if (result.m_immediateHit)
    {
        return start;
    }

    Vec2 location = result.m_hitLocation;
    if (result.m_blockingHit)
    {
        location += result.m_hitNormal * StaticWorldSettings::s_collisionEntityWallBuffer;
    }

    // Tiles outside the playable world exist, but nothing can be out there
    IntVec2 const tileCoords = SCWorld::GetTileCoordsAtWorldPos(location);
    if (!SCWorld::IsTileInPlayableWorld(tileCoords) || !world.DoesTileMatchTagQuery(tileCoords, raycast.m_allowedTiles))
    {
        return start;
    }
    return location;
}



//----------------------------------------------------------------------------------------------------------------------
static void SetRaycastHit(WorldRaycastResult& result, Vec2 const& hitNormal, float distance)
{
    result.m_blockingHit = true;
    result.m_hitNormal = hitNormal;
    result.m_hitLocation = result.m_raycast.m_start + result.m_raycast.m_direction * distance;
    result.m_distance = distance;
    result.m_t = distance / result.m_raycast.m_maxDistance;
}



//----------------------------------------------------------------------------------------------------------------------
WorldRaycastResult Raycast(SCWorld const& world, WorldRaycast const& raycast)
{
    WorldRaycastResult result;
    result.m_raycast = raycast;
    result.m_hitLocation = raycast.m_start;

    if (raycast.m_direction == Vec2::ZeroVector)
    {
        return result;
    }

    result.m_hitLocation = raycast.m_start + raycast.m_direction * raycast.m_maxDistance;

    IntVec2 currentWorldCoords = world.GetTileCoordsAtWorldPos(raycast.m_start);
    if (!world.m_tiles.IsValidCoords(currentWorldCoords))
    {
        return result;
    }

    if (!world.DoesTileMatchTagQuery(currentWorldCoords, raycast.m_allowedTiles))
    {
        // Somehow we got inside a block
        result.m_blockingHit = true;
        result.m_immediateHit = true;
        result.m_hitNormal = -raycast.m_direction;
        result.m_hitLocation = result.m_raycast.m_start;
        result.m_t = 0.f;
        result.m_distance = 0.f;
        return result;
    }

    AABB2 startTileBounds = world.GetTileBounds(currentWorldCoords);
    Vec2 tileMinsToRayStart = raycast.m_start - startTileBounds.mins;

    float stepX = MathUtils::Sign(raycast.m_direction.x);
    float stepY = MathUtils::Sign(raycast.m_direction.y);
    
    float toLeadingEdgeX = stepX < 0.f ? tileMinsToRayStart.x : StaticWorldSettings::s_tileWidth - tileMinsToRayStart.x;
    float toLeadingEdgeY = stepY < 0.f ? tileMinsToRayStart.y : StaticWorldSettings::s_tileWidth - tileMinsToRayStart.y;

    float rayLengthPerStepX = MathUtils::AbsF(1.f / raycast.m_direction.x);
    float rayLengthPerStepY = MathUtils::AbsF(1.f / raycast.m_direction.y);

    float totalRayLength = 0.f;
    float totalRayLengthX = rayLengthPerStepX * toLeadingEdgeX;
    float totalRayLengthY = rayLengthPerStepY * toLeadingEdgeY;

    while (totalRayLength < raycast.m_maxDistance)
    {
        // Step into the next tile, on whichever axis it's closer
        float nextRayLength = 0.f;
        Vec2 hitNormal;
        if (totalRayLengthX < totalRayLengthY)
        {
            currentWorldCoords = currentWorldCoords + IntVec2(static_cast<int>(stepX), 0);
            hitNormal = Vec2(-stepX, 0.f);
            nextRayLength = totalRayLengthX;
            totalRayLengthX += rayLengthPerStepX * StaticWorldSettings::s_tileWidth; // prepare for next iteration
        }
        else
        {
            currentWorldCoords = currentWorldCoords + IntVec2(0, static_cast<int>(stepY));
            hitNormal = Vec2(0.f, -stepY);
            nextRayLength = totalRayLengthY;
            totalRayLengthY += rayLengthPerStepY * StaticWorldSettings::s_tileWidth; // prepare for next iteration
        }

        if (!world.m_tiles.IsValidCoords(currentWorldCoords))
        {
            if (raycast.m_treatInvalidTilesAsSolid)
            {
                SetRaycastHit(result, hitNormal, totalRayLength);
            }
            return result; // Cannot continue, no-hit
        }

        if (nextRayLength > raycast.m_maxDistance)
        {
            return result;
        }

        totalRayLength = nextRayLength;

        if (!world.DoesTileMatchTagQuery(currentWorldCoords, raycast.m_allowedTiles))
        {
            SetRaycastHit(result, hitNormal, totalRayLength);
            return result;
        }
    }

    return result;
}



//----------------------------------------------------------------------------------------------------------------------
// Hits the closest corner of the tile, if the disc touches one before what it already hit
//
static void SweepDiscVsTileCorners(WorldDiscCast const& discCast, Vec2 const& discCastEndPoint, AABB2 const& tileBounds, WorldDiscCastResult& result)
{
    Vec2 const corners[4] = { tileBounds.mins, tileBounds.maxs, tileBounds.GetBottomRight(), tileBounds.GetTopLeft() };

    float smallestCornerT = FLT_MAX;
    int cornerHitIndex = -1;
    for (int cornerIndex = 0; cornerIndex < 4; ++cornerIndex)
    {
        float cornerT = 0.f;
        bool const didHit = GeometryUtils::SweepDiscVsPoint(discCast.m_start, discCastEndPoint, discCast.m_discRadius, corners[cornerIndex], cornerT);
        if (didHit && cornerT < smallestCornerT)
        {
            cornerHitIndex = cornerIndex;
            smallestCornerT = cornerT;
        }
    }

    if (smallestCornerT >= 0.f && smallestCornerT <= 1.f && smallestCornerT <= result.m_t)
    {
        // Corner hit
        result.m_blockingHit = true;
        result.m_t = smallestCornerT;
        result.m_distance = discCast.m_maxDistance * result.m_t;
        result.m_newDiscCenter = discCast.m_start + discCast.m_direction * result.m_distance;
        result.m_hitLocation = corners[cornerHitIndex];
        result.m_hitNormal = (result.m_newDiscCenter - result.m_hitLocation).GetNormalized();
    }
}



//----------------------------------------------------------------------------------------------------------------------
static void SweepDiscVsTile(WorldDiscCast const& discCast, Vec2 const& discCastEndPoint, AABB2 const& tileBounds, WorldDiscCastResult& result)
{
    // Line vs. expanded tile bounds for sweep test
    AABB2 expandedTileBounds = tileBounds.GetExpandedBy(discCast.m_discRadius);

    float tOfFirstIntersection;
    if (!GeometryUtils::GetFirstLineAABBIntersection(discCast.m_start, discCastEndPoint, expandedTileBounds, tOfFirstIntersection))
    {
        return;
    }

    Vec2 newDiscCenter = discCast.m_start + discCast.m_direction * discCast.m_maxDistance * tOfFirstIntersection;
    Vec2 nearestPoint = tileBounds.GetNearestPoint(newDiscCenter);
    float distSquared = nearestPoint.GetDistanceSquaredTo(newDiscCenter);

    float radiusSquared = discCast.m_discRadius * discCast.m_discRadius;
    if (distSquared > radiusSquared)
    {
        SweepDiscVsTileCorners(discCast, discCastEndPoint, tileBounds, result);
    }
    else if (tOfFirstIntersection <= result.m_t)
    {
        // Side wall hit
        result.m_blockingHit = true;
        result.m_t = tOfFirstIntersection;
        result.m_distance = discCast.m_maxDistance * result.m_t;
        result.m_newDiscCenter = newDiscCenter;
        result.m_hitLocation = tileBounds.GetNearestPoint(result.m_newDiscCenter);
        result.m_hitNormal = (result.m_newDiscCenter - result.m_hitLocation).GetNormalized();
    }
}



//----------------------------------------------------------------------------------------------------------------------
WorldDiscCastResult DiscCast(SCWorld const& world, WorldDiscCast const& discCast)
{
    WorldDiscCastResult result;
    result.m_discCast = discCast;
    result.m_hitLocation = discCast.m_start;
    Vec2 const discCastEndPoint = discCast.m_start + discCast.m_direction * discCast.m_maxDistance;
    result.m_newDiscCenter = discCastEndPoint;

    if (discCast.m_direction == Vec2::ZeroVector)
    {
        return result;
    }

    result.m_hitLocation = discCast.m_start + discCast.m_direction * discCast.m_maxDistance;

    // Check for initial hit
    float nearestDistSquared = FLT_MAX;
    world.ForEachPlayableTileOverlappingCapsule(discCast.m_start, discCast.m_start, discCast.m_discRadius, [&world, &discCast, &result, &nearestDistSquared](IntVec2 const& coords)
    {
        if (!world.DoesTileMatchTagQuery(coords, discCast.m_allowedTiles))
        {
            return true;
        }
        AABB2 tileBounds = world.GetTileBounds(coords);
        Vec2 nearestPoint = tileBounds.GetNearestPoint(discCast.m_start);
    
        float distSquared = nearestPoint.GetDistanceSquaredTo(discCast.m_start);
        if (distSquared < nearestDistSquared)
        {
            nearestDistSquared = distSquared;
    
            result.m_blockingHit = true;
            result.m_immediateHit = true;
            result.m_newDiscCenter = discCast.m_start;
            result.m_hitLocation = nearestPoint;
            result.m_hitNormal = (result.m_newDiscCenter - result.m_hitLocation).GetNormalized();
            result.m_t = 0.f;
            result.m_distance = 0.f;
        }
        return true;
    });

    // Sweep against all the tiles in the path
    world.ForEachPlayableTileOverlappingCapsule(discCast.m_start, discCastEndPoint, discCast.m_discRadius, [&world, &discCast, &result, &discCastEndPoint](IntVec2 const& coords)
    {
        if (world.DoesTileMatchTagQuery(coords, discCast.m_allowedTiles))
        {
            AABB2 tileBounds = world.GetTileBounds(coords);
            SweepDiscVsTile(discCast, discCastEndPoint, tileBounds, result);
        }
        return true;
    });

    return result;
}



//----------------------------------------------------------------------------------------------------------------------
void DebugDrawRaycast(WorldRaycastResult const& result, Renderer& renderer)
{
    VertexBufferID id = renderer.MakeVertexBuffer<Vertex_PCU>();
    VertexBuffer& vbo = *renderer.GetVertexBuffer(id);

    VertexUtils::AddVertsForDisc2D(vbo, result.m_raycast.m_start, 0.1f, 16, Rgba8::Yellow);
    VertexUtils::AddVertsForDisc2D(vbo, result.m_hitLocation, 0.1f, 16, Rgba8::Yellow);

    if (result.m_immediateHit)
    {
        VertexUtils::AddVertsForArrow2D(vbo, result.m_raycast.m_start, result.m_hitLocation, 0.05f, Rgba8::Gray);
        VertexUtils::AddVertsForArrow2D(vbo, result.m_raycast.m_start, result.m_raycast.m_start + result.m_hitNormal, 0.05f, Rgba8::Orange);
    }
    else if (result.m_blockingHit)
    {
        VertexUtils::AddVertsForArrow2D(vbo, result.m_raycast.m_start, result.m_hitLocation, 0.05f, Rgba8::Red);
        VertexUtils::AddVertsForArrow2D(vbo, result.m_hitLocation, result.m_hitLocation + result.m_hitNormal, 0.05f, Rgba8::Red);
    }
    else
    {
        VertexUtils::AddVertsForArrow2D(vbo, result.m_raycast.m_start, result.m_hitLocation, 0.05f, Rgba8::Yellow);
    }

    renderer.BindTexture();
    renderer.BindShader();
    renderer.DrawVertexBuffer(vbo);

    renderer.ReleaseVertexBuffer(id);
}



//----------------------------------------------------------------------------------------------------------------------
void AddVertsForRaycast(VertexBuffer& vbo, WorldRaycastResult const& result, float scaleMultiplier /*= 1.f*/)
{
    static int const numTrianglesPerDisc = 16;
    static float const pointRadius = 0.1f;
    static float const arrowThickness = 0.05f;

    VertexUtils::AddVertsForDisc2D(vbo, result.m_raycast.m_start, pointRadius * scaleMultiplier, numTrianglesPerDisc, Rgba8::Yellow);
    VertexUtils::AddVertsForDisc2D(vbo, result.m_hitLocation, pointRadius * scaleMultiplier, numTrianglesPerDisc, Rgba8::Yellow);

    if (result.m_immediateHit)
    {
        VertexUtils::AddVertsForArrow2D(vbo, result.m_raycast.m_start, result.m_hitLocation, arrowThickness * scaleMultiplier, Rgba8::Gray);
        VertexUtils::AddVertsForArrow2D(vbo, result.m_raycast.m_start, result.m_raycast.m_start + result.m_hitNormal, arrowThickness * scaleMultiplier, Rgba8::Orange);
    }
    else if (result.m_blockingHit)
    {
        VertexUtils::AddVertsForArrow2D(vbo, result.m_raycast.m_start, result.m_hitLocation, arrowThickness * scaleMultiplier, Rgba8::Red);
        VertexUtils::AddVertsForArrow2D(vbo, result.m_hitLocation, result.m_hitLocation + result.m_hitNormal, arrowThickness * scaleMultiplier, Rgba8::Red);
    }
    else
    {
        VertexUtils::AddVertsForArrow2D(vbo, result.m_raycast.m_start, result.m_hitLocation, arrowThickness * scaleMultiplier, Rgba8::Yellow);
    }
}



//----------------------------------------------------------------------------------------------------------------------
void AddVertsForDiscCast(VertexBuffer& vbo, WorldDiscCastResult const& result, float scaleMultiplier)
{
    static int const numTrianglesPerDisc = 16;
    static float const pointRadius = 0.1f;
    static float const arrowThickness = 0.05f;

    VertexUtils::AddVertsForCapsule2D(vbo, result.m_discCast.m_start, result.m_discCast.m_start + result.m_discCast.m_direction * result.m_discCast.m_maxDistance, result.m_discCast.m_discRadius, Rgba8(0, 0, 0, 25));
    VertexUtils::AddVertsForCapsule2D(vbo, result.m_discCast.m_start, result.m_discCast.m_start + result.m_discCast.m_direction * result.m_discCast.m_maxDistance * result.m_t, result.m_discCast.m_discRadius, Rgba8(0, 0, 0, 127));

    VertexUtils::AddVertsForArrow2D(vbo, result.m_discCast.m_start, result.m_newDiscCenter, arrowThickness * scaleMultiplier, Rgba8::Yellow);
    VertexUtils::AddVertsForDisc2D(vbo, result.m_newDiscCenter, pointRadius * scaleMultiplier, numTrianglesPerDisc, Rgba8::Yellow);

    if (result.m_blockingHit)
    {
        VertexUtils::AddVertsForDisc2D(vbo, result.m_discCast.m_start, pointRadius * scaleMultiplier, numTrianglesPerDisc, Rgba8::Yellow);
        VertexUtils::AddVertsForDisc2D(vbo, result.m_hitLocation, pointRadius * scaleMultiplier, numTrianglesPerDisc, Rgba8::Yellow);

        VertexUtils::AddVertsForArrow2D(vbo, result.m_hitLocation, result.m_hitLocation + result.m_hitNormal, arrowThickness * scaleMultiplier, Rgba8::Red);
    }
}
