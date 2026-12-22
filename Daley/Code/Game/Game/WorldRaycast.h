// Bradley Christensen - 2022-2026
#pragma once
#include "Engine/Core/TagQuery.h"
#include "Engine/Math/Vec2.h"



class Renderer;
class SCWorld;
class VertexBuffer;



//----------------------------------------------------------------------------------------------------------------------
struct WorldRaycast
{
    WorldRaycast() = default;
    WorldRaycast(Vec2 const& start, Vec2 const& dir, float maxDist) : m_start(start), m_direction(dir), m_maxDistance(maxDist) {}

    bool m_queryWorldTiles = true;
	bool m_treatInvalidTilesAsSolid = true;
    //bool m_queryActors = false; TODO
    TagQuery m_allowedTiles;
    Vec2 m_start;
    Vec2 m_direction;
    float m_maxDistance = 0.f;
};



//----------------------------------------------------------------------------------------------------------------------
struct WorldDiscCast : public WorldRaycast
{
    float m_discRadius = 0.f;
};



//----------------------------------------------------------------------------------------------------------------------
struct WorldRaycastResult
{
    WorldRaycast m_raycast;
    bool m_blockingHit = false;
    bool m_immediateHit = false;
    Vec2 m_hitLocation;
    Vec2 m_hitNormal;
    float m_distance = 0.f;
    float m_t = 1.f;
};



//----------------------------------------------------------------------------------------------------------------------
struct WorldDiscCastResult 
{
    WorldDiscCast m_discCast;
    bool m_blockingHit = false;
    bool m_immediateHit = false;
    Vec2 m_hitLocation;
    Vec2 m_hitNormal;
    Vec2 m_newDiscCenter;
    float m_distance = 0.f;
    float m_t = 1.f;
};



//----------------------------------------------------------------------------------------------------------------------
WorldRaycastResult Raycast(SCWorld const& world, WorldRaycast const& raycast);
WorldDiscCastResult DiscCast(SCWorld const& world, WorldDiscCast const& discCast);

// The point this far from start, or as close to it as enemies can get without walls or the edge of the map in the way
Vec2 GetWalkableLocationNear(SCWorld const& world, Vec2 const& start, Vec2 const& direction, float distance);
void DebugDrawRaycast(WorldRaycastResult const& result, Renderer& renderer);
void AddVertsForRaycast(VertexBuffer& vbo, WorldRaycastResult const& result, float scaleMultiplier = 1.f);
void AddVertsForDiscCast(VertexBuffer& vbo, WorldDiscCastResult const& result, float scaleMultiplier = 1.f);